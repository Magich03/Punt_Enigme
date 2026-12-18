//========= Copyright Valve Corporation, All rights reserved. ============//
//
// Shader model 3 LightmappedGeneric (see lightmappedgeneric_sm3_helper.h).
//
// Reconstructed from PUNT's stdshader_dx9.dll: InitParams (FUN_1006baf0), Init (FUN_1006b310)
// and the draw (FUN_10061d40), which follow the CS:GO helper with these PUNT changes:
//  - shader model 3 only, with PUNT's lightmappedgeneric_vs30/ps30 combos (no fast paths);
//  - $envmapblurlevel ($EnvmapInfo c13: mip count, cube size, blur level), $envmapanisotropybumpalphamask (c39),
//    $blendtintbybasealpha, $cubemap_parallax_fadeout;
//  - the vertex shader never takes the material's vertex color (VERTEXCOLOR 0): PUNT meshes carry a
//    per-vertex surface color in COLOR2 instead, which this engine supplies (white) from stream 15;
//  - $layertint1/2 go to the pixel shader as they are (no gamma to linear);
//  - texture transforms are always set.
// The parts that need engine state PUNT has and this engine does not yet (punctual lights) are set to "off"
// by SetSM3EngineStateDefaults; cascaded shadow maps and parallax-corrected cubemaps are set by the draw.
//
//=====================================================================================//

#include "lightmappedgeneric_sm3_helper.h"
#include "basevsshader.h"
#include "shaderlib/commandbuilder.h"
#include "convar.h"
#include "punt_shaderlib.h"
#include "punt_lightmappedgeneric_vs30.inc"	// combo tables of PUNT's HLSL (tools/punt/gen_inc.py)
#include "punt_lightmappedgeneric_ps30.inc"
#include "shaderapifast.h"

#include "tier0/memdbgon.h"

ConVar r_csm_caustics( "r_csm_caustics", "0", FCVAR_NONE );

extern ConVar mat_disable_fancy_blending;
extern ConVar mat_ambient_light_r;
extern ConVar mat_ambient_light_g;
extern ConVar mat_ambient_light_b;
extern ConVar mat_force_vertexfog;

static void mat_phong_lightmappedgeneric_changed( IConVar *var, const char *pOldValue, float flOldValue )
{
	g_pMaterialSystem->ReloadMaterials( NULL );
}
// PUNT's quality cap for parallax-corrected cubemaps: the highest correction type used (0 none, 1 sphere,
// 2 box, 3 planar, 4 mesh); types above it fall back to a sphere.
ConVar mat_env_cubemap_correction( "mat_env_cubemap_correction", "1", FCVAR_ARCHIVE, "Apply local cubemap projection correction." );
ConVar mat_cubemap_parallax( "mat_cubemap_parallax", "4", FCVAR_ARCHIVE, "Parallax-corrected cubemaps: 0 = off, 1 = sphere, 2 = box, 3 = planar, 4 = mesh (highest type used)" );

int GetCubemapParallaxType( const CubemapParallaxDetail_t *pDetail )
{
	if ( !mat_env_cubemap_correction.GetBool() ) return CUBEMAP_PARALLAX_NONE;
	int nMax = clamp( mat_cubemap_parallax.GetInt(), 0, CUBEMAP_PARALLAX_TYPE_COUNT - 1 );
	int nType = pDetail->m_nType;
	if ( nMax == CUBEMAP_PARALLAX_NONE || nType <= CUBEMAP_PARALLAX_NONE || nType >= CUBEMAP_PARALLAX_TYPE_COUNT )
		return CUBEMAP_PARALLAX_NONE;
	if ( nType > nMax )
		return CUBEMAP_PARALLAX_SPHERE;
	if ( nType >= CUBEMAP_PARALLAX_PLANAR && ( !pDetail->m_pDataTexture || pDetail->m_nDataCount <= 0 ) )
		return CUBEMAP_PARALLAX_SPHERE;
	return nType;
}

static ConVar mat_phong_lightmappedgeneric( "mat_phong_lightmappedgeneric", "1", FCVAR_DEVELOPMENTONLY,
	"0 = disable, 1 = default, 2 = visualize phong component only (no diffuse)", mat_phong_lightmappedgeneric_changed );

void SetSM3EngineStateDefaults( IShaderDynamicAPI *pShaderAPI, bool bCascadedShadows )
{
	BOOL bools[ PUNT_PSREG_PARALLAX_BOOL_FIRST + PUNT_PSREG_PARALLAX_BOOL_COUNT ] = { FALSE };
	bools[ PUNT_PSREG_CSM_BOOL ] = bCascadedShadows;
	pShaderAPI->SetBooleanPixelShaderConstant( PUNT_PSREG_CSM_BOOL, bools, ARRAYSIZE( bools ) );

	// Without sun shadows the CSM light color must be zero: the shader subtracts lightmap alpha * light color
	// as the "direct sun" before re-adding it shadowed, and maps without CSM data have alpha 1.
	if ( !bCascadedShadows )
	{
		static const float s_NoCSM[ CASCADED_SHADOW_MAPPING_CONSTANT_BUFFER_SIZE * 4 ] = { 0 };
		pShaderAPI->SetPixelShaderConstant( PUNT_PSREG_CSM_STATE, s_NoCSM, CASCADED_SHADOW_MAPPING_CONSTANT_BUFFER_SIZE );
	}

	CCommandBufferBuilder< CFixedCommandStorageBuffer<32> > commands;
	commands.SetPunctualLightingState( PUNT_PSREG_PUNCTUAL_LIGHTS );
	commands.End();
	pShaderAPI->ExecuteCommandBuffer( commands.Base() );
}

void InitParamsLightmappedGenericSM3( CBaseVSShader *pShader, IMaterialVar** params, const char *pMaterialName, LightmappedGenericSM3_Vars_t &info )
{
	SET_FLAGS2( MATERIAL_VAR2_SUPPORTS_HW_SKINNING );

	if ( !IS_FLAG_DEFINED( MATERIAL_VAR_VERTEXFOG ) && mat_force_vertexfog.GetBool() )
	{
		SET_FLAGS( MATERIAL_VAR_VERTEXFOG );
	}

	params[FLASHLIGHTTEXTURE]->SetStringValue( GetFlashlightTextureFilename() );

	if ( pShader->IsUsingGraphics() && params[info.m_nEnvmap]->IsDefined() && !pShader->CanUseEditorMaterials() )
	{
		if ( stricmp( params[info.m_nEnvmap]->GetStringValue(), "env_cubemap" ) == 0 )
		{
			Warning( "env_cubemap used on world geometry without rebuilding map. . ignoring: %s\n", pMaterialName );
			params[info.m_nEnvmap]->SetUndefined();
		}
	}

	if ( mat_disable_fancy_blending.GetBool() && ( info.m_nBlendModulateTexture != -1 ) )
	{
		params[info.m_nBlendModulateTexture]->SetUndefined();
	}

	if ( !params[info.m_nEnvmapTint]->IsDefined() )
		params[info.m_nEnvmapTint]->SetVecValue( 1.0f, 1.0f, 1.0f );

	// Older two-layer materials use a single reflection tint for both layers.
	if ( !params[info.m_nEnvmapTint2]->IsDefined() )
		params[info.m_nEnvmapTint2]->SetVecValue( params[info.m_nEnvmapTint]->GetVecValue(), 3 );

	if ( !params[info.m_nNoDiffuseBumpLighting]->IsDefined() )
		params[info.m_nNoDiffuseBumpLighting]->SetIntValue( 0 );

	if ( !params[info.m_nSelfIllumTint]->IsDefined() )
		params[info.m_nSelfIllumTint]->SetVecValue( 1.0f, 1.0f, 1.0f );

	if ( !params[info.m_nDetailScale]->IsDefined() )
		params[info.m_nDetailScale]->SetFloatValue( 4.0f );

	if ( !params[info.m_nDetailTint]->IsDefined() )
		params[info.m_nDetailTint]->SetVecValue( 1.0f, 1.0f, 1.0f, 1.0f );

	if ( !params[info.m_nDetailScale2]->IsDefined() )
		params[info.m_nDetailScale2]->SetFloatValue( 4.0f );

	if ( !params[info.m_nDetailTint2]->IsDefined() )
		params[info.m_nDetailTint2]->SetVecValue( 1.0f, 1.0f, 1.0f, 1.0f );

	InitFloatParam( info.m_nDetailTextureBlendFactor, params, 1.0 );
	InitIntParam( info.m_nDetailTextureCombineMode, params, 0 );
	InitFloatParam( info.m_nDetailTextureBlendFactor2, params, 1.0 );

	if ( !params[info.m_nFresnelReflection]->IsDefined() )
		params[info.m_nFresnelReflection]->SetFloatValue( 1.0f );

	if ( !params[info.m_nEnvmapMaskFrame]->IsDefined() )
		params[info.m_nEnvmapMaskFrame]->SetIntValue( 0 );

	if ( !params[info.m_nEnvmapMaskFrame2]->IsDefined() )
		params[info.m_nEnvmapMaskFrame2]->SetIntValue( 0 );

	if ( !params[info.m_nEnvmapFrame]->IsDefined() )
		params[info.m_nEnvmapFrame]->SetIntValue( 0 );

	if ( !params[info.m_nBumpFrame]->IsDefined() )
		params[info.m_nBumpFrame]->SetIntValue( 0 );

	if ( !params[info.m_nDetailFrame]->IsDefined() )
		params[info.m_nDetailFrame]->SetIntValue( 0 );

	if ( !params[info.m_nDetailFrame2]->IsDefined() )
		params[info.m_nDetailFrame2]->SetIntValue( 0 );

	if ( !params[info.m_nEnvmapContrast]->IsDefined() )
		params[info.m_nEnvmapContrast]->SetFloatValue( 0.0f );

	if ( !params[info.m_nEnvmapSaturation]->IsDefined() )
		params[info.m_nEnvmapSaturation]->SetFloatValue( 1.0f );

	if ( ( info.m_nEnvmapAnisotropyScale != -1 ) && !params[info.m_nEnvmapAnisotropyScale]->IsDefined() )
		params[info.m_nEnvmapAnisotropyScale]->SetFloatValue( 1.0f );

	if ( ( info.m_nNoEnvmapMip != -1 ) && !params[info.m_nNoEnvmapMip]->IsDefined() )
		params[info.m_nNoEnvmapMip]->SetIntValue( 0 );

	if ( ( info.m_nAddBumpMaps != -1 ) && !params[info.m_nAddBumpMaps]->IsDefined() )
		params[info.m_nAddBumpMaps]->SetIntValue( 0 );

	if ( ( info.m_nBumpDetailScale1 != -1 ) && !params[info.m_nBumpDetailScale1]->IsDefined() )
		params[info.m_nBumpDetailScale1]->SetIntValue( 1 );

	if ( ( info.m_nBumpDetailScale2 != -1 ) && !params[info.m_nBumpDetailScale2]->IsDefined() )
		params[info.m_nBumpDetailScale2]->SetIntValue( 1 );

	if ( ( info.m_nEnvMapLightScaleMinMax != -1 ) && !params[info.m_nEnvMapLightScaleMinMax]->IsDefined() )
		params[info.m_nEnvMapLightScaleMinMax]->SetVecValue( 0.0, 1.0 );

	if ( ( info.m_nCubemapParallaxFadeout != -1 ) && !params[info.m_nCubemapParallaxFadeout]->IsDefined() )
		params[info.m_nCubemapParallaxFadeout]->SetIntValue( 0 );

	InitFloatParam( info.m_nAlphaTestReference, params, 0.0f );

	// No texture means no self-illum or env mask in base alpha
	if ( !params[info.m_nBaseTexture]->IsDefined() )
	{
		CLEAR_FLAGS( MATERIAL_VAR_SELFILLUM );
		CLEAR_FLAGS( MATERIAL_VAR_BASEALPHAENVMAPMASK );
	}

	// If in decal mode, no debug override...
	if ( IS_FLAG_SET( MATERIAL_VAR_DECAL ) )
	{
		SET_FLAGS( MATERIAL_VAR_NO_DEBUG_OVERRIDE );
	}

	if ( !params[info.m_nForceBumpEnable]->IsDefined() )
	{
		params[info.m_nForceBumpEnable]->SetIntValue( 0 );
	}

	SET_FLAGS2( MATERIAL_VAR2_LIGHTING_LIGHTMAP );
	bool bShouldUseBump = g_pConfig->UseBumpmapping() || !!params[info.m_nForceBumpEnable]->GetIntValue();
	if ( bShouldUseBump && params[info.m_nBumpmap]->IsDefined() && ( params[info.m_nNoDiffuseBumpLighting]->GetIntValue() == 0 ) )
	{
		SET_FLAGS2( MATERIAL_VAR2_LIGHTING_BUMPED_LIGHTMAP );
	}

	// If mat_specular 0, then get rid of envmap
	if ( !g_pConfig->UseSpecular() && params[info.m_nEnvmap]->IsDefined() && params[info.m_nBaseTexture]->IsDefined() )
	{
		params[info.m_nEnvmap]->SetUndefined();
	}

	if ( ( info.m_nSelfShadowedBumpFlag != -1 ) && !params[info.m_nSelfShadowedBumpFlag]->IsDefined() )
	{
		params[info.m_nSelfShadowedBumpFlag]->SetIntValue( 0 );
	}

	InitIntParam( info.m_nShaderSrgbRead360, params, 0 );
	InitFloatParam( info.m_nEnvMapLightScale, params, 0.0f );

	// phong
	InitIntParam( info.m_nPhong, params, 0 );
	InitFloatParam( info.m_nPhongExp, params, 5.0f );
	InitFloatParam( info.m_nPhongExp2, params, 5.0f );
	InitFloatParam( info.m_nPhongBaseTint, params, 0.0f );
	InitFloatParam( info.m_nPhongBaseTint2, params, 0.0f );
	InitVecParam( info.m_nPhongMaskContrastBrightness, params, 1.0f, 0.0f );
	InitVecParam( info.m_nPhongMaskContrastBrightness2, params, 1.0f, 0.0f );
	InitVecParam( info.m_nPhongAmount, params, 2.0f, 2.0f, 2.0f, 1.0f );
	InitVecParam( info.m_nPhongAmount2, params, 2.0f, 2.0f, 2.0f, 1.0f );

	if ( params[info.m_nBaseTexture2]->IsDefined() && !params[info.m_nBaseTextureTransform2]->IsDefined() )
	{
		const VMatrix &mat = params[info.m_nBaseTextureTransform]->GetMatrixValue();
		params[info.m_nBaseTextureTransform2]->SetMatrixValue( mat );
	}

	if ( !params[info.m_nLayerTint1]->IsDefined() )
		params[info.m_nLayerTint1]->SetVecValue( 1.0f, 1.0f, 1.0f );

	if ( !params[info.m_nLayerTint2]->IsDefined() )
		params[info.m_nLayerTint2]->SetVecValue( 1.0f, 1.0f, 1.0f );

	InitIntParam( info.m_nAltLayerBlending, params, 0 );
	InitFloatParam( info.m_nBlendSoftness, params, 0.5f );
	InitFloatParam( info.m_nLayerBorderStrength, params, 0.5f );
	InitFloatParam( info.m_nLayerBorderOffset, params, 0.0f );
	InitFloatParam( info.m_nLayerBorderSoftness, params, 0.5f );
	InitVecParam( info.m_nLayerBorderTint, params, 1.0f, 1.0f, 1.0f, 1.0f );
	InitFloatParam( info.m_nEnvmapBlurLevel, params, 0.0f );
}

void InitLightmappedGenericSM3( CBaseVSShader *pShader, IMaterialVar** params, LightmappedGenericSM3_Vars_t &info )
{
	bool hasNormalMapAlphaEnvmapMask = g_pConfig->UseSpecular() && IS_FLAG_SET( MATERIAL_VAR_NORMALMAPALPHAENVMAPMASK );
	bool bShouldUseBump = g_pConfig->UseBumpmapping() || !!params[info.m_nForceBumpEnable]->GetIntValue();

	if ( ( bShouldUseBump || hasNormalMapAlphaEnvmapMask ) && params[info.m_nBumpmap]->IsDefined() )
	{
		pShader->LoadBumpMap( info.m_nBumpmap );
	}

	if ( bShouldUseBump && params[info.m_nBumpmap2]->IsDefined() )
	{
		pShader->LoadBumpMap( info.m_nBumpmap2 );
	}

	if ( params[info.m_nBaseTexture]->IsDefined() )
	{
		pShader->LoadTexture( info.m_nBaseTexture, TEXTUREFLAGS_SRGB );

		if ( !params[info.m_nBaseTexture]->GetTextureValue()->IsTranslucent() )
		{
			CLEAR_FLAGS( MATERIAL_VAR_SELFILLUM );
			CLEAR_FLAGS( MATERIAL_VAR_BASEALPHAENVMAPMASK );
		}
	}

	if ( params[info.m_nBaseTexture2]->IsDefined() )
	{
		pShader->LoadTexture( info.m_nBaseTexture2, TEXTUREFLAGS_SRGB );

		// Only load the blend modulate texture if we have a $basetexture2!
		if ( ( info.m_nBlendModulateTexture != -1 ) && params[info.m_nBlendModulateTexture]->IsDefined() )
		{
			pShader->LoadTexture( info.m_nBlendModulateTexture );
		}
	}

	if ( params[info.m_nDetail]->IsDefined() )
	{
		int nDetailBlendMode = ( info.m_nDetailTextureCombineMode == -1 ) ? 0 : params[info.m_nDetailTextureCombineMode]->GetIntValue();
		pShader->LoadTexture( info.m_nDetail, IsSRGBDetailTexture( nDetailBlendMode ) ? TEXTUREFLAGS_SRGB : 0 );

		if ( params[info.m_nDetail2]->IsDefined() )
		{
			pShader->LoadTexture( info.m_nDetail2, IsSRGBDetailTexture( nDetailBlendMode ) ? TEXTUREFLAGS_SRGB : 0 );
		}
	}

	pShader->LoadTexture( info.m_nFlashlightTexture, TEXTUREFLAGS_SRGB );

	// Don't alpha test if the alpha channel is used for other purposes
	if ( IS_FLAG_SET( MATERIAL_VAR_SELFILLUM ) || IS_FLAG_SET( MATERIAL_VAR_BASEALPHAENVMAPMASK ) )
	{
		CLEAR_FLAGS( MATERIAL_VAR_ALPHATEST );
	}

	if ( g_pConfig->UseSpecular() )
	{
		if ( params[info.m_nEnvmap]->IsDefined() )
		{
			pShader->LoadCubeMap( info.m_nEnvmap, g_pHardwareConfig->GetHDRType() == HDR_TYPE_NONE ? TEXTUREFLAGS_SRGB : 0 );

			if ( params[info.m_nEnvmapMask]->IsDefined() )
			{
				pShader->LoadTexture( info.m_nEnvmapMask );
			}

			if ( params[info.m_nBaseTexture2]->IsDefined() && params[info.m_nEnvmapMask2]->IsDefined() )
			{
				pShader->LoadTexture( info.m_nEnvmapMask2 );
			}
		}
		else
		{
			params[info.m_nEnvmapMask]->SetUndefined();
			params[info.m_nEnvmapMask2]->SetUndefined();
		}
	}
	else
	{
		params[info.m_nEnvmap]->SetUndefined();
		params[info.m_nEnvmapMask]->SetUndefined();
		params[info.m_nEnvmapMask2]->SetUndefined();
	}

	// We always need this because of the flashlight.
	SET_FLAGS2( MATERIAL_VAR2_NEEDS_TANGENT_SPACES );
}

// Two rows of a texture transform into pixel shader constants (as CBaseVSShader::SetPixelShaderTextureTransform)
template< class T >
static void SetPixelShaderTextureTransform( CCommandBufferBuilder< T > &cmds, IMaterialVar **params, int nReg, int nTransformVar )
{
	float transform[8] = { 1, 0, 0, 0, 0, 1, 0, 0 };
	IMaterialVar *pVar = ( nTransformVar >= 0 ) ? params[nTransformVar] : NULL;
	if ( pVar && pVar->GetType() == MATERIAL_VAR_TYPE_MATRIX )
	{
		const VMatrix &mat = pVar->GetMatrixValue();
		for ( int i = 0; i < 4; ++i )
		{
			transform[i] = mat[0][i];
			transform[4 + i] = mat[1][i];
		}
	}
	cmds.SetPixelShaderConstant( nReg, transform, 2 );
}

// PUNT's $EnvmapInfo (c13): x = mip count, y = cube size, z = $envmapblurlevel. PUNT's shaderapi fills x and y
// from the cubemap bound when the instance is drawn; here they come from the material's envmap texture.
static void GetEnvmapInfo( IMaterialVar **params, const LightmappedGenericSM3_Vars_t &info, float *pInfo )
{
	int nSize = 0;
	if ( params[info.m_nEnvmap]->IsTexture() )
	{
		ITexture *pEnvmap = params[info.m_nEnvmap]->GetTextureValue();
		nSize = pEnvmap ? pEnvmap->GetActualWidth() : 0;
	}
	if ( nSize <= 1 )
		nSize = 128;	// the size buildcubemaps makes
	int nMips = 1;
	while ( ( 1 << ( nMips - 1 ) ) < nSize )
		++nMips;
	pInfo[0] = (float)nMips;
	pInfo[1] = (float)nSize;
	pInfo[2] = GetFloatParam( info.m_nEnvmapBlurLevel, params, 0.0f );
	pInfo[3] = 0.0f;
}

void DrawLightmappedGenericSM3( CBaseVSShader *pShader, IMaterialVar** params, IShaderDynamicAPI *pShaderAPI, IShaderShadow* pShaderShadow,
							 LightmappedGenericSM3_Vars_t &info, CBasePerMaterialContextData **pContextDataPtr )
{
	bool hasFlashlight = pShader->UsingFlashlight( params );
	CLightmappedGenericSM3_Context *pContextData = reinterpret_cast< CLightmappedGenericSM3_Context *> ( *pContextDataPtr );
	bool bHDR = g_pHardwareConfig->GetHDRType() != HDR_TYPE_NONE;

	if ( pShaderShadow || ( !pContextData ) || pContextData->m_bMaterialVarsChanged || hasFlashlight )
	{
		bool hasBaseTexture = params[info.m_nBaseTexture]->IsTexture();
		int nAlphaChannelTextureVar = hasBaseTexture ? (int)info.m_nBaseTexture : (int)info.m_nEnvmapMask;
		BlendType_t nBlendType = pShader->EvaluateBlendRequirements( nAlphaChannelTextureVar, hasBaseTexture );
		bool bIsAlphaTested = IS_FLAG_SET( MATERIAL_VAR_ALPHATEST ) != 0;
		bool bFullyOpaqueWithoutAlphaTest = ( nBlendType != BT_BLENDADD ) && ( nBlendType != BT_BLEND ) && !hasFlashlight; //dest alpha is free for special use
		bool bFullyOpaque = bFullyOpaqueWithoutAlphaTest && !bIsAlphaTested;
		bool bNeedRegenStaticCmds = ( !pContextData ) || pShaderShadow;

		if ( !pContextData )								// make sure allocated
		{
			pContextData = new CLightmappedGenericSM3_Context;
			*pContextDataPtr = pContextData;
		}

		bool shouldUseBump = g_pConfig->UseBumpmapping() || !!params[info.m_nForceBumpEnable]->GetIntValue();
		bool hasBump = params[info.m_nBumpmap]->IsTexture() && shouldUseBump;
		bool hasSSBump = hasBump && ( info.m_nSelfShadowedBumpFlag != -1 ) && params[info.m_nSelfShadowedBumpFlag]->GetIntValue();
		bool hasBaseTexture2 = hasBaseTexture && params[info.m_nBaseTexture2]->IsTexture();
		bool hasBump2 = hasBump && params[info.m_nBumpmap2]->IsTexture();
		bool hasDetailTexture = params[info.m_nDetail]->IsTexture() && g_pConfig->UseDetailTexturing();
		bool hasDetailTexture2 = hasDetailTexture && hasBaseTexture2 && params[info.m_nDetail2]->IsTexture() && g_pConfig->UseDetailTexturing();
		bool hasSelfIllum = IS_FLAG_SET( MATERIAL_VAR_SELFILLUM );
		bool bHasBlendModulateTexture = ( info.m_nBlendModulateTexture != -1 ) && params[info.m_nBlendModulateTexture]->IsTexture();
		if ( !g_pHardwareConfig->SupportsPixelShaders_3_0() && !g_pHardwareConfig->SupportsPixelShaders_2_b() )
		{
			bHasBlendModulateTexture = false;
		}
		int nFancyBlendMode = bHasBlendModulateTexture;
		if ( nFancyBlendMode && GetIntParam( info.m_nAltLayerBlending, params, 0 ) )
		{
			nFancyBlendMode = GetIntParam( info.m_nLayerEdgeNormal, params, 0 ) ? 3 : 2;
		}
		bool hasNormalMapAlphaEnvmapMask = g_pConfig->UseSpecular() && IS_FLAG_SET( MATERIAL_VAR_NORMALMAPALPHAENVMAPMASK );
		bool hasPhong = g_pConfig->UseSpecular() && ( info.m_nPhong != -1 ) && params[info.m_nPhong]->GetIntValue();

		if ( hasFlashlight )
		{
			CBaseVSShader::DrawFlashlight_dx90_Vars_t vars;
			vars.m_bBump = hasBump;
			vars.m_nBumpmapVar = info.m_nBumpmap;
			vars.m_nBumpmapFrame = info.m_nBumpFrame;
			vars.m_nBumpTransform = info.m_nBumpTransform;
			vars.m_nFlashlightTextureVar = info.m_nFlashlightTexture;
			vars.m_nFlashlightTextureFrameVar = info.m_nFlashlightTextureFrame;
			vars.m_bLightmappedGeneric = true;
			vars.m_bWorldVertexTransition = hasBaseTexture2;
			vars.m_nBaseTexture2Var = info.m_nBaseTexture2;
			vars.m_nBaseTexture2FrameVar = info.m_nBaseTextureFrame2;
			vars.m_nBumpmap2Var = info.m_nBumpmap2;
			vars.m_nBumpmap2Frame = info.m_nBumpFrame2;
			vars.m_nBump2Transform = info.m_nBumpTransform2;
			vars.m_nAlphaTestReference = info.m_nAlphaTestReference;
			vars.m_bSSBump = hasSSBump;
			vars.m_nDetailVar = info.m_nDetail;
			vars.m_nDetailScale = info.m_nDetailScale;
			vars.m_nDetailTextureCombineMode = info.m_nDetailTextureCombineMode;
			vars.m_nDetailTextureBlendFactor = info.m_nDetailTextureBlendFactor;
			vars.m_nDetailTint = info.m_nDetailTint;
			vars.m_fSeamlessScale = ( info.m_nSeamlessMappingScale != -1 ) ? params[info.m_nSeamlessMappingScale]->GetFloatValue() : 0.0f;
			pShader->DrawFlashlight_dx90( params, pShaderAPI, pShaderShadow, vars );
			return;
		}

		pContextData->m_bFullyOpaque = bFullyOpaque;
		pContextData->m_bFullyOpaqueWithoutAlphaTest = bFullyOpaqueWithoutAlphaTest;

		bool hasEnvmapMask = params[info.m_nEnvmapMask]->IsTexture();
		float fDetailBlendFactor = GetFloatParam( info.m_nDetailTextureBlendFactor, params, 1.0 );
		float fDetail2BlendFactor = GetFloatParam( info.m_nDetailTextureBlendFactor2, params, 1.0 );
		bool bEnvmapAnisotropy = hasBump && !hasSSBump && ( info.m_nEnvmapAnisotropy != -1 ) && ( params[info.m_nEnvmapAnisotropy]->GetIntValue() == 1 );
		bool bEnvmapAnisotropyBumpAlphaMask = bEnvmapAnisotropy && ( info.m_nEnvmapAnisotropyBumpAlphaMask != -1 ) &&
			( params[info.m_nEnvmapAnisotropyBumpAlphaMask]->GetIntValue() == 1 );
		bool bNoEnvmapMip = hasBump && ( info.m_nNoEnvmapMip != -1 ) && ( params[info.m_nNoEnvmapMip]->GetIntValue() == 1 );
		bool bAddBumpMaps = hasBump && hasBump2 && ( info.m_nAddBumpMaps != -1 ) && ( params[info.m_nAddBumpMaps]->GetIntValue() == 1 );

		float flBumpDetailScale1 = 1;
		float flBumpDetailScale2 = 1;
		if ( bAddBumpMaps )
		{
			if ( info.m_nBumpDetailScale1 != -1 )
				flBumpDetailScale1 = params[info.m_nBumpDetailScale1]->GetFloatValue();
			if ( info.m_nBumpDetailScale2 != -1 )
				flBumpDetailScale2 = params[info.m_nBumpDetailScale2]->GetFloatValue();
		}

		if ( pShaderShadow || bNeedRegenStaticCmds )
		{
			bool hasEnvmap = params[info.m_nEnvmap]->IsTexture();
			bEnvmapAnisotropy = bEnvmapAnisotropy && hasEnvmap;
			hasNormalMapAlphaEnvmapMask = hasNormalMapAlphaEnvmapMask && !bEnvmapAnisotropy;
			bNoEnvmapMip = bNoEnvmapMip && hasEnvmap;

			int envmap_variant; //0 = no envmap, 1 = regular, 2 = darken in shadow mode
			if ( hasEnvmap )
			{
				envmap_variant = ( ( GetFloatParam( info.m_nEnvMapLightScale, params ) > 0.0f ) && ( g_pHardwareConfig->SupportsPixelShaders_2_b() || !hasBump2 ) ) ? 2 : 1;
			}
			else
			{
				envmap_variant = 0;
			}

			int nDetailBlendMode = DETAIL_BLEND_MODE_NONE;
			if ( hasDetailTexture )
			{
				nDetailBlendMode = GetIntParam( info.m_nDetailTextureCombineMode, params );
				ITexture *pDetailTexture = params[info.m_nDetail]->GetTextureValue();
				if ( pDetailTexture->GetFlags() & TEXTUREFLAGS_SSBUMP )
				{
					nDetailBlendMode = hasBump ? DETAIL_BLEND_MODE_SSBUMP_BUMP : DETAIL_BLEND_MODE_SSBUMP_NOBUMP;
				}
			}

			bool bSeamlessMapping = ( info.m_nSeamlessMappingScale != -1 ) && ( params[info.m_nSeamlessMappingScale]->GetFloatValue() != 0.0 );

			if ( bNeedRegenStaticCmds )
			{
				pContextData->ResetStaticCmds();
				CCommandBufferBuilder< CFixedCommandStorageBuffer< 5000 > > staticCmdsBuf;

				if ( !hasBaseTexture )
				{
					// if we only have an envmap (no basetexture), then we want the albedo to be black.
					staticCmdsBuf.BindStandardTexture( SHADER_SAMPLER0, TEXTURE_BINDFLAGS_SRGBREAD, hasEnvmap ? TEXTURE_BLACK : TEXTURE_WHITE );
				}
				staticCmdsBuf.BindStandardTexture( SHADER_SAMPLER1, bHDR ? TEXTURE_BINDFLAGS_NONE : TEXTURE_BINDFLAGS_SRGBREAD, TEXTURE_LIGHTMAP );

				if ( bSeamlessMapping )
				{
					staticCmdsBuf.SetVertexShaderConstant4( VERTEX_SHADER_SHADER_SPECIFIC_CONST_0,
						params[info.m_nSeamlessMappingScale]->GetFloatValue(), 0, 0, 0 );
				}
				staticCmdsBuf.StoreEyePosInPixelShaderConstant( 10 );
				staticCmdsBuf.SetPixelShaderFogParams( 11 );
				staticCmdsBuf.End();
				// now, copy buf
				pContextData->m_pStaticCmds = new uint8[staticCmdsBuf.Size()];
				memcpy( pContextData->m_pStaticCmds, staticCmdsBuf.Base(), staticCmdsBuf.Size() );
			}

			if ( pShaderShadow )
			{
				// Alpha test: FIXME: shouldn't this be handled in Shader_t::SetInitialShadowState
				pShaderShadow->EnableAlphaTest( bIsAlphaTested );
				if ( info.m_nAlphaTestReference != -1 && params[info.m_nAlphaTestReference]->GetFloatValue() > 0.0f )
				{
					pShaderShadow->AlphaFunc( SHADER_ALPHAFUNC_GEQUAL, params[info.m_nAlphaTestReference]->GetFloatValue() );
				}

				pShader->SetDefaultBlendingShadowState( nAlphaChannelTextureVar, hasBaseTexture );

				unsigned int flags = VERTEX_POSITION;
				if ( hasEnvmap )
				{
					flags |= VERTEX_TANGENT_S | VERTEX_TANGENT_T | VERTEX_NORMAL;
					// the parallax cubemap data texture (s13)
					pShaderShadow->EnableTexture( SHADER_SAMPLER13, true );
				}

				if ( hasDetailTexture )
				{
					pShaderShadow->EnableTexture( SHADER_SAMPLER12, true );
					pShaderShadow->EnableSRGBRead( SHADER_SAMPLER12, IsSRGBDetailTexture( nDetailBlendMode ) );
				}

				// PUNT: vertex color only for blending ($basetexture2/$bumpmap2); the surface color is COLOR2
				if ( hasBaseTexture2 || hasBump2 )
				{
					flags |= VERTEX_COLOR;
				}

				// texcoord0 : base texcoord, texcoord1 : lightmap texcoord, texcoord2 : lightmap texcoord offset
				int numTexCoords = hasBump ? 3 : 2;
				pShaderShadow->VertexShaderVertexFormat( flags, numTexCoords, 0, 0 );

				bool hasBaseAlphaEnvmapMask = IS_FLAG_SET( MATERIAL_VAR_BASEALPHAENVMAPMASK );
				int bumpmap_variant = hasSSBump ? 2 : hasBump;
				bool bParallaxFadeout = ( envmap_variant > 0 ) && GetIntParam( info.m_nCubemapParallaxFadeout, params, 0 ) > 0;

				DECLARE_STATIC_VERTEX_SHADER( punt_lightmappedgeneric_vs30 );
				SET_STATIC_VERTEX_SHADER_COMBO( ENVMAP_MASK, hasEnvmapMask );
				SET_STATIC_VERTEX_SHADER_COMBO( TANGENTSPACE, hasEnvmap );
				SET_STATIC_VERTEX_SHADER_COMBO( BUMPMAP, hasBump );
				SET_STATIC_VERTEX_SHADER_COMBO( DETAILTEXTURE, hasDetailTexture ? ( hasDetailTexture2 ? 2 : 1 ) : 0 );
				SET_STATIC_VERTEX_SHADER_COMBO( VERTEXCOLOR, 0 );
				SET_STATIC_VERTEX_SHADER_COMBO( VERTEXALPHATEXBLENDFACTOR, hasBaseTexture2 || hasBump2 );
				SET_STATIC_VERTEX_SHADER_COMBO( SEAMLESS, bSeamlessMapping );
				SET_STATIC_VERTEX_SHADER_COMBO( FANCY_BLENDING, bHasBlendModulateTexture );
				SET_STATIC_VERTEX_SHADER_COMBO( SELFILLUM, hasSelfIllum );
				SET_STATIC_VERTEX_SHADER_COMBO( PAINT, 0 );
				SET_STATIC_VERTEX_SHADER_COMBO( ADDBUMPMAPS, bAddBumpMaps );
				SET_STATIC_VERTEX_SHADER( punt_lightmappedgeneric_vs30 );

				DECLARE_STATIC_PIXEL_SHADER( punt_lightmappedgeneric_ps30 );
				SET_STATIC_PIXEL_SHADER_COMBO( BASETEXTURE2, hasBaseTexture2 );
				SET_STATIC_PIXEL_SHADER_COMBO( BUMPMAP, bumpmap_variant );
				SET_STATIC_PIXEL_SHADER_COMBO( BUMPMAP2, hasBump2 );
				SET_STATIC_PIXEL_SHADER_COMBO( CUBEMAP, envmap_variant );
				SET_STATIC_PIXEL_SHADER_COMBO( ENVMAPMASK, hasEnvmapMask );
				SET_STATIC_PIXEL_SHADER_COMBO( BASEALPHAENVMAPMASK, hasBaseAlphaEnvmapMask );
				SET_STATIC_PIXEL_SHADER_COMBO( SELFILLUM, hasSelfIllum );
				SET_STATIC_PIXEL_SHADER_COMBO( NORMALMAPALPHAENVMAPMASK, hasNormalMapAlphaEnvmapMask );
				// PUNT's ps30 only has fancy blending 0..1 (no $newlayerblending variants)
				SET_STATIC_PIXEL_SHADER_COMBO( FANCY_BLENDING, MIN( nFancyBlendMode, 1 ) );
				SET_STATIC_PIXEL_SHADER_COMBO( SEAMLESS, bSeamlessMapping );
				SET_STATIC_PIXEL_SHADER_COMBO( DETAIL_BLEND_MODE, nDetailBlendMode );
				SET_STATIC_PIXEL_SHADER_COMBO( DETAIL2, hasDetailTexture2 );
				SET_STATIC_PIXEL_SHADER_COMBO( ENVMAPANISOTROPY, bEnvmapAnisotropy );
				SET_STATIC_PIXEL_SHADER_COMBO( ADDBUMPMAPS, bAddBumpMaps );
				SET_STATIC_PIXEL_SHADER_COMBO( PHONG, hasPhong );
				SET_STATIC_PIXEL_SHADER_COMBO( BLENDTINTBYBASEALPHA, GetIntParam( info.m_nBlendTintByBaseAlpha, params, 0 ) != 0 );
				SET_STATIC_PIXEL_SHADER_COMBO( CUBEMAP_PARALLAX_FADEOUT, bParallaxFadeout );
				SET_STATIC_PIXEL_SHADER( punt_lightmappedgeneric_ps30 );

				// HACK HACK HACK - enable alpha writes all the time so that we have them for
				// underwater stuff and writing depth to dest alpha
				// But only do it if we're not using the alpha already for translucency
				pShaderShadow->EnableAlphaWrites( bFullyOpaque );
				pShaderShadow->EnableSRGBWrite( true );

				pShader->DefaultFog();

				// NOTE: This isn't optimal. If $color2 is ever changed by a material
				// proxy, this code won't get re-run, but too bad.
				float flLScale = pShaderShadow->GetLightMapScaleFactor();
				pShader->PI_BeginCommandBuffer();
				pShader->PI_SetModulationPixelShaderDynamicState( 21 );
				pShader->PI_SetModulationPixelShaderDynamicState_LinearScale_ScaleInW( 12, flLScale );
				pShader->PI_SetModulationVertexShaderDynamicState_LinearScale( flLScale );
				pShader->PI_EndCommandBuffer();
			} // end shadow state
		} // end shadow || regen display list

		if ( pShaderAPI && pContextData->m_bMaterialVarsChanged )
		{
			// need to regenerate the semistatic cmds
			pContextData->m_SemiStaticCmdsOut.Reset();
			pContextData->m_bMaterialVarsChanged = false;

			bool bSeamlessMapping = ( info.m_nSeamlessMappingScale != -1 ) && ( params[info.m_nSeamlessMappingScale]->GetFloatValue() != 0.0 );
			// Keep layer transforms in the shader-specific range c48..c57.
			if ( !bSeamlessMapping )
			{
				pContextData->m_SemiStaticCmdsOut.SetVertexShaderTextureTransform( VERTEX_SHADER_SHADER_SPECIFIC_CONST_0, info.m_nBaseTextureTransform );
				if ( hasBaseTexture2 )
				{
					// A 2D transform only uses xyw. Pack detail UV scale into the two spare z components.
					const VMatrix &uv = params[info.m_nBaseTextureTransform2]->GetMatrixValue();
					Vector2D scale( 1.0f, 1.0f );
					if ( hasDetailTexture2 )
					{
						IMaterialVar *pScale = params[info.m_nDetailScale2];
						if ( pScale->GetType() == MATERIAL_VAR_TYPE_VECTOR )
							pScale->GetVecValue( scale.Base(), 2 );
						else
							scale.x = scale.y = pScale->GetFloatValue();
					}
					const float uv2[8] = { uv[0][0], uv[0][1], scale.x, uv[0][3],
					                       uv[1][0], uv[1][1], scale.y, uv[1][3] };
					pContextData->m_SemiStaticCmdsOut.SetVertexShaderConstant( VERTEX_SHADER_SHADER_SPECIFIC_CONST_4, uv2, 2 );
				}
			}
			if ( hasBump )
			{
				pContextData->m_SemiStaticCmdsOut.SetVertexShaderTextureTransform( VERTEX_SHADER_SHADER_SPECIFIC_CONST_10, info.m_nBumpTransform );
				if ( hasBump2 )
				{
					pContextData->m_SemiStaticCmdsOut.SetVertexShaderTextureTransform( VERTEX_SHADER_SHADER_SPECIFIC_CONST_6, info.m_nBumpTransform2 );
				}
			}
			if ( bHasBlendModulateTexture )
			{
				pContextData->m_SemiStaticCmdsOut.SetVertexShaderTextureTransform( VERTEX_SHADER_SHADER_SPECIFIC_CONST_8, info.m_nBlendModulateTransform );
			}

			pContextData->m_SemiStaticCmdsOut.SetEnvMapTintPixelShaderDynamicState( 0, info.m_nEnvmapTint );
			if ( hasBaseTexture2 )
				pContextData->m_SemiStaticCmdsOut.SetEnvMapTintPixelShaderDynamicState( 1, info.m_nEnvmapTint2 );

			// pixel shader texture transforms
			if ( hasEnvmapMask )
			{
				SetPixelShaderTextureTransform( pContextData->m_SemiStaticCmdsOut, params, 35, info.m_nEnvmapMaskTransform );
			}
			bool hasEnvmapMask2 = params[info.m_nEnvmapMask2]->IsTexture();
			if ( hasEnvmapMask2 )
			{
				SetPixelShaderTextureTransform( pContextData->m_SemiStaticCmdsOut, params, 37, info.m_nEnvmapMaskTransform2 );
			}

			pContextData->m_SemiStaticCmdsOut.SetPixelShaderConstant4( 39, bEnvmapAnisotropyBumpAlphaMask ? 1.0f : 0.0f, 0, 0, 0 );

			if ( hasDetailTexture || bAddBumpMaps )
			{
				float detailTintAndBlend[4] = { 1, 1, 1, 1 };
				if ( info.m_nDetailTint != -1 )
				{
					params[info.m_nDetailTint]->GetVecValue( detailTintAndBlend, 3 );
				}
				if ( bAddBumpMaps ) // let's hijack detail tint for bump scales when detail normal mapping.
				{
					detailTintAndBlend[0] = flBumpDetailScale1;
					detailTintAndBlend[1] = flBumpDetailScale2;
				}
				detailTintAndBlend[3] = fDetailBlendFactor;
				pContextData->m_SemiStaticCmdsOut.SetPixelShaderConstant( 8, detailTintAndBlend );

				if ( hasDetailTexture2 )
				{
					float detail2TintAndBlend[4] = { 1, 1, 1, 1 };
					if ( info.m_nDetailTint2 != -1 )
					{
						params[info.m_nDetailTint2]->GetVecValue( detail2TintAndBlend, 3 );
					}
					detail2TintAndBlend[3] = fDetail2BlendFactor;
					pContextData->m_SemiStaticCmdsOut.SetPixelShaderConstant( 9, detail2TintAndBlend );
				}
			}

			bool hasEnvmap = params[info.m_nEnvmap]->IsTexture();
			bEnvmapAnisotropy = bEnvmapAnisotropy && hasEnvmap;
			int envmap_variant = 0;
			if ( hasEnvmap )
			{
				envmap_variant = ( ( GetFloatParam( info.m_nEnvMapLightScale, params ) > 0.0f ) && ( g_pHardwareConfig->SupportsPixelShaders_2_b() || !hasBump2 ) ) ? 2 : 1;

				float flFresnel = params[info.m_nFresnelReflection]->GetFloatValue();
				pContextData->m_SemiStaticCmdsOut.SetPixelShaderConstants( 2, 3 );
				pContextData->m_SemiStaticCmdsOut.OutputConstantData( params[info.m_nEnvmapContrast]->GetVecValue() );
				pContextData->m_SemiStaticCmdsOut.OutputConstantData( params[info.m_nEnvmapSaturation]->GetVecValue() );
				// [ 0, 0, 1-R(0), R(0) ]
				pContextData->m_SemiStaticCmdsOut.OutputConstantData4( 0., 0., 1.0 - flFresnel, flFresnel );
			}
			if ( IS_FLAG_SET( MATERIAL_VAR_SELFILLUM ) )
			{
				pContextData->m_SemiStaticCmdsOut.SetPixelShaderConstant( 7, params[info.m_nSelfIllumTint]->GetVecValue() );
			}

			// cubemap light scale mapping parms (c20)
			if ( ( envmap_variant == 2 ) || bEnvmapAnisotropy )
			{
				float envMapParams[4] = { 0, 0, 0, 0 };
				if ( bEnvmapAnisotropy )
				{
					envMapParams[0] = GetFloatParam( info.m_nEnvmapAnisotropyScale, params );
				}
				if ( envmap_variant == 2 )
				{
					envMapParams[1] = GetFloatParam( info.m_nEnvMapLightScale, params );
					float lightScaleMinMax[2] = { 0.0, 0.0 };
					params[info.m_nEnvMapLightScaleMinMax]->GetVecValue( lightScaleMinMax, 2 );
					envMapParams[2] = lightScaleMinMax[0];
					envMapParams[3] = lightScaleMinMax[1] + lightScaleMinMax[0];
				}
				pContextData->m_SemiStaticCmdsOut.SetPixelShaderConstant( 20, envMapParams );
			}

			// texture binds
			if ( hasBaseTexture )
			{
				pContextData->m_SemiStaticCmdsOut.BindTexture( pShader, SHADER_SAMPLER0, TEXTURE_BINDFLAGS_SRGBREAD, info.m_nBaseTexture, info.m_nBaseTextureFrame );
			}

			// always set the transform for detail textures since I'm assuming that you'll
			// always have a detailscale.
			if ( hasDetailTexture )
			{
				pContextData->m_SemiStaticCmdsOut.SetVertexShaderTextureScaledTransform( VERTEX_SHADER_SHADER_SPECIFIC_CONST_2, info.m_nBaseTextureTransform, info.m_nDetailScale );
			}

			if ( hasBaseTexture2 )
			{
				pContextData->m_SemiStaticCmdsOut.BindTexture( pShader, SHADER_SAMPLER7, TEXTURE_BINDFLAGS_SRGBREAD, info.m_nBaseTexture2, info.m_nBaseTextureFrame2 );
				pContextData->m_SemiStaticCmdsOut.SetPixelShaderConstant( 33, params[info.m_nLayerTint1]->GetVecValue() );
				pContextData->m_SemiStaticCmdsOut.SetPixelShaderConstant( 34, params[info.m_nLayerTint2]->GetVecValue() );
			}

			if ( nFancyBlendMode >= 2 )
			{
				float flBlendParams[ 4 ];
				flBlendParams[ 0 ] = GetFloatParam( info.m_nBlendSoftness, params, 0.5f );
				flBlendParams[ 1 ] = GetFloatParam( info.m_nLayerBorderStrength, params, 0.5f );
				flBlendParams[ 2 ] = -GetFloatParam( info.m_nLayerBorderOffset, params, 0.0f );
				flBlendParams[ 3 ] = GetFloatParam( info.m_nLayerBorderSoftness, params, 0.5f );
				pContextData->m_SemiStaticCmdsOut.SetPixelShaderConstant( 46, flBlendParams );
				pContextData->m_SemiStaticCmdsOut.SetPixelShaderConstantGammaToLinear( 47, info.m_nLayerBorderTint );

				flBlendParams[ 0 ] = GetIntParam( info.m_nLayerEdgePunchIn, params, 0 ) ? -1.0f : 1.0f;
				flBlendParams[ 1 ] = GetFloatParam( info.m_nLayerEdgeStrength, params, 0.5f );
				flBlendParams[ 2 ] = GetFloatParam( info.m_nLayerEdgeOffset, params, 0.0f );
				flBlendParams[ 3 ] = GetFloatParam( info.m_nLayerEdgeSoftness, params, 0.5f );
				pContextData->m_SemiStaticCmdsOut.SetPixelShaderConstant( 48, flBlendParams );
			}

			if ( hasDetailTexture )
			{
				TextureBindFlags_t nDetailBindFlags = SRGBReadMask( IsSRGBDetailTexture( GetIntParam( info.m_nDetailTextureCombineMode, params ) ) );
				pContextData->m_SemiStaticCmdsOut.BindTexture( pShader, SHADER_SAMPLER12, nDetailBindFlags, info.m_nDetail, info.m_nDetailFrame );
				if ( hasDetailTexture2 )
				{
					pContextData->m_SemiStaticCmdsOut.BindTexture( pShader, SHADER_SAMPLER9, nDetailBindFlags, info.m_nDetail2, info.m_nDetailFrame2 );
				}
			}

			if ( hasBump || hasNormalMapAlphaEnvmapMask )
			{
				if ( !g_pConfig->m_bFastNoBump )
				{
					pContextData->m_SemiStaticCmdsOut.BindTexture( pShader, SHADER_SAMPLER4, TEXTURE_BINDFLAGS_NONE, info.m_nBumpmap, info.m_nBumpFrame );
				}
				else
				{
					pContextData->m_SemiStaticCmdsOut.BindStandardTexture( SHADER_SAMPLER4, TEXTURE_BINDFLAGS_NONE, hasSSBump ? TEXTURE_SSBUMP_FLAT : TEXTURE_NORMALMAP_FLAT );
				}
			}
			if ( hasBump2 )
			{
				if ( !g_pConfig->m_bFastNoBump )
				{
					pContextData->m_SemiStaticCmdsOut.BindTexture( pShader, SHADER_SAMPLER5, TEXTURE_BINDFLAGS_NONE, info.m_nBumpmap2, info.m_nBumpFrame2 );
				}
				else
				{
					pContextData->m_SemiStaticCmdsOut.BindStandardTexture( SHADER_SAMPLER5, TEXTURE_BINDFLAGS_NONE, hasSSBump ? TEXTURE_NORMALMAP_FLAT : TEXTURE_SSBUMP_FLAT );
				}
			}

			if ( hasEnvmapMask )
			{
				pContextData->m_SemiStaticCmdsOut.BindTexture( pShader, SHADER_SAMPLER6, TEXTURE_BINDFLAGS_NONE, info.m_nEnvmapMask, info.m_nEnvmapMaskFrame );
				if ( hasEnvmapMask2 )
				{
					pContextData->m_SemiStaticCmdsOut.BindTexture( pShader, SHADER_SAMPLER10, TEXTURE_BINDFLAGS_NONE, info.m_nEnvmapMask2, info.m_nEnvmapMaskFrame2 );
				}
				else
				{
					pContextData->m_SemiStaticCmdsOut.BindTexture( pShader, SHADER_SAMPLER10, TEXTURE_BINDFLAGS_NONE, info.m_nEnvmapMask, info.m_nEnvmapMaskFrame );
				}
			}

			if ( bHasBlendModulateTexture )
			{
				pContextData->m_SemiStaticCmdsOut.BindTexture( pShader, SHADER_SAMPLER3, TEXTURE_BINDFLAGS_NONE, info.m_nBlendModulateTexture, -1 );
			}

			if ( ( hasBump || hasBump2 ) && bHasBlendModulateTexture )
			{
				// PUNT has no drop shadow parameters: all zero
				pContextData->m_SemiStaticCmdsOut.SetPixelShaderConstant4( 26, 0, 0, 0, 0 );
			}

			// handle mat_fullbright 2
			bool bLightingOnly = g_pConfig->nFullbright == 2 && !IS_FLAG_SET( MATERIAL_VAR_NO_DEBUG_OVERRIDE );
			if ( bLightingOnly )
			{
				pContextData->m_SemiStaticCmdsOut.BindStandardTexture( SHADER_SAMPLER0, TEXTURE_BINDFLAGS_SRGBREAD, hasSelfIllum ? TEXTURE_GREY_ALPHA_ZERO : TEXTURE_GREY );
				if ( hasBaseTexture2 )
				{
					pContextData->m_SemiStaticCmdsOut.BindStandardTexture( SHADER_SAMPLER7, TEXTURE_BINDFLAGS_SRGBREAD, TEXTURE_GREY );
				}
				if ( hasDetailTexture )
				{
					pContextData->m_SemiStaticCmdsOut.BindStandardTexture( SHADER_SAMPLER12, TEXTURE_BINDFLAGS_NONE, TEXTURE_GREY );
					if ( hasDetailTexture2 )
					{
						pContextData->m_SemiStaticCmdsOut.BindStandardTexture( SHADER_SAMPLER9, TEXTURE_BINDFLAGS_NONE, TEXTURE_GREY );
					}
				}

				// disable color modulation
				float color[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
				pContextData->m_SemiStaticCmdsOut.SetVertexShaderConstant( VERTEX_SHADER_MODULATION_COLOR, color );
			}

			// phong
			if ( hasPhong )
			{
				float phongExpAndBaseTintParams[4];
				phongExpAndBaseTintParams[0] = GetFloatParam( info.m_nPhongExp, params );
				phongExpAndBaseTintParams[1] = GetFloatParam( info.m_nPhongBaseTint, params );
				phongExpAndBaseTintParams[2] = GetFloatParam( info.m_nPhongExp2, params );
				phongExpAndBaseTintParams[3] = GetFloatParam( info.m_nPhongBaseTint2, params );
				pContextData->m_SemiStaticCmdsOut.SetPixelShaderConstant( 22, phongExpAndBaseTintParams );

				float phongMaskContrastAndBrightnessParams[4];
				float maskContrastBrightness[2] = { 0.0, 0.0 };
				params[info.m_nPhongMaskContrastBrightness]->GetVecValue( maskContrastBrightness, 2 );
				phongMaskContrastAndBrightnessParams[0] = maskContrastBrightness[0];
				phongMaskContrastAndBrightnessParams[1] = maskContrastBrightness[1];
				params[info.m_nPhongMaskContrastBrightness2]->GetVecValue( maskContrastBrightness, 2 );
				phongMaskContrastAndBrightnessParams[2] = maskContrastBrightness[0];
				phongMaskContrastAndBrightnessParams[3] = maskContrastBrightness[1];
				pContextData->m_SemiStaticCmdsOut.SetPixelShaderConstant( 23, phongMaskContrastAndBrightnessParams );

				float phongAmount[4], phongAmount2[4];
				params[info.m_nPhongAmount]->GetVecValue( phongAmount, 4 );
				params[info.m_nPhongAmount2]->GetVecValue( phongAmount2, 4 );
				if ( mat_phong_lightmappedgeneric.GetInt() == 2 )
				{
					// no diffuse: check the phong component alone
					phongAmount[3] = phongAmount2[3] = 0.0f;
				}
				else if ( mat_phong_lightmappedgeneric.GetInt() == 0 )
				{
					// no phong, default diffuse
					phongAmount[0] = phongAmount[1] = phongAmount[2] = 0.0f;
					phongAmount2[0] = phongAmount2[1] = phongAmount2[2] = 0.0f;
					phongAmount[3] = phongAmount2[3] = 1.0f;
				}
				pContextData->m_SemiStaticCmdsOut.SetPixelShaderConstant( 24, phongAmount );
				pContextData->m_SemiStaticCmdsOut.SetPixelShaderConstant( 25, phongAmount2 );
			}

			pContextData->m_SemiStaticCmdsOut.End();
		}
	}

	DYNAMIC_STATE
	{
		CCommandBufferBuilder< CFixedCommandStorageBuffer< 1000 > > DynamicCmdsOut;
		DynamicCmdsOut.Call( pContextData->m_pStaticCmds );
		DynamicCmdsOut.Call( pContextData->m_SemiStaticCmdsOut.Base() );

		bool hasEnvmap = params[info.m_nEnvmap]->IsTexture();
		if ( hasEnvmap )
		{
			DynamicCmdsOut.BindEnvCubemapTexture( pShader, SHADER_SAMPLER2, bHDR ? TEXTURE_BINDFLAGS_NONE : TEXTURE_BINDFLAGS_SRGBREAD, info.m_nEnvmap, info.m_nEnvmapFrame );

			float envmapInfo[4];
			GetEnvmapInfo( params, info, envmapInfo );
			DynamicCmdsOut.SetPixelShaderConstant( 13, envmapInfo );
		}

		int nFixedLightingMode = ShaderApiFast( pShaderAPI )->GetIntRenderingParameter( INT_RENDERPARM_ENABLE_FIXED_LIGHTING );
		if ( nFixedLightingMode == ENABLE_FIXED_LIGHTING_OUTPUTNORMAL_AND_DEPTH )
		{
			float vEyeDir[4];
			ShaderApiFast( pShaderAPI )->GetWorldSpaceCameraDirection( vEyeDir );
			float flFarZ = ShaderApiFast( pShaderAPI )->GetFarZ();
			vEyeDir[0] /= flFarZ;	// Divide by farZ for SSAO algorithm
			vEyeDir[1] /= flFarZ;
			vEyeDir[2] /= flFarZ;
			DynamicCmdsOut.SetVertexShaderConstant4( 12, vEyeDir[0], vEyeDir[1], vEyeDir[2], 1.0f );
		}

		MaterialFogMode_t fogType = ShaderApiFast( pShaderAPI )->GetSceneFogMode();

		DECLARE_DYNAMIC_VERTEX_SHADER( punt_lightmappedgeneric_vs30 );
		SET_DYNAMIC_VERTEX_SHADER_COMBO( LIGHTING_PREVIEW, nFixedLightingMode );
		SET_DYNAMIC_VERTEX_SHADER_CMD( DynamicCmdsOut, punt_lightmappedgeneric_vs30 );

		bool bWriteWaterFogToAlpha = pContextData->m_bFullyOpaque && ( fogType == MATERIAL_FOG_LINEAR_BELOW_FOG_Z );

		// only do ambient light when not using flashlight
		float vAmbientColor[4] = { mat_ambient_light_r.GetFloat(), mat_ambient_light_g.GetFloat(), mat_ambient_light_b.GetFloat(), 0.0f };
		if ( g_pConfig->nFullbright == 1 )
		{
			vAmbientColor[0] = vAmbientColor[1] = vAmbientColor[2] = 0.0f;
		}
		DynamicCmdsOut.SetPixelShaderConstant( 31, vAmbientColor, 1 );

		// Sun shadows (env_cascade_light): the cascades' depth atlas and state, as PUNT's draw sets them
		BOOL bCSMEnabled = pShaderAPI->IsCascadedShadowMapping() && !( g_pConfig->nFullbright == 1 ) && PuntSupportsCascadedShadowMapping();
		if ( bCSMEnabled )
		{
			ITexture *pDepthTextureAtlas = NULL;
			const CascadedShadowMappingState_t &cascadeState = pShaderAPI->GetCascadedShadowMappingState( &pDepthTextureAtlas, true );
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

		// Parallax-corrected cubemaps (map data of BSP 32/33 maps that the engine registers per cubemap):
		// b2..b5 one per type, c45 origin + radius, c46/s13 planar and mesh data, c47..c49 box (as PUNT's
		// shaderapi sets them). The editor keeps env_cubemap and gets no correction. Alternate layer blending
		// keeps its parameters in c46..c48 (PUNT's HLSL shares them), so those materials get none either.
		bool bAltLayerBlending = ( info.m_nBlendModulateTexture != -1 ) && params[info.m_nBlendModulateTexture]->IsTexture() &&
			GetIntParam( info.m_nAltLayerBlending, params, 0 );
		if ( hasEnvmap && !bAltLayerBlending && !pShader->CanUseEditorMaterials() )
		{
			const CubemapParallaxDetail_t *pDetail = g_pMaterialSystem->GetCubemapParallaxDetail( params[info.m_nEnvmap]->GetTextureValue() );
			int nType = pDetail ? GetCubemapParallaxType( pDetail ) : CUBEMAP_PARALLAX_NONE;
			if ( nType != CUBEMAP_PARALLAX_NONE )
			{
				BOOL bTypes[ PUNT_PSREG_PARALLAX_BOOL_COUNT ] = { FALSE };
				bTypes[ nType - 1 ] = TRUE;
				pShaderAPI->SetBooleanPixelShaderConstant( PUNT_PSREG_PARALLAX_BOOL_FIRST, bTypes, PUNT_PSREG_PARALLAX_BOOL_COUNT );

				float vOriginRadius[4] = { pDetail->m_vOrigin.x, pDetail->m_vOrigin.y, pDetail->m_vOrigin.z, pDetail->m_flRadius };
				DynamicCmdsOut.SetPixelShaderConstant( PUNT_PSREG_PARALLAX_ORIGIN, vOriginRadius );
				if ( nType == CUBEMAP_PARALLAX_BOX )
				{
					DynamicCmdsOut.SetPixelShaderConstant( PUNT_PSREG_PARALLAX_BOX, pDetail->m_flBox, 3 );
				}
				else if ( nType >= CUBEMAP_PARALLAX_PLANAR )
				{
					ITexture *pData = pDetail->m_pDataTexture;
					float flElements = ( nType == CUBEMAP_PARALLAX_PLANAR ) ? pDetail->m_nDataCount / 4.0f : pDetail->m_nDataCount / 3.0f;
					float vDataInfo[4] = { 1.0f / pData->GetActualWidth(), 1.0f / pData->GetActualHeight(), ( float )pDetail->m_nIndex, flElements };
					DynamicCmdsOut.SetPixelShaderConstant( PUNT_PSREG_PARALLAX_DATA_INFO, vDataInfo );
					DynamicCmdsOut.BindTexture( pShader, SHADER_SAMPLER13, TEXTURE_BINDFLAGS_NONE, pData, 0 );
				}
			}
		}

		DECLARE_DYNAMIC_PIXEL_SHADER( punt_lightmappedgeneric_ps30 );
		SET_DYNAMIC_PIXEL_SHADER_COMBO( WRITE_WATER_FOG_TO_DEST_ALPHA, bWriteWaterFogToAlpha );
		SET_DYNAMIC_PIXEL_SHADER_COMBO( WRITE_DEPTH_TO_DESTALPHA, 0 );
		SET_DYNAMIC_PIXEL_SHADER_COMBO( LIGHTING_PREVIEW, nFixedLightingMode );
		SET_DYNAMIC_PIXEL_SHADER_COMBO( CSM_CAUSTICS, bCSMEnabled && r_csm_caustics.GetBool() );
		SET_DYNAMIC_PIXEL_SHADER_CMD( DynamicCmdsOut, punt_lightmappedgeneric_ps30 );

		DynamicCmdsOut.End();
		ShaderApiFast( pShaderAPI )->ExecuteCommandBuffer( DynamicCmdsOut.Base() );
	}
	pShader->Draw();

	if ( IsPC() && ( IS_FLAG_SET( MATERIAL_VAR_ALPHATEST ) != 0 ) && pContextData->m_bFullyOpaqueWithoutAlphaTest )
	{
		//Alpha testing makes it so we can't write to dest alpha
		//Writing to depth makes it so later polygons can't write to dest alpha either
		//This leads to situations with garbage in dest alpha.

		//Fix it now by converting depth to dest alpha for any pixels that just wrote.
		pShader->DrawEqualDepthToDestAlpha();
	}
}
