//========= Copyright Valve Corporation, All rights reserved. ============//
//
// Shader model 3 LightmappedGeneric for every game: the 2023 PUNT version (reconstructed from PUNT's
// stdshader_dx9.dll on top of the CS:GO helper it derives from), running PUNT's HLSL from the shader
// shards. lightmappedgeneric_dx9.cpp uses it whenever the hardware has ps_3_0 (mat_lightmappedgeneric_legacy 0)
// and keeps the Portal 2 helper for older hardware and for the paint pass.
// Field order is PUNT's LightmappedGeneric_DX9_Vars_t (paint and drop shadow fields unused).
//
//=====================================================================================//

#ifndef LIGHTMAPPEDGENERIC_SM3_HELPER_H
#define LIGHTMAPPEDGENERIC_SM3_HELPER_H

#ifdef _WIN32
#pragma once
#endif

#include <string.h>
#include "basevsshader.h"
#include "shaderlib/commandbuilder.h"

struct LightmappedGenericSM3_Vars_t
{
	LightmappedGenericSM3_Vars_t() { memset( this, 0xFF, sizeof( LightmappedGenericSM3_Vars_t ) ); }

	int m_nBaseTexture;
	int m_nBaseTextureFrame;
	int m_nBaseTextureTransform;
	int m_nSelfIllumTint;

	int m_nDetail;
	int m_nDetailFrame;
	int m_nDetailScale;
	int m_nDetailTextureCombineMode;
	int m_nDetailTextureBlendFactor;
	int m_nDetailTint;

	int m_nDetail2;
	int m_nDetailFrame2;
	int m_nDetailScale2;
	int m_nDetailTextureBlendFactor2;
	int m_nDetailTint2;

	int m_nEnvmap;
	int m_nEnvmapFrame;
	int m_nEnvmapMask;
	int m_nEnvmapMaskFrame;
	int m_nEnvmapMaskTransform;
	int m_nEnvmapTint;
	int m_nEnvmapAnisotropy;
	int m_nEnvmapAnisotropyScale;
	int m_nEnvmapAnisotropyBumpAlphaMask;
	int m_nEnvmapContrast;
	int m_nEnvmapSaturation;
	int m_nEnvmapBlurLevel;
	int m_nNoEnvmapMip;

	int m_nBumpmap;
	int m_nBumpFrame;
	int m_nBumpTransform;
	int m_nBumpmap2;
	int m_nBumpFrame2;
	int m_nBumpTransform2;
	int m_nFresnelReflection;
	int m_nNoDiffuseBumpLighting;
	int m_nBaseTexture2;
	int m_nBaseTextureFrame2;
	int m_nBaseTextureTransform2;
	int m_nFlashlightTexture;
	int m_nFlashlightTextureFrame;
	int m_nBlendModulateTexture;
	int m_nSelfShadowedBumpFlag;
	int m_nForceBumpEnable;
	int m_nSeamlessMappingScale;
	int m_nAlphaTestReference;
	int m_nAddBumpMaps;
	int m_nBumpDetailScale1;
	int m_nBumpDetailScale2;
	int m_nShaderSrgbRead360;
	int m_nEnvMapLightScale;
	int m_nEnvMapLightScaleMinMax;

	int m_nUnusedPaint[4];

	int m_nPhong;
	int m_nPhongExp;
	int m_nPhongExp2;
	int m_nPhongBaseTint;
	int m_nPhongBaseTint2;
	int m_nPhongMaskContrastBrightness;
	int m_nPhongMaskContrastBrightness2;
	int m_nPhongAmount;
	int m_nPhongAmount2;

	int m_nUnusedDropShadow[4];

	int m_nLayerTint1;
	int m_nLayerTint2;
	int m_nBlendModulateTransform;
	int m_nEnvmapMask2;
	int m_nEnvmapMaskFrame2;
	int m_nEnvmapMaskTransform2;

	int m_nAltLayerBlending;
	int m_nBlendSoftness;
	int m_nLayerBorderStrength;
	int m_nLayerBorderOffset;
	int m_nLayerBorderSoftness;
	int m_nLayerBorderTint;
	int m_nLayerEdgePunchIn;
	int m_nLayerEdgeStrength;
	int m_nLayerEdgeOffset;
	int m_nLayerEdgeSoftness;
	int m_nLayerEdgeNormal;

	int m_nBlendTintByBaseAlpha;
	int m_nCubemapParallaxFadeout;
	int m_nEnvmapTint2;
};

class CLightmappedGenericSM3_Context : public CBasePerMaterialContextData
{
public:
	uint8 *m_pStaticCmds;
	CCommandBufferBuilder< CFixedCommandStorageBuffer< 960 > > m_SemiStaticCmdsOut;

	bool m_bFullyOpaque;
	bool m_bFullyOpaqueWithoutAlphaTest;

	void ResetStaticCmds( void )
	{
		if ( m_pStaticCmds )
		{
			delete[] m_pStaticCmds;
			m_pStaticCmds = NULL;
		}
	}

	CLightmappedGenericSM3_Context( void )
	{
		m_pStaticCmds = NULL;
		m_bFullyOpaque = m_bFullyOpaqueWithoutAlphaTest = false;
	}

	~CLightmappedGenericSM3_Context( void )
	{
		ResetStaticCmds();
	}
};

void InitParamsLightmappedGenericSM3( CBaseVSShader *pShader, IMaterialVar** params, const char *pMaterialName, LightmappedGenericSM3_Vars_t &info );
void InitLightmappedGenericSM3( CBaseVSShader *pShader, IMaterialVar** params, LightmappedGenericSM3_Vars_t &info );
void DrawLightmappedGenericSM3( CBaseVSShader *pShader, IMaterialVar** params, IShaderDynamicAPI *pShaderAPI, IShaderShadow* pShaderShadow,
							 LightmappedGenericSM3_Vars_t &info, CBasePerMaterialContextData **pContextDataPtr );

// State PUNT's shaderapi keeps for its pixel shaders that this engine does not have yet:
// cascaded shadows off (b0), no parallax cubemap correction (b2..b5) and no punctual lights (c90..c125).
void SetSM3EngineStateDefaults( IShaderDynamicAPI *pShaderAPI, bool bCascadedShadows = false );

// The parallax correction type a shader uses for a cubemap (CubemapParallaxType_t), after the
// mat_cubemap_parallax quality cap.
int GetCubemapParallaxType( const CubemapParallaxDetail_t *pDetail );

#endif // LIGHTMAPPEDGENERIC_SM3_HELPER_H
