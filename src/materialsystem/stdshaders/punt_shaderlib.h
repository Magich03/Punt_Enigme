//========= Copyright Valve Corporation, All rights reserved. ============//
//
// Helpers the generated PUNT combo headers (fxctmp9/punt_*.inc) and the PUNT shaders use in
// place of hardware config queries PUNT's shaderapi has and Portal 2's does not.
//
//=====================================================================================//

#ifndef PUNT_SHADERLIB_H
#define PUNT_SHADERLIB_H

#ifdef _WIN32
#pragma once
#endif

#include "tier1/convar.h"

// PUNT: g_pHardwareConfig->SupportsCascadedShadowMapping(). Cascaded shadow maps (env_cascade_light)
// need depth textures and shader model 3. The shaders still skip them (b0) while the map has none.
inline bool PuntSupportsCascadedShadowMapping()
{
	// cl_csm_enabled 0 at material load (mat_reloadallmaterials) also leaves the shadow code out of the shaders
	ConVarRef cl_csm_enabled( "cl_csm_enabled" );
	if ( cl_csm_enabled.IsValid() && !cl_csm_enabled.GetBool() )
		return false;
	return g_pHardwareConfig->SupportsPixelShaders_3_0() && g_pHardwareConfig->SupportsShadowDepthTextures();
}

// PUNT: g_pHardwareConfig->GetCSMShaderMode( materials->GetCurrentConfigForVideoCard().GetCSMQualityMode() ):
// CSM_MODE 0 = very low/low, 1 = medium, 2 = high (3 = ATI fetch4, not used). The quality is the client's
// csm_quality_level (0..3, as CS:GO); read when a material's shader state is built.
inline int PuntCSMShaderMode()
{
	ConVarRef csm_quality_level( "csm_quality_level" );
	int nQuality = csm_quality_level.IsValid() ? csm_quality_level.GetInt() : 3;
	return ( nQuality <= 1 ) ? 0 : ( ( nQuality == 2 ) ? 1 : 2 );
}

// PUNT pixel shaders keep these registers for engine-wide state that PUNT's shaderapi sets
// and Portal 2's does not (see the PUNT HLSL):
enum PuntShaderRegisters_t
{
	PUNT_PSREG_CSM_BOOL = 0,				// b0: cascaded shadow mapping enabled
	PUNT_PSREG_CSM_STATE = 64,				// c64..c89: CascadedShadowMappingState_t from m_vLightColor on
	PUNT_PSREG_TIME = 50,					// c50: time (CSM water caustics)
	PUNT_PSREG_PARALLAX_BOOL_FIRST = 2,		// b2..b5: parallax cubemap correction sphere/box/planar/mesh
	PUNT_PSREG_PARALLAX_BOOL_COUNT = 4,
	PUNT_PSREG_PARALLAX_ORIGIN = 45,		// c45: cubemap origin, radius
	PUNT_PSREG_PARALLAX_DATA_INFO = 46,		// c46: 1 / data width, 1 / data height, data row, element count
	PUNT_PSREG_PARALLAX_BOX = 47,			// c47..c49: box, world space -> unit cube
	PUNT_PSREG_PUNCTUAL_LIGHTS = 90,		// c90..c125: 6 punctual lights, 6 registers each
	PUNT_PSREG_PUNCTUAL_LIGHTS_COUNT = 36,
};

#endif // PUNT_SHADERLIB_H
