//========= Copyright Valve Corporation, All rights reserved. ============//
//
// Shader model 3 VertexLitGeneric for every game: PUNT 2023's VertexLitGeneric, the CS:GO phong shader
// used for every VertexLitGeneric material (phong or not), running PUNT's HLSL from the shader shards.
// Built from the Portal 2 phong helper and PUNT's stdshader_dx9.dll draw (FUN_100a5950, see
// build/punt/vlg_port_plan.md): PUNT's combos, its extra constants (c50 envmap params, c51 saturation and
// anisotropy, c52 envmap info, c11.w anisotropy bump alpha mask), b14 static vertex lighting, CSM, tree sway,
// and the flashlight drawn by the generic flashlight shader.
//
//=====================================================================================//
#include "BaseVSShader.h"
#include "vertexlitgeneric_dx9_helper.h"
#include "phong_dx9_helper.h"
#include "lightmappedgeneric_sm3_helper.h"
#include "convar.h"
#include "cpp_shader_constant_register_map.h"
#include "punt_shaderlib.h"
#include "punt_vertexlitgeneric_vs30.inc"	// combo tables of PUNT's HLSL (tools/punt/gen_inc.py)
#include "punt_vertexlitgeneric_ps30.inc"
#include "shaderlib/commandbuilder.h"
#include "shaderapifast.h"
#include "tier0/icommandline.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

extern ConVar r_csm_caustics;

extern ConVar r_rimlight;

class CVertexLitGenericSM3_Context : public CBasePerMaterialContextData
{
public:
	CCommandBufferBuilder< CFixedCommandStorageBuffer< 800 > > m_SemiStaticCmdsOut;
};

static bool phongInfoEnvmap( IMaterialVar **params, VertexLitGeneric_DX9_Vars_t &info )
{
	return ( info.m_nEnvmap != -1 ) && params[info.m_nEnvmap]->IsTexture();
}

// PUNT: mip count, cube size and $envmapblurlevel of the envmap (see lightmappedgeneric_sm3_helper.cpp)
static void GetSM3EnvmapInfo( IMaterialVar **params, int nEnvmapVar, int nBlurVar, float *pInfo )
{
	int nSize = 0;
	if ( nEnvmapVar != -1 && params[nEnvmapVar]->IsTexture() )
	{
		ITexture *pEnvmap = params[nEnvmapVar]->GetTextureValue();
		nSize = pEnvmap ? pEnvmap->GetActualWidth() : 0;
	}
	if ( nSize <= 1 )
		nSize = 128;
	int nMips = 1;
	while ( ( 1 << ( nMips - 1 ) ) < nSize )
		++nMips;
	pInfo[0] = (float)nMips;
	pInfo[1] = (float)nSize;
	pInfo[2] = GetFloatParam( nBlurVar, params, 0.0f );
	pInfo[3] = 0.0f;
}

// Tree sway constants of the PUNT vertex shader (layout and defaults from PUNT's draw)
static void SetSM3TreeSwayConstants( IShaderDynamicAPI *pShaderAPI, IMaterialVar **params, VertexLitGeneric_DX9_Vars_t &info )
{
	float vParams0[4] = { GetFloatParam( info.m_nTreeSwayScrumbleFalloffExp, params, 1.0f ), GetFloatParam( info.m_nTreeSwayFalloffExp, params, 1.0f ),
		GetFloatParam( info.m_nTreeSwayScrumbleSpeed, params, 3.0f ), GetFloatParam( info.m_nTreeSwaySpeedHighWindMultiplier, params, 2.0f ) };
	float vParams1[4] = { GetFloatParam( info.m_nTreeSwayHeight, params, 1000.0f ), GetFloatParam( info.m_nTreeSwayStartHeight, params, 0.1f ),
		GetFloatParam( info.m_nTreeSwayRadius, params, 300.0f ), GetFloatParam( info.m_nTreeSwayStartRadius, params, 0.2f ) };
	float vParams2[4] = { GetFloatParam( info.m_nTreeSwaySpeed, params, 1.0f ), GetFloatParam( info.m_nTreeSwayStrength, params, 10.0f ),
		GetFloatParam( info.m_nTreeSwayScrumbleFrequency, params, 12.0f ), GetFloatParam( info.m_nTreeSwayScrumbleStrength, params, 10.0f ) };
	float vParams3[4] = { GetFloatParam( info.m_nTreeSwaySpeedLerpStart, params, 3.0f ), GetFloatParam( info.m_nTreeSwaySpeedLerpEnd, params, 6.0f ), 0.0f, 0.0f };
	pShaderAPI->SetVertexShaderConstant( VERTEX_SHADER_SHADER_SPECIFIC_CONST_9, vParams0 );
	pShaderAPI->SetVertexShaderConstant( 217, vParams1 );	// SHADER_SPECIFIC_CONST_13
	pShaderAPI->SetVertexShaderConstant( 219, vParams2 );	// SHADER_SPECIFIC_CONST_14
	pShaderAPI->SetVertexShaderConstant( 221, vParams3 );	// SHADER_SPECIFIC_CONST_15
}

struct SM3VertexLitInfo_t
{
	bool m_bHasBaseTexture;
	bool m_bHasBaseTextureWrinkle;
	bool m_bHasBumpWrinkle;
	bool m_bHasDiffuseWarp;
	bool m_bHasPhong;
	bool m_bHasPhongWarp;
	bool m_bHasDetailTexture;
	bool m_bHasSelfIllum;
	bool m_bHasSelfIllumFresnel;
	bool m_bHasEnvmap;
	bool m_bHasRimLight;
};

static void ComputeSM3VertexLitInfo( CBaseVSShader *pShader, IMaterialVar** params,
	VertexLitGeneric_DX9_Vars_t &info, bool bHasFlashlightOnly, SM3VertexLitInfo_t *pInfo )
{
	pInfo->m_bHasBaseTexture = (info.m_nBaseTexture != -1) && params[info.m_nBaseTexture]->IsTexture();
	pInfo->m_bHasBaseTextureWrinkle = pInfo->m_bHasBaseTexture && 
									 (info.m_nWrinkle != -1) && params[info.m_nWrinkle]->IsTexture() &&
									 (info.m_nStretch != -1) && params[info.m_nStretch]->IsTexture();
	pInfo->m_bHasBumpWrinkle = (info.m_nBumpmap != -1) && params[info.m_nBumpmap]->IsTexture() && 
							   (info.m_nNormalWrinkle != -1) && params[info.m_nNormalWrinkle]->IsTexture() &&
							   (info.m_nNormalStretch != -1) && params[info.m_nNormalStretch]->IsTexture();
	pInfo->m_bHasEnvmap = !bHasFlashlightOnly && params[info.m_nEnvmap]->IsTexture();
	pInfo->m_bHasSelfIllum = IS_FLAG_SET( MATERIAL_VAR_SELFILLUM ) != 0;
	pInfo->m_bHasSelfIllumFresnel = ( pInfo->m_bHasSelfIllum ) && ( info.m_nSelfIllumFresnel != -1 ) && ( params[info.m_nSelfIllumFresnel]->GetIntValue() != 0 );
	pInfo->m_bHasPhong = WantsPhongShader( params, info );
	pInfo->m_bHasPhongWarp = (info.m_nPhongWarpTexture != -1) && params[info.m_nPhongWarpTexture]->IsTexture();
	pInfo->m_bHasDiffuseWarp = (info.m_nDiffuseWarpTexture != -1) && params[info.m_nDiffuseWarpTexture]->IsTexture();
	pInfo->m_bHasDetailTexture = ( info.m_nDetail != -1 ) && params[info.m_nDetail]->IsTexture();

	// Rimlight must be set to non-zero to trigger rim light combo (also requires Phong)
	pInfo->m_bHasRimLight = r_rimlight.GetBool() && pInfo->m_bHasPhong && (info.m_nRimLight != -1) && ( params[info.m_nRimLight]->GetIntValue() != 0 );
}

void DrawVertexLitGenericSM3( CBaseVSShader *pShader, IMaterialVar** params, IShaderDynamicAPI *pShaderAPI, IShaderShadow* pShaderShadow,
	                         VertexLitGeneric_DX9_Vars_t &info, VertexCompressionType_t vertexCompression, CBasePerMaterialContextData **pContextDataPtr )
{
	CVertexLitGenericSM3_Context *pContextData = reinterpret_cast< CVertexLitGenericSM3_Context *> ( *pContextDataPtr );

	bool bHasFlashlight = pShader->UsingFlashlight( params );
	if ( bHasFlashlight )
	{
		CBaseVSShader::DrawFlashlight_dx90_Vars_t vars;
		vars.m_bBump = g_pConfig->UseBumpmapping() && ( info.m_nBumpmap != -1 ) && params[info.m_nBumpmap]->IsTexture();
		vars.m_nBumpmapVar = info.m_nBumpmap;
		vars.m_nBumpmapFrame = info.m_nBumpFrame;
		vars.m_nBumpTransform = info.m_nBumpTransform;
		vars.m_nFlashlightTextureVar = info.m_nFlashlightTexture;
		vars.m_nFlashlightTextureFrameVar = info.m_nFlashlightTextureFrame;
		vars.m_bLightmappedGeneric = false;
		vars.m_bWorldVertexTransition = false;
		vars.m_nAlphaTestReference = info.m_nAlphaTestReference;
		vars.m_nDetailVar = info.m_nDetail;
		vars.m_nDetailScale = info.m_nDetailScale;
		vars.m_nDetailTextureCombineMode = info.m_nDetailTextureCombineMode;
		vars.m_nDetailTextureBlendFactor = info.m_nDetailTextureBlendFactor;
		vars.m_nDetailTint = info.m_nDetailTint;
		pShader->DrawFlashlight_dx90( params, pShaderAPI, pShaderShadow, vars );
		return;
	}
	bool bHasFlashlightOnly = bHasFlashlight && !IsGameConsole();
	const bool bExplicitLightmap = !bHasFlashlight && info.m_nPropLightmap >= 0 &&
		params[info.m_nPropLightmap]->IsTexture() && !params[info.m_nPropLightmap]->GetTextureValue()->IsError();
#if !defined( _X360 ) && !defined( _PS3 )
	bool bIsDecal = IS_FLAG_SET( MATERIAL_VAR_DECAL );
#endif
	bool bIsAlphaTested = IS_FLAG_SET( MATERIAL_VAR_ALPHATEST ) != 0;
	BlendType_t nBlendType = pShader->EvaluateBlendRequirements( info.m_nBaseTexture, true );
	bool bFullyOpaque = (nBlendType != BT_BLENDADD) && (nBlendType != BT_BLEND) && !bIsAlphaTested && !bHasFlashlightOnly; //dest alpha is free for special use
	bool bHasDisplacement = (info.m_nDisplacementMap != -1) && params[info.m_nDisplacementMap]->IsTexture();

	bool bHDR = g_pHardwareConfig->GetHDRType() != HDR_TYPE_NONE;
	bool bShaderSrgbRead = ( IsX360() && IS_PARAM_DEFINED( info.m_nShaderSrgbRead360 ) && params[info.m_nShaderSrgbRead360]->GetIntValue() );

	if( pShader->IsSnapshotting() )
	{
		SM3VertexLitInfo_t phongInfo;
		ComputeSM3VertexLitInfo( pShader, params, info, bHasFlashlightOnly, &phongInfo );

		int nDetailBlendMode = ( info.m_nDetailTextureCombineMode == -1 ) ? 0 : params[info.m_nDetailTextureCombineMode]->GetIntValue();
		bool bHasVertexColor = IS_FLAG_SET( MATERIAL_VAR_VERTEXCOLOR );
		bool bHasVertexAlpha = IS_FLAG_SET( MATERIAL_VAR_VERTEXALPHA );

		// look at color and alphamod stuff.
		// Unlit generic never uses the flashlight
		bool bHasEnvmap = !bHasFlashlightOnly && params[info.m_nEnvmap]->IsTexture();

		// Alpha test: FIXME: shouldn't this be handled in CBaseVSShader::SetInitialShadowState
		pShaderShadow->EnableAlphaTest( bIsAlphaTested );

		if( info.m_nAlphaTestReference != -1 && params[info.m_nAlphaTestReference]->GetFloatValue() > 0.0f )
		{
			pShaderShadow->AlphaFunc( SHADER_ALPHAFUNC_GEQUAL, params[info.m_nAlphaTestReference]->GetFloatValue() );
		}

		// Based upon vendor and device dependent formats
		if( bHasFlashlightOnly )
		{
			if (params[info.m_nBaseTexture]->IsTexture())
			{
				pShader->SetAdditiveBlendingShadowState( info.m_nBaseTexture, true );
			}

			if( bIsAlphaTested )
			{
				// disable alpha test and use the zfunc zequals since alpha isn't guaranteed to 
				// be the same on both the regular pass and the flashlight pass.
				pShaderShadow->EnableAlphaTest( false );
				pShaderShadow->DepthFunc( SHADER_DEPTHFUNC_EQUAL );
			}
			pShaderShadow->EnableBlending( true );
			pShaderShadow->EnableDepthWrites( false );

			// Be sure not to write to dest alpha
			pShaderShadow->EnableAlphaWrites( false );
		}

		if ( !bHasFlashlightOnly ) // not flashlight pass
		{
			if (params[info.m_nBaseTexture]->IsTexture())
			{
				pShader->SetDefaultBlendingShadowState( info.m_nBaseTexture, true );
			}
		}
		
		unsigned int flags = VERTEX_POSITION | VERTEX_NORMAL;
		int userDataSize = 0;

		// Always enable...will bind white if nothing specified...
		pShaderShadow->EnableTexture( SHADER_SAMPLER0, true );		// Base (albedo) map
		pShaderShadow->EnableSRGBRead( SHADER_SAMPLER0, !bShaderSrgbRead );

		if( bHasFlashlight )
		{
			pShaderShadow->EnableTexture( SHADER_SAMPLER4, true );	// Shadow depth map
			//pShaderShadow->SetShadowDepthFiltering( SHADER_SAMPLER4 );
			pShaderShadow->EnableSRGBRead( SHADER_SAMPLER4, false );

			pShaderShadow->EnableTexture( SHADER_SAMPLER6, true );	// Flashlight cookie
			pShaderShadow->EnableSRGBRead( SHADER_SAMPLER6, true );
		}

		userDataSize = 4; // tangent S

		pShaderShadow->EnableSRGBRead( SHADER_SAMPLER13, IsSRGBDetailTexture( nDetailBlendMode ) );

		if ( phongInfo.m_bHasSelfIllum )
		{
			pShaderShadow->EnableTexture( SHADER_SAMPLER14, true );
		}

		if( bHasVertexColor || bHasVertexAlpha )
		{
			flags |= VERTEX_COLOR;
		}

		if ( bHasEnvmap && !bHasFlashlightOnly )
		{
			pShaderShadow->EnableTexture( SHADER_SAMPLER5, true );
			pShaderShadow->EnableSRGBRead( SHADER_SAMPLER5, false );
		}

		pShaderShadow->EnableTexture( SHADER_SAMPLER4, true );
		if ( PuntSupportsCascadedShadowMapping() )
		{
			pShaderShadow->EnableTexture( SHADER_SAMPLER15, true );
		}
		if ( phongInfo.m_bHasDetailTexture )
		{
			pShaderShadow->EnableTexture( SHADER_SAMPLER13, true );
		}

		if ( bHasDisplacement && IsPC() && g_pHardwareConfig->HasFastVertexTextures() )
		{
			pShaderShadow->EnableVertexTexture( SHADER_VERTEXTEXTURE_SAMPLER2, true );
		}

		pShaderShadow->EnableSRGBWrite( true );
		
		// texcoord0 : base texcoord, texcoord2 : decal hw morph delta
		int pTexCoordDim[3] = { 2, 0, 3 };
		int nTexCoordCount = 1;

#if !defined( _X360 ) && !defined( _PS3 )
		// Special morphed decal information 
		if ( bIsDecal && g_pHardwareConfig->HasFastVertexTextures() )
		{
			nTexCoordCount = 3;
		}
#endif

		// This shader supports compressed vertices, so OR in that flag:
		flags |= VERTEX_FORMAT_COMPRESSED;

		pShaderShadow->VertexShaderVertexFormat( flags, nTexCoordCount, pTexCoordDim, userDataSize );



		// The vertex shader uses the vertex id stream
		SET_FLAGS2( MATERIAL_VAR2_USES_VERTEXID );

		int nTreeSway = GetIntParam( info.m_nTreeSway, params, 0 );
		bool bEnvmapAnisotropy = bHasEnvmap && GetIntParam( info.m_nEnvmapAnisotropy, params, 0 ) == 1;
		bool bParallaxFadeout = bHasEnvmap && GetIntParam( info.m_nCubemapParallaxFadeout, params, 0 ) > 0;
		ClampDetailBlendModeAndWarn( nDetailBlendMode, 0, 8 );

		DECLARE_STATIC_VERTEX_SHADER( punt_vertexlitgeneric_vs30 );
		SET_STATIC_VERTEX_SHADER_COMBO( DECAL, bIsDecal );
		SET_STATIC_VERTEX_SHADER_COMBO( TREESWAY, clamp( nTreeSway, 0, 2 ) );
		SET_STATIC_VERTEX_SHADER( punt_vertexlitgeneric_vs30 );

		DECLARE_STATIC_PIXEL_SHADER( punt_vertexlitgeneric_ps30 );
		SET_STATIC_PIXEL_SHADER_COMBO( BUMPMAP, ( info.m_nBumpmap != -1 ) && params[info.m_nBumpmap]->IsDefined() );
		SET_STATIC_PIXEL_SHADER_COMBO( CUBEMAP, bHasEnvmap );
		SET_STATIC_PIXEL_SHADER_COMBO( SPECULARLIGHTING, phongInfo.m_bHasPhong );
		SET_STATIC_PIXEL_SHADER_COMBO( SELFILLUM, phongInfo.m_bHasSelfIllum );
		SET_STATIC_PIXEL_SHADER_COMBO( SELFILLUMFRESNEL, phongInfo.m_bHasSelfIllumFresnel );
		SET_STATIC_PIXEL_SHADER_COMBO( FLASHLIGHT, 0 );
		SET_STATIC_PIXEL_SHADER_COMBO( LIGHTWARPTEXTURE, phongInfo.m_bHasDiffuseWarp && phongInfo.m_bHasPhong );
		SET_STATIC_PIXEL_SHADER_COMBO( PHONGWARPTEXTURE, phongInfo.m_bHasPhongWarp && phongInfo.m_bHasPhong );
		SET_STATIC_PIXEL_SHADER_COMBO( WRINKLEMAP, phongInfo.m_bHasBaseTextureWrinkle );
		SET_STATIC_PIXEL_SHADER_COMBO( DETAIL_BLEND_MODE, phongInfo.m_bHasDetailTexture ? nDetailBlendMode : 0 );
		SET_STATIC_PIXEL_SHADER_COMBO( DETAILTEXTURE, phongInfo.m_bHasDetailTexture );
		SET_STATIC_PIXEL_SHADER_COMBO( RIMLIGHT, phongInfo.m_bHasRimLight );
		SET_STATIC_PIXEL_SHADER_COMBO( PHONG_HALFLAMBERT, 0 );
		SET_STATIC_PIXEL_SHADER_COMBO( ENVMAPANISOTROPY, bEnvmapAnisotropy );
		SET_STATIC_PIXEL_SHADER_COMBO( CUBEMAP_PARALLAX_FADEOUT, bParallaxFadeout );
		SET_STATIC_PIXEL_SHADER( punt_vertexlitgeneric_ps30 );

		if( bHasFlashlightOnly )
		{
			pShader->FogToBlack();
		}
		else
		{
			pShader->DefaultFog();
		}

		// HACK HACK HACK - enable alpha writes all the time so that we have them for underwater stuff
		pShaderShadow->EnableAlphaWrites( bFullyOpaque );

		pShader->PI_BeginCommandBuffer();
		if ( !bExplicitLightmap )
			pShader->PI_SetPropLightmap( SHADER_SAMPLER4, 15, ( info.m_nBumpmap != -1 ) && params[info.m_nBumpmap]->IsDefined() );
		if ( bHasEnvmap && !bHasFlashlightOnly && !pShader->CanUseEditorMaterials() &&
			params[info.m_nEnvmap]->IsTextureValueInternalEnvCubemap() )
		{
			pShader->PI_SetCubemapParallax( PUNT_PSREG_PARALLAX_ORIGIN, PUNT_PSREG_PARALLAX_DATA_INFO,
				PUNT_PSREG_PARALLAX_BOX, PUNT_PSREG_PARALLAX_BOOL_FIRST, SHADER_SAMPLER5 );
		}
		pShader->PI_SetPixelShaderAmbientLightCube( PSREG_AMBIENT_CUBE );
		pShader->PI_SetPixelShaderLocalLighting( PSREG_LIGHT_INFO_ARRAY );
		pShader->PI_SetVertexShaderAmbientLightCube();
		pShader->PI_SetModulationPixelShaderDynamicState_LinearColorSpace( 1 );
		// material can opt out of per-instance modulation via $nodiffusemodulation
		bool bAllowDiffuseModulation = ( info.m_nAllowDiffuseModulation == -1 ) ? true : ( params[info.m_nAllowDiffuseModulation]->GetIntValue() != 0 );
		if ( bAllowDiffuseModulation )
		{
			pShader->PI_SetModulationPixelShaderDynamicState_LinearColorSpace( 1 );
		}
		else
		{
			pShader->PI_SetModulationPixelShaderDynamicState_Identity( 1 );
		}
		pShader->PI_EndCommandBuffer();
	}
	else // not snapshotting -- begin dynamic state
	{
		// Deal with semisatic
		if ( ( !pContextData ) || ( pContextData->m_bMaterialVarsChanged ) )
		{
			if ( !pContextData )								// make sure allocated
			{
				pContextData = new CVertexLitGenericSM3_Context;
				*pContextDataPtr = pContextData;
			}

			pContextData->m_SemiStaticCmdsOut.Reset();
			pContextData->m_bMaterialVarsChanged = false;

			SM3VertexLitInfo_t phongInfo;
			ComputeSM3VertexLitInfo( pShader, params, info, bHasFlashlightOnly, &phongInfo );

			int nDetailBlendMode = ( info.m_nDetailTextureCombineMode == -1 ) ? 0 : params[info.m_nDetailTextureCombineMode]->GetIntValue();
			bool bHasBump = (info.m_nBumpmap != -1) && params[info.m_nBumpmap]->IsTexture();
			bool bLightingOnly = g_pConfig->nFullbright == 2 && !IS_FLAG_SET( MATERIAL_VAR_NO_DEBUG_OVERRIDE );
			bool bHasSelfIllumMask = ( phongInfo.m_bHasSelfIllum ) && (info.m_nSelfIllumMask != -1) && params[info.m_nSelfIllumMask]->IsTexture();
			float fBlendFactor = ( info.m_nDetailTextureBlendFactor == -1 )? 1 : params[info.m_nDetailTextureBlendFactor]->GetFloatValue();
			bool bHasSpecularExponentTexture = (info.m_nPhongExponentTexture != -1) && params[info.m_nPhongExponentTexture]->IsTexture();
			bool bHasPhongTintMap = bHasSpecularExponentTexture && (info.m_nPhongAlbedoTint != -1) && ( params[info.m_nPhongAlbedoTint]->GetIntValue() != 0 );
			bool bHasNormalMapAlphaEnvmapMask = IS_FLAG_SET( MATERIAL_VAR_NORMALMAPALPHAENVMAPMASK );
			bool bHasRimMaskMap = bHasSpecularExponentTexture && phongInfo.m_bHasRimLight && (info.m_nRimMask != -1) && ( params[info.m_nRimMask]->GetIntValue() != 0 );
			bool bHasSinglePassFlashlight = IsX360() || IsPS3(); // NOTE: If you change this, fix state.m_nDepthTweakConstant below! And, deal with SINGLE_PASS_FLASHLIGHT in phong_ps20b.fxc

			if( phongInfo.m_bHasBaseTexture )
			{
				pContextData->m_SemiStaticCmdsOut.BindTexture( pShader, SHADER_SAMPLER0, bShaderSrgbRead ? TEXTURE_BINDFLAGS_NONE : TEXTURE_BINDFLAGS_SRGBREAD, info.m_nBaseTexture, info.m_nBaseTextureFrame );
			}
			else
			{
				pContextData->m_SemiStaticCmdsOut.BindStandardTexture( SHADER_SAMPLER0, bShaderSrgbRead ? TEXTURE_BINDFLAGS_NONE : TEXTURE_BINDFLAGS_SRGBREAD, TEXTURE_WHITE );
			}

			if ( phongInfo.m_bHasBaseTextureWrinkle )
			{
				pContextData->m_SemiStaticCmdsOut.BindTexture( pShader, SHADER_SAMPLER9, bShaderSrgbRead ? TEXTURE_BINDFLAGS_NONE : TEXTURE_BINDFLAGS_SRGBREAD, info.m_nWrinkle, info.m_nBaseTextureFrame );
				pContextData->m_SemiStaticCmdsOut.BindTexture( pShader, SHADER_SAMPLER10, bShaderSrgbRead ? TEXTURE_BINDFLAGS_NONE : TEXTURE_BINDFLAGS_SRGBREAD, info.m_nStretch, info.m_nBaseTextureFrame );
			}

			if( phongInfo.m_bHasDiffuseWarp && phongInfo.m_bHasPhong )
			{
				static ConVarRef r_lightwarpidentity( "r_lightwarpidentity" );
				if ( r_lightwarpidentity.GetBool() )
				{
					pContextData->m_SemiStaticCmdsOut.BindStandardTexture( SHADER_SAMPLER2, TEXTURE_BINDFLAGS_SRGBREAD, TEXTURE_IDENTITY_LIGHTWARP );
				}
				else
				{
					pContextData->m_SemiStaticCmdsOut.BindTexture( pShader, SHADER_SAMPLER2, TEXTURE_BINDFLAGS_SRGBREAD, info.m_nDiffuseWarpTexture );
				}
			}

			if( phongInfo.m_bHasPhongWarp )
			{
				pContextData->m_SemiStaticCmdsOut.BindTexture( pShader, SHADER_SAMPLER1, TEXTURE_BINDFLAGS_NONE, info.m_nPhongWarpTexture );
			}

			// Specular exponent map or dummy
			if( bHasSpecularExponentTexture && phongInfo.m_bHasPhong )
			{
				pContextData->m_SemiStaticCmdsOut.BindTexture( pShader, SHADER_SAMPLER7, TEXTURE_BINDFLAGS_NONE, info.m_nPhongExponentTexture );
			}
			else
			{
				pContextData->m_SemiStaticCmdsOut.BindStandardTexture( SHADER_SAMPLER7, TEXTURE_BINDFLAGS_NONE, TEXTURE_WHITE );
			}

			if( !g_pConfig->m_bFastNoBump )
			{
				if( bHasBump )
					pContextData->m_SemiStaticCmdsOut.BindTexture( pShader, SHADER_SAMPLER3, TEXTURE_BINDFLAGS_NONE, info.m_nBumpmap, info.m_nBumpFrame );
				else
					pContextData->m_SemiStaticCmdsOut.BindStandardTexture( SHADER_SAMPLER3, TEXTURE_BINDFLAGS_NONE, TEXTURE_NORMALMAP_FLAT );

				if ( phongInfo.m_bHasBumpWrinkle )
				{
					pContextData->m_SemiStaticCmdsOut.BindTexture( pShader, SHADER_SAMPLER11, TEXTURE_BINDFLAGS_NONE, info.m_nNormalWrinkle, info.m_nBumpFrame );
					pContextData->m_SemiStaticCmdsOut.BindTexture( pShader, SHADER_SAMPLER12, TEXTURE_BINDFLAGS_NONE, info.m_nNormalStretch, info.m_nBumpFrame );
				}
				else if ( phongInfo.m_bHasBaseTextureWrinkle )
				{
					pContextData->m_SemiStaticCmdsOut.BindTexture( pShader, SHADER_SAMPLER11, TEXTURE_BINDFLAGS_NONE, info.m_nBumpmap, info.m_nBumpFrame );
					pContextData->m_SemiStaticCmdsOut.BindTexture( pShader, SHADER_SAMPLER12, TEXTURE_BINDFLAGS_NONE, info.m_nBumpmap, info.m_nBumpFrame );
				}
			}
			else // Just flat bump maps
			{
				if ( bHasBump )
				{
					pContextData->m_SemiStaticCmdsOut.BindStandardTexture( SHADER_SAMPLER3, TEXTURE_BINDFLAGS_NONE, TEXTURE_NORMALMAP_FLAT );
				}

				if ( phongInfo.m_bHasBaseTextureWrinkle || phongInfo.m_bHasBumpWrinkle )
				{
					pContextData->m_SemiStaticCmdsOut.BindTexture( pShader, SHADER_SAMPLER11, TEXTURE_BINDFLAGS_NONE, TEXTURE_NORMALMAP_FLAT );
					pContextData->m_SemiStaticCmdsOut.BindTexture( pShader, SHADER_SAMPLER12, TEXTURE_BINDFLAGS_NONE, TEXTURE_NORMALMAP_FLAT );
				}
			}

			if ( phongInfo.m_bHasDetailTexture )
			{
				pContextData->m_SemiStaticCmdsOut.BindTexture( pShader, SHADER_SAMPLER13, IsSRGBDetailTexture( nDetailBlendMode ) ? TEXTURE_BINDFLAGS_SRGBREAD : TEXTURE_BINDFLAGS_NONE, info.m_nDetail, info.m_nDetailFrame );
			}

			if ( phongInfo.m_bHasSelfIllum )
			{
				if ( bHasSelfIllumMask )												// Separate texture for self illum?
				{
					pContextData->m_SemiStaticCmdsOut.BindTexture( pShader, SHADER_SAMPLER14, TEXTURE_BINDFLAGS_NONE, info.m_nSelfIllumMask );	// Bind it
				}
				else																	// else
				{
					pContextData->m_SemiStaticCmdsOut.BindStandardTexture( SHADER_SAMPLER14, TEXTURE_BINDFLAGS_NONE, TEXTURE_BLACK );	// Bind dummy
				}
			}

			if( !bHasFlashlightOnly )
			{
				if ( phongInfo.m_bHasEnvmap )
				{
					pContextData->m_SemiStaticCmdsOut.BindEnvCubemapTexture( pShader, SHADER_SAMPLER8, bHDR ? TEXTURE_BINDFLAGS_NONE : TEXTURE_BINDFLAGS_SRGBREAD, info.m_nEnvmap, info.m_nEnvmapFrame );
				}
			}
			
			pContextData->m_SemiStaticCmdsOut.SetVertexShaderTextureTransform( VERTEX_SHADER_SHADER_SPECIFIC_CONST_0, info.m_nBaseTextureTransform );

			if( bHasBump )
			{
				pContextData->m_SemiStaticCmdsOut.SetVertexShaderTextureTransform( VERTEX_SHADER_SHADER_SPECIFIC_CONST_2, info.m_nBumpTransform );
			}

			if ( phongInfo.m_bHasDetailTexture )
			{
				if ( IS_PARAM_DEFINED( info.m_nDetailTextureTransform ) )
				{
					pContextData->m_SemiStaticCmdsOut.SetVertexShaderTextureScaledTransform( VERTEX_SHADER_SHADER_SPECIFIC_CONST_4,
						info.m_nDetailTextureTransform, 
						info.m_nDetailScale );
				}
				else
				{
					pContextData->m_SemiStaticCmdsOut.SetVertexShaderTextureScaledTransform( VERTEX_SHADER_SHADER_SPECIFIC_CONST_4,
						info.m_nBaseTextureTransform, 
						info.m_nDetailScale );
				}
			}

			pContextData->m_SemiStaticCmdsOut.SetPixelShaderConstant_W( PSREG_SELFILLUMTINT, info.m_nSelfIllumTint, fBlendFactor );
			bool bInvertPhongMask = ( info.m_nInvertPhongMask != -1 ) && ( params[info.m_nInvertPhongMask]->GetIntValue() != 0 );
			float fInvertPhongMask = bInvertPhongMask ? 1 : 0;

			bool bHasBaseAlphaPhongMask = (info.m_nBaseMapAlphaPhongMask != -1) && ( params[info.m_nBaseMapAlphaPhongMask]->GetIntValue() != 0 );
			float fHasBaseAlphaPhongMask = bHasBaseAlphaPhongMask ? 1 : 0;
			bool bBlendTintByBaseAlpha = (info.m_nBlendTintByBaseAlpha != -1) && ( params[info.m_nBlendTintByBaseAlpha]->GetIntValue() != 0 );
			float fBlendTintByBaseAlpha = bBlendTintByBaseAlpha ? 1 : 0;
			
			// Controls for lerp-style paths through shader code
			// y: 0 when $disable_basealpha_transluscent_lookup
			bool bNoTranslucentLookup = GetIntParam( info.m_nDisableBaseAlphaTranslucentLookup, params, 0 ) != 0;
			if ( IS_FLAG_SET( MATERIAL_VAR_BASEALPHAENVMAPMASK ) && info.m_nBaseAlphaEnvMapMaskMinMaxExp != -1 )
			{
				const float *pMaskRange = params[info.m_nBaseAlphaEnvMapMaskMinMaxExp]->GetVecValue();
				if ( pMaskRange[0] == 1.0f && pMaskRange[1] == 0.0f && pMaskRange[2] == 1.0f )
					fInvertPhongMask = 1.0f;
			}
			if ( GetIntParam( info.m_nInvertEnvmapMask, params, 0 ) != 0 )
				fInvertPhongMask = 1.0f;
			float vShaderControls[4] = { fHasBaseAlphaPhongMask, bNoTranslucentLookup ? 0.0f : 1.0f, 1.0f-fBlendTintByBaseAlpha, fInvertPhongMask };
			pContextData->m_SemiStaticCmdsOut.SetPixelShaderConstant( PSREG_SHADER_CONTROLS, vShaderControls, 1 );

			if ( phongInfo.m_bHasSelfIllumFresnel && !bHasFlashlightOnly )
			{
				float vConstScaleBiasExp[4] = { 1.0f, 0.0f, 1.0f, 0.0f };
				float flMin = IS_PARAM_DEFINED( info.m_nSelfIllumFresnelMinMaxExp ) ? params[info.m_nSelfIllumFresnelMinMaxExp]->GetVecValue()[0] : 0.0f;
				float flMax = IS_PARAM_DEFINED( info.m_nSelfIllumFresnelMinMaxExp ) ? params[info.m_nSelfIllumFresnelMinMaxExp]->GetVecValue()[1] : 1.0f;
				float flExp = IS_PARAM_DEFINED( info.m_nSelfIllumFresnelMinMaxExp ) ? params[info.m_nSelfIllumFresnelMinMaxExp]->GetVecValue()[2] : 1.0f;

				vConstScaleBiasExp[1] = ( flMax != 0.0f ) ? ( flMin / flMax ) : 0.0f; // Bias
				vConstScaleBiasExp[0] = 1.0f - vConstScaleBiasExp[1]; // Scale
				vConstScaleBiasExp[2] = flExp; // Exp
				vConstScaleBiasExp[3] = flMax; // Brightness

				pContextData->m_SemiStaticCmdsOut.SetPixelShaderConstant( PSREG_SELFILLUM_SCALE_BIAS_EXP, vConstScaleBiasExp, 1 );
			}

			if( !bHasFlashlightOnly )
			{
				pContextData->m_SemiStaticCmdsOut.BindStandardTexture( SHADER_SAMPLER5, TEXTURE_BINDFLAGS_NONE, TEXTURE_NORMALIZATION_CUBEMAP_SIGNED );

				if( phongInfo.m_bHasEnvmap )
				{
					float vEnvMapTint_MaskControl[4] = {1.0f, 1.0f, 1.0f, 0.0f};

					// If we have a tint, grab it
					if ( (info.m_nEnvmapTint != -1) && params[info.m_nEnvmapTint]->IsDefined() )
						params[info.m_nEnvmapTint]->GetVecValue(vEnvMapTint_MaskControl, 3);

					// Set control for source of env map mask (normal alpha or base alpha)
					vEnvMapTint_MaskControl[3] = bHasNormalMapAlphaEnvmapMask ? 1.0f : 0.0f;

					// Handle mat_fullbright 2 (diffuse lighting only with 50% gamma space basetexture)
					if( bLightingOnly )
					{
						vEnvMapTint_MaskControl[0] = vEnvMapTint_MaskControl[1] = vEnvMapTint_MaskControl[2] = 0.0f;
					}

					pContextData->m_SemiStaticCmdsOut.SetPixelShaderConstant( PSREG_ENVMAP_TINT__SHADOW_TWEAKS, vEnvMapTint_MaskControl, 1 );

					// c50: envmap contrast (1 - $envmapcontrast), diffuse cubemap scale, light scale min/max
					float flContrast = GetFloatParam( info.m_nEnvmapContrast, params, 0.0f );
					float vLightScale[2] = { 0.0f, 0.0f };
					if ( info.m_nEnvmapLightScale != -1 && params[info.m_nEnvmapLightScale]->IsDefined() )
						params[info.m_nEnvmapLightScale]->GetVecValue( vLightScale, 2 );
					float vEnvmapParams[4] = { flContrast > 0.0f ? 1.0f - flContrast : 1.0f, 0.0f, vLightScale[0], vLightScale[0] + vLightScale[1] };
					pContextData->m_SemiStaticCmdsOut.SetPixelShaderConstant( 50, vEnvmapParams, 1 );

					// c51: envmap saturation, anisotropy scale in w
					float vSaturation[4] = { 1.0f, 1.0f, 1.0f, 0.0f };
					if ( info.m_nEnvmapSaturation != -1 && params[info.m_nEnvmapSaturation]->IsDefined() )
						params[info.m_nEnvmapSaturation]->GetVecValue( vSaturation, 3 );
					if ( GetIntParam( info.m_nEnvmapAnisotropy, params, 0 ) == 1 )
						vSaturation[3] = GetFloatParam( info.m_nEnvmapAnisotropyScale, params, 1.0f );
					pContextData->m_SemiStaticCmdsOut.SetPixelShaderConstant( 51, vSaturation, 1 );
				}
			}

			// Pack Phong exponent in with the eye position
			float vSpecularTint[4] = {1, 1, 1, 4};
			float vFresnelRanges_SpecBoost[4] = {0, 0.5, 1, 1}, vRimBoost[4] = {1, 1, 1, 1};

			// Get the tint parameter
			if ( (info.m_nPhongTint != -1) && params[info.m_nPhongTint]->IsDefined() )
			{
				params[info.m_nPhongTint]->GetVecValue(vSpecularTint, 3);
			}

			// Get the rim light power (goes in w of Phong tint)
			if ( phongInfo.m_bHasRimLight && (info.m_nRimLightPower != -1) && params[info.m_nRimLightPower]->IsDefined() )
			{
				vSpecularTint[3] = params[info.m_nRimLightPower]->GetFloatValue();
				vSpecularTint[3] = MAX(vSpecularTint[3], 1.0f);	// Make sure this is at least 1
			}

			// Get the rim boost (goes in w of flashlight position)
			if ( phongInfo.m_bHasRimLight && (info.m_nRimLightBoost != -1) && params[info.m_nRimLightBoost]->IsDefined() )
			{
				vRimBoost[3] = params[info.m_nRimLightBoost]->GetFloatValue();
			}

			// Single pass flashlight has to use a separate constant for this stuff since a flashlight constant is repurposed for rimlighting when doing multi-pass flashlight.
			if ( phongInfo.m_bHasRimLight )
			{
				if ( bHasSinglePassFlashlight )
				{
					float vRimParams[4] = {0, 0, 0, 0};
					vRimParams[0] = bHasRimMaskMap ? params[info.m_nRimMask]->GetFloatValue() : 0.0f;
					vRimParams[1] = params[info.m_nRimLightBoost]->GetFloatValue();

					// Rim mask...if this is true, use alpha channel of spec exponent texture to mask the rim term
					pContextData->m_SemiStaticCmdsOut.SetPixelShaderConstant( PSREG_RIMPARAMS, vRimParams, 1 );
				}
				else if ( !bHasFlashlight )
				{
					float vRimMaskControl[4] = {0, 0, 0, 0}; // Only x is relevant in shader code
					vRimMaskControl[0] = bHasRimMaskMap ? params[info.m_nRimMask]->GetFloatValue() : 0.0f;

					// Rim mask...if this is true, use alpha channel of spec exponent texture to mask the rim term
					pContextData->m_SemiStaticCmdsOut.SetPixelShaderConstant( PSREG_FLASHLIGHT_ATTENUATION, vRimMaskControl, 1 );
				}
			}

			// If it's all zeros, there was no constant tint in the vmt
			if ( (vSpecularTint[0] == 0.0f) && (vSpecularTint[1] == 0.0f) && (vSpecularTint[2] == 0.0f) )
			{
				if ( bHasPhongTintMap )				// If we have a map to use, tell the shader
				{
					vSpecularTint[0] = -1;
				}
				else								// Otherwise, just tint with white
				{
					vSpecularTint[0] = 1.0f;
					vSpecularTint[1] = 1.0f;
					vSpecularTint[2] = 1.0f;
				}
			}

			// handle mat_fullbright 2 (diffuse lighting only)
			if( bLightingOnly )
			{
				// BASETEXTURE
				if( phongInfo.m_bHasSelfIllum && !bHasFlashlightOnly )
				{
					pContextData->m_SemiStaticCmdsOut.BindStandardTexture( SHADER_SAMPLER0, bShaderSrgbRead ? TEXTURE_BINDFLAGS_NONE : TEXTURE_BINDFLAGS_SRGBREAD, TEXTURE_GREY_ALPHA_ZERO );

					if ( phongInfo.m_bHasBaseTextureWrinkle || phongInfo.m_bHasBumpWrinkle )
					{
						pContextData->m_SemiStaticCmdsOut.BindStandardTexture( SHADER_SAMPLER9, bShaderSrgbRead ? TEXTURE_BINDFLAGS_NONE : TEXTURE_BINDFLAGS_SRGBREAD, TEXTURE_GREY_ALPHA_ZERO );	// Compressed wrinklemap
						pContextData->m_SemiStaticCmdsOut.BindStandardTexture( SHADER_SAMPLER10, bShaderSrgbRead ? TEXTURE_BINDFLAGS_NONE : TEXTURE_BINDFLAGS_SRGBREAD, TEXTURE_GREY_ALPHA_ZERO );	// Stretched wrinklemap
					}
				}
				else
				{
					pContextData->m_SemiStaticCmdsOut.BindStandardTexture( SHADER_SAMPLER0, bShaderSrgbRead ? TEXTURE_BINDFLAGS_NONE : TEXTURE_BINDFLAGS_SRGBREAD, TEXTURE_GREY );

					if ( phongInfo.m_bHasBaseTextureWrinkle || phongInfo.m_bHasBumpWrinkle )
					{
						pContextData->m_SemiStaticCmdsOut.BindStandardTexture( SHADER_SAMPLER9, bShaderSrgbRead ? TEXTURE_BINDFLAGS_NONE : TEXTURE_BINDFLAGS_SRGBREAD, TEXTURE_GREY );		// Compressed wrinklemap
						pContextData->m_SemiStaticCmdsOut.BindStandardTexture( SHADER_SAMPLER10, bShaderSrgbRead ? TEXTURE_BINDFLAGS_NONE : TEXTURE_BINDFLAGS_SRGBREAD, TEXTURE_GREY );	// Stretched wrinklemap
					}
				}

				// DETAILTEXTURE
				if ( phongInfo.m_bHasDetailTexture )
				{
					pContextData->m_SemiStaticCmdsOut.BindStandardTexture( SHADER_SAMPLER13, ( nDetailBlendMode != 0 ) ? TEXTURE_BINDFLAGS_SRGBREAD : TEXTURE_BINDFLAGS_NONE, TEXTURE_GREY );
				}

				// turn off specularity
				vSpecularTint[0] = vSpecularTint[1] = vSpecularTint[2] = 0.0f;
			}

			if ( (info.m_nPhongFresnelRanges != -1) && params[info.m_nPhongFresnelRanges]->IsDefined() )
			{
				params[info.m_nPhongFresnelRanges]->GetVecValue( vFresnelRanges_SpecBoost, 3 );	// Grab optional Fresnel range parameters
			}

			if ( (info.m_nPhongBoost != -1 ) && params[info.m_nPhongBoost]->IsDefined())		// Grab optional Phong boost param
			{
				vFresnelRanges_SpecBoost[3] = params[info.m_nPhongBoost]->GetFloatValue();
			}
			else
			{
				vFresnelRanges_SpecBoost[3] = 1.0f;
			}

			bool bHasBaseLuminancePhongMask = (info.m_nBaseMapLuminancePhongMask != -1) && ( params[info.m_nBaseMapLuminancePhongMask]->GetIntValue() != 0 );
			float fHasBaseLuminancePhongMask = bHasBaseLuminancePhongMask ? 1 : 0;
			float vShaderControls2[4] = {0.0f, fHasBaseLuminancePhongMask, 0.0f, 0.0f};
			if ( !bHasFlashlightOnly )
			{
				if ( phongInfo.m_bHasEnvmap ) 
				{
					if ( (info.m_nEnvmapFresnel != -1) && params[info.m_nEnvmapFresnel]->IsDefined() )
					{
						vShaderControls2[0] = params[info.m_nEnvmapFresnel]->GetFloatValue();
					}
				}
			}
			if ( (info.m_nPhongExponent != -1) && params[info.m_nPhongExponent]->IsDefined() )
			{
				vShaderControls2[2] = params[info.m_nPhongExponent]->GetFloatValue();		// This overrides the channel in the map
			}
			else
			{
				vShaderControls2[2] = 0;													// Use the alpha channel of the normal map for the exponent
			}

			vShaderControls2[3] = bHasSelfIllumMask ? 1.0f : 0.0f;

			pContextData->m_SemiStaticCmdsOut.SetPixelShaderConstant( PSREG_FRESNEL_SPEC_PARAMS, vFresnelRanges_SpecBoost, 1 );
			pContextData->m_SemiStaticCmdsOut.SetPixelShaderConstant( PSREG_FLASHLIGHT_POSITION_RIM_BOOST, vRimBoost, 1 );	// Rim boost in w on non-flashlight pass
			pContextData->m_SemiStaticCmdsOut.SetPixelShaderConstant( PSREG_SPEC_RIM_PARAMS, vSpecularTint, 1 );
			pContextData->m_SemiStaticCmdsOut.SetPixelShaderConstant( PSREG_SHADER_CONTROLS_2, vShaderControls2, 1 );

			pContextData->m_SemiStaticCmdsOut.SetPixelShaderFogParams( PSREG_FOG_PARAMS );

			if ( bHasFlashlight )
			{
				CBCmdSetPixelShaderFlashlightState_t state;
				state.m_LightSampler = SHADER_SAMPLER6;
				state.m_DepthSampler = SHADER_SAMPLER4;
				state.m_ShadowNoiseSampler = SHADER_SAMPLER5;
				state.m_nColorConstant = PSREG_FLASHLIGHT_COLOR;
				state.m_nAttenConstant = PSREG_FLASHLIGHT_ATTENUATION;
				state.m_nOriginConstant = PSREG_FLASHLIGHT_POSITION_RIM_BOOST;
				state.m_nDepthTweakConstant = bHasSinglePassFlashlight ? 43 : PSREG_ENVMAP_TINT__SHADOW_TWEAKS; // NOTE: Reg 43 not available on < ps3.0!
				state.m_nScreenScaleConstant = PSREG_FLASHLIGHT_SCREEN_SCALE;
				state.m_nWorldToTextureConstant = PSREG_FLASHLIGHT_TO_WORLD_TEXTURE;
				state.m_bFlashlightNoLambert = false;
				state.m_bSinglePassFlashlight = bHasSinglePassFlashlight;
				pContextData->m_SemiStaticCmdsOut.SetPixelShaderFlashlightState( state );

				if ( !( IsX360() || IsPS3() ) && ( g_pHardwareConfig->GetDXSupportLevel() > 92 ) )
				{
					pContextData->m_SemiStaticCmdsOut.SetPixelShaderUberLightState( 
						PSREG_UBERLIGHT_SMOOTH_EDGE_0,		PSREG_UBERLIGHT_SMOOTH_EDGE_1,
						PSREG_UBERLIGHT_SMOOTH_EDGE_OOW,	PSREG_UBERLIGHT_SHEAR_ROUND, 
						PSREG_UBERLIGHT_AABB,				PSREG_UBERLIGHT_WORLD_TO_LIGHT );
				}
			}
			pContextData->m_SemiStaticCmdsOut.End();
		}

		CCommandBufferBuilder< CFixedCommandStorageBuffer< 1000 > > DynamicCmdsOut;
		DynamicCmdsOut.Call( pContextData->m_SemiStaticCmdsOut.Base() );

		// c52: envmap mip count, cube size, $envmapblurlevel, base alpha envmap mask (PUNT sets it per instance)
		if ( phongInfoEnvmap( params, info ) )
		{
			float vEnvmapInfo[4];
			GetSM3EnvmapInfo( params, info.m_nEnvmap, info.m_nEnvmapBlurLevel, vEnvmapInfo );
			vEnvmapInfo[3] = IS_FLAG_SET( MATERIAL_VAR_BASEALPHAENVMAPMASK ) ? 1.0f : 0.0f;
			DynamicCmdsOut.SetPixelShaderConstant( 52, vEnvmapInfo, 1 );
		}

		static ConVarRef mat_prop_lightmaps( "mat_prop_lightmaps", true );
		const bool bUseLightmap = bExplicitLightmap && ( !mat_prop_lightmaps.IsValid() || mat_prop_lightmaps.GetBool() );
		if ( bUseLightmap )
			DynamicCmdsOut.BindTexture( pShader, SHADER_SAMPLER4, TEXTURE_BINDFLAGS_NONE, info.m_nPropLightmap, -1 );
		else
			DynamicCmdsOut.BindStandardTexture( SHADER_SAMPLER4, TEXTURE_BINDFLAGS_NONE, TEXTURE_BLACK );

		bool bFlashlightShadows = false;
		bool bUberlight = false;
		float flAmbientOcclusionStrength = ( info.m_nAmbientOcclusion == -1 ) ? 0.0f : params[info.m_nAmbientOcclusion]->GetFloatValue();
		if ( bHasFlashlight )
		{
			ShaderApiFast( pShaderAPI )->GetFlashlightShaderInfo( &bFlashlightShadows, &bUberlight );
			flAmbientOcclusionStrength *= ShaderApiFast( pShaderAPI )->GetFlashlightAmbientOcclusion();
		}

		float vEyePos_AmbientOcclusion[4];
		ShaderApiFast( pShaderAPI )->GetWorldSpaceCameraPosition( vEyePos_AmbientOcclusion );
		// PUNT: w is the $envmapanisotropybumpalphamask control
		vEyePos_AmbientOcclusion[3] = ( GetIntParam( info.m_nEnvmapAnisotropy, params, 0 ) == 1 && GetIntParam( info.m_nEnvmapAnisotropyBumpAlphaMask, params, 0 ) == 1 ) ? 1.0f : 0.0f;
		flAmbientOcclusionStrength;
		DynamicCmdsOut.SetPixelShaderConstant( PSREG_EYEPOS_SPEC_EXPONENT, vEyePos_AmbientOcclusion, 1 );

		MaterialFogMode_t fogType = ShaderApiFast( pShaderAPI )->GetSceneFogMode();
		int numBones = ShaderApiFast( pShaderAPI )->GetCurrentNumBones();

		bool bWriteDepthToAlpha = false;
		bool bWriteWaterFogToAlpha = false;

		if( bFullyOpaque ) 
		{
			bWriteDepthToAlpha = ShaderApiFast( pShaderAPI )->ShouldWriteDepthToDestAlpha();
			bWriteWaterFogToAlpha = (fogType == MATERIAL_FOG_LINEAR_BELOW_FOG_Z);
			AssertMsg( !(bWriteDepthToAlpha && bWriteWaterFogToAlpha), "Can't write two values to alpha at the same time." );
		}

		LightState_t lightState = { 0, false, false };
		if( !bHasFlashlightOnly )
		{
			ShaderApiFast( pShaderAPI )->GetDX9LightState( &lightState );
		}

		pShader->SetHWMorphVertexShaderState( VERTEX_SHADER_SHADER_SPECIFIC_CONST_6, VERTEX_SHADER_SHADER_SPECIFIC_CONST_7, SHADER_VERTEXTEXTURE_SAMPLER0 );

		int nLightingPreviewMode = ShaderApiFast( pShaderAPI )->GetIntRenderingParameter( INT_RENDERPARM_ENABLE_FIXED_LIGHTING );
		if ( nLightingPreviewMode == ENABLE_FIXED_LIGHTING_OUTPUTNORMAL_AND_DEPTH )
		{
			float vEyeDir[4];
			ShaderApiFast( pShaderAPI )->GetWorldSpaceCameraDirection( vEyeDir );
			float flFarZ = ShaderApiFast( pShaderAPI )->GetFarZ();
			vEyeDir[0] /= flFarZ;	// Divide by farZ for SSAO algorithm
			vEyeDir[1] /= flFarZ;
			vEyeDir[2] /= flFarZ;
			ShaderApiFast( pShaderAPI )->SetVertexShaderConstant( VERTEX_SHADER_SHADER_SPECIFIC_CONST_8, vEyeDir );
		}

		// Tree sway (PUNT VS: SHADER_SPECIFIC_CONST_8/9/13/14/15 and the time)
		int nTreeSway = GetIntParam( info.m_nTreeSway, params, 0 );
		if ( nTreeSway )
		{
			SetSM3TreeSwayConstants( pShaderAPI, params, info );
		}

		// Sun shadows (CSM), as the PUNT draw sets them; never for $disablecsmlookup materials
		BOOL bCSMEnabled = pShaderAPI->IsCascadedShadowMapping() && PuntSupportsCascadedShadowMapping() && !( g_pConfig->nFullbright == 1 ) &&
			GetIntParam( info.m_nDisableCSMLookup, params, 0 ) == 0;
		if ( bCSMEnabled )
		{
			ITexture *pDepthTextureAtlas = NULL;
			const CascadedShadowMappingState_t &cascadeState = pShaderAPI->GetCascadedShadowMappingState( &pDepthTextureAtlas, false );
			if ( pDepthTextureAtlas )
			{
				DynamicCmdsOut.BindTexture( pShader, SHADER_SAMPLER15, TEXTURE_BINDFLAGS_SHADOWDEPTH, pDepthTextureAtlas, 0 );
				DynamicCmdsOut.SetPixelShaderConstant( PUNT_PSREG_CSM_STATE, &cascadeState.m_vLightColor.x, CASCADED_SHADOW_MAPPING_CONSTANT_BUFFER_SIZE );
			}
			else
			{
				bCSMEnabled = false;
			}
		}
		if ( bCSMEnabled )
		{
			float vTime[4] = { static_cast<float>( pShaderAPI->CurrentTime() ), 0.0f, 0.0f, 0.0f };
			DynamicCmdsOut.SetPixelShaderConstant( PUNT_PSREG_TIME, vTime );
		}
		SetSM3EngineStateDefaults( pShaderAPI, bCSMEnabled != 0 );

		// b14: the mesh has a static lighting color stream (baked prop vertex lighting); b15: prop lightmap
		BOOL bStaticLightBools[2] = { lightState.m_bStaticLight ? TRUE : FALSE, bUseLightmap ? TRUE : FALSE };
		pShaderAPI->SetBooleanPixelShaderConstant( 14, bStaticLightBools, 2 );

		static ConVarRef r_staticlight_streams( "r_staticlight_streams", true );
		const bool bStaticLight3 = lightState.m_bStaticLight && r_staticlight_streams.GetInt() == 3;
		static const char *pTraceMaterial = CommandLine()->ParmValue( "-punt_vhv_trace_material", "" );
		if ( *pTraceMaterial && info.m_nBaseTexture != -1 && params[info.m_nBaseTexture]->IsTexture() )
		{
			const char *pBaseTexture = params[info.m_nBaseTexture]->GetTextureValue()->GetName();
			const unsigned int nState = ( bStaticLight3 ? 4 : 0 ) | ( lightState.m_bStaticLight ? 2 : 0 ) | ( bCSMEnabled ? 1 : 0 );
			static unsigned int seenStates = 0;
			if ( !V_stricmp( pBaseTexture, pTraceMaterial ) && !( seenStates & ( 1u << nState ) ) )
			{
				seenStates |= 1u << nState;
				Msg( "Punt VHV draw texture=%s static=%d streams3=%d csm=%d\n",
					pBaseTexture, lightState.m_bStaticLight ? 1 : 0, bStaticLight3 ? 1 : 0, bCSMEnabled ? 1 : 0 );
			}
		}
		DECLARE_DYNAMIC_VERTEX_SHADER( punt_vertexlitgeneric_vs30 );
		SET_DYNAMIC_VERTEX_SHADER_COMBO( COMPRESSED_VERTS, (int)vertexCompression );
		SET_DYNAMIC_VERTEX_SHADER_COMBO( SKINNING, numBones > 0 );
		SET_DYNAMIC_VERTEX_SHADER_COMBO( MORPHING, ShaderApiFast( pShaderAPI )->IsHWMorphingEnabled() );
		SET_DYNAMIC_VERTEX_SHADER_COMBO( STATICLIGHT3, bStaticLight3 );
		SET_DYNAMIC_VERTEX_SHADER_COMBO( LIGHTING_PREVIEW, nLightingPreviewMode != 0 );
		SET_DYNAMIC_VERTEX_SHADER_CMD( DynamicCmdsOut, punt_vertexlitgeneric_vs30 );

		DECLARE_DYNAMIC_PIXEL_SHADER( punt_vertexlitgeneric_ps30 );
		SET_DYNAMIC_PIXEL_SHADER_COMBO( WRITEWATERFOGTODESTALPHA, nLightingPreviewMode ? false : bWriteWaterFogToAlpha );
		SET_DYNAMIC_PIXEL_SHADER_COMBO( NUM_LIGHTS, nLightingPreviewMode ? 0 : lightState.m_nNumLights );
		SET_DYNAMIC_PIXEL_SHADER_COMBO( WRITE_DEPTH_TO_DESTALPHA, 0 );
		SET_DYNAMIC_PIXEL_SHADER_COMBO( STATICLIGHT3, bStaticLight3 );
		SET_DYNAMIC_PIXEL_SHADER_COMBO( LIGHTING_PREVIEW, nLightingPreviewMode );
		SET_DYNAMIC_PIXEL_SHADER_COMBO( CSM_CAUSTICS, bCSMEnabled && r_csm_caustics.GetBool() );
		SET_DYNAMIC_PIXEL_SHADER_CMD( DynamicCmdsOut, punt_vertexlitgeneric_ps30 );

		bool bUnusedTexCoords[3] = { false, false, !ShaderApiFast( pShaderAPI )->IsHWMorphingEnabled() || !bIsDecal };
		ShaderApiFast( pShaderAPI )->MarkUnusedVertexFields( 0, 3, bUnusedTexCoords );

		// Set constant to enable translation of VPOS to render target coordinates in ps_3_0
		ShaderApiFast( pShaderAPI )->SetScreenSizeForVPOS();

		DynamicCmdsOut.End();
		ShaderApiFast( pShaderAPI )->ExecuteCommandBuffer( DynamicCmdsOut.Base() );
	}
	pShader->Draw();
}
