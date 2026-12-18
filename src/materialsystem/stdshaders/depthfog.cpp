#include "basevsshader.h"
#include "renderparm.h"
#include "mathlib/vmatrix.h"
#include "tier0/icommandline.h"
#include "punt_depthfog_vs30.inc"
#include "punt_depthfog_ps30.inc"

#include "tier0/memdbgon.h"

BEGIN_VS_SHADER( DepthFog, "Planar depth fog" )
	BEGIN_SHADER_PARAMS
		SHADER_PARAM( FOGGRADIENT, SHADER_PARAM_TYPE_TEXTURE, "", "Fog gradient" )
		SHADER_PARAM( FOGNEAR, SHADER_PARAM_TYPE_FLOAT, "0", "Near distance from fog plane" )
		SHADER_PARAM( FOGFAR, SHADER_PARAM_TYPE_FLOAT, "100", "Far distance from fog plane" )
		SHADER_PARAM( FOGNEARALPHA, SHADER_PARAM_TYPE_FLOAT, "0", "Near opacity" )
		SHADER_PARAM( FOGFARALPHA, SHADER_PARAM_TYPE_FLOAT, "1", "Far opacity" )
		SHADER_PARAM( FOGCOSERP, SHADER_PARAM_TYPE_BOOL, "0", "Cosine interpolation" )
		SHADER_PARAM( FOGNOISE, SHADER_PARAM_TYPE_BOOL, "0", "Enable procedural noise" )
		SHADER_PARAM( FOGNOISESCALE, SHADER_PARAM_TYPE_FLOAT, "1", "Noise scale" )
		SHADER_PARAM( FOGSCROLLRATE, SHADER_PARAM_TYPE_VEC3, "[1 1 1]", "Noise scroll rate" )
		SHADER_PARAM( FOGNOISEINTENSITY, SHADER_PARAM_TYPE_FLOAT, "1", "Noise intensity" )
		SHADER_PARAM( FOGNOISEDEPTH, SHADER_PARAM_TYPE_FLOAT, "100", "Noise depth" )
		SHADER_PARAM( SHOULDOVERRIDEFOGPLANENORMAL, SHADER_PARAM_TYPE_BOOL, "0", "Override plane normal" )
		SHADER_PARAM( FOGPLANENORMALOVERRIDE, SHADER_PARAM_TYPE_VEC3, "[0 0 0]", "World plane normal" )
		SHADER_PARAM( SHOULDOVERRIDEFOGPLANEPOSITION, SHADER_PARAM_TYPE_BOOL, "0", "Override plane position" )
		SHADER_PARAM( FOGPLANEPOSITIONOVERRIDE, SHADER_PARAM_TYPE_VEC3, "[0 0 0]", "World plane position" )
		SHADER_PARAM( NATIVEDEPTH, SHADER_PARAM_TYPE_TEXTURE, "_rt_FullFrameDepthNative", "Device depth" )
	END_SHADER_PARAMS

	SHADER_INIT_PARAMS()
	{
		SET_PARAM_STRING_IF_NOT_DEFINED( NATIVEDEPTH, "_rt_FullFrameDepthNative" );
		SET_PARAM_FLOAT_IF_NOT_DEFINED( FOGNEAR, 0.0f );
		SET_PARAM_FLOAT_IF_NOT_DEFINED( FOGFAR, 100.0f );
		SET_PARAM_FLOAT_IF_NOT_DEFINED( FOGNEARALPHA, 0.0f );
		SET_PARAM_FLOAT_IF_NOT_DEFINED( FOGFARALPHA, 1.0f );
		SET_PARAM_INT_IF_NOT_DEFINED( FOGCOSERP, 0 );
		SET_PARAM_INT_IF_NOT_DEFINED( FOGNOISE, 0 );
		SET_PARAM_FLOAT_IF_NOT_DEFINED( FOGNOISESCALE, 1.0f );
		SET_PARAM_FLOAT_IF_NOT_DEFINED( FOGNOISEINTENSITY, 1.0f );
		SET_PARAM_FLOAT_IF_NOT_DEFINED( FOGNOISEDEPTH, 100.0f );
		SET_PARAM_INT_IF_NOT_DEFINED( SHOULDOVERRIDEFOGPLANENORMAL, 0 );
		SET_PARAM_INT_IF_NOT_DEFINED( SHOULDOVERRIDEFOGPLANEPOSITION, 0 );
		if ( !params[FOGSCROLLRATE]->IsDefined() )
			params[FOGSCROLLRATE]->SetVecValue( 1, 1, 1 );
		if ( !params[FOGPLANENORMALOVERRIDE]->IsDefined() )
			params[FOGPLANENORMALOVERRIDE]->SetVecValue( 0, 0, 0 );
		if ( !params[FOGPLANEPOSITIONOVERRIDE]->IsDefined() )
			params[FOGPLANEPOSITIONOVERRIDE]->SetVecValue( 0, 0, 0 );
		SET_FLAGS2( MATERIAL_VAR2_NEEDS_NATIVE_DEPTH );
		SET_FLAGS( MATERIAL_VAR_TRANSLUCENT );
		SET_FLAGS( MATERIAL_VAR_NO_DEBUG_OVERRIDE );
		SET_FLAGS2( MATERIAL_VAR2_SUPPORTS_HW_SKINNING );
		if ( IS_FLAG_SET( MATERIAL_VAR_MODEL ) )
			SET_FLAGS2( MATERIAL_VAR2_NEEDS_TANGENT_SPACES );
	}

	SHADER_FALLBACK
	{
		return 0;
	}

	SHADER_INIT
	{
		if ( g_pHardwareConfig->SupportsResolveDepth() )
			LoadTexture( NATIVEDEPTH );
		if ( params[FOGGRADIENT]->IsDefined() && params[FOGGRADIENT]->GetStringValue()[0] )
			LoadTexture( FOGGRADIENT );
		if ( CommandLine()->CheckParm( "-depthfog_trace" ) )
			Msg( "DepthFogInit: native=%d texture=%d flags=0x%x\n", g_pHardwareConfig->SupportsResolveDepth(), params[NATIVEDEPTH]->IsTexture(), params[FLAGS]->GetIntValue() );
	}

	SHADER_DRAW
	{
		const bool model = IS_FLAG_SET( MATERIAL_VAR_MODEL );
		const bool gradient = params[FOGGRADIENT]->IsTexture();
		SHADOW_STATE
		{
			pShaderShadow->EnableDepthWrites( false );
			pShaderShadow->EnableAlphaWrites( false );
			pShaderShadow->EnableBlending( true );
			pShaderShadow->BlendFunc( SHADER_BLEND_SRC_ALPHA, SHADER_BLEND_ONE_MINUS_SRC_ALPHA );
			pShaderShadow->EnableSRGBWrite( true );
			pShaderShadow->EnableTexture( SHADER_SAMPLER1, true );
			pShaderShadow->EnableTexture( SHADER_SAMPLER2, gradient );
			pShaderShadow->VertexShaderVertexFormat( VERTEX_POSITION | VERTEX_NORMAL | VERTEX_FORMAT_COMPRESSED,
				1, NULL, model ? 4 : 0 );
			DECLARE_STATIC_VERTEX_SHADER( punt_depthfog_vs30 );
			SET_STATIC_VERTEX_SHADER_COMBO( MODEL, model );
			SET_STATIC_VERTEX_SHADER( punt_depthfog_vs30 );
			DECLARE_STATIC_PIXEL_SHADER( punt_depthfog_ps30 );
			SET_STATIC_PIXEL_SHADER_COMBO( FOG_GRADIENT, gradient );
			SET_STATIC_PIXEL_SHADER_COMBO( FOG_NOISE, params[FOGNOISE]->GetIntValue() != 0 );
			SET_STATIC_PIXEL_SHADER_COMBO( FOG_COSERP, params[FOGCOSERP]->GetIntValue() != 0 );
			SET_STATIC_PIXEL_SHADER_COMBO( OVERRIDE_POSITION, params[SHOULDOVERRIDEFOGPLANEPOSITION]->GetIntValue() != 0 );
			SET_STATIC_PIXEL_SHADER_COMBO( OVERRIDE_NORMAL, params[SHOULDOVERRIDEFOGPLANENORMAL]->GetIntValue() != 0 );
			SET_STATIC_PIXEL_SHADER_COMBO( FXAA, 0 );
			SET_STATIC_PIXEL_SHADER( punt_depthfog_ps30 );
		}
		DYNAMIC_STATE
		{
			if ( CommandLine()->CheckParm( "-depthfog_trace" ) )
			{
				static int previous = -1;
				int state = ( g_pHardwareConfig->SupportsResolveDepth() ? 1 : 0 ) |
					( g_pHardwareConfig->SupportsPixelShaders_3_0() ? 2 : 0 ) |
					( pShaderAPI->GetIntRenderingParameter( INT_RENDERPARM_NATIVE_DEPTH_VALID ) ? 4 : 0 ) |
					( params[NATIVEDEPTH]->IsTexture() ? 8 : 0 );
				if ( state != previous )
					Msg( "DepthFogDraw: state=0x%x\n", state );
				previous = state;
			}
			if ( !g_pHardwareConfig->SupportsResolveDepth() || !g_pHardwareConfig->SupportsPixelShaders_3_0() ||
				!pShaderAPI->GetIntRenderingParameter( INT_RENDERPARM_NATIVE_DEPTH_VALID ) || !params[NATIVEDEPTH]->IsTexture() )
			{
				Draw( false );
				return;
			}
			VMatrix view, projection, inverse, constants;
			pShaderAPI->GetMatrix( MATERIAL_VIEW, view.Base() );
			pShaderAPI->GetActualProjectionMatrix( projection.Base() );
			if ( !MatrixInverseGeneral( view * projection, inverse ) )
			{
				Draw( false );
				return;
			}
			MatrixTranspose( inverse, constants );
			pShaderAPI->SetPixelShaderConstant( 21, constants.Base(), 4 );
			float fogColor[4] = { 1, 1, 1, 1 };
			params[COLOR]->GetVecValue( fogColor, MIN( params[COLOR]->VectorSize(), 4 ) );
			fogColor[3] *= params[ALPHA]->GetFloatValue();
			pShaderAPI->SetPixelShaderConstant( 25, fogColor );
			BindTexture( SHADER_SAMPLER1, TEXTURE_BINDFLAGS_NONE, NATIVEDEPTH );
			if ( gradient )
				BindTexture( SHADER_SAMPLER2, TEXTURE_BINDFLAGS_NONE, FOGGRADIENT );
			float eye[4] = { 0, 0, 0, 0 }, direction[4] = { 0, 0, 0, 0 };
			pShaderAPI->GetWorldSpaceCameraPosition( eye );
			pShaderAPI->GetWorldSpaceCameraDirection( direction );
			pShaderAPI->SetPixelShaderConstant( 19, eye );
			pShaderAPI->SetPixelShaderConstant( 20, direction );
			float position[4] = { 0, 0, 0, 0 }, normal[4] = { 0, 0, 0, 0 };
			params[FOGPLANEPOSITIONOVERRIDE]->GetVecValue( position, 3 );
			params[FOGPLANENORMALOVERRIDE]->GetVecValue( normal, 3 );
			pShaderAPI->SetPixelShaderConstant( 26, position );
			pShaderAPI->SetPixelShaderConstant( 27, normal );
			const float nearDistance = params[FOGNEAR]->GetFloatValue();
			const float farDistance = MAX( params[FOGFAR]->GetFloatValue(), nearDistance + 0.001f );
			float fog[4] = { nearDistance, farDistance, 0, (float)pShaderAPI->CurrentTime() };
			pShaderAPI->SetPixelShaderConstant( 28, fog );
			int width, height;
			pShaderAPI->GetBackBufferDimensions( width, height );
			float screen[4] = { (float)width, (float)height, params[FOGNEARALPHA]->GetFloatValue(), params[FOGFARALPHA]->GetFloatValue() };
			pShaderAPI->SetPixelShaderConstant( 29, screen );
			float noise[4] = { 0, 0, 0, MAX( params[FOGNOISESCALE]->GetFloatValue(), 0.001f ) };
			params[FOGSCROLLRATE]->GetVecValue( noise, 3 );
			pShaderAPI->SetPixelShaderConstant( 50, noise );
			float noiseDepth[4] = { params[FOGNOISEINTENSITY]->GetFloatValue(), params[FOGNOISEDEPTH]->GetFloatValue(), 0, 0 };
			pShaderAPI->SetPixelShaderConstant( 51, noiseDepth );
			DECLARE_DYNAMIC_VERTEX_SHADER( punt_depthfog_vs30 );
			SET_DYNAMIC_VERTEX_SHADER_COMBO( COMPRESSED_VERTS, (int)vertexCompression );
			SET_DYNAMIC_VERTEX_SHADER_COMBO( SKINNING, pShaderAPI->GetCurrentNumBones() > 0 );
			SET_DYNAMIC_VERTEX_SHADER( punt_depthfog_vs30 );
			DECLARE_DYNAMIC_PIXEL_SHADER( punt_depthfog_ps30 );
			SET_DYNAMIC_PIXEL_SHADER( punt_depthfog_ps30 );
		}
		Draw();
	}
END_SHADER
