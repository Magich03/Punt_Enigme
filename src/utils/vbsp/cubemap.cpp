//========= Copyright © 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
// $NoKeywords: $
//=============================================================================//

#include "vbsp.h"
#include "bsplib.h"
#include "tier1/utlbuffer.h"
#include "tier1/utlmap.h"
#include "tier1/utldict.h"
#include "mathlib/vector4d.h"
#include "punt_cubemap.h"
#include "tier1/utlvector.h"
#include "bitmap/imageformat.h"
#include <keyvalues.h>
#include "tier1/strtools.h"
#include "tier1/utlsymbol.h"
#include "vtf/vtf.h"
#include "materialpatch.h"
#include "materialsystem/imaterialsystem.h"
#include "materialsystem/imaterial.h"
#include "materialsystem/imaterialvar.h"


/*
	Meager documentation for how the cubemaps are assigned.


	While loading the map, it calls:
		*** Cubemap_SaveBrushSides
			Builds a list of what cubemaps manually were assigned to what faces
			in s_EnvCubemapToBrushSides.

	Immediately after loading the map, it calls:
		*** Cubemap_FixupBrushSidesMaterials
			Goes through s_EnvCubemapToBrushSides and does Cubemap_CreateTexInfo for each
			side referenced by an env_cubemap manually.

	Then it calls Cubemap_AttachDefaultCubemapToSpecularSides:
		*** Cubemap_InitCubemapSideData:
			Setup s_aCubemapSideData.bHasEnvMapInMaterial and bManuallyPickedByAnEnvCubemap for each side.
			bHasEnvMapInMaterial is set if the side's material has $envmap.
			bManuallyPickedByAnEnvCubemap is true if the side was in s_EnvCubemapToBrushSides.

		Then, for each bHasEnvMapInMaterial and !bManuallyPickedByAnEnvCubemap (ie: every specular surface that wasn't 
		referenced by some env_cubemap), it does Cubemap_CreateTexInfo.
*/

struct PatchInfo_t
{
	char *m_pMapName;
	int m_pOrigin[3];
};

struct CubemapInfo_t
{
	int m_nTableId;
	bool m_bSpecular;
};

static bool CubemapLessFunc( const CubemapInfo_t &lhs, const CubemapInfo_t &rhs )
{ 
	return ( lhs.m_nTableId < rhs.m_nTableId );	
}


typedef CUtlVector<int> IntVector_t;
static CUtlVector<IntVector_t> s_EnvCubemapToBrushSides;

static CUtlVector<char *> s_DefaultCubemapNames;
static char g_IsCubemapTexData[MAX_MAP_TEXDATA];


struct CubemapSideData_t
{
	bool bHasEnvMapInMaterial;
	bool bManuallyPickedByAnEnvCubemap;
};

static CubemapSideData_t s_aCubemapSideData[MAX_MAP_BRUSHSIDES];



inline bool SideHasCubemapAndWasntManuallyReferenced( int iSide )
{
	return s_aCubemapSideData[iSide].bHasEnvMapInMaterial && !s_aCubemapSideData[iSide].bManuallyPickedByAnEnvCubemap;
}


void Cubemap_InsertSample( const Vector& origin, int size )
{
	if ( g_nCubemapSamples >= MAX_MAP_CUBEMAPSAMPLES )
		Error( "Too many env_cubemap entities (limit %d)\n", MAX_MAP_CUBEMAPSAMPLES );
	dcubemapsample_t *pSample = &g_CubemapSamples[g_nCubemapSamples];
	pSample->origin[0] = ( int )origin[0];	
	pSample->origin[1] = ( int )origin[1];	
	pSample->origin[2] = ( int )origin[2];	
	pSample->size = size;
	g_nCubemapSamples++;
}

struct PuntCubemapDetailDisk_t
{
	int m_nIndex;
	Vector m_vOrigin;
	byte m_bPriority;
	byte m_Padding0[3];
	float m_flPriority;
	float m_flPriorityRadius;
	byte m_bUseVolumeForPriority;
	byte m_bStrictPriority;
	byte m_Padding1[2];
	int m_nType;
	Vector m_vSphereOrigin;
	float m_flSphereRadius;
	int m_nFirstFloat;
	int m_nFloatCount;
};
COMPILE_TIME_ASSERT( sizeof( PuntCubemapDetailDisk_t ) == 60 );
COMPILE_TIME_ASSERT( sizeof( Vector4D ) == 16 );

static CUtlVector<PuntCubemapDetailDisk_t> s_PuntCubemapDetails;
static CUtlVector<Vector4D> s_PuntCubemapVolumes;
static CUtlVector<byte> s_PuntCubemapBrushPriorities;

static bool PuntCubemapBox( const CUtlVector<Vector4D> &planes, CUtlVector<Vector4D> &matrix )
{
	if ( planes.Count() != 6 )
		return false;

	bool used[6] = {};
	Vector axes[3];
	for ( int row = 0; row < 3; ++row )
	{
		int first = 0;
		while ( used[first] )
			++first;
		const Vector4D &a = planes[first];
		const Vector normal( a.x, a.y, a.z );
		int opposite = first + 1;
		for ( ; opposite < 6; ++opposite )
		{
			const Vector4D &b = planes[opposite];
			if ( !used[opposite] && fabsf( a.x + b.x ) < 0.001f && fabsf( a.y + b.y ) < 0.001f && fabsf( a.z + b.z ) < 0.001f )
				break;
		}
		if ( opposite == 6 )
			return false;
		for ( int axis = 0; axis < row; ++axis )
		{
			if ( fabsf( DotProduct( axes[axis], normal ) ) > 0.001f )
				return false;
		}
		const float upper = -planes[opposite].w;
		const float lower = a.w;
		if ( upper - lower <= 0.001f )
			return false;
		const float scale = 1.0f / ( upper - lower );
		matrix.AddToTail( Vector4D( normal.x * scale, normal.y * scale, normal.z * scale, -lower * scale ) );
		axes[row] = normal;
		used[first] = used[opposite] = true;
	}
	return true;
}

static int PuntCubemapVolume( const entity_t &volume, CUtlVector<Vector4D> &data )
{
	int brushCount = 0;
	for ( int i = 0; i < volume.numbrushes; ++i )
		brushCount += g_MainMap->mapbrushes[volume.firstbrush + i].numsides > 0;
	if ( brushCount == 0 )
		return CUBEMAP_PARALLAX_NONE;

	const bool bMesh = brushCount > 1;
	for ( int i = 0; i < volume.numbrushes; ++i )
	{
		const mapbrush_t &brush = g_MainMap->mapbrushes[volume.firstbrush + i];
		for ( int j = 0; j < brush.numsides; ++j )
		{
			const side_t &side = brush.original_sides[j];
			const winding_t *w = side.winding;
			if ( side.bevel || !w || w->numpoints < 3 || ( side.surf & ( SURF_NODRAW | SURF_SKIP ) ) != 0 )
				continue;

			if ( bMesh )
			{
				const char *name = g_MainMap->side_brushtextures[&side - g_MainMap->brushsides].name;
				float faceMode = 0.0f;
				if ( !Q_stricmp( name, "tools/toolscubemapvolumebackface" ) )
					faceMode = 1.0f;
				else if ( !Q_stricmp( name, "tools/toolscubemapvolumetwosided" ) )
					faceMode = 2.0f;
				for ( int k = w->numpoints - 2; k > 0; --k )
				{
					const int vertices[] = { w->numpoints - 1, k, k - 1 };
					for ( int index : vertices )
					{
						const Vector point = w->p[index] + volume.origin;
						data.AddToTail( Vector4D( point.x, point.y, point.z, faceMode ) );
					}
				}
			}
			else
			{
				const plane_t &plane = g_MainMap->mapplanes[side.planenum];
				data.AddToTail( Vector4D( -plane.normal.x, -plane.normal.y, -plane.normal.z,
					-( plane.dist + DotProduct( plane.normal, volume.origin ) ) ) );
			}
		}
	}

	if ( !bMesh )
	{
		CUtlVector<Vector4D> matrix;
		if ( PuntCubemapBox( data, matrix ) )
		{
			data.Swap( matrix );
			return CUBEMAP_PARALLAX_BOX;
		}
	}
	if ( data.Count() >= 4 )
		return bMesh ? CUBEMAP_PARALLAX_MESH : CUBEMAP_PARALLAX_PLANAR;
	data.RemoveAll();
	return CUBEMAP_PARALLAX_NONE;
}

static void PuntRemoveCubemapVolumeBrushes( const CUtlVector<int> &volumeEntities )
{
	CUtlVector<bool> remove;
	remove.SetCount( g_MainMap->nummapbrushes );
	for ( int i = 0; i < remove.Count(); ++i )
		remove[i] = false;
	for ( int nVolume = 0; nVolume < volumeEntities.Count(); ++nVolume )
	{
		entity_t &entity = g_MainMap->entities[volumeEntities[nVolume]];
		for ( int i = 0; i < entity.numbrushes; ++i )
			remove[entity.firstbrush + i] = true;
		entity.epairs = NULL;
		entity.numbrushes = 0;
	}

	CUtlVector<int> brushOffsets;
	brushOffsets.SetCount( remove.Count() + 1 );
	int dest = 0;
	for ( int src = 0; src < remove.Count(); ++src )
	{
		brushOffsets[src] = dest;
		if ( remove[src] )
			continue;
		if ( dest != src )
			g_MainMap->mapbrushes[dest] = g_MainMap->mapbrushes[src];
		++dest;
	}
	brushOffsets[remove.Count()] = dest;
	g_MainMap->nummapbrushes = dest;
	for ( int i = 0; i < g_MainMap->num_entities; ++i )
		g_MainMap->entities[i].firstbrush = brushOffsets[g_MainMap->entities[i].firstbrush];
}

void Cubemap_BuildPuntData()
{
	CUtlDict<int, int> namedVolumes;
	CUtlVector<int> volumeEntities;
	for ( int i = 0; i < g_MainMap->num_entities; ++i )
	{
		entity_t &entity = g_MainMap->entities[i];
		if ( Q_stricmp( ValueForKey( &entity, "classname" ), "env_cubemap_volume" ) )
			continue;
		volumeEntities.AddToTail( i );
		const char *name = ValueForKey( &entity, "targetname" );
		if ( !*name )
		{
			Vector nearPoint = entity.origin;
			if ( entity.numbrushes )
			{
				const mapbrush_t &brush = g_MainMap->mapbrushes[entity.firstbrush];
				nearPoint += ( brush.mins + brush.maxs ) * 0.5f;
			}
			Warning( "WARNING: env_cubemap_volume without a name near (%.1f %.1f %.1f) will be removed. Set targetname and reference it from env_cubemap.\n",
				nearPoint.x, nearPoint.y, nearPoint.z );
		}
		else if ( namedVolumes.Find( name ) != namedVolumes.InvalidIndex() )
			Error( "Multiple env_cubemap_volume entities named %s\n", name );
		else
			namedVolumes.Insert( name, i );
	}

	const bool needsDefault = g_nCubemapSamples == 0;
	entity_t fallback = {};
	if ( needsDefault )
	{
		Warning( "WARNING: Map does not contain env_cubemaps.\n" );
		fallback.origin.Init();
		int i;
		for ( i = 0; i < g_MainMap->num_entities; ++i )
		{
			entity_t &spawn = g_MainMap->entities[i];
			if ( !Q_stricmp( ValueForKey( &spawn, "classname" ), "info_player_start" ) )
			{
				fallback.origin = spawn.origin + Vector( 0, 0, 64 );
				Msg( "Placing default cubemap at info_player_start + eye height.\n" );
				break;
			}
		}
		if ( i == g_MainMap->num_entities )
			Warning( "Placing default cubemap at world origin. This may cause problems!\n" );
		Cubemap_InsertSample( fallback.origin, 0 );
		Cubemap_SaveBrushSides( "" );
	}

	const int width = 256;
	const int height = MAX_MAP_CUBEMAPSAMPLES;
	const char *dataPath = "materials/dev/cubemap_parallax_data.vtf";
	RemoveFileFromPak( GetPakFile(), dataPath );
	IVTFTexture *texture = NULL;
	if ( g_nCubemapSamples > 0 )
	{
		texture = CreateVTFTexture();
		texture->Init( width, height, 1, IMAGE_FORMAT_RGBA32323232F, TEXTUREFLAGS_POINTSAMPLE |
			TEXTUREFLAGS_CLAMPS | TEXTUREFLAGS_CLAMPT | TEXTUREFLAGS_NOMIP | TEXTUREFLAGS_NOLOD | TEXTUREFLAGS_NODEBUGOVERRIDE, 1, 1 );
		memset( texture->ImageData( 0, 0, 0 ), 0, width * height * sizeof( Vector4D ) );
	}

	s_PuntCubemapDetails.RemoveAll();
	s_PuntCubemapVolumes.RemoveAll();
	s_PuntCubemapBrushPriorities.RemoveAll();
	for ( int i = needsDefault ? -1 : 0; i < g_MainMap->num_entities; ++i )
	{
		entity_t &entity = i < 0 ? fallback : g_MainMap->entities[i];
		if ( i >= 0 && Q_stricmp( ValueForKey( &entity, "classname" ), "env_cubemap" ) )
			continue;
		PuntCubemapDetailDisk_t detail = {};
		detail.m_nIndex = s_PuntCubemapDetails.Count();
		detail.m_vOrigin = detail.m_vSphereOrigin = entity.origin;
		detail.m_bPriority = IntForKey( &entity, "Priority" ) != 0;
		detail.m_bUseVolumeForPriority = IntForKey( &entity, "UseVolumeAsPriority" ) != 0;
		detail.m_bStrictPriority = IntForKey( &entity, "StrictPriorityZones" ) != 0;
		detail.m_flPriority = FloatForKeyWithDefault( &entity, "PriorityValue", 1.0f );
		detail.m_flSphereRadius = FloatForKeyWithDefault( &entity, "radius", -1.0f );
		detail.m_flPriorityRadius = FloatForKeyWithDefault( &entity, "PriorityRadius", -1.0f );
		if ( detail.m_flPriorityRadius <= 0.0f )
			detail.m_flPriorityRadius = detail.m_flSphereRadius;
		detail.m_nFirstFloat = detail.m_nFloatCount = -1;
		detail.m_nType = detail.m_flSphereRadius > 0.0f ? CUBEMAP_PARALLAX_SPHERE : CUBEMAP_PARALLAX_NONE;

		CUtlVector<Vector4D> data;
		const char *name = ValueForKey( &entity, "volume" );
		if ( *name )
		{
			const int found = namedVolumes.Find( name );
			if ( found == namedVolumes.InvalidIndex() )
				Warning( "env_cubemap references missing volume %s\n", name );
			else
			{
				const int type = PuntCubemapVolume( g_MainMap->entities[namedVolumes[found]], data );
				if ( data.Count() == 0 )
					Warning( "env_cubemap_volume %s has no usable sides\n", name );
				else
					detail.m_nType = type;
			}
		}
		if ( data.Count() > width - 3 )
			Error( "env_cubemap_volume %s exceeds %d data entries\n", name, width - 3 );
		if ( data.Count() > 0 )
		{
			detail.m_nFirstFloat = s_PuntCubemapVolumes.Count() * 4;
			detail.m_nFloatCount = data.Count() * 4;
			s_PuntCubemapVolumes.AddMultipleToTail( data.Count(), data.Base() );
		}

		Vector4D *row = reinterpret_cast<Vector4D *>( texture->ImageData( 0, 0, 0, 0, detail.m_nIndex ) );
		row[0].Init( detail.m_vOrigin.x, detail.m_vOrigin.y, detail.m_vOrigin.z, static_cast<float>( detail.m_nType ) );
		row[1].Init( detail.m_vSphereOrigin.x, detail.m_vSphereOrigin.y, detail.m_vSphereOrigin.z, detail.m_flSphereRadius );
		const bool bIndexed = detail.m_nType >= CUBEMAP_PARALLAX_PLANAR;
		if ( bIndexed )
			row[2].Init( static_cast<float>( data.Count() ), 0, 0, 0 );
		if ( data.Count() > 0 )
			memcpy( row + ( bIndexed ? 3 : 2 ), data.Base(), data.Count() * sizeof( Vector4D ) );
		s_PuntCubemapDetails.AddToTail( detail );
		s_PuntCubemapBrushPriorities.AddToTail( IntForKey( &entity, "UsePriorityForBrushes" ) != 0 );
		entity.epairs = NULL;
	}

	SetPuntBSPExtraLump( LUMP_CUBEMAP_DETAILS, s_PuntCubemapDetails.Base(), s_PuntCubemapDetails.Count() * sizeof( PuntCubemapDetailDisk_t ) );
	SetPuntBSPExtraLump( LUMP_CUBEMAP_VOLUMES, s_PuntCubemapVolumes.Base(), s_PuntCubemapVolumes.Count() * sizeof( Vector4D ) );
	if ( texture )
	{
		CUtlBuffer output;
		if ( !texture->Serialize( output ) )
			Error( "Could not serialize Punt cubemap parallax data\n" );
		AddBufferToPak( GetPakFile(), dataPath, output.Base(), output.TellPut(), false );
		DestroyVTFTexture( texture );
	}
	if ( volumeEntities.Count() > 0 )
		PuntRemoveCubemapVolumeBrushes( volumeEntities );
}

static const char *FindSkyboxMaterialName( void )
{
	for( int i = 0; i < g_MainMap->num_entities; i++ )
	{
		char* pEntity = ValueForKey(&g_MainMap->entities[i], "classname");
		if (!strcmp(pEntity, "worldspawn"))
		{
			return ValueForKey( &g_MainMap->entities[i], "skyname" );
		}
	}
	return NULL;
}

static void BackSlashToForwardSlash( char *pname )
{
	while ( *pname ) {
		if ( *pname == '\\' )
			*pname = '/';
		pname++;
	}
}

static void ForwardSlashToBackSlash( char *pname )
{
	while ( *pname ) {
		if ( *pname == '/' )
			*pname = '\\';
		pname++;
	}
}


//-----------------------------------------------------------------------------
// Finds materials that are used by a particular material
//-----------------------------------------------------------------------------
#define MAX_MATERIAL_NAME 512

// This is the list of materialvars which are used in our codebase to look up dependent materials
static const char *s_pDependentMaterialVar[] = 
{
	"$bottommaterial",	// Used by water materials
	"$crackmaterial",	// Used by shattered glass materials
	"$fallbackmaterial",	// Used by all materials

	"",					// Always must be last
};

static const char *FindDependentMaterial( const char *pMaterialName, const char **ppMaterialVar = NULL )
{
	// FIXME: This is a terrible way of doing this! It creates a dependency
	// between vbsp and *all* code which reads dependent materials from materialvars
	// At the time of writing this function, that means the engine + studiorender.
	// We need a better way of figuring out how to do this, but for now I'm trying to do
	// the fastest solution possible since it's close to ship

	static char pDependentMaterialName[MAX_MATERIAL_NAME];
	for( int i = 0; s_pDependentMaterialVar[i][0]; ++i )
	{
		if ( !GetValueFromMaterial( pMaterialName, s_pDependentMaterialVar[i], pDependentMaterialName, MAX_MATERIAL_NAME - 1 ) )
			continue;

		if ( !Q_stricmp( pDependentMaterialName, pMaterialName ) )
		{
			Warning( "Material %s is depending on itself through materialvar %s! Ignoring...\n", pMaterialName, s_pDependentMaterialVar[i] );
				continue;
		}

		// Return the material var that caused the dependency
		if ( ppMaterialVar )
		{
			*ppMaterialVar = s_pDependentMaterialVar[i];
		}

#ifdef _DEBUG
		// FIXME: Note that this code breaks if a material has more than 1 dependent material
		++i;
		static char pDependentMaterialName2[MAX_MATERIAL_NAME];
		while( s_pDependentMaterialVar[i][0] )
		{
			Assert( !GetValueFromMaterial( pMaterialName, s_pDependentMaterialVar[i], pDependentMaterialName2, MAX_MATERIAL_NAME - 1 ) );
			++i;
		}
#endif

		return pDependentMaterialName;
	}

	return NULL;
}

void VTFNameToHDRVTFName( const char *pSrcName, char *pDest, int maxLen, bool bHDR )
{
	Q_strncpy( pDest, pSrcName, maxLen );
	if( !bHDR )
	{
		return;
	}
	char *pDot = Q_stristr( pDest, ".vtf" );
	if( !pDot )
	{
		return;
	}
	Q_strncpy( pDot, ".hdr.vtf", maxLen - ( pDot - pDest ) );
}

#define DEFAULT_CUBEMAP_SIZE 32

void CreateDefaultCubemaps( bool bHDR )
{
	memset( g_IsCubemapTexData, 0, sizeof(g_IsCubemapTexData) );

	// Create the destination cubemap
	IVTFTexture *pDstCubemap = CreateVTFTexture();
	pDstCubemap->Init( DEFAULT_CUBEMAP_SIZE, DEFAULT_CUBEMAP_SIZE, 1,
		IMAGE_FORMAT_DEFAULT, TEXTUREFLAGS_ENVMAP, 1 );

	// First iterate over all frames
	for (int iFrame = 0; iFrame < pDstCubemap->FrameCount(); ++iFrame)
	{
		// Next iterate over all normal cube faces (we know there's 6 cause it's an envmap)
		for (int iFace = 0; iFace < 6; ++iFace )
		{
			// Finally, iterate over all mip levels in the *destination*
			for (int iMip = 0; iMip < pDstCubemap->MipCount(); ++iMip )
			{
				unsigned char *pDstBits = pDstCubemap->ImageData( iFrame, iFace, iMip );
				int iSize = pDstCubemap->ComputeMipSize( iMip );
				// Make the default cubemap black
				memset( pDstBits, 0, iSize );
			}
		}
	}

	// Now that the bits are in place, compute the spheremaps...
	pDstCubemap->GenerateSpheremap();

	// Convert the cubemap to the final format
	pDstCubemap->ConvertImageFormat( bHDR ? IMAGE_FORMAT_RGBA16161616F : IMAGE_FORMAT_DXT5, false );

	// Write the puppy out!
	char dstVTFFileName[1024];
	if( bHDR )
	{
		sprintf( dstVTFFileName, "materials/maps/%s/cubemapdefault.hdr.vtf", mapbase );
	}
	else
	{
		sprintf( dstVTFFileName, "materials/maps/%s/cubemapdefault.vtf", mapbase );
	}

	CUtlBuffer outputBuf;
	if (!pDstCubemap->Serialize( outputBuf ))
	{
		Warning( "Error serializing default cubemap %s\n", dstVTFFileName );
		return;
	}

	IZip *pak = GetPakFile();

	// spit out the default one.
	AddBufferToPak( pak, dstVTFFileName, outputBuf.Base(), outputBuf.TellPut(), false );

	// spit out all of the ones that are attached to world geometry.
	int i;
	for( i = 0; i < s_DefaultCubemapNames.Count(); i++ )
	{
		char vtfName[MAX_PATH];
		VTFNameToHDRVTFName( s_DefaultCubemapNames[i], vtfName, MAX_PATH, bHDR );
		if( FileExistsInPak( pak, vtfName ) )
		{
			continue;
		}
		AddBufferToPak( pak, vtfName, outputBuf.Base(),outputBuf.TellPut(), false );
	}

	DestroyVTFTexture( pDstCubemap );
}	

void Cubemap_CreateDefaultCubemaps( void )
{
	CreateDefaultCubemaps( false );
	CreateDefaultCubemaps( true );
}

// Builds a list of what cubemaps manually were assigned to what faces
// in s_EnvCubemapToBrushSides.
void Cubemap_SaveBrushSides( const char *pSideListStr )
{
	IntVector_t &brushSidesVector = s_EnvCubemapToBrushSides[s_EnvCubemapToBrushSides.AddToTail()];
	char *pTmp = ( char * )_alloca( strlen( pSideListStr ) + 1 );
	strcpy( pTmp, pSideListStr );
	const char *pScan = strtok( pTmp, " " );
	if( !pScan )
	{
		return;
	}
	do
	{
		int brushSideID;
		if( sscanf( pScan, "%d", &brushSideID ) == 1 )
		{
			brushSidesVector.AddToTail( brushSideID );
		}
	} while( ( pScan = strtok( NULL, " " ) ) );
}


//-----------------------------------------------------------------------------
// Generate patched material name
//-----------------------------------------------------------------------------
static void GeneratePatchedName( const char *pMaterialName, const PatchInfo_t &info, bool bMaterialName, char *pBuffer, int nMaxLen )
{
	const char *pSeparator = bMaterialName ? "_" : "";
	int nLen = Q_snprintf( pBuffer, nMaxLen, "maps/%s/%s%s%d_%d_%d", info.m_pMapName, 
		pMaterialName, pSeparator, info.m_pOrigin[0], info.m_pOrigin[1], info.m_pOrigin[2] ); 

	if ( bMaterialName )
	{
		Assert( nLen < TEXTURE_NAME_LENGTH - 1 );
		if ( nLen >= TEXTURE_NAME_LENGTH - 1 )
		{
			Error( "Generated env_cubemap patch name : %s too long! (max = %d)\n", pBuffer, TEXTURE_NAME_LENGTH );
		}
	}

	BackSlashToForwardSlash( pBuffer );
	Q_strlower( pBuffer );
}


//-----------------------------------------------------------------------------
// Patches the $envmap for a material and all its dependents, returns true if any patching happened
//-----------------------------------------------------------------------------
static bool PatchEnvmapForMaterialAndDependents( const char *pMaterialName, const PatchInfo_t &info, const char *pCubemapTexture )
{
	// Do *NOT* patch the material if there is an $envmap specified and it's not 'env_cubemap'

	// FIXME: It's theoretically ok to patch the material if $envmap is not specified,
	// because we're using the 'replace' block, which will only add the env_cubemap if 
	// $envmap is specified in the source material. But it will fail if someone adds
	// a specific non-env_cubemap $envmap to the source material at a later point. Bleah

	// See if we have an $envmap to patch
	bool bShouldPatchEnvCubemap = DoesMaterialHaveKeyValuePair( pMaterialName, "$envmap", "env_cubemap" );

	// See if we have a dependent material to patch
	bool bDependentMaterialPatched = false;
	const char *pDependentMaterialVar = NULL;
	const char *pDependentMaterial = FindDependentMaterial( pMaterialName, &pDependentMaterialVar );
	if ( pDependentMaterial )
	{
		bDependentMaterialPatched = PatchEnvmapForMaterialAndDependents( pDependentMaterial, info, pCubemapTexture );
	}

	// If we have neither to patch, we're done
	if ( !bShouldPatchEnvCubemap && !bDependentMaterialPatched )
		return false;

	// Otherwise we have to make a patched version of ourselves
	char pPatchedMaterialName[1024];
	GeneratePatchedName( pMaterialName, info, true, pPatchedMaterialName, 1024 );

	MaterialPatchInfo_t pPatchInfo[2];
	int nPatchCount = 0;
	if ( bShouldPatchEnvCubemap )
	{
		pPatchInfo[nPatchCount].m_pKey = "$envmap";
		pPatchInfo[nPatchCount].m_pRequiredOriginalValue = "env_cubemap";
		pPatchInfo[nPatchCount].m_pValue = pCubemapTexture;
		++nPatchCount;
	}

	char pDependentPatchedMaterialName[1024];
	if ( bDependentMaterialPatched )
	{
		// FIXME: Annoying! I either have to pass back the patched dependent material name
		// or reconstruct it. Both are sucky.
		GeneratePatchedName( pDependentMaterial, info, true, pDependentPatchedMaterialName, 1024 );
		pPatchInfo[nPatchCount].m_pKey = pDependentMaterialVar;
		pPatchInfo[nPatchCount].m_pValue = pDependentPatchedMaterialName;
		++nPatchCount;
	}

	CreateMaterialPatch( pMaterialName, pPatchedMaterialName, nPatchCount, pPatchInfo, PATCH_REPLACE );

	return true;
}


//-----------------------------------------------------------------------------
// Finds a texinfo that has a particular 
//-----------------------------------------------------------------------------


//-----------------------------------------------------------------------------
// Create a VMT to override the specified texinfo which references the cubemap entity at the specified origin.
// Returns the index of the new (or preexisting) texinfo referencing that VMT.
//
// Also adds the new cubemap VTF filename to s_DefaultCubemapNames so it can copy the
// default (skybox) cubemap into this file so the cubemap doesn't have the pink checkerboard at
// runtime before they run buildcubemaps.
//-----------------------------------------------------------------------------
static int Cubemap_CreateTexInfo( int originalTexInfo, int origin[3] )
{
	// Don't make cubemap tex infos for nodes
	if ( originalTexInfo == TEXINFO_NODE )
		return originalTexInfo;

	texinfo_t *pTexInfo = &texinfo[originalTexInfo];
	dtexdata_t *pTexData = GetTexData( pTexInfo->texdata );
	const char *pMaterialName = TexDataStringTable_GetString( pTexData->nameStringTableID );
	if ( g_IsCubemapTexData[pTexInfo->texdata] )
	{
		Warning("Multiple references for cubemap on texture %s!!!\n", pMaterialName );
		return originalTexInfo;
	}

	// Get out of here if the originalTexInfo is already a generated material for this position.
	char pStringToSearchFor[512];
	Q_snprintf( pStringToSearchFor, 512, "_%d_%d_%d", origin[0], origin[1], origin[2] );
	if ( Q_stristr( pMaterialName, pStringToSearchFor ) )
		return originalTexInfo;

	// Package up information needed to generate patch names
	PatchInfo_t info;
	info.m_pMapName = mapbase;
	info.m_pOrigin[0] = origin[0];
	info.m_pOrigin[1] = origin[1];
	info.m_pOrigin[2] = origin[2];

	// Generate the name of the patched material
	char pGeneratedTexDataName[1024];
	GeneratePatchedName( pMaterialName, info, true, pGeneratedTexDataName, 1024 );

	// Make sure the texdata doesn't already exist.
	int nTexDataID = FindTexData( pGeneratedTexDataName );
	bool bHasTexData = (nTexDataID != -1);
	if( !bHasTexData )
	{
		// Generate the new "$envmap" texture name.
		char pTextureName[1024];
		GeneratePatchedName( "c", info, false, pTextureName, 1024 );

		// Hook the texture into the material and all dependent materials
		// but if no hooking was necessary, exit out
		if ( !PatchEnvmapForMaterialAndDependents( pMaterialName, info, pTextureName ) )
			return originalTexInfo;
		
		// Store off the name of the cubemap that we need to create since we successfully patched
		char pFileName[1024];
		int nLen = Q_snprintf( pFileName, 1024, "materials/%s.vtf", pTextureName );
		int id = s_DefaultCubemapNames.AddToTail();
		s_DefaultCubemapNames[id] = new char[ nLen + 1 ];
		strcpy( s_DefaultCubemapNames[id], pFileName );

		// Make a new texdata
		nTexDataID = AddCloneTexData( pTexData, pGeneratedTexDataName );
		g_IsCubemapTexData[nTexDataID] = true;
	}

	Assert( nTexDataID != -1 );
	
	texinfo_t newTexInfo;
	newTexInfo = *pTexInfo;
	newTexInfo.texdata = nTexDataID;
	
	int nTexInfoID = -1;

	// See if we need to make a new texinfo
	bool bHasTexInfo = false;
	if( bHasTexData )
	{
		nTexInfoID = FindTexInfo( newTexInfo );
		bHasTexInfo = (nTexInfoID != -1);
	}
	
	// Make a new texinfo if we need to.
	if( !bHasTexInfo )
	{
		nTexInfoID = texinfo.AddToTail( newTexInfo );
	}

	Assert( nTexInfoID != -1 );
	return nTexInfoID;
}

static bool PuntTexinfoCubemapLess( const uint64 &lhs, const uint64 &rhs )
{
	return lhs < rhs;
}

static int Cubemap_AssignTexInfo( int originalTexInfo, int nCubemap )
{
	if ( !BSPVersionIsPunt( g_BSPWriteVersion ) )
		return Cubemap_CreateTexInfo( originalTexInfo, g_CubemapSamples[nCubemap].origin );
	if ( originalTexInfo < 0 )
		return originalTexInfo;

	static CUtlMap<uint64, int> assignments( PuntTexinfoCubemapLess );
	const uint64 key = ( static_cast<uint64>( originalTexInfo ) << 32 ) | static_cast<uint32>( nCubemap );
	const int nAssignment = assignments.Find( key );
	if ( nAssignment != assignments.InvalidIndex() )
		return assignments[nAssignment];

	const texinfo_t newTexInfo = texinfo[originalTexInfo];
	const int nTexinfo = texinfo.AddToTail( newTexInfo );
	SetPuntTexinfoCubemap( nTexinfo, nCubemap );
	assignments.Insert( key, nTexinfo );
	return nTexinfo;
}

static int SideIDToIndex( int brushSideID )
{
	int i;
	for( i = 0; i < g_MainMap->nummapbrushsides; i++ )
	{
		if( g_MainMap->brushsides[i].id == brushSideID )
		{
			return i;
		}
	}
	return -1;
}


//-----------------------------------------------------------------------------
// Goes through s_EnvCubemapToBrushSides and does Cubemap_CreateTexInfo for each
// side referenced by an env_cubemap manually.
//-----------------------------------------------------------------------------
void Cubemap_FixupBrushSidesMaterials( void )
{
	Msg( "fixing up env_cubemap materials on brush sides...\n" );
	Assert( s_EnvCubemapToBrushSides.Count() == g_nCubemapSamples );

	int cubemapID;
	for( cubemapID = 0; cubemapID < g_nCubemapSamples; cubemapID++ )
	{
		IntVector_t &brushSidesVector = s_EnvCubemapToBrushSides[cubemapID];
		int i;
		for( i = 0; i < brushSidesVector.Count(); i++ )
		{
			int brushSideID = brushSidesVector[i];
			int sideIndex = SideIDToIndex( brushSideID );
			if( sideIndex < 0 )
			{
				Warning("env_cubemap pointing at deleted brushside near (%d, %d, %d)\n", 
					g_CubemapSamples[cubemapID].origin[0], g_CubemapSamples[cubemapID].origin[1], g_CubemapSamples[cubemapID].origin[2] );

				continue;
			}
			
			side_t *pSide = &g_MainMap->brushsides[sideIndex];

#ifdef DEBUG
			if ( pSide->pMapDisp )
			{
				Assert( pSide->texinfo == pSide->pMapDisp->face.texinfo );
			}
#endif
			
			pSide->texinfo = Cubemap_AssignTexInfo( pSide->texinfo, cubemapID );
			if ( pSide->pMapDisp )
			{
				pSide->pMapDisp->face.texinfo = pSide->texinfo;
			}
		}
	}
}


//-----------------------------------------------------------------------------
//-----------------------------------------------------------------------------
void Cubemap_ResetCubemapSideData( void )
{
	for ( int iSide = 0; iSide < MAX_MAP_BRUSHSIDES; ++iSide )
	{
		s_aCubemapSideData[iSide].bHasEnvMapInMaterial = false;
		s_aCubemapSideData[iSide].bManuallyPickedByAnEnvCubemap = false;
	}
}


//-----------------------------------------------------------------------------
// Returns true if the material or any of its dependents use an $envmap
//-----------------------------------------------------------------------------
bool DoesMaterialOrDependentsUseEnvmap( const char *pPatchedMaterialName )
{
	const char *pOriginalMaterialName = GetOriginalMaterialNameForPatchedMaterial( pPatchedMaterialName );
	if( DoesMaterialHaveKey( pOriginalMaterialName, "$envmap" ) )
		return true;

	const char *pDependentMaterial = FindDependentMaterial( pOriginalMaterialName );
	if ( !pDependentMaterial )
		return false;

	return DoesMaterialOrDependentsUseEnvmap( pDependentMaterial );
}


//-----------------------------------------------------------------------------
// Builds a list of all texdatas which need fixing up
//-----------------------------------------------------------------------------
void Cubemap_InitCubemapSideData( bool bPunt )
{
	if ( !bPunt )
	{
		// This tree is used to prevent re-parsing material vars multiple times
		CUtlRBTree<CubemapInfo_t> lookup( 0, g_MainMap->nummapbrushsides, CubemapLessFunc );

		// Fill in specular data.
		for ( int iSide = 0; iSide < g_MainMap->nummapbrushsides; ++iSide )
		{
			side_t *pSide = &g_MainMap->brushsides[iSide];
			if ( !pSide )
				continue;

			if ( pSide->texinfo == TEXINFO_NODE )
				continue;

			texinfo_t *pTex = &texinfo[pSide->texinfo];
			if ( !pTex )
				continue;

			dtexdata_t *pTexData = GetTexData( pTex->texdata );
			if ( !pTexData )
				continue;

			CubemapInfo_t info;
			info.m_nTableId = pTexData->nameStringTableID;

			// Have we encountered this materal? If so, then copy the data we cached off before
			int i = lookup.Find( info );
			if ( i != lookup.InvalidIndex() )
			{
				s_aCubemapSideData[iSide].bHasEnvMapInMaterial = lookup[i].m_bSpecular;
				continue;
			}

			// First time we've seen this material. Figure out if it uses env_cubemap
			const char *pPatchedMaterialName = TexDataStringTable_GetString( pTexData->nameStringTableID );
			info.m_bSpecular = DoesMaterialOrDependentsUseEnvmap( pPatchedMaterialName );
			s_aCubemapSideData[ iSide ].bHasEnvMapInMaterial = info.m_bSpecular;
			lookup.Insert( info );
		}
	}

	// Fill in cube map data.
	for ( int iCubemap = 0; iCubemap < g_nCubemapSamples; ++iCubemap )
	{
		IntVector_t &sideList = s_EnvCubemapToBrushSides[iCubemap];
		int nSideCount = sideList.Count();
		for ( int iSide = 0; iSide < nSideCount; ++iSide )
		{
			int nSideID = sideList[iSide];
			int nIndex = SideIDToIndex( nSideID );
			if ( nIndex < 0 )
				continue;

			s_aCubemapSideData[nIndex].bManuallyPickedByAnEnvCubemap = true;
		}
	}
}

//-----------------------------------------------------------------------------
//-----------------------------------------------------------------------------
static int PuntCubemapForBrushPoint( const Vector &point )
{
	int best = -1;
	float bestPriority = -FLT_MAX;
	float bestDistance = FLT_MAX;
	for ( int i = 0; i < s_PuntCubemapDetails.Count(); ++i )
	{
		const PuntCubemapDetailDisk_t &detail = s_PuntCubemapDetails[i];
		if ( !s_PuntCubemapBrushPriorities[i] || !detail.m_bPriority )
			continue;

		const float distance = point.DistToSqr( detail.m_vOrigin );
		bool inside;
		if ( detail.m_bUseVolumeForPriority && detail.m_nFirstFloat >= 0 )
		{
			const Vector4D &first = s_PuntCubemapVolumes[detail.m_nFirstFloat / 4];
			inside = PuntCubemapContainsPoint( detail.m_nType, first.Base(), detail.m_nFloatCount, point );
		}
		else
		{
			const float radius = detail.m_flPriorityRadius;
			inside = radius > 0.0f && distance <= radius * radius;
		}
		if ( inside && ( detail.m_flPriority > bestPriority || ( detail.m_flPriority == bestPriority && distance < bestDistance ) ) )
		{
			best = i;
			bestPriority = detail.m_flPriority;
			bestDistance = distance;
		}
	}
	return best;
}

int Cubemap_FindClosestCubemap( const Vector &entityOrigin, side_t *pSide )
{
	if ( !pSide )
		return -1;

	// Return a valid (if random) cubemap if there's no winding
	if ( !pSide->winding )
		return 0;

	// Calculate the center point.
	Vector vecCenter;
	vecCenter.Init();

	for ( int iPoint = 0; iPoint < pSide->winding->numpoints; ++iPoint )
	{
		VectorAdd( vecCenter, pSide->winding->p[iPoint], vecCenter );
	}
	VectorScale( vecCenter, 1.0f / pSide->winding->numpoints, vecCenter );
	vecCenter += entityOrigin;
	if ( BSPVersionIsPunt( g_BSPWriteVersion ) )
	{
		const int priorityCubemap = PuntCubemapForBrushPoint( vecCenter );
		if ( priorityCubemap >= 0 )
			return priorityCubemap;
	}
	plane_t *pPlane = &g_MainMap->mapplanes[pSide->planenum];

	// Find the closest cubemap.
	int iMinCubemap = -1;
	float flMinDist = FLT_MAX;

	// Look for cubemaps in front of the surface first.
	for ( int iCubemap = 0; iCubemap < g_nCubemapSamples; ++iCubemap )
	{	
		dcubemapsample_t *pSample = &g_CubemapSamples[iCubemap];
		Vector vecSampleOrigin( static_cast<float>( pSample->origin[0] ),
								static_cast<float>( pSample->origin[1] ),
								static_cast<float>( pSample->origin[2] ) );
		Vector vecDelta;
		VectorSubtract( vecSampleOrigin, vecCenter, vecDelta );
		float flDist = vecDelta.NormalizeInPlace();
		float flDot = DotProduct( vecDelta, pPlane->normal );
		if ( ( flDot >= 0.0f ) && ( flDist < flMinDist ) )
		{
			flMinDist = flDist;
			iMinCubemap = iCubemap;
		}
	}

	// Didn't find anything in front search for closest.
	if( iMinCubemap == -1 )
	{
		for ( int iCubemap = 0; iCubemap < g_nCubemapSamples; ++iCubemap )
		{	
			dcubemapsample_t *pSample = &g_CubemapSamples[iCubemap];
			Vector vecSampleOrigin( static_cast<float>( pSample->origin[0] ),
				static_cast<float>( pSample->origin[1] ),
				static_cast<float>( pSample->origin[2] ) );
			Vector vecDelta;
			VectorSubtract( vecSampleOrigin, vecCenter, vecDelta );
			float flDist = vecDelta.Length();
			if ( flDist < flMinDist )
			{
				flMinDist = flDist;
				iMinCubemap = iCubemap;
			}
		}
	}

	return iMinCubemap;
}


//-----------------------------------------------------------------------------
// For every specular surface that wasn't referenced by some env_cubemap, call Cubemap_CreateTexInfo.
//-----------------------------------------------------------------------------
void Cubemap_AttachDefaultCubemapToSpecularSides( void )
{
	if ( g_nCubemapSamples == 0 )
		return;
	const bool bPunt = BSPVersionIsPunt( g_BSPWriteVersion );
	Cubemap_ResetCubemapSideData();
	Cubemap_InitCubemapSideData( bPunt );

	// build a mapping from side to entity id so that we can get the entity origin
	CUtlVector<int> sideToEntityIndex;
	sideToEntityIndex.SetCount(g_MainMap->nummapbrushsides);
	int i;
	for ( i = 0; i < g_MainMap->nummapbrushsides; i++ )
	{
		sideToEntityIndex[i] = -1;
	}

	for ( i = 0; i < g_MainMap->nummapbrushes; i++ )
	{
		int entityIndex = g_MainMap->mapbrushes[i].entitynum;
		for ( int j = 0; j < g_MainMap->mapbrushes[i].numsides; j++ )
		{
			side_t *side = &g_MainMap->mapbrushes[i].original_sides[j];
			int sideIndex = side - g_MainMap->brushsides;
			sideToEntityIndex[sideIndex] = entityIndex;
		}
	}

	for ( int iSide = 0; iSide < g_MainMap->nummapbrushsides; ++iSide )
	{
		side_t *pSide = &g_MainMap->brushsides[iSide];
		if ( s_aCubemapSideData[iSide].bManuallyPickedByAnEnvCubemap ||
			 ( !bPunt && !SideHasCubemapAndWasntManuallyReferenced( iSide ) ) )
			continue;


		int currentEntity = sideToEntityIndex[iSide];
		if ( currentEntity < 0 && bPunt && pSide->pMapDisp )
			currentEntity = GetDispInfoEntityNum( pSide->pMapDisp );
		if ( currentEntity < 0 || currentEntity >= g_MainMap->num_entities || pSide->texinfo < 0 )
			continue;

		int iCubemap = Cubemap_FindClosestCubemap( g_MainMap->entities[currentEntity].origin, pSide );
		if ( iCubemap == -1 )
			continue;

#ifdef DEBUG
		if ( pSide->pMapDisp )
		{
			Assert( pSide->texinfo == pSide->pMapDisp->face.texinfo );
		}
#endif				
		pSide->texinfo = Cubemap_AssignTexInfo( pSide->texinfo, iCubemap );
		if ( pSide->pMapDisp )
		{
			pSide->pMapDisp->face.texinfo = pSide->texinfo;
		}
	}
}

// Populate with cubemaps that were skipped
void Cubemap_AddUnreferencedCubemaps()
{
	if ( BSPVersionIsPunt( g_BSPWriteVersion ) )
	{
		for ( int i = 0; i < g_nCubemapSamples; ++i )
		{
			char name[MAX_PATH];
			const int length = Q_snprintf( name, sizeof( name ), "materials/maps/%s/env_cubemap_%d.vtf", mapbase, i );
			if ( length < 0 || length >= sizeof( name ) - 1 )
				Error( "Cubemap texture name is too long: %s\n", mapbase );
			const int entry = s_DefaultCubemapNames.AddToTail();
			s_DefaultCubemapNames[entry] = new char[length + 1];
			V_strncpy( s_DefaultCubemapNames[entry], name, length + 1 );
		}
		return;
	}

	char				pTextureName[1024];
	char				pFileName[1024];
	PatchInfo_t			info;
	dcubemapsample_t	*pSample;
	int					i,j;

	for ( i=0; i<g_nCubemapSamples; ++i )
	{
		pSample = &g_CubemapSamples[i];	

		// generate the formatted texture name based on cubemap origin
		info.m_pMapName   = mapbase;
		info.m_pOrigin[0] = pSample->origin[0];
		info.m_pOrigin[1] = pSample->origin[1];
		info.m_pOrigin[2] = pSample->origin[2];
		GeneratePatchedName( "c", info, false, pTextureName, 1024 );
		
		// find or add
		for ( j=0; j<s_DefaultCubemapNames.Count(); ++j )
		{
			if ( !stricmp( s_DefaultCubemapNames[j], pTextureName ) )
			{
				// already added
				break;
			}
		}
		if ( j == s_DefaultCubemapNames.Count() )
		{
			int nLen = Q_snprintf( pFileName, 1024, "materials/%s.vtf", pTextureName );

			int id = s_DefaultCubemapNames.AddToTail();
			s_DefaultCubemapNames[id] = new char[nLen + 1];
			strcpy( s_DefaultCubemapNames[id], pFileName );
		}
	}
}
