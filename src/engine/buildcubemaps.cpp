//===== Copyright 1996-2005, Valve Corporation, All rights reserved. ======//
//
// Purpose: 
//
// $Workfile:     $
// $Date:         $
// $NoKeywords: $
//===========================================================================//

// HDRFIXME: reduce the number of include files here.
#include "render_pch.h"
#include "client.h"
#include "cdll_int.h"
#include "lightcache.h"
#include "client_class.h"
#include "icliententitylist.h"
#include "traceinit.h"
#include "server.h"
#include "ispatialpartitioninternal.h"
#include "cdll_engine_int.h"
#include "filesystem.h"
#include "filesystem_engine.h"
#include "materialsystem/itexture.h"
#include "view.h"
#include "tier0/dbg.h"
#include "tier2/fileutils.h"
#include "staticpropmgr.h"
#include "icliententity.h"
#include "gl_drawlights.h"
#include "overlay.h"
#include "vmodes.h"
#include "gl_cvars.h"
#include "utlbuffer.h"
#include "vtf/vtf.h"
#include "bitmap/imageformat.h"
#include "cbenchmark.h"
#include "r_decal.h"
#include "ivideomode.h"
#include "tier0/icommandline.h"
#include "dmxloader/dmxelement.h"
#include "dmxloader/dmxloader.h"
#include "bitmap/floatbitmap.h"
#include "tier2/tier2.h"
#include "../utils/common/bsplib.h"
#include "ibsppack.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

// putting this here so that it is replicated to the client.dll and materialsystem.dll
ConVar dynamic_tonemap( "mat_dynamic_tonemapping", "1", FCVAR_CHEAT );
ConVar building_cubemaps( "building_cubemaps", "0" );
ConVar reload_materials( "reload_materials", "0" );
ConVar r_DrawBeams( "r_DrawBeams", "1", FCVAR_CHEAT, "0=Off, 1=Normal, 2=Wireframe" );

static ConVar mat_force_tonemap_scale( "mat_force_tonemap_scale", "0.0", FCVAR_CHEAT );

static const char *facingName[6] = { "rt", "lf", "bk", "ft", "up", "dn" };

#if !defined( DEDICATED )

// Cubemap builds render outside the normal frame loop. Drain queued studio draws
// before changing the view or reading the back buffer.
extern void V_RenderVGuiOnly();

class CCubemapRenderScope
{
public:
	CCubemapRenderScope() : m_bQueued( Host_AllowQueuedMaterialSystem( false ) )
	{
		V_RenderVGuiOnly();
	}
	~CCubemapRenderScope()
	{
		Host_AllowQueuedMaterialSystem( m_bQueued );
	}
private:
	bool m_bQueued;
};

static bool ValidCubemapSize( int size )
{
	return size > 0 && size <= 1024 && (size & (size - 1)) == 0 &&
		size <= videomode->GetModeWidth() && size <= videomode->GetModeHeight();
}

static bool ReadCubemapFace( IMatRenderContext *ctx, int screenSize, IVTFTexture *cube, int face, bool hdr )
{
	const int size = cube->Width();
	CUtlMemory<unsigned char> pixels( 0, screenSize * screenSize * (hdr ? 8 : 4) );
	ImageLoader::ResampleInfo_t info;
	info.m_nSrcWidth = info.m_nSrcHeight = screenSize;
	info.m_nDestWidth = info.m_nDestHeight = size;
	info.m_flSrcGamma = info.m_flDestGamma = 1.0f;
	info.m_pDest = cube->ImageData( 0, face, 0 );
	info.m_pSrc = pixels.Base();
	if ( hdr )
	{
		ITexture *target = materials->FindTexture( "_rt_FullFrameFB", TEXTURE_GROUP_RENDER_TARGET );
		if ( !target || target->IsError() )
			return false;
		ctx->PushRenderTargetAndViewport( target );
		ctx->ReadPixels( 0, 0, screenSize, screenSize, pixels.Base(), IMAGE_FORMAT_RGBA16161616F );
		ctx->PopRenderTargetAndViewport();
		CUtlMemory<unsigned char> floats( 0, screenSize * screenSize * 16 );
		if ( !ImageLoader::ConvertImageFormat( pixels.Base(), IMAGE_FORMAT_RGBA16161616F,
			floats.Base(), IMAGE_FORMAT_RGBA32323232F, screenSize, screenSize ) )
			return false;
		info.m_pSrc = floats.Base();
		if ( !ImageLoader::ResampleRGBA32323232F( info ) )
			return false;
		for ( int i = 0; i < size * size; ++i )
			reinterpret_cast<float *>( info.m_pDest )[4*i+3] = 1.0f;
	}
	else
	{
		ctx->ReadPixels( 0, 0, screenSize, screenSize, pixels.Base(), IMAGE_FORMAT_RGBA8888 );
		if ( !ImageLoader::ResampleRGBA8888( info ) )
			return false;
		for ( int i = 0; i < size * size; ++i )
			info.m_pDest[4*i+3] = 255;
	}
	return !g_LostVideoMemory;
}



//-----------------------------------------------------------------------------
// Main entry point for taking cubemap snapshots
//-----------------------------------------------------------------------------
static bool TakeCubemapSnapshot( Vector origin, const char *pFileNameBase, int tgaSize, bool bPFM, IVTFTexture *cube = NULL )
{
	if ( IsGameConsole() || g_LostVideoMemory || !ValidCubemapSize( tgaSize ) )
		return false;

	bool success = true;
	const float previousExposure = mat_force_tonemap_scale.GetFloat();
	ITexture *pSaveRenderTarget = NULL;
	
	CMatRenderContextPtr pRenderContext( materials );

	// HDRFIXME: push/pop
	if( bPFM )
	{
		pSaveRenderTarget = pRenderContext->GetRenderTarget();
		pRenderContext->SetRenderTarget( NULL );
	}

	// Render water reflections at 512 where possible, even for small samples.
	int screenBufSize = MAX( 512, tgaSize );
	while ( screenBufSize > videomode->GetModeWidth() || screenBufSize > videomode->GetModeHeight() )
		screenBufSize >>= 1;
	
	char	name[1024];
	CViewSetup	view;
	memset( &view, 0, sizeof(view) );
	view.origin = origin;
	view.m_flAspectRatio = 1.0f;
	view.m_bRenderToSubrectOfLargerScreen = true;

	// garymcthack
	view.zNear = 8.0f;
	view.zFar = 28400.0f;

	view.x = 0;
	view.y = 0;

	view.width = view.m_nUnscaledWidth = screenBufSize;
	view.height = view.m_nUnscaledHeight = screenBufSize;


	const char *pExtension = ".tga";
	if( bPFM )
	{
		pExtension = ".pfm";
	}

	Shader_BeginRendering();

	if( bPFM )
	{
		int backbufferWidth, backbufferHeight;
		materials->GetBackBufferDimensions( backbufferWidth, backbufferHeight );
		pRenderContext->Viewport( 0, 0, backbufferWidth, backbufferHeight );
		pRenderContext->ClearColor3ub( 128, 128, 128 );
		pRenderContext->ClearBuffers( true, true );
	}

	int nFlags = VIEW_CLEAR_COLOR | VIEW_CLEAR_DEPTH;
	
	// NOTE: This is for a workaround on ATI with building cubemaps.  
	// Clearing just the viewport doesn't seem to work properly.
	nFlags |= VIEW_CLEAR_FULL_TARGET;
	
	static float angle0[6]={0, 0, 0, 0, - 90, 90};
	static float angle1[6]={0, 180, 90, 270, 0, 0};
	static CubeMapFaceIndex_t face_idx[6]={CUBEMAP_FACE_RIGHT, CUBEMAP_FACE_LEFT,
										CUBEMAP_FACE_BACK, CUBEMAP_FACE_FRONT,
										CUBEMAP_FACE_UP, CUBEMAP_FACE_DOWN};
	static int engine_cubemap_idx_to_fbm_idx[6]={4, 3, 0, 2, 5, 1};

	if (bPFM)
	{
		FloatCubeMap_t Envmap(tgaSize, tgaSize);
		for( int side = 0; side < 6; side++ )
		{
			view.angles[0] = angle0[side];
			view.angles[1] = angle1[side];
			view.angles[2] = 0;
			view.fov = 90;
			view.fovViewmodel = 90;
			view.origin = origin;
			if (g_pMaterialSystemHardwareConfig->GetHDRType() == HDR_TYPE_INTEGER)
			{
				FloatBitMap_t &hdr_map = Envmap.face_maps[engine_cubemap_idx_to_fbm_idx[side]];
				hdr_map.Clear( 0, 0, 0, 1 );
				// we are going to need to render multiple exposures
				float exposure = 16.0;
				bool bOverExposedTexels = true;
				while( bOverExposedTexels && ( exposure > 0.05 ))
				{
					mat_force_tonemap_scale.SetValue( exposure );
					g_ClientDLL->RenderView( view, nFlags, 0 );
					uint8 * pImage = new uint8[ screenBufSize * screenBufSize * 4 ];
					uint8 * pImage1 = new uint8[ tgaSize * tgaSize * 4 ];

					// Get Bits from the material system
					pRenderContext->ReadPixels( 0, 0, screenBufSize, screenBufSize,
												 pImage, IMAGE_FORMAT_RGBA8888 );

					ImageLoader::ResampleInfo_t info;
					info.m_pSrc = pImage;
					info.m_pDest = pImage1;
					info.m_nSrcWidth = screenBufSize;
					info.m_nSrcHeight = screenBufSize;
					info.m_nDestWidth = tgaSize;
					info.m_nDestHeight = tgaSize;
					info.m_flSrcGamma = 1.0f;
					info.m_flDestGamma = 1.0f;

					if( ! ImageLoader::ResampleRGBA8888( info ) )
					{
						Sys_Error( "Can't resample\n" );
					}
					FloatBitMap_t ldr_map( tgaSize, tgaSize );
					for( int x1 = 0; x1 < tgaSize; x1++ )
						for( int y1 = 0; y1 < tgaSize; y1++ )
							for( int c = 0; c < 3; c++ )
								ldr_map.Pixel( x1, y1, 0, c ) = pImage1[c + 4 * ( x1 + tgaSize * y1 )]* ( 1 / 255.0 );
					delete[] pImage;
					delete[] pImage1;
					ldr_map.RaiseToPower( 2.2 );				// gamma to linear
					float scale = 1.0 / exposure;
					bOverExposedTexels = false;
					for( int x = 0; x < hdr_map.NumCols(); x++ )
						for( int y = 0; y < hdr_map.NumRows(); y++ )
							for( int c = 0; c < 3; c++ )
							{
								float texel = ldr_map.Pixel( x, y, 0, c );
								if ( texel > 0.98 )
									bOverExposedTexels = true;
								texel *= scale;
								hdr_map.Pixel( x, y, 0, c ) = MAX( hdr_map.Pixel( x, y, 0, c ), texel );
							}
					exposure *= 0.75;
					materials->SwapBuffers();
				}
				mat_force_tonemap_scale.SetValue( previousExposure );
				if ( cube )
				{
					float *dest = reinterpret_cast<float *>( cube->ImageData( 0, face_idx[side], 0 ) );
					for ( int y = 0; y < tgaSize; ++y )
					for ( int x = 0; x < tgaSize; ++x )
					{
						for ( int c = 0; c < 3; ++c )
							*dest++ = hdr_map.Pixel( x, y, 0, c );
						*dest++ = 1.0f;
					}
				}
			}
			else
			{
				g_ClientDLL->RenderView( view, nFlags, 0 );
				if ( cube )
				{
					success = ReadCubemapFace( pRenderContext, screenBufSize, cube, face_idx[side], true );
					if ( !success )
						break;
					continue;
				}
				Q_snprintf( name, sizeof( name ), "%s%s%s", pFileNameBase, facingName[side],pExtension );
				Assert( strlen( name ) < 1023 );
				videomode->TakeSnapshotTGARect( name, 0, 0, screenBufSize, screenBufSize, tgaSize, tgaSize, bPFM, face_idx[side]);
			}
		}
		if ( !cube && g_pMaterialSystemHardwareConfig->GetHDRType() == HDR_TYPE_INTEGER)
		{
// 			FloatCubeMap_t OutEnvmap(tgaSize, tgaSize);
// 			for(int f=0;f<6;f++)
// 				OutEnvmap.face_maps[f].Clear(0,0,0,1);
// 			Envmap.Resample(OutEnvmap,15.0);
 			Q_snprintf( name, sizeof( name ), "%s", pFileNameBase);
 			Envmap.WritePFMs( name );
// 			Q_snprintf( name, sizeof( name ), "%s_filtered", pFileNameBase);
// 			OutEnvmap.WritePFMs( name );
		}

	}
	else
	{
		for(int side=0;side<6;side++)
		{
			view.angles[0] = angle0[side];
			view.angles[1] = angle1[side];
			view.angles[2] = 0;
			view.fov = 90;
			view.fovViewmodel = 90;
			view.origin = origin;
			
			
			g_ClientDLL->RenderView( view, nFlags, 0 );
			if ( cube )
			{
				success = ReadCubemapFace( pRenderContext, screenBufSize, cube, face_idx[side], false );
				materials->SwapBuffers();
				if ( !success )
					break;
				continue;
			}
			Q_snprintf( name, sizeof( name ), "%s%s%s", pFileNameBase, facingName[side],pExtension );
			Assert( strlen( name ) < 1023 );
			videomode->TakeSnapshotTGARect( name, 0, 0, screenBufSize, screenBufSize, tgaSize, tgaSize, bPFM, face_idx[side]);
		}
	}
		
	if( bPFM )
	{
		materials->SwapBuffers();
	}
	
	// HDRFIXME: push/pop
	if( bPFM )
	{
		pRenderContext->SetRenderTarget( pSaveRenderTarget );
	}
	return success && !g_LostVideoMemory;
}

class CCubemapCollection
{
public:
	bool Add( char const *szCubemapFile );
	void Purge() { m_arrEntries.RemoveAll(); }

protected:
	CUtlSymbolTable m_arrEntries;
};

//
// Adds a cubemap to the unique list of cubemaps,
// returns true when added a new unique cubemap,
// or false if the cubemap has already been added before.
//
bool CCubemapCollection::Add( char const *szCubemapFile )
{
	if ( m_arrEntries.Find( szCubemapFile ) != CUtlSymbol() )
	{
		return false;
	}
	else
	{
		m_arrEntries.AddString( szCubemapFile );
		return true;
	}
}

static bool BuildSingleCubemap( const Vector &origin, int size, bool hdr, CUtlBuffer &output )
{
	if ( !ValidCubemapSize( size ) )
	{
		Warning( "Bad cubemap size %d. Use a power of two within the current viewport.\n", size );
		return false;
	}
	IVTFTexture *cube = CreateVTFTexture();
	if ( !cube )
		return false;

	const ImageFormat format = hdr ? IMAGE_FORMAT_RGBA32323232F : IMAGE_FORMAT_RGBA8888;
	bool ok = cube->Init( size, size, 1, format, TEXTUREFLAGS_ENVMAP, 1 );
	if ( ok )
		ok = TakeCubemapSnapshot( origin, NULL, size, hdr, cube );
	if ( ok )
	{
		cube->FixCubemapFaceOrientation();
		cube->GenerateMipmaps();
		cube->ComputeReflectivity();
		if ( hdr )
			cube->ConvertImageFormat( IMAGE_FORMAT_RGBA16161616F, false );
		ok = cube->Serialize( output );
	}
	DestroyVTFTexture( cube );
	return ok;
}


//-----------------------------------------------------------------------------
// Grab six views for environment mapping tests
//-----------------------------------------------------------------------------
CON_COMMAND( envmap, "" )
{
	if ( IsGameConsole() )
		return;

	char	base[ 256 ];
	IClientEntity *world = entitylist->GetClientEntity( 0 );

	if( world && world->GetModel() )
	{
		Q_FileBase( modelloader->GetName( ( model_t *)world->GetModel() ), base, sizeof( base ) );
	}
	else
		return;

	int strLen = strlen( base ) + strlen( "cubemap_screenshots/" ) + 1;
	char *str = ( char * )stackalloc( strLen );
	Q_snprintf( str, strLen, "cubemap_screenshots/%s", base );
	g_pFileSystem->CreateDirHierarchy( "cubemap_screenshots", "DEFAULT_WRITE_PATH" );

	CCubemapRenderScope renderScope;
	if ( !TakeCubemapSnapshot( MainViewOrigin(), str, mat_envmaptgasize.GetInt(),
			g_pMaterialSystemHardwareConfig->GetHDRType() != HDR_TYPE_NONE ) )
		Warning( "Failed to capture cubemap faces.\n" );
}


//-----------------------------------------------------------------------------
// Write lighting information to a DMX file
//-----------------------------------------------------------------------------
static void WriteLightProbe( const char *pBasePath, const LightingState_t& state, bool bHDR )
{
	char pFullPath[MAX_PATH];
	Q_strncpy( pFullPath, pBasePath, sizeof(pFullPath) );
	Q_SetExtension( pFullPath, ".prb", sizeof(pFullPath) );

	DECLARE_DMX_CONTEXT();
	CDmxElement *pLightProbe = CreateDmxElement( "DmeElement" );

	const char *pCubemap = pBasePath + Q_strlen( "materials/" );
	CDmxElementModifyScope modify( pLightProbe );
	pLightProbe->SetValue( "name", "lightprobe" );
	pLightProbe->SetValue( "cubemap", pCubemap );

	if ( bHDR )
	{
		char pTemp[MAX_PATH];
		Q_snprintf( pTemp, sizeof(pTemp), "%s_hdr", pCubemap );
		pLightProbe->SetValue( "cubemapHdr", pTemp );
	}

	CDmxAttribute *pAmbientCube = pLightProbe->AddAttribute( "ambientCube" );
	CUtlVector< Vector >& vec = pAmbientCube->GetArrayForEdit<Vector>();
	for ( int i = 0; i < 6 ; ++i )
	{
		vec.AddToTail( state.r_boxcolor[i] );
	}

	CDmxAttribute *pLocalLightList = pLightProbe->AddAttribute( "localLights" );
	CUtlVector< CDmxElement* >& lights = pLocalLightList->GetArrayForEdit<CDmxElement*>();

	modify.Release();

	for ( int i = 0; i < state.numlights; ++i )
	{
		CDmxElement* pLight = CreateDmxElement( "DmeElement" );
		lights.AddToTail( pLight );

		CDmxElementModifyScope modify( pLight );

		const dworldlight_t &wl = *state.locallight[i];

		pLight->SetValue( "color", wl.intensity );
		switch( wl.type )
		{
		case emit_point:
			pLight->SetValue( "name", "Point" );
			pLight->SetValue( "origin", wl.origin );
			pLight->SetValue( "attenuation", Vector( wl.constant_attn, wl.linear_attn, wl.quadratic_attn ) );
			pLight->SetValue( "maxDistance", wl.radius );
			break;

		case emit_spotlight:
			pLight->SetValue( "name", "Spot" );
			pLight->SetValue( "origin", wl.origin );
			pLight->SetValue( "direction", wl.normal );
			pLight->SetValue( "attenuation", Vector( wl.constant_attn, wl.linear_attn, wl.quadratic_attn ) );
			pLight->SetValue( "theta", 2.0f * acosf( clamp( wl.stopdot, -1.0f, 1.0f ) ) );
			pLight->SetValue( "phi", 2.0f * acosf( clamp( wl.stopdot2, -1.0f, 1.0f ) ) );
			pLight->SetValue( "exponent", wl.exponent ? wl.exponent : 1.0f );
			pLight->SetValue( "maxDistance", wl.radius );
			break;

		case emit_surface:
			pLight->SetValue( "name", "Spot" );
			pLight->SetValue( "origin", wl.origin );
			pLight->SetValue( "direction", wl.normal );
			pLight->SetValue( "attenuation", Vector( 0.0f, 0.0f, 1.0f ) );
			pLight->SetValue( "theta", 0.0f );
			pLight->SetValue( "phi", 0.0f );
			pLight->SetValue( "exponent", 1.0f );
			pLight->SetValue( "maxDistance", wl.radius );
			break;

		case emit_skylight:
			pLight->SetValue( "name", "Directional" );
			pLight->SetValue( "direction", wl.normal );
			break;
		}
	}

	CUtlBuffer buf( 0, 0, CUtlBuffer::TEXT_BUFFER );
	if ( SerializeDMX( buf, pLightProbe, pFullPath ) )
	{
		g_pFullFileSystem->WriteFile( pFullPath, "MOD", buf );
	}

	CleanupDMX( pLightProbe );
}


//-----------------------------------------------------------------------------
// Grab an envmap @ the view position + write lighting information
//-----------------------------------------------------------------------------
CON_COMMAND( lightprobe, 
	"Samples the lighting environment.\n"
	"Creates a cubemap and a file indicating the local lighting in a subdirectory called 'materials/lightprobes'\n."
	"The lightprobe command requires you specify a base file name.\n" )
{
	if ( IsGameConsole() )
		return;

	if ( args.ArgC() < 2 ) 
	{
		ConMsg( "sample_lighting usage: lightprobe <base file name> [cubemap dimension]\n" );
		return;
	}

	int nTGASize = mat_envmaptgasize.GetInt();
	if ( args.ArgC() >= 3 )
	{
		nTGASize = atoi( args[2] );
	}

	if ( !entitylist->GetClientEntity( 0 ) || !ValidCubemapSize( nTGASize ) ||
		 !args[1][0] || V_IsAbsolutePath( args[1] ) || V_strstr( args[1], ".." ) ||
		 V_strstr( args[1], ":" ) || V_strlen( args[1] ) > MAX_PATH - 40 )
	{
		Warning( "Use lightprobe <relative name> [power of two within viewport] on a loaded map.\n" );
		return;
	}

	char pBasePath[MAX_PATH];
	Q_snprintf( pBasePath, sizeof(pBasePath), "materials/lightprobes/%s", args[1] );
	Q_StripFilename( pBasePath );
	g_pFileSystem->CreateDirHierarchy( pBasePath, "DEFAULT_WRITE_PATH" );

	CCubemapRenderScope renderScope;
	const Vector origin = MainViewOrigin();
	const bool bHDR = g_pMaterialSystemHardwareConfig->GetHDRType() != HDR_TYPE_NONE;
	for ( int pass = bHDR ? 1 : 0; pass >= 0; --pass )
	{
		CUtlBuffer texture;
		char path[MAX_PATH];
		Q_snprintf( path, sizeof( path ), "materials/lightprobes/%s%s.vtf", args[1], pass ? "_hdr" : "" );
		if ( !BuildSingleCubemap( origin, nTGASize, pass != 0, texture ) ||
			 !g_pFileSystem->WriteFile( path, "MOD", texture ) )
		{
			Warning( "Could not write lightprobe texture '%s'.\n", path );
			return;
		}
	}
	// Get the lighting at the point
	LightingState_t lightingState;
	LightcacheGetDynamic_Stats stats;
	LightcacheGetDynamic( origin, lightingState, stats, NULL );

	Q_snprintf( pBasePath, sizeof(pBasePath), "materials/lightprobes/%s", args[1] );
	WriteLightProbe( pBasePath, lightingState, bHDR );
}


static bool LoadSrcVTFFiles( IVTFTexture *pSrcVTFTextures[6], const char *pSkyboxBaseName )
{
	if ( IsGameConsole() )
	{
		return false;
	}
	else
	{
		int i;
		for( i = 0; i < 6; i++ )
		{
			// !!! FIXME: This needs to open the vmt (or some other method) to find the correct LDR or HDR set of skybox textures! Look in vbsp\cubemap.cpp!
			char srcVTFFileName[1024];
			Q_snprintf( srcVTFFileName, sizeof( srcVTFFileName ), "materials/skybox/%s%s.vtf", pSkyboxBaseName, facingName[i] );

			CUtlBuffer buf;
			if ( !g_pFileSystem->ReadFile( srcVTFFileName, NULL, buf ) )
				return false;

			pSrcVTFTextures[i] = CreateVTFTexture();
			if (!pSrcVTFTextures[i]->Unserialize(buf))
			{
				Warning("*** Error unserializing skybox texture: %s\n", pSkyboxBaseName );
				return false;
			}

			// NOTE: texture[0] is a side texture that could be 1/2 height, so allow this and also allow 4x4 faces
			if ( ( ( pSrcVTFTextures[i]->Width() != pSrcVTFTextures[0]->Width() ) && ( pSrcVTFTextures[i]->Width() != 4 ) ) ||
				 ( ( pSrcVTFTextures[i]->Height() != pSrcVTFTextures[0]->Height() ) && ( pSrcVTFTextures[i]->Height() != pSrcVTFTextures[0]->Height()*2 )  && ( pSrcVTFTextures[i]->Height() != 4 ) ) ||
				 ( pSrcVTFTextures[i]->Flags() != pSrcVTFTextures[0]->Flags() ) )
			{
				Warning("*** Error: Skybox vtf files for %s weren't compiled with the same size texture and/or same flags!\n", pSkyboxBaseName );
				return false;
			}
		}

		return true;
	}
}

#define DEFAULT_CUBEMAP_SIZE 32

void Cubemap_CreateDefaultCubemap( const char *pMapName, IBSPPack *iBSPPack )
{
	if ( IsGameConsole() )
		return;

#ifndef _GAMECONSOLE
	// NOTE: This implementation depends on the fact that all VTF files contain
	// all mipmap levels
	ConVarRef skyboxBaseNameConVar( "sv_skyname" );

	IVTFTexture *pSrcVTFTextures[6];

	if ( !skyboxBaseNameConVar.IsValid() || !skyboxBaseNameConVar.GetString() )
	{
		Warning( "Couldn't create default cubemap\n" );
		return;
	}

	const char *pSkyboxBaseName = skyboxBaseNameConVar.GetString();

	if( !LoadSrcVTFFiles( pSrcVTFTextures, pSkyboxBaseName ) )
	{
		Warning( "Can't load skybox file %s to build the default cubemap!\n", pSkyboxBaseName );
		return;
	}
	Msg( "Creating default cubemaps for env_cubemap using skybox %s...\n", pSkyboxBaseName );
			
	// Figure out the mip differences between the two textures
	int iMipLevelOffset = 0;
	int tmp = pSrcVTFTextures[0]->Width();
	while( tmp > DEFAULT_CUBEMAP_SIZE )
	{
		iMipLevelOffset++;
		tmp >>= 1;
	}

	// Create the destination cubemap
	IVTFTexture *pDstCubemap = CreateVTFTexture();
	pDstCubemap->Init( DEFAULT_CUBEMAP_SIZE, DEFAULT_CUBEMAP_SIZE, 1,
		pSrcVTFTextures[0]->Format(), pSrcVTFTextures[0]->Flags() | TEXTUREFLAGS_ENVMAP, 
		pSrcVTFTextures[0]->FrameCount() );

	// First iterate over all frames
	for (int iFrame = 0; iFrame < pDstCubemap->FrameCount(); ++iFrame)
	{
		// Next iterate over all normal cube faces (we know there's 6 cause it's an envmap)
		for (int iFace = 0; iFace < 6; ++iFace )
		{
			// Finally, iterate over all mip levels in the *destination*
			for (int iMip = 0; iMip < pDstCubemap->MipCount(); ++iMip )
			{
				// Copy the bits from the source images into the cube faces
				unsigned char *pSrcBits = pSrcVTFTextures[iFace]->ImageData( iFrame, 0, iMip + iMipLevelOffset );
				unsigned char *pDstBits = pDstCubemap->ImageData( iFrame, iFace, iMip );
				int iSize = pDstCubemap->ComputeMipSize( iMip );
				int iSrcMipSize = pSrcVTFTextures[iFace]->ComputeMipSize( iMip + iMipLevelOffset );

				// !!! FIXME: Set this to black until the LDR/HDR issues are fixed on line ~563 in this file
				memset( pDstBits, 0, iSize );
				continue;

				if ( ( pSrcVTFTextures[iFace]->Width() == 4 ) && ( pSrcVTFTextures[iFace]->Height() == 4 ) ) // If texture is 4x4 square
				{
					// Force mip level 2 to get the 1x1 face
					unsigned char *pSrcBits = pSrcVTFTextures[iFace]->ImageData( iFrame, 0, 2 );
					int iSrcMipSize = pSrcVTFTextures[iFace]->ComputeMipSize( 2 );

					// Replicate 1x1 mip level across entire face
					//memset( pDstBits, 0, iSize ); 
					for ( int i = 0; i < ( iSize / iSrcMipSize ); i++ )
					{
						memcpy( pDstBits + ( i * iSrcMipSize ), pSrcBits, iSrcMipSize ); 
					}
				}
				else if ( pSrcVTFTextures[iFace]->Width() == pSrcVTFTextures[iFace]->Height() ) // If texture is square
				{
					if ( iSrcMipSize != iSize )
					{
						Warning( "%s - ERROR! Cannot copy square face for default cubemap! iSrcMipSize(%d) != iSize(%d)\n", pSkyboxBaseName, iSrcMipSize, iSize );
						memset( pDstBits, 0, iSize );
					}
					else
					{
						// Just copy the mip level
						memcpy( pDstBits, pSrcBits, iSize ); 
					}
				}
				else if ( pSrcVTFTextures[iFace]->Width() == pSrcVTFTextures[iFace]->Height()*2 ) // If texture is rectangle 2x wide
				{
					int iMipWidth, iMipHeight, iMipDepth;
					pDstCubemap->ComputeMipLevelDimensions( iMip, &iMipWidth, &iMipHeight, &iMipDepth );
					if ( ( iMipHeight > 1 ) && ( iSrcMipSize*2 != iSize ) )
					{
						Warning( "%s - ERROR building default cube map! %d*2 != %d\n", pSkyboxBaseName, iSrcMipSize, iSize );
						memset( pDstBits, 0, iSize );
					}
					else
					{
						// Copy row at a time and repeat last row
						memcpy( pDstBits, pSrcBits, iSize/2 ); 
						//memcpy( pDstBits + iSize/2, pSrcBits, iSize/2 );
						int nSrcRowSize = pSrcVTFTextures[iFace]->RowSizeInBytes( iMip + iMipLevelOffset );
						int nDstRowSize = pDstCubemap->RowSizeInBytes( iMip );
						if ( nSrcRowSize != nDstRowSize )
						{
							Warning( "%s - ERROR building default cube map! nSrcRowSize(%d) != nDstRowSize(%d)!\n", pSkyboxBaseName, nSrcRowSize, nDstRowSize );
							memset( pDstBits, 0, iSize );
						}
						else
						{
							for ( int i = 0; i < ( iSize/2 / nSrcRowSize ); i++ )
							{
								memcpy( pDstBits + iSize/2 + i*nSrcRowSize, pSrcBits + iSrcMipSize - nSrcRowSize, nSrcRowSize );
							}
						}
					}
				}
				else
				{
					// ERROR! This code only supports square and rectangluar 2x wide
					Warning( "%s - Couldn't create default cubemap because texture res is %dx%d\n", pSkyboxBaseName, pSrcVTFTextures[iFace]->Width(), pSrcVTFTextures[iFace]->Height() );
					memset( pDstBits, 0, iSize );
					return;
				}
			}
		}
	}

	int flagUnion = 0;
	int i;
	for( i = 0; i < 6; i++ )
	{
		flagUnion |= pSrcVTFTextures[i]->Flags();
	}
	bool bHasAlpha = 
		( ( flagUnion & ( TEXTUREFLAGS_ONEBITALPHA | TEXTUREFLAGS_EIGHTBITALPHA ) ) != 0 );
	
	// Convert the cube to format that we can apply tools to it...
//	ImageFormat originalFormat = pDstCubemap->Format();
	pDstCubemap->ConvertImageFormat( IMAGE_FORMAT_DEFAULT, false );

	if( !bHasAlpha )
	{
		// set alpha to zero since the source doesn't have any alpha in it
		unsigned char *pImageData = pDstCubemap->ImageData();
		int size = pDstCubemap->ComputeTotalSize(); // in bytes!
		unsigned char *pEnd = pImageData + size;
		for( ; pImageData < pEnd; pImageData += 4 )
		{
			pImageData[3] = ( unsigned char )0;
		}
	}

	// Fixup the cubemap facing
	pDstCubemap->FixCubemapFaceOrientation();

	// Now that the bits are in place, compute the spheremaps...
	pDstCubemap->GenerateSpheremap();

	// Convert the cubemap to the final format
	pDstCubemap->ConvertImageFormat( IMAGE_FORMAT_DXT5, false );

	// Write the puppy out!
	char dstVTFFileName[1024];
	Q_snprintf( dstVTFFileName, sizeof( dstVTFFileName ), "materials/maps/%s/cubemapdefault.vtf", pMapName );

	CUtlBuffer outputBuf;
	if (!pDstCubemap->Serialize( outputBuf ))
	{
		Warning( "Error serializing default cubemap %s\n", dstVTFFileName );
		return;
	}

	// spit out the default one.
	iBSPPack->AddBufferToPack( dstVTFFileName, outputBuf.Base(), outputBuf.TellPut(), false );

	// Clean up the textures
	for( i = 0; i < 6; i++ )
	{
		DestroyVTFTexture( pSrcVTFTextures[i] );
	}
	DestroyVTFTexture( pDstCubemap );
#endif
}	

static void CubemapSampleName( char *path, int size, const char *directory, const mcubemapsample_t &sample, int index, const char *suffix )
{
	if ( index >= 0 )
		Q_snprintf( path, size, "%s/env_cubemap_%d%s", directory, index, suffix );
	else
		Q_snprintf( path, size, "%s/c%d_%d_%d%s", directory, static_cast<int>( sample.origin.x ),
			static_cast<int>( sample.origin.y ), static_cast<int>( sample.origin.z ), suffix );
}


static int savedMouseEnable, savedOpenPortals;
//Added these to seperate from R_BuildCubemapSamples to a) clean it up abit and b) fix the issue where if it fails, mouse is disabled.
static bool saveShadows = true;
static bool bDrawWater = true;
static int nSaveLightStyle = -1;
static int bSaveDrawBeams = true;
static bool bSaveMatSpecular = true;
static int nOldOcclusionVal = 1;
static int nOldBloomDisable = 0;
static int originaldrawMRMModelsVal = 1; 
void R_BuildCubemapSamples_PreBuild()
{
	if ( IsGameConsole() )
		return;

	FORCE_DEFAULT_SPLITSCREEN_PLAYER_GUARD;

	// Make sure that the file is writable before building cubemaps.
	Assert( g_pFileSystem->FileExists( GetBaseLocalClient().m_szLevelName, "GAME" ) );
	if( !g_pFileSystem->IsFileWritable( GetBaseLocalClient().m_szLevelName, "GAME" ) )
	{
		Warning( "%s is not writable!!!  Check it out before running buildcubemaps.\n", GetBaseLocalClient().m_szLevelName.Get() );
		return;
	}

	// disable the mouse so that it won't be recentered all the bloody time.
	ConVarRef cl_mouseenable( "cl_mouseenable" );
	if( cl_mouseenable.IsValid() )
	{
		savedMouseEnable = cl_mouseenable.GetInt();
		cl_mouseenable.SetValue( 0 );
	}
	
	ConVarRef r_shadows( "r_shadows" );
	saveShadows = true;
	if ( r_shadows.IsValid() )
	{
		saveShadows = r_shadows.GetBool();
		r_shadows.SetValue( 0 );
	}
	// Clear the water surface.
	ConVarRef mat_drawwater( "mat_drawwater" );
	bDrawWater = true;
	if ( mat_drawwater.IsValid() )
	{
		bDrawWater = mat_drawwater.GetBool();
		mat_drawwater.SetValue( 0 );
	} 
	nSaveLightStyle = -1;
	ConVarRef r_lightstyle( "r_lightstyle" );
	if ( r_lightstyle.IsValid() )
	{
		nSaveLightStyle = r_lightstyle.GetInt();
		r_lightstyle.SetValue( 0 );
		R_RedownloadAllLightmaps();
	}

	bSaveDrawBeams = r_DrawBeams.GetInt();
	r_DrawBeams.SetValue( 0 );

	bSaveMatSpecular = mat_fastspecular.GetBool();

//	ConVar *r_drawtranslucentworld = ( ConVar * )cv->FindVar( "r_drawtranslucentworld" );
//	ConVar *r_drawtranslucentrenderables = ( ConVar * )cv->FindVar( "r_drawtranslucentrenderables" );

//	bool bSaveDrawTranslucentWorld = true;
//	bool bSaveDrawTranslucentRenderables = true;
//	if( r_drawtranslucentworld )
//	{
//		bSaveDrawTranslucentWorld = r_drawtranslucentworld->GetBool();
		// NOTE! : We use to set this to 0 for HDR.
		//		r_drawtranslucentworld->SetValue( 0 );
//	}
//	if( r_drawtranslucentrenderables )
//	{
//		bSaveDrawTranslucentRenderables = r_drawtranslucentrenderables->GetBool();
		// NOTE! : We use to set this to 0 for HDR.
//		r_drawtranslucentrenderables->SetValue( 0 );
//	}

	building_cubemaps.SetValue( 1 );
	
	ConVarRef r_portalsopenall( "r_portalsopenall" );
	if( r_portalsopenall.IsValid() )
	{
		savedOpenPortals = r_portalsopenall.GetInt();
		r_portalsopenall.SetValue( 1 );
	}

	nOldOcclusionVal = 1;
	ConVarRef r_occlusion( "r_occlusion" );
	if( r_occlusion.IsValid() )
	{
		nOldOcclusionVal = r_occlusion.GetInt();
		r_occlusion.SetValue( 0 );
	}
	
	ConVarRef mat_disable_bloom( "mat_disable_bloom" );
	nOldBloomDisable = 0;
	if ( mat_disable_bloom.IsValid() )
	{
		nOldBloomDisable = mat_disable_bloom.GetInt();
		mat_disable_bloom.SetValue( 1 );
	}
	ConVarRef drawMRMModelsCVar( "r_drawothermodels" );
	if( drawMRMModelsCVar.IsValid() )
		originaldrawMRMModelsVal = drawMRMModelsCVar.GetInt();


}
void R_BuildCubemapSamples_PostBuild()
{
	// re-enable the mouse.
	ConVarRef cl_mouseenable( "cl_mouseenable" );
	if( cl_mouseenable.IsValid() )
	{
		cl_mouseenable.SetValue( savedMouseEnable );
	}
	ConVarRef r_shadows( "r_shadows" );
	if( r_shadows.IsValid() )
	{
		r_shadows.SetValue( saveShadows );
	}
	ConVarRef mat_drawwater( "mat_drawwater" );
	if ( mat_drawwater.IsValid() )
	{
		mat_drawwater.SetValue( bDrawWater );
	}
	if( bSaveMatSpecular )
	{
		mat_fastspecular.SetValue( "1" );
	}
	else
	{
		mat_fastspecular.SetValue( "0" );
	}

	ConVarRef r_lightstyle( "r_lightstyle" );
	if( r_lightstyle.IsValid() )
	{
		r_lightstyle.SetValue( nSaveLightStyle );
		R_RedownloadAllLightmaps();
	}

	ConVarRef r_portalsopenall( "r_portalsopenall" );
	if( r_portalsopenall.IsValid() )
	{
		r_portalsopenall.SetValue( savedOpenPortals );
	}
	ConVarRef r_occlusion( "r_occlusion" );
	if( r_occlusion.IsValid() )
	{
		r_occlusion.SetValue( nOldOcclusionVal );
	}
	ConVarRef mat_disable_bloom( "mat_disable_bloom" );
	if ( mat_disable_bloom.IsValid() )
	{
		mat_disable_bloom.SetValue( nOldBloomDisable);
	}

	r_DrawBeams.SetValue( bSaveDrawBeams );
	
	ConVarRef drawMRMModelsCVar( "r_drawothermodels" );
	if( drawMRMModelsCVar.IsValid() )
	{ 
		drawMRMModelsCVar.SetValue( originaldrawMRMModelsVal );
	}
	building_cubemaps.SetValue( 0 );

}
void R_BuildCubemapSamples( int numIterations )
{
	if ( IsGameConsole() )
		return;

	if ( !entitylist->GetClientEntity( 0 ) || numIterations < 1 )
		return;
	// Make sure that the file is writable before building cubemaps.
	Assert( g_pFileSystem->FileExists( GetBaseLocalClient().m_szLevelName, "GAME" ) );
	if( !g_pFileSystem->IsFileWritable( GetBaseLocalClient().m_szLevelName, "GAME" ) )
	{
		Warning( "%s is not writable!!!  Check it out before running buildcubemaps.\n", GetBaseLocalClient().m_szLevelName.Get() );
		return;
	}
	
	R_BuildCubemapSamples_PreBuild();

	int bounce;
	for( bounce = 0; bounce < numIterations; bounce++ )
	{
		if( bounce == 0 )
		{
			mat_fastspecular.SetValue( "0" );
		}
		else
		{
			mat_fastspecular.SetValue( "1" );
		}
		UpdateMaterialSystemConfig();
		
		char	mapName[ 256 ];
		IClientEntity *world = entitylist->GetClientEntity( 0 );

		if( world && world->GetModel() )
		{
			const model_t *pModel = world->GetModel();
			const char *pModelName = modelloader->GetName( pModel );
			
			// This handles the case where you have a map in a directory under maps. 
			// We need to keep everything after "maps/" so it looks for the BSP file in the right place.
			if ( Q_stristr( pModelName, "maps/" ) == pModelName ||
				Q_stristr( pModelName, "maps\\" ) == pModelName )
			{
				Q_strncpy( mapName, &pModelName[5], sizeof( mapName ) );
				Q_StripExtension( mapName, mapName, sizeof( mapName ) );
			}
			else
			{
				Q_FileBase( pModelName, mapName, sizeof( mapName ) );
			}
		}
		else
		{
			ConDMsg( "R_BuildCubemapSamples: No map loaded!\n" );
			R_BuildCubemapSamples_PostBuild(); 
			return;
		}
		
		model_t *pWorldModel = ( model_t *)world->GetModel();
		char mapPath[MAX_PATH];
		Q_snprintf( mapPath, sizeof( mapPath ), "maps/%s.bsp", mapName );
		char fullMapPath[ MAX_PATH ];
		GetModSubdirectory( mapPath, fullMapPath, MAX_PATH );
		int header[2] = {};
		FileHandle_t bsp = g_pFileSystem->Open( fullMapPath, "rb" );
		if ( bsp != FILESYSTEM_INVALID_HANDLE )
		{
			g_pFileSystem->Read( header, sizeof( header ), bsp );
			g_pFileSystem->Close( bsp );
		}
		const bool bIndexed = LittleLong( header[0] ) == IDBSPHEADER && BSPVersionIsPunt( LittleLong( header[1] ) );
		const int count = pWorldModel->brush.pShared->m_nCubemapSamples;
		if ( LittleLong( header[0] ) != IDBSPHEADER || !count )
		{
			Warning( "No local BSP or cubemap samples for '%s'.\n", mapName );
			R_BuildCubemapSamples_PostBuild();
			return;
		}

		CSysModule *pModule;
		IBSPPackUpdate *iBSPPack = NULL;
		pModule = FileSystem_LoadModule( "bsppack" );
		if ( pModule )
		{
			CreateInterfaceFn factory = Sys_GetFactory( pModule );
			if ( factory )
			{
				iBSPPack = ( IBSPPackUpdate * )factory( IBSPPACK_UPDATE_VERSION, NULL );
			}
		}
		if( !iBSPPack )
		{
			ConMsg( "Can't load bsppack.dll\n" );
			if ( pModule )
				FileSystem_UnloadModule( pModule );
			R_BuildCubemapSamples_PostBuild(); 
			return;
		}
		ConVarRef drawMRMModelsCVar( "r_drawothermodels" );
		if( drawMRMModelsCVar.IsValid() )
		{
			drawMRMModelsCVar.SetValue( 0 );
		}

		bool bOldLightSpritesActive = ActivateLightSprites( true );
		const bool bSupportsHDR = g_pMaterialSystemHardwareConfig->GetHDRType() != HDR_TYPE_NONE;
		char pMatDir[MAX_PATH];
		iBSPPack->SetHDRMode( bSupportsHDR );

		CUtlBuffer map;
		bool ok = iBSPPack->BeginUpdate( g_pFullFileSystem, fullMapPath, map );
		if ( !ok )
			Warning( "Cannot update the embedded pack in %s.\n", fullMapPath );

		// Cram the textures into the bsp.
		Q_snprintf( pMatDir, sizeof(pMatDir), "materials/maps/%s", mapName );
		CCubemapCollection uniqueCubemaps;
		for ( int i = 0; ok && i < count; ++i )
		{
			const mcubemapsample_t &sample = pWorldModel->brush.pShared->m_pCubemapSamples[i];
			char name[MAX_PATH];
			CubemapSampleName( name, sizeof( name ), pMatDir, sample, bIndexed ? i : -1,
				bSupportsHDR ? ".hdr.vtf" : ".vtf" );
			if ( !uniqueCubemaps.Add( name ) )
				continue;

			Msg( "bounce: %d/%d sample: %d/%d\n", bounce+1, numIterations, i+1, count );
			int size = sample.size == 0 ? mat_envmaptgasize.GetInt() :
				( sample.size > 0 && sample.size <= 11 ? 1 << (sample.size - 1) : 0 );
			CUtlBuffer texture;
			if ( !BuildSingleCubemap( sample.origin, size, bSupportsHDR, texture ) )
			{
				ok = false;
				break;
			}
			iBSPPack->AddBufferToPack( name, texture.Base(), texture.TellPut(), false );
		}
		ActivateLightSprites( bOldLightSpritesActive );
		if ( ok )
		{
			if ( !bIndexed )
				Cubemap_CreateDefaultCubemap( mapName, iBSPPack );
			ok = iBSPPack->CommitUpdate( fullMapPath, map );
			if ( !ok )
				Warning( "Could not replace %s with the updated BSP.\n", fullMapPath );
		}
		iBSPPack->ClearPackFile();
		FileSystem_UnloadModule( pModule );
		if ( !ok )
		{
			Warning( "Cubemap capture failed, map left unchanged.\n" );
			R_BuildCubemapSamples_PostBuild();
			UpdateMaterialSystemConfig();
			return;
		}
		if ( bounce + 1 != numIterations )
			continue;

		if ( Host_IsSinglePlayerGame() )
		{
			// use restart setpos to back to the same point in the same map
			Cbuf_AddText( Cbuf_GetCurrentPlayer(), "restart setpos\n" );
		}
		else
		{
			// can't use restart in a multiplayer game, so just load the map in listen server mode.
			// FIXME: Could add a setpos x y z setang a b c to end of the map command to reset the location, but l4d stomps it with a spawn point. 
			Cbuf_AddText( Cbuf_GetCurrentPlayer(), va( "map %s\n", mapName ) );
		}
	}

	R_BuildCubemapSamples_PostBuild(); 

	UpdateMaterialSystemConfig();

	// after map reloads, run any state that had to wait for map to reload
	reload_materials.SetValue( 1 );
}

#if !defined( DEDICATED ) && !defined( _GAMECONSOLE )
CON_COMMAND( buildcubemaps, "Rebuild cubemaps." )
{
	CCubemapRenderScope renderScope;
	if ( args.ArgC() == 1 )
	{
		R_BuildCubemapSamples( 1 );
	}
	else if( args.ArgC() == 2 )
	{
		R_BuildCubemapSamples( atoi( args[ 1 ] ) );
	}
	else
	{
		ConMsg( "Usage: buildcubemaps [numBounces]\n" );
	}
}
#endif // DEDICATED

#endif
