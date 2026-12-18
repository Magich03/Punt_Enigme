//===================== Copyright (c) Valve Corporation. All Rights Reserved. ======================

// Turning off 32bit lightmaps on Portal 2 to save shader perf. --Thorsten
//#define USE_32BIT_LIGHTMAPS_ON_360 //uncomment to use 32bit lightmaps, be sure to keep this in sync with the same #define in materialsystem/cmatlightmaps.cpp

// NOTE: This has to be before inclusion of common_multiblend_fxc.h to get the vertex format right!
#if ( DETAIL_BLEND_MODE == 12 )
	#define DETAILTEXTURE 0
#else
	#define DETAILTEXTURE 1
#endif

//
// - This is the fog header to include for pixel shaders if the shader does support pixel-shader-blended vertex fog.
//



#if ( PIXELFOGTYPE == 1 )
	// No matter what shader model we are, we do pixel fog for water and don't use fixed function hardware fog blending.
	#undef DOPIXELFOG
	#define DOPIXELFOG 1
#endif

#if defined( SHADER_MODEL_PS_2_0 ) && ( PIXELFOGTYPE == 0 )
	#define HARDWAREFOGBLEND 1
#else
	#define HARDWAREFOGBLEND 0
#endif

// FIXME!  Will need to revisit this once we are doing water/height fog again.  Needs to be pixel for in the water case.
//========== Copyright (c) Valve Corporation, All rights reserved. ==========//
//
// Purpose: Common pixel shader code
//
// $NoKeywords: $
//
//===========================================================================//

#ifndef COMMON_PS_FXC_H_
#define COMMON_PS_FXC_H_

//========== Copyright (c) Valve Corporation, All rights reserved. ==========//
//
// Purpose: 
//
// $NoKeywords: $
//
// Dummy build counter (used to force all shaders to be rebuilt): 33
//
//===========================================================================//
#ifndef COMMON_FXC_H_
#define COMMON_FXC_H_

#if defined( _PS3 ) || defined( _X360 )
#	define _GAMECONSOLE 1
#endif

//========== Copyright (c) Valve Corporation, All rights reserved. ==========//
//
// Purpose: Common shader compiler pragmas
//
// $NoKeywords: $
//
//===========================================================================//
#ifndef COMMON_PRAGMAS_H_
#define COMMON_PRAGMAS_H_

//
// Validated shader models:
//
// SHADER_MODEL_VS_1_1
// SHADER_MODEL_VS_2_0
// SHADER_MODEL_VS_3_0
//
// SHADER_MODEL_PS_1_1
// SHADER_MODEL_PS_1_4
// SHADER_MODEL_PS_2_0
// SHADER_MODEL_PS_2_B
// SHADER_MODEL_PS_3_0
//
//
//
// Platforms:
//
//  PC
// _X360
//

// Special pragmas silencing common warnings
#pragma warning ( disable : 3557 ) // warning X3557: Loop only executes for N iteration(s), forcing loop to unroll
#pragma warning ( disable : 3595 ) // warning X3595: Microcode Compiler possible performance issue: pixel shader input semantic ___ is unused
#pragma warning ( disable : 3596 ) // warning X3596: Microcode Compiler possible performance issue: pixel shader input semantic ___ is unused
#pragma warning ( disable : 4702 ) // warning X4702: complement opportunity missed because input result WAS clamped from 0 to 1

#endif //#ifndef COMMON_PRAGMAS_H_
// ==================================================
// Copyright LunchHouse Software, 2021
// Purpose: Common constants used within HLSL
// Note: FOR C++ flavor, see common_consts.h
// ==================================================

#ifndef COMMON_CONSTS_FXH
#define COMMON_CONSTS_FXH

#define PSHADER_VECT_SCALE 1.0
#define VSHADER_VECT_SCALE 1.0

// GR - HDR luminance maps to 0..n range
// IMPORTANT: Keep the same value as in materialsystem_global.h
// HDRFIXME: Make this a pixel shader constant?
#define MAX_HDR_OVERBRIGHT 16.0f

#define LINEAR_FOG_COLOR 29
#define TONE_MAPPING_SCALE_PSH_CONSTANT 30

#define DEPTH_FEATHER_PROJ_TO_VIEW_Z 	13
#define DEPTH_FEATHER_PROJ_TO_VIEW_W 	14
#define DEPTH_FEATHER_VIEWPORT_MAD 		15

#endif // COMMON_CONSTS_FXH

#if defined( NV3X ) || defined( _PS3 )
#	define HALF half
#	define HALF2 half2
#	define HALF3 half3
#	define HALF4 half4
#	define HALF3x3 half3x3
#	define HALF3x4 half3x4
#	define HALF4x3 half4x3
#	define HALF_CONSTANT( _constant )	((HALF)_constant)
#else
#	define HALF float
#	define HALF2 float2
#	define HALF3 float3
#	define HALF4 float4
#	define HALF3x3 float3x3
#	define HALF3x4 float3x4
#	define HALF4x3 float4x3
#	define HALF_CONSTANT( _constant )	_constant
#   define h4tex2D tex2D
#   define h3tex2D tex2D
#   define h3texCUBE texCUBE
#   define h4texCUBE texCUBE
#endif

#define FP16_MAX	65504.0f

// This is where all common code for both vertex and pixel shaders.
#define OO_SQRT_3 0.57735025882720947f
static const HALF3 bumpBasis[3] = {
	HALF3( 0.81649661064147949f, 0.0f, OO_SQRT_3 ),
	HALF3(  -0.40824833512306213f, 0.70710676908493042f, OO_SQRT_3 ),
	HALF3(  -0.40824821591377258f, -0.7071068286895752f, OO_SQRT_3 )
};
static const HALF3 bumpBasisTranspose[3] = {
	HALF3( 0.81649661064147949f, -0.40824833512306213f, -0.40824833512306213f ),
	HALF3(  0.0f, 0.70710676908493042f, -0.7071068286895752f ),
	HALF3(  OO_SQRT_3, OO_SQRT_3, OO_SQRT_3 )
};

#if defined( _X360 )
#define REVERSE_DEPTH_ON_X360 //uncomment to use D3DFMT_D24FS8 with an inverted depth viewport for better performance. Keep this in sync with the same named #define in public/shaderapi/shareddefs.h
//Note that the reversal happens in the viewport. So ONLY reading back from a depth texture should be affected. Projected math is unaffected.
#endif

bool IsX360( void )
{
	#if defined( _X360 )
		return true;
	#else
		return false;
	#endif
}

bool IsSonyPS3( void )
{
#if defined( _PS3 )
	return true;
#else
	return false;
#endif
}

bool IsGameConsole( void )
{
#if defined( _GAMECONSOLE )
	return true;
#else
	return false;
#endif
}

#if defined( _PS3 )
#define hlsl_float4x3_element( MATRIX,ROW4,COL3 ) ((MATRIX)[COL3][ROW4])
#define hlsl_float4x3 float3x4
#else
#define hlsl_float4x3_element( MATRIX,ROW4,COL3 ) ((MATRIX)[ROW4][COL3])
#define hlsl_float4x3 float4x3
#endif



float3 CalcReflectionVectorNormalized( float3 normal, float3 eyeVector )
{
	// FIXME: might be better of normalizing with a normalizing cube map and
	// get rid of the dot( normal, normal )
	// compute reflection vector r = 2 * ((n dot v)/(n dot n)) n - v
	return 2.0 * ( dot( normal, eyeVector ) / dot( normal, normal ) ) * normal - eyeVector;
}

float3 CalcReflectionVectorUnnormalized( float3 normal, float3 eyeVector )
{
	// FIXME: might be better of normalizing with a normalizing cube map and
	// get rid of the dot( normal, normal )
	// compute reflection vector r = 2 * ((n dot v)/(n dot n)) n - v
	//  multiply all values through by N.N.  uniformly scaling reflection vector won't affect result
	//  since it is used in a cubemap lookup
	return (2.0*(dot( normal, eyeVector ))*normal) - (dot( normal, normal )*eyeVector);
}

float3 HuePreservingColorClamp( float3 c )
{
	// Get the max of all of the color components and a specified maximum amount
	float maximum = max( max( c.x, c.y ), max( c.z, 1.0f ) );

	return (c / maximum);
}

float3 HuePreservingColorClamp( float3 c, float maxVal )
{
	// Get the max of all of the color components and a specified maximum amount
	float maximum = max( max( c.x, c.y ), max( c.z, maxVal ) );
	return (c * ( maxVal / maximum ) );
}

#if (AA_CLAMP==1)
float2 ComputeLightmapCoordinates( float4 Lightmap1and2Coord, float2 Lightmap3Coord ) 
{
    float2 result = saturate(Lightmap1and2Coord.xy) * Lightmap1and2Coord.wz * 0.99;
    result += Lightmap3Coord;
    return result;
}


void ComputeBumpedLightmapCoordinates( float4 Lightmap1and2Coord, float2 Lightmap3Coord,
									  out float2 bumpCoord1,
									  out float2 bumpCoord2,
									  out float2 bumpCoord3 ) 
{
    float2 result = saturate(Lightmap1and2Coord.xy) * Lightmap1and2Coord.wz * 0.99;
    result += Lightmap3Coord;
    bumpCoord1 = result + float2(Lightmap1and2Coord.z, 0);
    bumpCoord2 = result + 2*float2(Lightmap1and2Coord.z, 0);
    bumpCoord3 = result + 3*float2(Lightmap1and2Coord.z, 0);
}
#else
float2 ComputeLightmapCoordinates( float4 Lightmap1and2Coord, float2 Lightmap3Coord ) 
{
    return Lightmap1and2Coord.xy;
}

void ComputeBumpedLightmapCoordinates( float4 Lightmap1and2Coord, float2 Lightmap3Coord,
									  out float2 bumpCoord1,
									  out float2 bumpCoord2,
									  out float2 bumpCoord3 ) 
{
    bumpCoord1 = Lightmap1and2Coord.xy;
    bumpCoord2 = Lightmap1and2Coord.wz; // reversed order!!!
    bumpCoord3 = Lightmap3Coord.xy;
}
#endif

// Versions of matrix multiply functions which force HLSL compiler to explictly use DOTs, 
// not giving it the option of using MAD expansion.  In a perfect world, the compiler would
// always pick the best strategy, and these shouldn't be needed.. but.. well.. umm..
//
// lorenmcq

float3 mul3x3(float3 v, float3x3 m)
{
#if defined( _PS3 )
	return mul( m, v );
#elif !defined( _X360 )
    return float3(dot(v, transpose(m)[0]), dot(v, transpose(m)[1]), dot(v, transpose(m)[2]));
#else
	// xbox360 fxc.exe (new back end) borks with transposes, generates bad code
	return mul( v, m );
#endif
}

float3 mul4x3(float4 v, hlsl_float4x3 m)
{
#if defined( _PS3 )
	return mul( m, v );
#elif !defined( _X360 )
	return float3(dot(v, transpose(m)[0]), dot(v, transpose(m)[1]), dot(v, transpose(m)[2]));
#else
	// xbox360 fxc.exe (new back end) borks with transposes, generates bad code
	return mul( v, m );
#endif
}

float3 DecompressHDR( float4 input )
{
	return input.rgb * input.a * MAX_HDR_OVERBRIGHT;
}

float4 CompressHDR( float3 input )
{
	// FIXME: want to use min so that we clamp to white, but what happens if we 
	// have an albedo component that's less than 1/MAX_HDR_OVERBRIGHT?
	//	float fMax = max( max( color.r, color.g ), color.b );
	float4 output;
	float fMax = min( min( input.r, input.g ), input.b );
	if( fMax > 1.0f )
	{
		float oofMax = 1.0f / fMax;
		output.rgb = oofMax * input.rgb;
		output.a = min( fMax / MAX_HDR_OVERBRIGHT, 1.0f );
	}
	else
	{
		output.rgb = input.rgb;
		output.a = 0.0f;
	}
	return output;
}

// 2.2 gamma conversion routines
float LinearToGamma( const float f1linear )
{
	return pow( f1linear, 1.0f / 2.2f );
}

float3 LinearToGamma( const float3 f3linear )
{
	return pow( f3linear, 1.0f / 2.2f );
}

float4 LinearToGamma( const float4 f4linear )
{
	return float4( pow( f4linear.xyz, 1.0f / 2.2f ), f4linear.w );
}

float GammaToLinear( const float gamma )
{
	return pow( abs(gamma), 2.2f );
}

float3 GammaToLinear( const float3 gamma )
{
	return pow( abs(gamma), 2.2f );
}

float4 GammaToLinear( const float4 gamma )
{
	return float4( pow( abs(gamma.xyz), 2.2f ), gamma.w );
}

// sRGB gamma conversion routines
float3 SrgbGammaToLinear( float3 vSrgbGammaColor )
{
	// 15 asm instructions
	float3 vLinearSegment = vSrgbGammaColor.rgb / 12.92f;
	float3 vExpSegment = pow( ( ( vSrgbGammaColor.rgb / 1.055f ) + ( 0.055f / 1.055f ) ), 2.4f );

	float3 vLinearColor = { ( vSrgbGammaColor.r <= 0.04045f ) ? vLinearSegment.r : vExpSegment.r,
							( vSrgbGammaColor.g <= 0.04045f ) ? vLinearSegment.g : vExpSegment.g,
							( vSrgbGammaColor.b <= 0.04045f ) ? vLinearSegment.b : vExpSegment.b };

	return vLinearColor.rgb;
}

HALF3 h3SrgbGammaToLinear( HALF3 vSrgbGammaColor )
{
	// 15 asm instructions
	HALF3 vLinearSegment = vSrgbGammaColor.rgb / 12.92h;
	HALF3 vExpSegment = pow( ( ( vSrgbGammaColor.rgb / 1.055h) + ( 0.055h / 1.055h ) ), 2.4h );

	HALF3 vLinearColor = { ( vSrgbGammaColor.r <= 0.04045h ) ? vLinearSegment.r : vExpSegment.r,
							( vSrgbGammaColor.g <= 0.04045h ) ? vLinearSegment.g : vExpSegment.g,
							( vSrgbGammaColor.b <= 0.04045h ) ? vLinearSegment.b : vExpSegment.b };

	return vLinearColor.rgb;
}

float3 SrgbLinearToGamma( float3 vLinearColor )
{
	// 15 asm instructions
	float3 vLinearSegment = vLinearColor.rgb * 12.92f;
	float3 vExpSegment = ( 1.055f * pow( vLinearColor.rgb, ( 1.0f / 2.4f ) ) ) - 0.055f;

	float3 vGammaColor = {  ( vLinearColor.r <= 0.0031308f ) ? vLinearSegment.r : vExpSegment.r,
							( vLinearColor.g <= 0.0031308f ) ? vLinearSegment.g : vExpSegment.g,
							( vLinearColor.b <= 0.0031308f ) ? vLinearSegment.b : vExpSegment.b };

	return vGammaColor.rgb;
}

// Function to do srgb read in shader code
#ifndef SHADER_SRGB_READ
	#define SHADER_SRGB_READ 0
#endif

float4 tex2Dsrgb( sampler iSampler, float2 iUv )
{
	// This function is named as a hint that the texture is meant to be read with
	// an sRGB->linear conversion. We have to do this in shader code on the 360 sometimes.
	#if ( SHADER_SRGB_READ == 0 )
	{
		// Don't fake the srgb read in shader code
		return tex2D( iSampler, iUv.xy );
	}
	#else
	{
		if ( IsX360() )
		{
			float4 vTextureValue = tex2D( iSampler, iUv.xy );
			vTextureValue.rgb = X360GammaToLinear( vTextureValue.rgb );
			return vTextureValue.rgba;
		}
		else
		{
			float4 vTextureValue = tex2D( iSampler, iUv.xy );
			vTextureValue.rgb = SrgbGammaToLinear( vTextureValue.rgb );
			return vTextureValue.rgba;
		}
	}
	#endif
}

HALF3 h3tex2Dsrgb( sampler iSampler, float2 iUv )
{
	// This function is named as a hint that the texture is meant to be read with
	// an sRGB->linear conversion. We have to do this in shader code on the 360 sometimes.
	#if ( SHADER_SRGB_READ == 0 )
	{
		// Don't fake the srgb read in shader code
		return h3tex2D( iSampler, iUv.xy ).rgb;
	}
	#else
	{
		if ( IsX360() )
		{
			HALF3 vTextureValue = tex2D( iSampler, iUv.xy );
			vTextureValue.rgb = X360GammaToLinear( vTextureValue.rgb );
			return vTextureValue.rgb;
		}
		else
		{
			HALF3 vTextureValue = h3tex2D( iSampler, iUv.xy );
			vTextureValue.rgb = h3SrgbGammaToLinear( vTextureValue.rgb );
			return vTextureValue.rgb;
		}
	}
	#endif
}

HALF4 h4tex2Dsrgb( sampler iSampler, float2 iUv )
{
	// This function is named as a hint that the texture is meant to be read with
	// an sRGB->linear conversion. We have to do this in shader code on the 360 sometimes.
	#if ( SHADER_SRGB_READ == 0 )
	{
		// Don't fake the srgb read in shader code
		return h4tex2D( iSampler, iUv.xy );
	}
	#else
	{
		if ( IsX360() )
		{
			HALF4 vTextureValue = tex2D( iSampler, iUv.xy );
			vTextureValue.rgb = X360GammaToLinear( vTextureValue.rgb );
			return vTextureValue.rgba;
		}
		else
		{
			HALF4 vTextureValue = h4tex2D( iSampler, iUv.xy );
			vTextureValue.rgb = h3SrgbGammaToLinear( vTextureValue.rgb );
			return vTextureValue.rgba;
		}
	}
	#endif
}

// Tangent transform helper functions
float3 Vec3WorldToTangent( float3 iWorldVector, float3 iWorldNormal, float3 iWorldTangent, float3 iWorldBinormal )
{
	float3 vTangentVector;
	vTangentVector.x = dot( iWorldVector.xyz, iWorldTangent.xyz );
	vTangentVector.y = dot( iWorldVector.xyz, iWorldBinormal.xyz );
	vTangentVector.z = dot( iWorldVector.xyz, iWorldNormal.xyz );
	return vTangentVector.xyz; // Return without normalizing
}

float3 Vec3WorldToTangentNormalized( float3 iWorldVector, float3 iWorldNormal, float3 iWorldTangent, float3 iWorldBinormal )
{
	return normalize( Vec3WorldToTangent( iWorldVector, iWorldNormal, iWorldTangent, iWorldBinormal ) );
}

float3 Vec3TangentToWorld( float3 iTangentVector, float3 iWorldNormal, float3 iWorldTangent, float3 iWorldBinormal )
{
	float3 vWorldVector;
	vWorldVector.xyz = iTangentVector.x * iWorldTangent.xyz;
	vWorldVector.xyz += iTangentVector.y * iWorldBinormal.xyz;
	vWorldVector.xyz += iTangentVector.z * iWorldNormal.xyz;
	return vWorldVector.xyz; // Return without normalizing
}

float3 Vec3TangentToWorldNormalized( float3 iTangentVector, float3 iWorldNormal, float3 iWorldTangent, float3 iWorldBinormal )
{
	return normalize( Vec3TangentToWorld( iTangentVector, iWorldNormal, iWorldTangent, iWorldBinormal ) );
}

// returns 1.0f for no fog, 0.0f for fully fogged
float CalcRangeFogFactorFixedFunction( float3 worldPos, float3 eyePos, float flFogMaxDensity, float flFogEndOverRange, float flFogOORange )
{
	float dist = distance( eyePos.xyz, worldPos.xyz );
	return max( flFogMaxDensity, ( -dist * flFogOORange ) + flFogEndOverRange );
}

// returns 0.0f for no fog, 1.0f for fully fogged which is opposite of what fixed function fog expects so that we don't have to do a "1-x" in the pixel shader.
float CalcRangeFogFactorNonFixedFunction( float3 worldPos, float3 eyePos, float flFogMaxDensity, float flFogEndOverRange, float flFogOORange )
{
	float dist = distance( eyePos.xyz, worldPos.xyz );
	return min( flFogMaxDensity, saturate( flFogEndOverRange + ( dist * flFogOORange ) ) );
}

float4 TransformFlashlightWorldToTexture( float3 vWorldPos, float4x4 vFlashlightWorldToTexture )
{
#ifdef _PS3
	float4 vSpotTexCoord = mul( vFlashlightWorldToTexture, float4( vWorldPos, 1.0f ) );
#else // _PS3
	float4 vSpotTexCoord = mul( float4( vWorldPos, 1.0f ), vFlashlightWorldToTexture );
#endif // !_PS3

	return vSpotTexCoord;
}

// common shared overbrigthen factor used by prop lighting systems, valve hack - Graham
#define cOverbright			2.0f

inline float normalize(float value, float min, float max)
{
	return (value - min) / (max - min);
}

inline float denormalize(float value, float min, float max)
{
	return value * (max - min) + min;
}

#endif //#ifndef COMMON_FXC_H_

// Put global skip commands here. . make sure and check that the appropriate vars are defined
// so these aren't used on the wrong shaders!

// --------------------------------------------------------------------------------
// We don't ever write water fog to dest alpha if we aren't doing water fog.
// --------------------------------------------------------------------------------
// Ditch all fastpath attempts if we are doing LIGHTING_PREVIEW.
// --------------------------------------------------------------------------------
// Ditch flashlight depth when flashlight is disabled
// --------------------------------------------------------------------------------

// PS3 sRGB writes require a half4 return value
#if defined( _PS3 )
#define float4_color_return_type half4
#else // _PS3
#define float4_color_return_type float4
#endif // !_PS3

// System defined pixel shader constants

#if defined( _X360 )
const bool g_bHighQualityShadows : register( b0 );
#endif

// NOTE: w == 1.0f / (Dest alpha compressed depth range).
const float4 g_LinearFogColor : register( c29 );
#define OO_DESTALPHA_DEPTH_RANGE (g_LinearFogColor.w)

// Linear and gamma light scale values
const float4 cLightScale : register( c30 );
#define LINEAR_LIGHT_SCALE (cLightScale.x)
#define LIGHT_MAP_SCALE (cLightScale.y)
#define ENV_MAP_SCALE (cLightScale.z)
#define GAMMA_LIGHT_SCALE (cLightScale.w)

// Flashlight constants
#if defined(SHADER_MODEL_PS_2_0) || defined(SHADER_MODEL_PS_2_B) || defined(SHADER_MODEL_PS_3_0)
#if PUNT_TERRAIN_PROJECTOR
 const float4 cFlashlightColor       : register( c40 );
#else
 const float4 cFlashlightColor       : register( c28 );
#endif
 #define flFlashlightNoLambertValue cFlashlightColor.w // This is either 0.0 or 2.0
 
 const float4 cFlashlightScreenScale : register( c31 );
 #define flFlashlightShadowBufferOneOverWidth cFlashlightScreenScale.z // 1.0f / ShadowBufferWidth
 #define flFlashlightShadowBufferTwoOverWidth cFlashlightScreenScale.w // 2.0f / ShadowBufferWidth
#endif

// 3.0 standard constants
#if defined( SHADER_MODEL_PS_3_0 )
const float4 cScreenSize : register( c32 ); // Used for converting VPOS to useful 2D coordinates
#endif

const float4 g_vDepthFeatherProjToViewZW[2] : register( c13 );
const float4 g_vDepthFeatherViewportMad : register( c15 );

#define HDR_INPUT_MAP_SCALE 16.0f

#define TONEMAP_SCALE_NONE 0
#define TONEMAP_SCALE_LINEAR 1
#define TONEMAP_SCALE_GAMMA 2

#define PIXEL_FOG_TYPE_NONE -1 //MATERIAL_FOG_NONE is handled by PIXEL_FOG_TYPE_RANGE, this is for explicitly disabling fog in the shader
#define PIXEL_FOG_TYPE_RANGE 0 //range+none packed together in ps2b. Simply none in ps20 (instruction limits)
#define PIXEL_FOG_TYPE_HEIGHT 1

// If you change these, make the corresponding change in hardwareconfig.cpp
#define NVIDIA_PCF			0
#define ATI_NO_PCF_FETCH4	1
#define NVIDIA_PCF_CHEAP	2
#define ATI_NOPCF			3

#define GAMECONSOLE_NINE_TAP_PCF	0
#define GAMECONSOLE_SINGLE_TAP_PCF	1

struct LPREVIEW_PS_OUT
{
	float4 color : COLOR0;
	float4 normal : COLOR1;
	float4 position : COLOR2;
	float4 flags : COLOR3;
};

/*
// unused
float Luminance( float3 color )
{
	return dot( color, float3( 0.30f, 0.59f, 0.11f ) );
}
*/

/*
// unused
float LuminanceScaled( float3 color )
{
	return dot( color, float3( 0.30f / MAX_HDR_OVERBRIGHT, 0.59f / MAX_HDR_OVERBRIGHT, 0.11f / MAX_HDR_OVERBRIGHT ) );
}
*/

/*
// unused
float AvgColor( float3 color )
{
	return dot( color, float3( 0.33333f, 0.33333f, 0.33333f ) );
}
*/

/*
// unused
half4 DiffuseBump( sampler lightmapSampler,
                   float2  lightmapTexCoord1,
                   float2  lightmapTexCoord2,
                   float2  lightmapTexCoord3,
                   float3   normal )
{
	float3 lightmapColor1 = tex2D( lightmapSampler, lightmapTexCoord1 );
	float3 lightmapColor2 = tex2D( lightmapSampler, lightmapTexCoord2 );
	float3 lightmapColor3 = tex2D( lightmapSampler, lightmapTexCoord3 );

	float3 diffuseLighting;
	diffuseLighting = saturate( dot( normal, bumpBasis[0] ) ) * lightmapColor1 +
					  saturate( dot( normal, bumpBasis[1] ) ) * lightmapColor2 +
					  saturate( dot( normal, bumpBasis[2] ) ) * lightmapColor3;

	return float4( diffuseLighting, LuminanceScaled( diffuseLighting ) );
}
*/


/*
// unused
float Fresnel( float3 normal,
              float3 eye,
              float2 scaleBias )
{
	float fresnel = 1.0f - dot( normal, eye );
	fresnel = pow( fresnel, 5.0f );

	return fresnel * scaleBias.x + scaleBias.y;
}
*/

/*
// unused
half4 GetNormal( sampler normalSampler,
                 float2 normalTexCoord )
{
	float4 normal = tex2D( normalSampler, normalTexCoord );
	normal.rgb = 2.0f * normal.rgb - 1.0f;

	return normal;
}
*/

// Calculate the "dp" variable, which I do not fully understand
// It's some Gary McTaggart voodoo - Graham
float3 GetBumpedLightingInfluence(float3 vNormal)
{
	float3 dp;
	dp.x = saturate( dot( vNormal, bumpBasis[0] ) );
	dp.y = saturate( dot( vNormal, bumpBasis[1] ) );
	dp.z = saturate( dot( vNormal, bumpBasis[2] ) );
	dp *= dp;
	return dp;
}

// Needs to match NormalDecodeMode_t enum in imaterialsystem.h
#define NORM_DECODE_NONE			0
#define NORM_DECODE_ATI2N			1
#define NORM_DECODE_ATI2N_ALPHA		2

float4 DecompressNormal( sampler NormalSampler, float2 tc, int nDecompressionMode, sampler AlphaSampler )
{
	float4 normalTexel = tex2D( NormalSampler, tc );
	float4 result;

	if ( nDecompressionMode == NORM_DECODE_NONE )
	{
		result = float4(normalTexel.xyz * 2.0f - 1.0f, normalTexel.a );
	}
	else if ( nDecompressionMode == NORM_DECODE_ATI2N )
	{
		result.xy = normalTexel.xy * 2.0f - 1.0f;
		result.z = sqrt( 1.0f - dot(result.xy, result.xy) );
		result.a = 1.0f;
	}
	else // ATI2N plus ATI1N for alpha
	{
		result.xy = normalTexel.xy * 2.0f - 1.0f;
		result.z = sqrt( 1.0f - dot(result.xy, result.xy) );
		result.a = tex2D( AlphaSampler, tc ).x;					// Note that this comes in on the X channel
	}

	return result;
}


float4 DecompressNormal( sampler NormalSampler, float2 tc, int nDecompressionMode )
{
	return DecompressNormal( NormalSampler, tc, nDecompressionMode, NormalSampler );
}


float3 NormalizeWithCubemap( samplerCUBE normalizeSampler, float3 input )
{
//	return texCUBE( normalizeSampler, input ) * 2.0f - 1.0f;
	return texCUBE( normalizeSampler, input ).xyz ;
}

/*
half4 EnvReflect( sampler envmapSampler,
				 sampler normalizeSampler,
				 float3 normal,
				 float3 eye,
				 float2 fresnelScaleBias )
{
	float3 normEye = NormalizeWithCubemap( normalizeSampler, eye );
	float fresnel = Fresnel( normal, normEye, fresnelScaleBias );
	float3 reflect = CalcReflectionVectorUnnormalized( normal, eye );
	return texCUBE( envmapSampler, reflect );
}
*/

#if defined( SHADER_MODEL_PS_3_0 )
// cScreenSize.xy contains { 1.0/w, 1.0/h }
// cScreenSize.zw contains { 0.5/w, 0.5/h }
float2 ComputeScreenPos( float2 vPos )
{
	return vPos * cScreenSize.xy + cScreenSize.zw;
}
#endif


// Vectorized smoothstep for doing three smoothsteps at once.  Used by uberlight
float3 smoothstep3( float3 edge0, float3 edge1, float3 OneOverWidth, float3 x )
{
	x = saturate((x - edge0) * OneOverWidth);	// Scale, bias and saturate x to the range of zero to one
	return x*x*(3-2*x);							// Evaluate polynomial
}


float CalcWaterFogAlpha( const float flWaterZ, const float flEyePosZ, const float flWorldPosZ, const float flProjPosZ, const float flFogOORange )
{
#if 0
	// This version is what you use if you want a line-integral throught he water for water fog.
//	float flDepthFromWater = flWaterZ - flWorldPosZ + 2.0f; // hackity hack . .this is for the DF_FUDGE_UP in view_scene.cpp
	float flDepthFromWater = flWaterZ - flWorldPosZ;

	// if flDepthFromWater < 0, then set it to 0
	// This is the equivalent of moving the vert to the water surface if it's above the water surface
	// We'll do this with the saturate at the end instead.
//	flDepthFromWater = max( 0.0f, flDepthFromWater );

	// Calculate the ratio of water fog to regular fog (ie. how much of the distance from the viewer
	// to the vert is actually underwater.
	float flDepthFromEye = flEyePosZ - flWorldPosZ;
	float f = (flDepthFromWater / flDepthFromEye) * flProjPosZ;

	// $tmp.w is now the distance that we see through water.
	return saturate( f * flFogOORange );
#else
	// This version is simply using the depth of the water to determine fog factor,
	// which is cheaper than doing the line integral and also fixes some problems with having 
	// a hard line on the shore when the water surface is viewed tangentially.
	// hackity hack . .the 2.0 is for the DF_FUDGE_UP in view_scene.cpp
	return saturate( ( flWaterZ - flWorldPosZ - 2.0f ) * flFogOORange );
#endif
}

HALF CalcPixelFogFactor( int iPIXELFOGTYPE, const float4 fogParams, const float3 vEyePos, const float3 vWorldPos, const float flProjPosZ )
{
	float retVal;
	if ( iPIXELFOGTYPE == PIXEL_FOG_TYPE_NONE )
	{
		retVal = 0.0f;
	}
	if ( iPIXELFOGTYPE == PIXEL_FOG_TYPE_RANGE ) //range fog, or no fog depending on fog parameters
	{
		// This is one only path that we go down for L4D.
		float flFogMaxDensity = fogParams.z;
		float flFogEndOverRange = fogParams.x;
		float flFogOORange = fogParams.w;
		retVal = CalcRangeFogFactorNonFixedFunction( vWorldPos, vEyePos, flFogMaxDensity, flFogEndOverRange, flFogOORange );
	}
	else if ( iPIXELFOGTYPE == PIXEL_FOG_TYPE_HEIGHT ) //height fog
	{
		retVal = CalcWaterFogAlpha( fogParams.y, vEyePos.z, vWorldPos.z, flProjPosZ, fogParams.w );
	}

	return retVal;
}

HALF CalcPixelFogFactorSupportsVertexFog( int iPIXELFOGTYPE, const float4 fogParams, const float3 vEyePos, const float3 vWorldPos, const float flProjPosZ, const HALF flVertexFogFactor )
{
	#if defined( DOPIXELFOG )
	{
		return CalcPixelFogFactor( iPIXELFOGTYPE, fogParams, vEyePos, vWorldPos, flProjPosZ );
	}
	#else
	{
		return flVertexFogFactor;
	}
	#endif
}

//g_FogParams not defined by default, but this is the same layout for every shader that does define it
#define g_FogEndOverRange	g_FogParams.x
#define g_WaterZ			g_FogParams.y
#define g_FogMaxDensity		g_FogParams.z
#define g_FogOORange		g_FogParams.w
float3 BlendPixelFog( const float3 vShaderColor, float pixelFogFactor, const float3 vFogColor, const int iPIXELFOGTYPE )
{
	if( iPIXELFOGTYPE == PIXEL_FOG_TYPE_RANGE ) //either range fog or no fog depending on fog parameters and whether this is ps20 or ps2b
	{
		#if !(defined(SHADER_MODEL_PS_1_1) || defined(SHADER_MODEL_PS_1_4) || defined(SHADER_MODEL_PS_2_0)) //Minimum requirement of ps2b
			return lerp( vShaderColor.rgb, vFogColor.rgb, pixelFogFactor * pixelFogFactor ); //squaring the factor will get the middle range mixing closer to hardware fog
		#else
			return vShaderColor;
		#endif
	}
	else if( iPIXELFOGTYPE == PIXEL_FOG_TYPE_HEIGHT )
	{
		return lerp( vShaderColor.rgb, vFogColor.rgb, pixelFogFactor );
	}
	else if( iPIXELFOGTYPE == PIXEL_FOG_TYPE_NONE )
	{
		return vShaderColor;
	}
}

HALF3 BlendPixelFogHalf( const HALF3 vShaderColor, HALF pixelFogFactor, const HALF3 vFogColor, const int iPIXELFOGTYPE )
{
	if( iPIXELFOGTYPE == PIXEL_FOG_TYPE_RANGE ) //either range fog or no fog depending on fog parameters and whether this is ps20 or ps2b
	{
		#if !(defined(SHADER_MODEL_PS_1_1) || defined(SHADER_MODEL_PS_1_4) || defined(SHADER_MODEL_PS_2_0)) //Minimum requirement of ps2b
			return lerp( vShaderColor.rgb, vFogColor.rgb, pixelFogFactor * pixelFogFactor ); //squaring the factor will get the middle range mixing closer to hardware fog
		#else
			return vShaderColor;
		#endif
	}
	else if( iPIXELFOGTYPE == PIXEL_FOG_TYPE_HEIGHT )
	{
		return lerp( vShaderColor.rgb, vFogColor.rgb, pixelFogFactor );
	}
	else if( iPIXELFOGTYPE == PIXEL_FOG_TYPE_NONE )
	{
		return vShaderColor;
	}
}

// NOTE: NO LONGER USED FOR SOFT PARTICLES! This is an old
// and now deprecated part of the shader pipeline.
// Here for backwards compat. - Graham
float SoftParticleDepth( float flDepth )
{
	return flDepth * OO_DESTALPHA_DEPTH_RANGE;
}


float DepthToDestAlpha( const float flProjZ )
{
	#if !(defined(SHADER_MODEL_PS_1_1) || defined(SHADER_MODEL_PS_1_4) || defined(SHADER_MODEL_PS_2_0)) //Minimum requirement of ps2b
		return SoftParticleDepth( flProjZ );
	#else
		return 1.0f;
	#endif
}

float4_color_return_type FinalOutput( const float4 vShaderColor, float pixelFogFactor, const int iPIXELFOGTYPE, const int iTONEMAP_SCALE_TYPE, const bool bWriteDepthToDestAlpha = false, const float flProjZ = 1.0f )
{
	float4 result;
	if( iTONEMAP_SCALE_TYPE == TONEMAP_SCALE_LINEAR )
	{
		result.rgb = vShaderColor.rgb * LINEAR_LIGHT_SCALE;
	}
	else if( iTONEMAP_SCALE_TYPE == TONEMAP_SCALE_GAMMA )
	{
		result.rgb = vShaderColor.rgb * GAMMA_LIGHT_SCALE;
	}
	else if( iTONEMAP_SCALE_TYPE == TONEMAP_SCALE_NONE )
	{
		result.rgb = vShaderColor.rgb;
	}
	
	if( bWriteDepthToDestAlpha )
		result.a = DepthToDestAlpha( flProjZ );
	else
		result.a = vShaderColor.a;

	if ( iPIXELFOGTYPE == PIXEL_FOG_TYPE_RANGE )
	{
		result.rgb = BlendPixelFog( result.rgb, pixelFogFactor, g_LinearFogColor.rgb, iPIXELFOGTYPE );
	}


	return ( float4_color_return_type )result;
}

float4_color_return_type FinalOutputHalf( const HALF4 vShaderColor, float pixelFogFactor, const int iPIXELFOGTYPE, const int iTONEMAP_SCALE_TYPE, const bool bWriteDepthToDestAlpha = false, const float flProjZ = 1.0f )
{
	HALF4 result;
	if( iTONEMAP_SCALE_TYPE == TONEMAP_SCALE_LINEAR )
	{
		result.rgb = vShaderColor.rgb * (HALF)LINEAR_LIGHT_SCALE;
	}
	else if( iTONEMAP_SCALE_TYPE == TONEMAP_SCALE_GAMMA )
	{
		result.rgb = vShaderColor.rgb * (HALF)GAMMA_LIGHT_SCALE;
	}
	else if( iTONEMAP_SCALE_TYPE == TONEMAP_SCALE_NONE )
	{
		result.rgb = vShaderColor.rgb;
	}
	
	if( bWriteDepthToDestAlpha )
		result.a = DepthToDestAlpha( flProjZ );
	else
		result.a = vShaderColor.a;

	if ( iPIXELFOGTYPE == PIXEL_FOG_TYPE_RANGE )
	{
		result.rgb = BlendPixelFogHalf( result.rgb, pixelFogFactor, g_LinearFogColor.rgb, iPIXELFOGTYPE );
	}

	return ( float4_color_return_type )result;
}

LPREVIEW_PS_OUT FinalOutput( const LPREVIEW_PS_OUT vShaderColor, float pixelFogFactor, const int iPIXELFOGTYPE, const int iTONEMAP_SCALE_TYPE )
{
	LPREVIEW_PS_OUT result;
	result.color = FinalOutput( vShaderColor.color, pixelFogFactor, iPIXELFOGTYPE, iTONEMAP_SCALE_TYPE );
	result.normal.rgb = vShaderColor.normal.rgb;
	result.normal.a = vShaderColor.normal.a;

	result.position.rgb = vShaderColor.position.rgb;
	result.position.a = vShaderColor.position.a;

	result.flags.rgb = vShaderColor.flags.rgb;
	result.flags.a = vShaderColor.flags.a;

	return result;
}


float RemapValClamped( float val, float A, float B, float C, float D)
{
	float cVal = (val - A) / (B - A);
	cVal = saturate( cVal );

	return C + (D - C) * cVal;
}


//===================================================================================//
// This is based on Natasha Tatarchuk's Parallax Occlusion Mapping (ATI)
//===================================================================================//
// INPUT:
//		inTexCoord: 
//			the texcoord for the height/displacement map before parallaxing
//
//		vParallax:
//			Compute initial parallax displacement direction:
//			float2 vParallaxDirection = normalize( vViewTS.xy );
//			float fLength = length( vViewTS );
//			float fParallaxLength = sqrt( fLength * fLength - vViewTS.z * vViewTS.z ) / vViewTS.z; 
//			Out.vParallax = vParallaxDirection * fParallaxLength * fProjectedBumpHeight;
//
//		vNormal:
//			tangent space normal
//
//		vViewW: 
//			float3 vViewW = /*normalize*/(mul( matViewInverse, float4( 0, 0, 0, 1)) - inPosition );
//
// OUTPUT:
//		the new texcoord after parallaxing
float2 CalcParallaxedTexCoord( float2 inTexCoord, float2 vParallax, float3 vNormal, 
							   float3 vViewW, sampler HeightMapSampler )
{
	const int nMinSamples = 8;
	const int nMaxSamples = 50;

   //  Normalize the incoming view vector to avoid artifacts:
//   vView = normalize( vView );
   vViewW = normalize( vViewW );
//   vLight = normalize( vLight );
   
   // Change the number of samples per ray depending on the viewing angle
   // for the surface. Oblique angles require smaller step sizes to achieve 
   // more accurate precision         
   int nNumSteps = (int) lerp( nMaxSamples, nMinSamples, dot( vViewW, vNormal ) );
      
   float4 cResultColor = float4( 0, 0, 0, 1 );
         
   //===============================================//
   // Parallax occlusion mapping offset computation //
   //===============================================//      
   float fCurrHeight = 0.0;
   float fStepSize   = 1.0 / (float) nNumSteps;
   float fPrevHeight = 1.0;
   float fNextHeight = 0.0;

   int nStepIndex = 0;
//   bool bCondition = true;
   
   float2 dx = ddx( inTexCoord );
   float2 dy = ddy( inTexCoord );
   
   float2 vTexOffsetPerStep = fStepSize * vParallax;
   
   float2 vTexCurrentOffset = inTexCoord;
   float fCurrentBound = 1.0;
   
   float x = 0;
   float y = 0;
   float xh = 0;
   float yh = 0;   
   
   float2 texOffset2 = 0;
   
   bool bCondition = true;
   while ( bCondition == true && nStepIndex < nNumSteps ) 
   {
      vTexCurrentOffset -= vTexOffsetPerStep;
      
      fCurrHeight = tex2Dgrad( HeightMapSampler, vTexCurrentOffset, dx, dy ).r;
            
      fCurrentBound -= fStepSize;
      
      if ( fCurrHeight > fCurrentBound ) 
      {                
         x  = fCurrentBound; 
         y  = fCurrentBound + fStepSize; 
         xh = fCurrHeight;
         yh = fPrevHeight;
         
         texOffset2 = vTexCurrentOffset - vTexOffsetPerStep;
                  
         bCondition = false;
      }
      else
      {
         nStepIndex++;
         fPrevHeight = fCurrHeight;
      }
     
   }   // End of while ( bCondition == true && nStepIndex > -1 )#else

   fCurrentBound -= fStepSize;
   
   float fParallaxAmount;
   float numerator = (x * (y - yh) - y * (x - xh));
   float denomenator = ((y - yh) - (x - xh));
	// avoid NaN generation
   if( ( numerator == 0.0f ) && ( denomenator == 0.0f ) )
   {
      fParallaxAmount = 0.0f;
   }
   else
   {
      fParallaxAmount = numerator / denomenator;
   }

   float2 vParallaxOffset = vParallax * (1 - fParallaxAmount );

   // Sample the height at the next possible step:
   fNextHeight = tex2Dgrad( HeightMapSampler, texOffset2, dx, dy ).r;
   
   // Original offset:
   float2 texSampleBase = inTexCoord - vParallaxOffset;

   return texSampleBase;

#if 0
   cResultColor.rgb = ComputeDiffuseColor( texSampleBase, vLight );
        
   float fBound = 1.0 - fStepSize * nStepIndex;
   if ( fNextHeight < fCurrentBound )
//    if( 0 )
   {
      //void DoIteration( in float2 vParallaxJittered, in float3 vLight, inout float4 cResultColor )
      //cResultColor.rgb = float3(1,0,0);
      DoIteration( vParallax + vPixelSize, vLight, fStepSize, inTexCoord, nStepIndex, dx, dy, fBound, cResultColor );
      DoIteration( vParallax - vPixelSize, vLight, fStepSize, inTexCoord, nStepIndex, dx, dy, fBound, cResultColor );
      DoIteration( vParallax + float2( -vPixelSize.x, vPixelSize.y ), vLight, fStepSize, inTexCoord, nStepIndex, dx, dy, fBound, cResultColor );
      DoIteration( vParallax + float2( vPixelSize.x, -vPixelSize.y ), vLight, fStepSize, inTexCoord, nStepIndex, dx, dy, fBound, cResultColor );

      cResultColor.rgb /= 5;
//      cResultColor.rgb = float3( 1.0f, 0.0f, 0.0f );
   }   // End of if ( fNextHeight < fCurrentBound )
  
#if DOSHADOWS
   {
      //============================================//
      // Soft shadow and self-occlusion computation //
      //============================================//
      // Compute the blurry shadows (note that this computation takes into 
      // account self-occlusion for shadow computation):
      float sh0 =  tex2D( sNormalMap, texSampleBase).w;
      float shA = (tex2D( sNormalMap, texSampleBase + inXY * 0.88 ).w - sh0 - 0.88 ) *  1 * fShadowSoftening;
      float sh9 = (tex2D( sNormalMap, texSampleBase + inXY * 0.77 ).w - sh0 - 0.77 ) *  2 * fShadowSoftening;
      float sh8 = (tex2D( sNormalMap, texSampleBase + inXY * 0.66 ).w - sh0 - 0.66 ) *  4 * fShadowSoftening;
      float sh7 = (tex2D( sNormalMap, texSampleBase + inXY * 0.55 ).w - sh0 - 0.55 ) *  6 * fShadowSoftening;
      float sh6 = (tex2D( sNormalMap, texSampleBase + inXY * 0.44 ).w - sh0 - 0.44 ) *  8 * fShadowSoftening;
      float sh5 = (tex2D( sNormalMap, texSampleBase + inXY * 0.33 ).w - sh0 - 0.33 ) * 10 * fShadowSoftening;
      float sh4 = (tex2D( sNormalMap, texSampleBase + inXY * 0.22 ).w - sh0 - 0.22 ) * 12 * fShadowSoftening;
      
      // Compute the actual shadow strength:
      float fShadow = 1 - max( max( max( max( max( max( shA, sh9 ), sh8 ), sh7 ), sh6 ), sh5 ), sh4 );

      cResultColor.rgb *= fShadow * 0.6 + 0.4;
   }
#endif
   
   return cResultColor;
#endif
}


//======================================//
// HSL Color space conversion routines  //
//======================================//

#define HUE          0
#define SATURATION   1
#define LIGHTNESS    2

// Convert from RGB to HSL color space
float4 RGBtoHSL( float4 inColor )
{
   float h, s;
   float flMax = max( inColor.r, max( inColor.g, inColor.b ) );
   float flMin = min( inColor.r, min( inColor.g, inColor.b ) );
   
   float l = (flMax + flMin) / 2.0f;
   
   if (flMax == flMin)   // achromatic case
   {
      s = h = 0;
   }
   else                  // chromatic case
   {
      // Next, calculate the hue
      float delta = flMax - flMin;
      
      // First, calculate the saturation
      if (l < 0.5f)      // If we're in the lower hexcone
      {
         s = delta/(flMax + flMin);
      }
      else
      {
         s = delta/(2 - flMax - flMin);
      }
      
      if ( inColor.r == flMax )
      {
         h = (inColor.g - inColor.b)/delta;      // color between yellow and magenta
      }
      else if ( inColor.g == flMax )
      {
         h = 2 + (inColor.b - inColor.r)/delta;  // color between cyan and yellow
      }
      else // blue must be max
      {
         h = 4 + (inColor.r - inColor.g)/delta;  // color between magenta and cyan
      }
      
      h *= 60.0f;
      
      if (h < 0.0f)
      {
         h += 360.0f;
      }
      
      h /= 360.0f;  
   }

   return float4 (h, s, l, 1.0f);
}

float HueToRGB( float v1, float v2, float vH )
{
   float fResult = v1;
   
   vH = fmod (vH + 1.0f, 1.0f);

   if ( ( 6.0f * vH ) < 1.0f )
   {
      fResult = ( v1 + ( v2 - v1 ) * 6.0f * vH );
   }
   else if ( ( 2.0f * vH ) < 1.0f )
   {
      fResult = ( v2 );
   }
   else if ( ( 3.0f * vH ) < 2.0f )
   {
      fResult = ( v1 + ( v2 - v1 ) * ( ( 2.0f / 3.0f ) - vH ) * 6.0f );
   }

   return fResult;
}

// Convert from HSL to RGB color space
float4 HSLtoRGB( float4 hsl )
{
   float r, g, b;
   float h = hsl[HUE];
   float s = hsl[SATURATION];
   float l = hsl[LIGHTNESS];

   if ( s == 0 )
   {
      r = g = b = l;
   }
   else
   {
      float v1, v2;
      
      if ( l < 0.5f )
         v2 = l * ( 1.0f + s );
      else
         v2 = ( l + s ) - ( s * l );

      v1 = 2 * l - v2;

      r = HueToRGB( v1, v2, h + ( 1.0f / 3.0f ) );
      g = HueToRGB( v1, v2, h );
      b = HueToRGB( v1, v2, h - ( 1.0f / 3.0f ) );
   }
  
   return float4( r, g, b, 1.0f );
}


// texture combining modes for combining base and detail/basetexture2
#define TCOMBINE_RGB_EQUALS_BASE_x_DETAILx2 0				// original mode
#define TCOMBINE_RGB_ADDITIVE 1								// base.rgb+detail.rgb*fblend
#define TCOMBINE_DETAIL_OVER_BASE 2
#define TCOMBINE_FADE 3										// straight fade between base and detail.
#define TCOMBINE_BASE_OVER_DETAIL 4                         // use base alpha for blend over detail
#define TCOMBINE_RGB_ADDITIVE_SELFILLUM 5                   // add detail color post lighting
#define TCOMBINE_RGB_ADDITIVE_SELFILLUM_THRESHOLD_FADE 6
#define TCOMBINE_MOD2X_SELECT_TWO_PATTERNS 7				// use alpha channel of base to select between mod2x channels in r+a of detail
#define TCOMBINE_MULTIPLY 8
#define TCOMBINE_MASK_BASE_BY_DETAIL_ALPHA 9                // use alpha channel of detail to mask base
#define TCOMBINE_SSBUMP_BUMP 10								// use detail to modulate lighting as an ssbump
#define TCOMBINE_SSBUMP_NOBUMP 11					// detail is an ssbump but use it as an albedo. shader does the magic here - no user needs to specify mode 11
#define TCOMBINE_NONE 12									// there is no detail texture

HALF4 TextureCombine( HALF4 baseColor, HALF4 detailColor, int combine_mode,
					   HALF fBlendFactor )
{
	if ( combine_mode == TCOMBINE_MOD2X_SELECT_TWO_PATTERNS)
	{
		HALF3 dc=lerp(detailColor.r,detailColor.a, baseColor.a);
		baseColor.rgb*=lerp(HALF3(1,1,1),2.0h*dc,fBlendFactor);
	}
	if ( combine_mode == TCOMBINE_RGB_EQUALS_BASE_x_DETAILx2)
		baseColor.rgb*=lerp(HALF3(1,1,1),2.0h*detailColor.rgb,fBlendFactor);
	if ( combine_mode == TCOMBINE_RGB_ADDITIVE )
 		baseColor.rgb += fBlendFactor * detailColor.rgb;
	if ( combine_mode == TCOMBINE_DETAIL_OVER_BASE )
	{
		HALF fblend=fBlendFactor * detailColor.a;
		baseColor.rgb = lerp( baseColor.rgb, detailColor.rgb, fblend);
	}
	if ( combine_mode == TCOMBINE_FADE )
	{
		baseColor = lerp( baseColor, detailColor, fBlendFactor);
	}
	if ( combine_mode == TCOMBINE_BASE_OVER_DETAIL )
	{
		HALF fblend=fBlendFactor * (1-baseColor.a);
		baseColor.rgb = lerp( baseColor.rgb, detailColor.rgb, fblend );
		baseColor.a = detailColor.a;
	}
	if ( combine_mode == TCOMBINE_MULTIPLY )
	{
		baseColor = lerp( baseColor, baseColor*detailColor, fBlendFactor);
	}

	if (combine_mode == TCOMBINE_MASK_BASE_BY_DETAIL_ALPHA )
	{
		baseColor.a = lerp( baseColor.a, baseColor.a*detailColor.a, fBlendFactor );
	}
	if ( combine_mode == TCOMBINE_SSBUMP_NOBUMP )
	{
		baseColor.rgb = baseColor.rgb * dot( detailColor.rgb, 2.0h/3.0h );
	}
	return baseColor;
}

float3 lerp5(float3 f1, float3 f2, float i1, float i2, float x)
{
  return f1+(f2-f1)*(x-i1)/(i2-i1);
}

HALF3 TextureCombinePostLighting( HALF3 lit_baseColor, HALF4 detailColor, int combine_mode,
								   HALF fBlendFactor )
{
	if ( combine_mode == TCOMBINE_RGB_ADDITIVE_SELFILLUM )
 		lit_baseColor += fBlendFactor * detailColor.rgb;
	if ( combine_mode == TCOMBINE_RGB_ADDITIVE_SELFILLUM_THRESHOLD_FADE )
	{
 		// fade in an unusual way - instead of fading out color, remap an increasing band of it from
 		// 0..1
		if ( fBlendFactor > 0.5h)
			lit_baseColor += min(1, (1.0h/fBlendFactor)*max(0, detailColor.rgb-(1-fBlendFactor) ) );
		else
			lit_baseColor += 2*fBlendFactor*2*max(0, detailColor.rgb-.5h);
	}
	return lit_baseColor;
}

#if ( defined( _X360 ) || defined ( _PS3 ) )		
float SampleHardwareDepth( sampler DepthSampler, float2 vDepthSampleCoords )
{
	float flSceneProjZ = 0.0f;
	
	#if ( defined( _PS3 ) )
	{
		float3 vSceneDepth = tex2D( DepthSampler, vDepthSampleCoords ).xyz;
		// There's a slightly faster, but less precise way to recover Z here if we need it - see the Cgc docs.
		vSceneDepth = round( vSceneDepth.xyz * 255.0f );
		float3 vDepthFactorPrecise = float3( 65536.0/16777215.0, 256.0/16777215.0, 1.0/16777215.0 );
		flSceneProjZ = dot( vSceneDepth.xyz, vDepthFactorPrecise );
	}
	#elif ( defined( _X360 ) )
	{
		float4 vSampledDepths;
		asm 
		{
			tfetch2D vSampledDepths.x___, vDepthSampleCoords, DepthSampler, OffsetX=0.5, OffsetY=0.5, MinFilter=point, MagFilter=point, MipFilter=point
		};
		flSceneProjZ = vSampledDepths.x;
		#if ( defined( REVERSE_DEPTH_ON_X360 ) )
		{
			flSceneProjZ = 1.0f - flSceneProjZ;
		}
		#endif
    }
	#endif
	
	return flSceneProjZ;
}
#endif

float linearize_depth(float d, float zNear, float zFar)
{
	return (2.0 * zNear) / (zFar + zNear - d * (zFar - zNear));
	
	//float z_n = 2.0 * d - 1.0;
	//return 2.0 * zNear * zFar / (zFar + zNear - z_n * (zFar - zNear));
	
	//return zNear * zFar / (zFar + d * (zNear - zFar));
}

// Performs depth feathering.
// vDepthBlendConstants is:
//	x - depth feathering scale
//	y - nearz
//	z - farz
// 	w - nothing
// Value is set by SetDepthFeatheringPixelShaderConstant
HALF DepthFeathering( sampler DepthSampler, const float4 vProjPos, float4 vDepthBlendConstants )
{
	float flNearZ = vDepthBlendConstants.y;
	float flFarZ = vDepthBlendConstants.z;
	
	float3 vProjPosDivW = vProjPos.xyz / vProjPos.w;
	float2 vScreenPos = vProjPosDivW.xy * g_vDepthFeatherViewportMad.xy + g_vDepthFeatherViewportMad.zw;
	
	float flSceneDepth = tex2Dlod( DepthSampler, float4(vScreenPos.xy, 0, 0) ).r;
	flSceneDepth = linearize_depth(flSceneDepth, flNearZ, flFarZ);
	
	float flSpriteDepth = linearize_depth(vProjPosDivW.z, flNearZ, flFarZ);

	float flFeatheredAlpha = abs(flSpriteDepth - flSceneDepth) * vDepthBlendConstants.x;
	//flFeatheredAlpha = max( smoothstep( 0.75f, 1.0f, flSceneDepth ), flFeatheredAlpha ); //as the sprite approaches the edge of our compressed depth space, the math stops working. So as the sprite approaches the far depth, smoothly remove feathering.
	flFeatheredAlpha = saturate( flFeatheredAlpha );

	return flFeatheredAlpha;
}

HALF ComputeCameraFade( float4 vProjPos, float flNearPlane = 7.0f )
{
#if ( defined( _X360 ) || defined ( _PS3 ) )		
	// Compute viewspace Z and W, just like depth feathering (which is currently only supported on the consoles, 
	// which is why I'm only computing the factor in viewspace on the consoles as well).
	float flSurfViewZ = dot( vProjPos, g_vDepthFeatherProjToViewZW[0] );
	float flSurfViewW = dot( vProjPos, g_vDepthFeatherProjToViewZW[1] );
	// Project to W=1.
	flSurfViewZ /= flSurfViewW;
	// Compute fade factor from viewspace Z.
	float flFadeFactorScale = .06f;
	flSurfViewZ = saturate( ( -flSurfViewZ - flNearPlane  ) * flFadeFactorScale );
	return flSurfViewZ * flSurfViewZ;
#else
	return smoothstep( 0.0f, 1.0f, saturate( vProjPos.z * 0.025f ) );
#endif	
}

#define ORDERED_DITHER_MAGNITUDE .008f

float3 ScreenSpaceOrderedDither( float2 vScreenPos )
{
	if (0)
	{
		// No dithering.
		return float3(0.0f, 0.0f, 0.0f);
	}
	else if (1)
	{
		// Iestyn's RGB dither (3 extra instructions).
	    float3 vDither = dot( float2(171, 231), vScreenPos );
    	vDither = frac( vDither / float3( 103, 71, 97 ) ) - 0.5f;
		return ( vDither / 255 ) * .175f;
	}
	else if (0)
	{
		// 2x2 ordered dither.
		vScreenPos = frac( vScreenPos * .5f ) * 2.0f;
		return ( ( vScreenPos.y * 3.0f + ( vScreenPos.y * 2.0f - 1.0f ) * vScreenPos.x * -2.0f ) - 2.0f ) * ( ORDERED_DITHER_MAGNITUDE / 4.0f );
	}
	else		
	{
		// 2x2 ordered dither (unoptimized - ~5 extra instructions).
		float3 vOutput = float3(0, 0, 0);
		
		int2 vDitherPhase = frac(vScreenPos * .5f) * 2.0f;
		float flMagnitude = ORDERED_DITHER_MAGNITUDE * (1.0f/4.0f);
		if (vDitherPhase.x)
		{
			if (vDitherPhase.y)
			{
				// 11: 1
				vOutput.xyz += float3(1.0f, 1.0f, 1.0f) * flMagnitude;
			}
			else
			{
				// 10: 2
				vOutput.xyz += float3(2.0f, 2.0f, 2.0f) * flMagnitude;
			}
		}
		else
		{
			if (vDitherPhase.y)
			{
				// 01: 3
				vOutput.xyz += float3(3.0f, 3.0f, 3.0f) * flMagnitude;
			}
			else
			{
				// 00: 0
				//vOutput = float3(0.0f, 0.0f, 0.0f);
			}
		}
		// Output biasing to match Iestyn's dither.
		vOutput -= float3(2.0f, 2.0f, 2.0f) * flMagnitude;
		return vOutput;
	}		
}

// a "mipless tex2D" function, for sampling lightmaps, mainly. - Graham
float4 tex2Dnomip(sampler s, float2 uv)
{
	return tex2Dlod(s, float4(uv.x, uv.y, 0, 0));
}

#define PANEL_TOPLEFT		0
#define PANEL_TOPRIGHT		1
#define PANEL_BOTTOMLEFT	2
#define PANEL_BOTTOMRIGHT	3
// debug function, returns either 0, 1, 2 or 3, depending on the quadrant of the screen
//
//	int iPanel = Screenspace2x2Panel(i.baseCoords);
//	if (iPanel == PANEL_TOPLEFT)
//	{
//	}
//	else if (iPanel == PANEL_TOPRIGHT)
//	{
//	}
//	else if (iPanel == PANEL_BOTTOMLEFT)
//	{
//	}
//	else if (iPanel = PANEL_BOTTOMRIGHT)
//	{
//	}
int Screenspace2x2Panel(float2 vScreenSpaceTexCoord)
{
	return int(dot(floor(vScreenSpaceTexCoord * 2.0f), float2(1.0f, 2.0f)));
}

// Performs a cube lookup fix.
// Logic copied from CMFT.
// v - current lookup coordinates (texCUBElod flavor)
// cube_size - the current size of this cubemap (in pixels)
float4 FixCubeLookupSeams(float4 v, float cube_size)
{
    float ax = abs(v.x);
    float ay = abs(v.y);
    float az = abs(v.z);
    float vmax = max(max(ax, ay), az);
    float scale = 1.0 - exp2(v.w) / cube_size;
    if (ax != vmax) { v.x *= scale; }
    if (ay != vmax) { v.y *= scale; }
    if (az != vmax) { v.z *= scale; }
    return v;
}

// Performs a cube lookup fix.
// Logic copied from CMFT.
// v - current lookup coordinates (texCUBE flavor)
// lod - target LOD
// cube_size - the current size of this cubemap (in pixels)
float4 FixCubeLookupSeams(float3 v, float lod, float cube_size)
{
	return FixCubeLookupSeams(float4(v, lod), cube_size);
}

#endif //#ifndef COMMON_PS_FXC_H_
//========== Copyright (c) Valve Corporation, All rights reserved. ==========//
//
// Purpose: Common pixel shader code specific to flashlights
//
// $NoKeywords: $
//
//=============================================================================//
#ifndef COMMON_FLASHLIGHT_FXC_H_
#define COMMON_FLASHLIGHT_FXC_H_

//========== Copyright (c) Valve Corporation, All rights reserved. ==========//
//
// Purpose: Common pixel shader code
//
// $NoKeywords: $
//
//===========================================================================//

#ifndef COMMON_PS_FXC_H_
#define COMMON_PS_FXC_H_

//========== Copyright (c) Valve Corporation, All rights reserved. ==========//
//
// Purpose: 
//
// $NoKeywords: $
//
// Dummy build counter (used to force all shaders to be rebuilt): 33
//
//===========================================================================//
#ifndef COMMON_FXC_H_
#define COMMON_FXC_H_

#if defined( _PS3 ) || defined( _X360 )
#	define _GAMECONSOLE 1
#endif

//========== Copyright (c) Valve Corporation, All rights reserved. ==========//
//
// Purpose: Common shader compiler pragmas
//
// $NoKeywords: $
//
//===========================================================================//
#ifndef COMMON_PRAGMAS_H_
#define COMMON_PRAGMAS_H_

//
// Validated shader models:
//
// SHADER_MODEL_VS_1_1
// SHADER_MODEL_VS_2_0
// SHADER_MODEL_VS_3_0
//
// SHADER_MODEL_PS_1_1
// SHADER_MODEL_PS_1_4
// SHADER_MODEL_PS_2_0
// SHADER_MODEL_PS_2_B
// SHADER_MODEL_PS_3_0
//
//
//
// Platforms:
//
//  PC
// _X360
//

// Special pragmas silencing common warnings
#pragma warning ( disable : 3557 ) // warning X3557: Loop only executes for N iteration(s), forcing loop to unroll
#pragma warning ( disable : 3595 ) // warning X3595: Microcode Compiler possible performance issue: pixel shader input semantic ___ is unused
#pragma warning ( disable : 3596 ) // warning X3596: Microcode Compiler possible performance issue: pixel shader input semantic ___ is unused
#pragma warning ( disable : 4702 ) // warning X4702: complement opportunity missed because input result WAS clamped from 0 to 1

#endif //#ifndef COMMON_PRAGMAS_H_
// ==================================================
// Copyright LunchHouse Software, 2021
// Purpose: Common constants used within HLSL
// Note: FOR C++ flavor, see common_consts.h
// ==================================================

#ifndef COMMON_CONSTS_FXH
#define COMMON_CONSTS_FXH

#define PSHADER_VECT_SCALE 1.0
#define VSHADER_VECT_SCALE 1.0

// GR - HDR luminance maps to 0..n range
// IMPORTANT: Keep the same value as in materialsystem_global.h
// HDRFIXME: Make this a pixel shader constant?
#define MAX_HDR_OVERBRIGHT 16.0f

#define LINEAR_FOG_COLOR 29
#define TONE_MAPPING_SCALE_PSH_CONSTANT 30

#define DEPTH_FEATHER_PROJ_TO_VIEW_Z 	13
#define DEPTH_FEATHER_PROJ_TO_VIEW_W 	14
#define DEPTH_FEATHER_VIEWPORT_MAD 		15

#endif // COMMON_CONSTS_FXH

#if defined( NV3X ) || defined( _PS3 )
#	define HALF half
#	define HALF2 half2
#	define HALF3 half3
#	define HALF4 half4
#	define HALF3x3 half3x3
#	define HALF3x4 half3x4
#	define HALF4x3 half4x3
#	define HALF_CONSTANT( _constant )	((HALF)_constant)
#else
#	define HALF float
#	define HALF2 float2
#	define HALF3 float3
#	define HALF4 float4
#	define HALF3x3 float3x3
#	define HALF3x4 float3x4
#	define HALF4x3 float4x3
#	define HALF_CONSTANT( _constant )	_constant
#   define h4tex2D tex2D
#   define h3tex2D tex2D
#   define h3texCUBE texCUBE
#   define h4texCUBE texCUBE
#endif

#define FP16_MAX	65504.0f

// This is where all common code for both vertex and pixel shaders.
#define OO_SQRT_3 0.57735025882720947f
static const HALF3 bumpBasis[3] = {
	HALF3( 0.81649661064147949f, 0.0f, OO_SQRT_3 ),
	HALF3(  -0.40824833512306213f, 0.70710676908493042f, OO_SQRT_3 ),
	HALF3(  -0.40824821591377258f, -0.7071068286895752f, OO_SQRT_3 )
};
static const HALF3 bumpBasisTranspose[3] = {
	HALF3( 0.81649661064147949f, -0.40824833512306213f, -0.40824833512306213f ),
	HALF3(  0.0f, 0.70710676908493042f, -0.7071068286895752f ),
	HALF3(  OO_SQRT_3, OO_SQRT_3, OO_SQRT_3 )
};

#if defined( _X360 )
#define REVERSE_DEPTH_ON_X360 //uncomment to use D3DFMT_D24FS8 with an inverted depth viewport for better performance. Keep this in sync with the same named #define in public/shaderapi/shareddefs.h
//Note that the reversal happens in the viewport. So ONLY reading back from a depth texture should be affected. Projected math is unaffected.
#endif

bool IsX360( void )
{
	#if defined( _X360 )
		return true;
	#else
		return false;
	#endif
}

bool IsSonyPS3( void )
{
#if defined( _PS3 )
	return true;
#else
	return false;
#endif
}

bool IsGameConsole( void )
{
#if defined( _GAMECONSOLE )
	return true;
#else
	return false;
#endif
}

#if defined( _PS3 )
#define hlsl_float4x3_element( MATRIX,ROW4,COL3 ) ((MATRIX)[COL3][ROW4])
#define hlsl_float4x3 float3x4
#else
#define hlsl_float4x3_element( MATRIX,ROW4,COL3 ) ((MATRIX)[ROW4][COL3])
#define hlsl_float4x3 float4x3
#endif



float3 CalcReflectionVectorNormalized( float3 normal, float3 eyeVector )
{
	// FIXME: might be better of normalizing with a normalizing cube map and
	// get rid of the dot( normal, normal )
	// compute reflection vector r = 2 * ((n dot v)/(n dot n)) n - v
	return 2.0 * ( dot( normal, eyeVector ) / dot( normal, normal ) ) * normal - eyeVector;
}

float3 CalcReflectionVectorUnnormalized( float3 normal, float3 eyeVector )
{
	// FIXME: might be better of normalizing with a normalizing cube map and
	// get rid of the dot( normal, normal )
	// compute reflection vector r = 2 * ((n dot v)/(n dot n)) n - v
	//  multiply all values through by N.N.  uniformly scaling reflection vector won't affect result
	//  since it is used in a cubemap lookup
	return (2.0*(dot( normal, eyeVector ))*normal) - (dot( normal, normal )*eyeVector);
}

float3 HuePreservingColorClamp( float3 c )
{
	// Get the max of all of the color components and a specified maximum amount
	float maximum = max( max( c.x, c.y ), max( c.z, 1.0f ) );

	return (c / maximum);
}

float3 HuePreservingColorClamp( float3 c, float maxVal )
{
	// Get the max of all of the color components and a specified maximum amount
	float maximum = max( max( c.x, c.y ), max( c.z, maxVal ) );
	return (c * ( maxVal / maximum ) );
}

#if (AA_CLAMP==1)
float2 ComputeLightmapCoordinates( float4 Lightmap1and2Coord, float2 Lightmap3Coord ) 
{
    float2 result = saturate(Lightmap1and2Coord.xy) * Lightmap1and2Coord.wz * 0.99;
    result += Lightmap3Coord;
    return result;
}


void ComputeBumpedLightmapCoordinates( float4 Lightmap1and2Coord, float2 Lightmap3Coord,
									  out float2 bumpCoord1,
									  out float2 bumpCoord2,
									  out float2 bumpCoord3 ) 
{
    float2 result = saturate(Lightmap1and2Coord.xy) * Lightmap1and2Coord.wz * 0.99;
    result += Lightmap3Coord;
    bumpCoord1 = result + float2(Lightmap1and2Coord.z, 0);
    bumpCoord2 = result + 2*float2(Lightmap1and2Coord.z, 0);
    bumpCoord3 = result + 3*float2(Lightmap1and2Coord.z, 0);
}
#else
float2 ComputeLightmapCoordinates( float4 Lightmap1and2Coord, float2 Lightmap3Coord ) 
{
    return Lightmap1and2Coord.xy;
}

void ComputeBumpedLightmapCoordinates( float4 Lightmap1and2Coord, float2 Lightmap3Coord,
									  out float2 bumpCoord1,
									  out float2 bumpCoord2,
									  out float2 bumpCoord3 ) 
{
    bumpCoord1 = Lightmap1and2Coord.xy;
    bumpCoord2 = Lightmap1and2Coord.wz; // reversed order!!!
    bumpCoord3 = Lightmap3Coord.xy;
}
#endif

// Versions of matrix multiply functions which force HLSL compiler to explictly use DOTs, 
// not giving it the option of using MAD expansion.  In a perfect world, the compiler would
// always pick the best strategy, and these shouldn't be needed.. but.. well.. umm..
//
// lorenmcq

float3 mul3x3(float3 v, float3x3 m)
{
#if defined( _PS3 )
	return mul( m, v );
#elif !defined( _X360 )
    return float3(dot(v, transpose(m)[0]), dot(v, transpose(m)[1]), dot(v, transpose(m)[2]));
#else
	// xbox360 fxc.exe (new back end) borks with transposes, generates bad code
	return mul( v, m );
#endif
}

float3 mul4x3(float4 v, hlsl_float4x3 m)
{
#if defined( _PS3 )
	return mul( m, v );
#elif !defined( _X360 )
	return float3(dot(v, transpose(m)[0]), dot(v, transpose(m)[1]), dot(v, transpose(m)[2]));
#else
	// xbox360 fxc.exe (new back end) borks with transposes, generates bad code
	return mul( v, m );
#endif
}

float3 DecompressHDR( float4 input )
{
	return input.rgb * input.a * MAX_HDR_OVERBRIGHT;
}

float4 CompressHDR( float3 input )
{
	// FIXME: want to use min so that we clamp to white, but what happens if we 
	// have an albedo component that's less than 1/MAX_HDR_OVERBRIGHT?
	//	float fMax = max( max( color.r, color.g ), color.b );
	float4 output;
	float fMax = min( min( input.r, input.g ), input.b );
	if( fMax > 1.0f )
	{
		float oofMax = 1.0f / fMax;
		output.rgb = oofMax * input.rgb;
		output.a = min( fMax / MAX_HDR_OVERBRIGHT, 1.0f );
	}
	else
	{
		output.rgb = input.rgb;
		output.a = 0.0f;
	}
	return output;
}

// 2.2 gamma conversion routines
float LinearToGamma( const float f1linear )
{
	return pow( f1linear, 1.0f / 2.2f );
}

float3 LinearToGamma( const float3 f3linear )
{
	return pow( f3linear, 1.0f / 2.2f );
}

float4 LinearToGamma( const float4 f4linear )
{
	return float4( pow( f4linear.xyz, 1.0f / 2.2f ), f4linear.w );
}

float GammaToLinear( const float gamma )
{
	return pow( abs(gamma), 2.2f );
}

float3 GammaToLinear( const float3 gamma )
{
	return pow( abs(gamma), 2.2f );
}

float4 GammaToLinear( const float4 gamma )
{
	return float4( pow( abs(gamma.xyz), 2.2f ), gamma.w );
}

// sRGB gamma conversion routines
float3 SrgbGammaToLinear( float3 vSrgbGammaColor )
{
	// 15 asm instructions
	float3 vLinearSegment = vSrgbGammaColor.rgb / 12.92f;
	float3 vExpSegment = pow( ( ( vSrgbGammaColor.rgb / 1.055f ) + ( 0.055f / 1.055f ) ), 2.4f );

	float3 vLinearColor = { ( vSrgbGammaColor.r <= 0.04045f ) ? vLinearSegment.r : vExpSegment.r,
							( vSrgbGammaColor.g <= 0.04045f ) ? vLinearSegment.g : vExpSegment.g,
							( vSrgbGammaColor.b <= 0.04045f ) ? vLinearSegment.b : vExpSegment.b };

	return vLinearColor.rgb;
}

HALF3 h3SrgbGammaToLinear( HALF3 vSrgbGammaColor )
{
	// 15 asm instructions
	HALF3 vLinearSegment = vSrgbGammaColor.rgb / 12.92h;
	HALF3 vExpSegment = pow( ( ( vSrgbGammaColor.rgb / 1.055h) + ( 0.055h / 1.055h ) ), 2.4h );

	HALF3 vLinearColor = { ( vSrgbGammaColor.r <= 0.04045h ) ? vLinearSegment.r : vExpSegment.r,
							( vSrgbGammaColor.g <= 0.04045h ) ? vLinearSegment.g : vExpSegment.g,
							( vSrgbGammaColor.b <= 0.04045h ) ? vLinearSegment.b : vExpSegment.b };

	return vLinearColor.rgb;
}

float3 SrgbLinearToGamma( float3 vLinearColor )
{
	// 15 asm instructions
	float3 vLinearSegment = vLinearColor.rgb * 12.92f;
	float3 vExpSegment = ( 1.055f * pow( vLinearColor.rgb, ( 1.0f / 2.4f ) ) ) - 0.055f;

	float3 vGammaColor = {  ( vLinearColor.r <= 0.0031308f ) ? vLinearSegment.r : vExpSegment.r,
							( vLinearColor.g <= 0.0031308f ) ? vLinearSegment.g : vExpSegment.g,
							( vLinearColor.b <= 0.0031308f ) ? vLinearSegment.b : vExpSegment.b };

	return vGammaColor.rgb;
}

// Function to do srgb read in shader code
#ifndef SHADER_SRGB_READ
	#define SHADER_SRGB_READ 0
#endif

float4 tex2Dsrgb( sampler iSampler, float2 iUv )
{
	// This function is named as a hint that the texture is meant to be read with
	// an sRGB->linear conversion. We have to do this in shader code on the 360 sometimes.
	#if ( SHADER_SRGB_READ == 0 )
	{
		// Don't fake the srgb read in shader code
		return tex2D( iSampler, iUv.xy );
	}
	#else
	{
		if ( IsX360() )
		{
			float4 vTextureValue = tex2D( iSampler, iUv.xy );
			vTextureValue.rgb = X360GammaToLinear( vTextureValue.rgb );
			return vTextureValue.rgba;
		}
		else
		{
			float4 vTextureValue = tex2D( iSampler, iUv.xy );
			vTextureValue.rgb = SrgbGammaToLinear( vTextureValue.rgb );
			return vTextureValue.rgba;
		}
	}
	#endif
}

HALF3 h3tex2Dsrgb( sampler iSampler, float2 iUv )
{
	// This function is named as a hint that the texture is meant to be read with
	// an sRGB->linear conversion. We have to do this in shader code on the 360 sometimes.
	#if ( SHADER_SRGB_READ == 0 )
	{
		// Don't fake the srgb read in shader code
		return h3tex2D( iSampler, iUv.xy ).rgb;
	}
	#else
	{
		if ( IsX360() )
		{
			HALF3 vTextureValue = tex2D( iSampler, iUv.xy );
			vTextureValue.rgb = X360GammaToLinear( vTextureValue.rgb );
			return vTextureValue.rgb;
		}
		else
		{
			HALF3 vTextureValue = h3tex2D( iSampler, iUv.xy );
			vTextureValue.rgb = h3SrgbGammaToLinear( vTextureValue.rgb );
			return vTextureValue.rgb;
		}
	}
	#endif
}

HALF4 h4tex2Dsrgb( sampler iSampler, float2 iUv )
{
	// This function is named as a hint that the texture is meant to be read with
	// an sRGB->linear conversion. We have to do this in shader code on the 360 sometimes.
	#if ( SHADER_SRGB_READ == 0 )
	{
		// Don't fake the srgb read in shader code
		return h4tex2D( iSampler, iUv.xy );
	}
	#else
	{
		if ( IsX360() )
		{
			HALF4 vTextureValue = tex2D( iSampler, iUv.xy );
			vTextureValue.rgb = X360GammaToLinear( vTextureValue.rgb );
			return vTextureValue.rgba;
		}
		else
		{
			HALF4 vTextureValue = h4tex2D( iSampler, iUv.xy );
			vTextureValue.rgb = h3SrgbGammaToLinear( vTextureValue.rgb );
			return vTextureValue.rgba;
		}
	}
	#endif
}

// Tangent transform helper functions
float3 Vec3WorldToTangent( float3 iWorldVector, float3 iWorldNormal, float3 iWorldTangent, float3 iWorldBinormal )
{
	float3 vTangentVector;
	vTangentVector.x = dot( iWorldVector.xyz, iWorldTangent.xyz );
	vTangentVector.y = dot( iWorldVector.xyz, iWorldBinormal.xyz );
	vTangentVector.z = dot( iWorldVector.xyz, iWorldNormal.xyz );
	return vTangentVector.xyz; // Return without normalizing
}

float3 Vec3WorldToTangentNormalized( float3 iWorldVector, float3 iWorldNormal, float3 iWorldTangent, float3 iWorldBinormal )
{
	return normalize( Vec3WorldToTangent( iWorldVector, iWorldNormal, iWorldTangent, iWorldBinormal ) );
}

float3 Vec3TangentToWorld( float3 iTangentVector, float3 iWorldNormal, float3 iWorldTangent, float3 iWorldBinormal )
{
	float3 vWorldVector;
	vWorldVector.xyz = iTangentVector.x * iWorldTangent.xyz;
	vWorldVector.xyz += iTangentVector.y * iWorldBinormal.xyz;
	vWorldVector.xyz += iTangentVector.z * iWorldNormal.xyz;
	return vWorldVector.xyz; // Return without normalizing
}

float3 Vec3TangentToWorldNormalized( float3 iTangentVector, float3 iWorldNormal, float3 iWorldTangent, float3 iWorldBinormal )
{
	return normalize( Vec3TangentToWorld( iTangentVector, iWorldNormal, iWorldTangent, iWorldBinormal ) );
}

// returns 1.0f for no fog, 0.0f for fully fogged
float CalcRangeFogFactorFixedFunction( float3 worldPos, float3 eyePos, float flFogMaxDensity, float flFogEndOverRange, float flFogOORange )
{
	float dist = distance( eyePos.xyz, worldPos.xyz );
	return max( flFogMaxDensity, ( -dist * flFogOORange ) + flFogEndOverRange );
}

// returns 0.0f for no fog, 1.0f for fully fogged which is opposite of what fixed function fog expects so that we don't have to do a "1-x" in the pixel shader.
float CalcRangeFogFactorNonFixedFunction( float3 worldPos, float3 eyePos, float flFogMaxDensity, float flFogEndOverRange, float flFogOORange )
{
	float dist = distance( eyePos.xyz, worldPos.xyz );
	return min( flFogMaxDensity, saturate( flFogEndOverRange + ( dist * flFogOORange ) ) );
}

float4 TransformFlashlightWorldToTexture( float3 vWorldPos, float4x4 vFlashlightWorldToTexture )
{
#ifdef _PS3
	float4 vSpotTexCoord = mul( vFlashlightWorldToTexture, float4( vWorldPos, 1.0f ) );
#else // _PS3
	float4 vSpotTexCoord = mul( float4( vWorldPos, 1.0f ), vFlashlightWorldToTexture );
#endif // !_PS3

	return vSpotTexCoord;
}

// common shared overbrigthen factor used by prop lighting systems, valve hack - Graham
#define cOverbright			2.0f

inline float normalize(float value, float min, float max)
{
	return (value - min) / (max - min);
}

inline float denormalize(float value, float min, float max)
{
	return value * (max - min) + min;
}

#endif //#ifndef COMMON_FXC_H_

// Put global skip commands here. . make sure and check that the appropriate vars are defined
// so these aren't used on the wrong shaders!

// --------------------------------------------------------------------------------
// We don't ever write water fog to dest alpha if we aren't doing water fog.
// --------------------------------------------------------------------------------
// Ditch all fastpath attempts if we are doing LIGHTING_PREVIEW.
// --------------------------------------------------------------------------------
// Ditch flashlight depth when flashlight is disabled
// --------------------------------------------------------------------------------

// PS3 sRGB writes require a half4 return value
#if defined( _PS3 )
#define float4_color_return_type half4
#else // _PS3
#define float4_color_return_type float4
#endif // !_PS3

// System defined pixel shader constants

#if defined( _X360 )
const bool g_bHighQualityShadows : register( b0 );
#endif

// NOTE: w == 1.0f / (Dest alpha compressed depth range).
const float4 g_LinearFogColor : register( c29 );
#define OO_DESTALPHA_DEPTH_RANGE (g_LinearFogColor.w)

// Linear and gamma light scale values
const float4 cLightScale : register( c30 );
#define LINEAR_LIGHT_SCALE (cLightScale.x)
#define LIGHT_MAP_SCALE (cLightScale.y)
#define ENV_MAP_SCALE (cLightScale.z)
#define GAMMA_LIGHT_SCALE (cLightScale.w)

// Flashlight constants
#if defined(SHADER_MODEL_PS_2_0) || defined(SHADER_MODEL_PS_2_B) || defined(SHADER_MODEL_PS_3_0)
#if PUNT_TERRAIN_PROJECTOR
 const float4 cFlashlightColor       : register( c40 );
#else
 const float4 cFlashlightColor       : register( c28 );
#endif
 #define flFlashlightNoLambertValue cFlashlightColor.w // This is either 0.0 or 2.0
 
 const float4 cFlashlightScreenScale : register( c31 );
 #define flFlashlightShadowBufferOneOverWidth cFlashlightScreenScale.z // 1.0f / ShadowBufferWidth
 #define flFlashlightShadowBufferTwoOverWidth cFlashlightScreenScale.w // 2.0f / ShadowBufferWidth
#endif

// 3.0 standard constants
#if defined( SHADER_MODEL_PS_3_0 )
const float4 cScreenSize : register( c32 ); // Used for converting VPOS to useful 2D coordinates
#endif

const float4 g_vDepthFeatherProjToViewZW[2] : register( c13 );
const float4 g_vDepthFeatherViewportMad : register( c15 );

#define HDR_INPUT_MAP_SCALE 16.0f

#define TONEMAP_SCALE_NONE 0
#define TONEMAP_SCALE_LINEAR 1
#define TONEMAP_SCALE_GAMMA 2

#define PIXEL_FOG_TYPE_NONE -1 //MATERIAL_FOG_NONE is handled by PIXEL_FOG_TYPE_RANGE, this is for explicitly disabling fog in the shader
#define PIXEL_FOG_TYPE_RANGE 0 //range+none packed together in ps2b. Simply none in ps20 (instruction limits)
#define PIXEL_FOG_TYPE_HEIGHT 1

// If you change these, make the corresponding change in hardwareconfig.cpp
#define NVIDIA_PCF			0
#define ATI_NO_PCF_FETCH4	1
#define NVIDIA_PCF_CHEAP	2
#define ATI_NOPCF			3

#define GAMECONSOLE_NINE_TAP_PCF	0
#define GAMECONSOLE_SINGLE_TAP_PCF	1

struct LPREVIEW_PS_OUT
{
	float4 color : COLOR0;
	float4 normal : COLOR1;
	float4 position : COLOR2;
	float4 flags : COLOR3;
};

/*
// unused
float Luminance( float3 color )
{
	return dot( color, float3( 0.30f, 0.59f, 0.11f ) );
}
*/

/*
// unused
float LuminanceScaled( float3 color )
{
	return dot( color, float3( 0.30f / MAX_HDR_OVERBRIGHT, 0.59f / MAX_HDR_OVERBRIGHT, 0.11f / MAX_HDR_OVERBRIGHT ) );
}
*/

/*
// unused
float AvgColor( float3 color )
{
	return dot( color, float3( 0.33333f, 0.33333f, 0.33333f ) );
}
*/

/*
// unused
half4 DiffuseBump( sampler lightmapSampler,
                   float2  lightmapTexCoord1,
                   float2  lightmapTexCoord2,
                   float2  lightmapTexCoord3,
                   float3   normal )
{
	float3 lightmapColor1 = tex2D( lightmapSampler, lightmapTexCoord1 );
	float3 lightmapColor2 = tex2D( lightmapSampler, lightmapTexCoord2 );
	float3 lightmapColor3 = tex2D( lightmapSampler, lightmapTexCoord3 );

	float3 diffuseLighting;
	diffuseLighting = saturate( dot( normal, bumpBasis[0] ) ) * lightmapColor1 +
					  saturate( dot( normal, bumpBasis[1] ) ) * lightmapColor2 +
					  saturate( dot( normal, bumpBasis[2] ) ) * lightmapColor3;

	return float4( diffuseLighting, LuminanceScaled( diffuseLighting ) );
}
*/


/*
// unused
float Fresnel( float3 normal,
              float3 eye,
              float2 scaleBias )
{
	float fresnel = 1.0f - dot( normal, eye );
	fresnel = pow( fresnel, 5.0f );

	return fresnel * scaleBias.x + scaleBias.y;
}
*/

/*
// unused
half4 GetNormal( sampler normalSampler,
                 float2 normalTexCoord )
{
	float4 normal = tex2D( normalSampler, normalTexCoord );
	normal.rgb = 2.0f * normal.rgb - 1.0f;

	return normal;
}
*/

// Calculate the "dp" variable, which I do not fully understand
// It's some Gary McTaggart voodoo - Graham
float3 GetBumpedLightingInfluence(float3 vNormal)
{
	float3 dp;
	dp.x = saturate( dot( vNormal, bumpBasis[0] ) );
	dp.y = saturate( dot( vNormal, bumpBasis[1] ) );
	dp.z = saturate( dot( vNormal, bumpBasis[2] ) );
	dp *= dp;
	return dp;
}

// Needs to match NormalDecodeMode_t enum in imaterialsystem.h
#define NORM_DECODE_NONE			0
#define NORM_DECODE_ATI2N			1
#define NORM_DECODE_ATI2N_ALPHA		2

float4 DecompressNormal( sampler NormalSampler, float2 tc, int nDecompressionMode, sampler AlphaSampler )
{
	float4 normalTexel = tex2D( NormalSampler, tc );
	float4 result;

	if ( nDecompressionMode == NORM_DECODE_NONE )
	{
		result = float4(normalTexel.xyz * 2.0f - 1.0f, normalTexel.a );
	}
	else if ( nDecompressionMode == NORM_DECODE_ATI2N )
	{
		result.xy = normalTexel.xy * 2.0f - 1.0f;
		result.z = sqrt( 1.0f - dot(result.xy, result.xy) );
		result.a = 1.0f;
	}
	else // ATI2N plus ATI1N for alpha
	{
		result.xy = normalTexel.xy * 2.0f - 1.0f;
		result.z = sqrt( 1.0f - dot(result.xy, result.xy) );
		result.a = tex2D( AlphaSampler, tc ).x;					// Note that this comes in on the X channel
	}

	return result;
}


float4 DecompressNormal( sampler NormalSampler, float2 tc, int nDecompressionMode )
{
	return DecompressNormal( NormalSampler, tc, nDecompressionMode, NormalSampler );
}


float3 NormalizeWithCubemap( samplerCUBE normalizeSampler, float3 input )
{
//	return texCUBE( normalizeSampler, input ) * 2.0f - 1.0f;
	return texCUBE( normalizeSampler, input ).xyz ;
}

/*
half4 EnvReflect( sampler envmapSampler,
				 sampler normalizeSampler,
				 float3 normal,
				 float3 eye,
				 float2 fresnelScaleBias )
{
	float3 normEye = NormalizeWithCubemap( normalizeSampler, eye );
	float fresnel = Fresnel( normal, normEye, fresnelScaleBias );
	float3 reflect = CalcReflectionVectorUnnormalized( normal, eye );
	return texCUBE( envmapSampler, reflect );
}
*/

#if defined( SHADER_MODEL_PS_3_0 )
// cScreenSize.xy contains { 1.0/w, 1.0/h }
// cScreenSize.zw contains { 0.5/w, 0.5/h }
float2 ComputeScreenPos( float2 vPos )
{
	return vPos * cScreenSize.xy + cScreenSize.zw;
}
#endif


// Vectorized smoothstep for doing three smoothsteps at once.  Used by uberlight
float3 smoothstep3( float3 edge0, float3 edge1, float3 OneOverWidth, float3 x )
{
	x = saturate((x - edge0) * OneOverWidth);	// Scale, bias and saturate x to the range of zero to one
	return x*x*(3-2*x);							// Evaluate polynomial
}


float CalcWaterFogAlpha( const float flWaterZ, const float flEyePosZ, const float flWorldPosZ, const float flProjPosZ, const float flFogOORange )
{
#if 0
	// This version is what you use if you want a line-integral throught he water for water fog.
//	float flDepthFromWater = flWaterZ - flWorldPosZ + 2.0f; // hackity hack . .this is for the DF_FUDGE_UP in view_scene.cpp
	float flDepthFromWater = flWaterZ - flWorldPosZ;

	// if flDepthFromWater < 0, then set it to 0
	// This is the equivalent of moving the vert to the water surface if it's above the water surface
	// We'll do this with the saturate at the end instead.
//	flDepthFromWater = max( 0.0f, flDepthFromWater );

	// Calculate the ratio of water fog to regular fog (ie. how much of the distance from the viewer
	// to the vert is actually underwater.
	float flDepthFromEye = flEyePosZ - flWorldPosZ;
	float f = (flDepthFromWater / flDepthFromEye) * flProjPosZ;

	// $tmp.w is now the distance that we see through water.
	return saturate( f * flFogOORange );
#else
	// This version is simply using the depth of the water to determine fog factor,
	// which is cheaper than doing the line integral and also fixes some problems with having 
	// a hard line on the shore when the water surface is viewed tangentially.
	// hackity hack . .the 2.0 is for the DF_FUDGE_UP in view_scene.cpp
	return saturate( ( flWaterZ - flWorldPosZ - 2.0f ) * flFogOORange );
#endif
}

HALF CalcPixelFogFactor( int iPIXELFOGTYPE, const float4 fogParams, const float3 vEyePos, const float3 vWorldPos, const float flProjPosZ )
{
	float retVal;
	if ( iPIXELFOGTYPE == PIXEL_FOG_TYPE_NONE )
	{
		retVal = 0.0f;
	}
	if ( iPIXELFOGTYPE == PIXEL_FOG_TYPE_RANGE ) //range fog, or no fog depending on fog parameters
	{
		// This is one only path that we go down for L4D.
		float flFogMaxDensity = fogParams.z;
		float flFogEndOverRange = fogParams.x;
		float flFogOORange = fogParams.w;
		retVal = CalcRangeFogFactorNonFixedFunction( vWorldPos, vEyePos, flFogMaxDensity, flFogEndOverRange, flFogOORange );
	}
	else if ( iPIXELFOGTYPE == PIXEL_FOG_TYPE_HEIGHT ) //height fog
	{
		retVal = CalcWaterFogAlpha( fogParams.y, vEyePos.z, vWorldPos.z, flProjPosZ, fogParams.w );
	}

	return retVal;
}

HALF CalcPixelFogFactorSupportsVertexFog( int iPIXELFOGTYPE, const float4 fogParams, const float3 vEyePos, const float3 vWorldPos, const float flProjPosZ, const HALF flVertexFogFactor )
{
	#if defined( DOPIXELFOG )
	{
		return CalcPixelFogFactor( iPIXELFOGTYPE, fogParams, vEyePos, vWorldPos, flProjPosZ );
	}
	#else
	{
		return flVertexFogFactor;
	}
	#endif
}

//g_FogParams not defined by default, but this is the same layout for every shader that does define it
#define g_FogEndOverRange	g_FogParams.x
#define g_WaterZ			g_FogParams.y
#define g_FogMaxDensity		g_FogParams.z
#define g_FogOORange		g_FogParams.w
float3 BlendPixelFog( const float3 vShaderColor, float pixelFogFactor, const float3 vFogColor, const int iPIXELFOGTYPE )
{
	if( iPIXELFOGTYPE == PIXEL_FOG_TYPE_RANGE ) //either range fog or no fog depending on fog parameters and whether this is ps20 or ps2b
	{
		#if !(defined(SHADER_MODEL_PS_1_1) || defined(SHADER_MODEL_PS_1_4) || defined(SHADER_MODEL_PS_2_0)) //Minimum requirement of ps2b
			return lerp( vShaderColor.rgb, vFogColor.rgb, pixelFogFactor * pixelFogFactor ); //squaring the factor will get the middle range mixing closer to hardware fog
		#else
			return vShaderColor;
		#endif
	}
	else if( iPIXELFOGTYPE == PIXEL_FOG_TYPE_HEIGHT )
	{
		return lerp( vShaderColor.rgb, vFogColor.rgb, pixelFogFactor );
	}
	else if( iPIXELFOGTYPE == PIXEL_FOG_TYPE_NONE )
	{
		return vShaderColor;
	}
}

HALF3 BlendPixelFogHalf( const HALF3 vShaderColor, HALF pixelFogFactor, const HALF3 vFogColor, const int iPIXELFOGTYPE )
{
	if( iPIXELFOGTYPE == PIXEL_FOG_TYPE_RANGE ) //either range fog or no fog depending on fog parameters and whether this is ps20 or ps2b
	{
		#if !(defined(SHADER_MODEL_PS_1_1) || defined(SHADER_MODEL_PS_1_4) || defined(SHADER_MODEL_PS_2_0)) //Minimum requirement of ps2b
			return lerp( vShaderColor.rgb, vFogColor.rgb, pixelFogFactor * pixelFogFactor ); //squaring the factor will get the middle range mixing closer to hardware fog
		#else
			return vShaderColor;
		#endif
	}
	else if( iPIXELFOGTYPE == PIXEL_FOG_TYPE_HEIGHT )
	{
		return lerp( vShaderColor.rgb, vFogColor.rgb, pixelFogFactor );
	}
	else if( iPIXELFOGTYPE == PIXEL_FOG_TYPE_NONE )
	{
		return vShaderColor;
	}
}

// NOTE: NO LONGER USED FOR SOFT PARTICLES! This is an old
// and now deprecated part of the shader pipeline.
// Here for backwards compat. - Graham
float SoftParticleDepth( float flDepth )
{
	return flDepth * OO_DESTALPHA_DEPTH_RANGE;
}


float DepthToDestAlpha( const float flProjZ )
{
	#if !(defined(SHADER_MODEL_PS_1_1) || defined(SHADER_MODEL_PS_1_4) || defined(SHADER_MODEL_PS_2_0)) //Minimum requirement of ps2b
		return SoftParticleDepth( flProjZ );
	#else
		return 1.0f;
	#endif
}

float4_color_return_type FinalOutput( const float4 vShaderColor, float pixelFogFactor, const int iPIXELFOGTYPE, const int iTONEMAP_SCALE_TYPE, const bool bWriteDepthToDestAlpha = false, const float flProjZ = 1.0f )
{
	float4 result;
	if( iTONEMAP_SCALE_TYPE == TONEMAP_SCALE_LINEAR )
	{
		result.rgb = vShaderColor.rgb * LINEAR_LIGHT_SCALE;
	}
	else if( iTONEMAP_SCALE_TYPE == TONEMAP_SCALE_GAMMA )
	{
		result.rgb = vShaderColor.rgb * GAMMA_LIGHT_SCALE;
	}
	else if( iTONEMAP_SCALE_TYPE == TONEMAP_SCALE_NONE )
	{
		result.rgb = vShaderColor.rgb;
	}
	
	if( bWriteDepthToDestAlpha )
		result.a = DepthToDestAlpha( flProjZ );
	else
		result.a = vShaderColor.a;

	if ( iPIXELFOGTYPE == PIXEL_FOG_TYPE_RANGE )
	{
		result.rgb = BlendPixelFog( result.rgb, pixelFogFactor, g_LinearFogColor.rgb, iPIXELFOGTYPE );
	}


	return ( float4_color_return_type )result;
}

float4_color_return_type FinalOutputHalf( const HALF4 vShaderColor, float pixelFogFactor, const int iPIXELFOGTYPE, const int iTONEMAP_SCALE_TYPE, const bool bWriteDepthToDestAlpha = false, const float flProjZ = 1.0f )
{
	HALF4 result;
	if( iTONEMAP_SCALE_TYPE == TONEMAP_SCALE_LINEAR )
	{
		result.rgb = vShaderColor.rgb * (HALF)LINEAR_LIGHT_SCALE;
	}
	else if( iTONEMAP_SCALE_TYPE == TONEMAP_SCALE_GAMMA )
	{
		result.rgb = vShaderColor.rgb * (HALF)GAMMA_LIGHT_SCALE;
	}
	else if( iTONEMAP_SCALE_TYPE == TONEMAP_SCALE_NONE )
	{
		result.rgb = vShaderColor.rgb;
	}
	
	if( bWriteDepthToDestAlpha )
		result.a = DepthToDestAlpha( flProjZ );
	else
		result.a = vShaderColor.a;

	if ( iPIXELFOGTYPE == PIXEL_FOG_TYPE_RANGE )
	{
		result.rgb = BlendPixelFogHalf( result.rgb, pixelFogFactor, g_LinearFogColor.rgb, iPIXELFOGTYPE );
	}

	return ( float4_color_return_type )result;
}

LPREVIEW_PS_OUT FinalOutput( const LPREVIEW_PS_OUT vShaderColor, float pixelFogFactor, const int iPIXELFOGTYPE, const int iTONEMAP_SCALE_TYPE )
{
	LPREVIEW_PS_OUT result;
	result.color = FinalOutput( vShaderColor.color, pixelFogFactor, iPIXELFOGTYPE, iTONEMAP_SCALE_TYPE );
	result.normal.rgb = vShaderColor.normal.rgb;
	result.normal.a = vShaderColor.normal.a;

	result.position.rgb = vShaderColor.position.rgb;
	result.position.a = vShaderColor.position.a;

	result.flags.rgb = vShaderColor.flags.rgb;
	result.flags.a = vShaderColor.flags.a;

	return result;
}


float RemapValClamped( float val, float A, float B, float C, float D)
{
	float cVal = (val - A) / (B - A);
	cVal = saturate( cVal );

	return C + (D - C) * cVal;
}


//===================================================================================//
// This is based on Natasha Tatarchuk's Parallax Occlusion Mapping (ATI)
//===================================================================================//
// INPUT:
//		inTexCoord: 
//			the texcoord for the height/displacement map before parallaxing
//
//		vParallax:
//			Compute initial parallax displacement direction:
//			float2 vParallaxDirection = normalize( vViewTS.xy );
//			float fLength = length( vViewTS );
//			float fParallaxLength = sqrt( fLength * fLength - vViewTS.z * vViewTS.z ) / vViewTS.z; 
//			Out.vParallax = vParallaxDirection * fParallaxLength * fProjectedBumpHeight;
//
//		vNormal:
//			tangent space normal
//
//		vViewW: 
//			float3 vViewW = /*normalize*/(mul( matViewInverse, float4( 0, 0, 0, 1)) - inPosition );
//
// OUTPUT:
//		the new texcoord after parallaxing
float2 CalcParallaxedTexCoord( float2 inTexCoord, float2 vParallax, float3 vNormal, 
							   float3 vViewW, sampler HeightMapSampler )
{
	const int nMinSamples = 8;
	const int nMaxSamples = 50;

   //  Normalize the incoming view vector to avoid artifacts:
//   vView = normalize( vView );
   vViewW = normalize( vViewW );
//   vLight = normalize( vLight );
   
   // Change the number of samples per ray depending on the viewing angle
   // for the surface. Oblique angles require smaller step sizes to achieve 
   // more accurate precision         
   int nNumSteps = (int) lerp( nMaxSamples, nMinSamples, dot( vViewW, vNormal ) );
      
   float4 cResultColor = float4( 0, 0, 0, 1 );
         
   //===============================================//
   // Parallax occlusion mapping offset computation //
   //===============================================//      
   float fCurrHeight = 0.0;
   float fStepSize   = 1.0 / (float) nNumSteps;
   float fPrevHeight = 1.0;
   float fNextHeight = 0.0;

   int nStepIndex = 0;
//   bool bCondition = true;
   
   float2 dx = ddx( inTexCoord );
   float2 dy = ddy( inTexCoord );
   
   float2 vTexOffsetPerStep = fStepSize * vParallax;
   
   float2 vTexCurrentOffset = inTexCoord;
   float fCurrentBound = 1.0;
   
   float x = 0;
   float y = 0;
   float xh = 0;
   float yh = 0;   
   
   float2 texOffset2 = 0;
   
   bool bCondition = true;
   while ( bCondition == true && nStepIndex < nNumSteps ) 
   {
      vTexCurrentOffset -= vTexOffsetPerStep;
      
      fCurrHeight = tex2Dgrad( HeightMapSampler, vTexCurrentOffset, dx, dy ).r;
            
      fCurrentBound -= fStepSize;
      
      if ( fCurrHeight > fCurrentBound ) 
      {                
         x  = fCurrentBound; 
         y  = fCurrentBound + fStepSize; 
         xh = fCurrHeight;
         yh = fPrevHeight;
         
         texOffset2 = vTexCurrentOffset - vTexOffsetPerStep;
                  
         bCondition = false;
      }
      else
      {
         nStepIndex++;
         fPrevHeight = fCurrHeight;
      }
     
   }   // End of while ( bCondition == true && nStepIndex > -1 )#else

   fCurrentBound -= fStepSize;
   
   float fParallaxAmount;
   float numerator = (x * (y - yh) - y * (x - xh));
   float denomenator = ((y - yh) - (x - xh));
	// avoid NaN generation
   if( ( numerator == 0.0f ) && ( denomenator == 0.0f ) )
   {
      fParallaxAmount = 0.0f;
   }
   else
   {
      fParallaxAmount = numerator / denomenator;
   }

   float2 vParallaxOffset = vParallax * (1 - fParallaxAmount );

   // Sample the height at the next possible step:
   fNextHeight = tex2Dgrad( HeightMapSampler, texOffset2, dx, dy ).r;
   
   // Original offset:
   float2 texSampleBase = inTexCoord - vParallaxOffset;

   return texSampleBase;

#if 0
   cResultColor.rgb = ComputeDiffuseColor( texSampleBase, vLight );
        
   float fBound = 1.0 - fStepSize * nStepIndex;
   if ( fNextHeight < fCurrentBound )
//    if( 0 )
   {
      //void DoIteration( in float2 vParallaxJittered, in float3 vLight, inout float4 cResultColor )
      //cResultColor.rgb = float3(1,0,0);
      DoIteration( vParallax + vPixelSize, vLight, fStepSize, inTexCoord, nStepIndex, dx, dy, fBound, cResultColor );
      DoIteration( vParallax - vPixelSize, vLight, fStepSize, inTexCoord, nStepIndex, dx, dy, fBound, cResultColor );
      DoIteration( vParallax + float2( -vPixelSize.x, vPixelSize.y ), vLight, fStepSize, inTexCoord, nStepIndex, dx, dy, fBound, cResultColor );
      DoIteration( vParallax + float2( vPixelSize.x, -vPixelSize.y ), vLight, fStepSize, inTexCoord, nStepIndex, dx, dy, fBound, cResultColor );

      cResultColor.rgb /= 5;
//      cResultColor.rgb = float3( 1.0f, 0.0f, 0.0f );
   }   // End of if ( fNextHeight < fCurrentBound )
  
#if DOSHADOWS
   {
      //============================================//
      // Soft shadow and self-occlusion computation //
      //============================================//
      // Compute the blurry shadows (note that this computation takes into 
      // account self-occlusion for shadow computation):
      float sh0 =  tex2D( sNormalMap, texSampleBase).w;
      float shA = (tex2D( sNormalMap, texSampleBase + inXY * 0.88 ).w - sh0 - 0.88 ) *  1 * fShadowSoftening;
      float sh9 = (tex2D( sNormalMap, texSampleBase + inXY * 0.77 ).w - sh0 - 0.77 ) *  2 * fShadowSoftening;
      float sh8 = (tex2D( sNormalMap, texSampleBase + inXY * 0.66 ).w - sh0 - 0.66 ) *  4 * fShadowSoftening;
      float sh7 = (tex2D( sNormalMap, texSampleBase + inXY * 0.55 ).w - sh0 - 0.55 ) *  6 * fShadowSoftening;
      float sh6 = (tex2D( sNormalMap, texSampleBase + inXY * 0.44 ).w - sh0 - 0.44 ) *  8 * fShadowSoftening;
      float sh5 = (tex2D( sNormalMap, texSampleBase + inXY * 0.33 ).w - sh0 - 0.33 ) * 10 * fShadowSoftening;
      float sh4 = (tex2D( sNormalMap, texSampleBase + inXY * 0.22 ).w - sh0 - 0.22 ) * 12 * fShadowSoftening;
      
      // Compute the actual shadow strength:
      float fShadow = 1 - max( max( max( max( max( max( shA, sh9 ), sh8 ), sh7 ), sh6 ), sh5 ), sh4 );

      cResultColor.rgb *= fShadow * 0.6 + 0.4;
   }
#endif
   
   return cResultColor;
#endif
}


//======================================//
// HSL Color space conversion routines  //
//======================================//

#define HUE          0
#define SATURATION   1
#define LIGHTNESS    2

// Convert from RGB to HSL color space
float4 RGBtoHSL( float4 inColor )
{
   float h, s;
   float flMax = max( inColor.r, max( inColor.g, inColor.b ) );
   float flMin = min( inColor.r, min( inColor.g, inColor.b ) );
   
   float l = (flMax + flMin) / 2.0f;
   
   if (flMax == flMin)   // achromatic case
   {
      s = h = 0;
   }
   else                  // chromatic case
   {
      // Next, calculate the hue
      float delta = flMax - flMin;
      
      // First, calculate the saturation
      if (l < 0.5f)      // If we're in the lower hexcone
      {
         s = delta/(flMax + flMin);
      }
      else
      {
         s = delta/(2 - flMax - flMin);
      }
      
      if ( inColor.r == flMax )
      {
         h = (inColor.g - inColor.b)/delta;      // color between yellow and magenta
      }
      else if ( inColor.g == flMax )
      {
         h = 2 + (inColor.b - inColor.r)/delta;  // color between cyan and yellow
      }
      else // blue must be max
      {
         h = 4 + (inColor.r - inColor.g)/delta;  // color between magenta and cyan
      }
      
      h *= 60.0f;
      
      if (h < 0.0f)
      {
         h += 360.0f;
      }
      
      h /= 360.0f;  
   }

   return float4 (h, s, l, 1.0f);
}

float HueToRGB( float v1, float v2, float vH )
{
   float fResult = v1;
   
   vH = fmod (vH + 1.0f, 1.0f);

   if ( ( 6.0f * vH ) < 1.0f )
   {
      fResult = ( v1 + ( v2 - v1 ) * 6.0f * vH );
   }
   else if ( ( 2.0f * vH ) < 1.0f )
   {
      fResult = ( v2 );
   }
   else if ( ( 3.0f * vH ) < 2.0f )
   {
      fResult = ( v1 + ( v2 - v1 ) * ( ( 2.0f / 3.0f ) - vH ) * 6.0f );
   }

   return fResult;
}

// Convert from HSL to RGB color space
float4 HSLtoRGB( float4 hsl )
{
   float r, g, b;
   float h = hsl[HUE];
   float s = hsl[SATURATION];
   float l = hsl[LIGHTNESS];

   if ( s == 0 )
   {
      r = g = b = l;
   }
   else
   {
      float v1, v2;
      
      if ( l < 0.5f )
         v2 = l * ( 1.0f + s );
      else
         v2 = ( l + s ) - ( s * l );

      v1 = 2 * l - v2;

      r = HueToRGB( v1, v2, h + ( 1.0f / 3.0f ) );
      g = HueToRGB( v1, v2, h );
      b = HueToRGB( v1, v2, h - ( 1.0f / 3.0f ) );
   }
  
   return float4( r, g, b, 1.0f );
}


// texture combining modes for combining base and detail/basetexture2
#define TCOMBINE_RGB_EQUALS_BASE_x_DETAILx2 0				// original mode
#define TCOMBINE_RGB_ADDITIVE 1								// base.rgb+detail.rgb*fblend
#define TCOMBINE_DETAIL_OVER_BASE 2
#define TCOMBINE_FADE 3										// straight fade between base and detail.
#define TCOMBINE_BASE_OVER_DETAIL 4                         // use base alpha for blend over detail
#define TCOMBINE_RGB_ADDITIVE_SELFILLUM 5                   // add detail color post lighting
#define TCOMBINE_RGB_ADDITIVE_SELFILLUM_THRESHOLD_FADE 6
#define TCOMBINE_MOD2X_SELECT_TWO_PATTERNS 7				// use alpha channel of base to select between mod2x channels in r+a of detail
#define TCOMBINE_MULTIPLY 8
#define TCOMBINE_MASK_BASE_BY_DETAIL_ALPHA 9                // use alpha channel of detail to mask base
#define TCOMBINE_SSBUMP_BUMP 10								// use detail to modulate lighting as an ssbump
#define TCOMBINE_SSBUMP_NOBUMP 11					// detail is an ssbump but use it as an albedo. shader does the magic here - no user needs to specify mode 11
#define TCOMBINE_NONE 12									// there is no detail texture

HALF4 TextureCombine( HALF4 baseColor, HALF4 detailColor, int combine_mode,
					   HALF fBlendFactor )
{
	if ( combine_mode == TCOMBINE_MOD2X_SELECT_TWO_PATTERNS)
	{
		HALF3 dc=lerp(detailColor.r,detailColor.a, baseColor.a);
		baseColor.rgb*=lerp(HALF3(1,1,1),2.0h*dc,fBlendFactor);
	}
	if ( combine_mode == TCOMBINE_RGB_EQUALS_BASE_x_DETAILx2)
		baseColor.rgb*=lerp(HALF3(1,1,1),2.0h*detailColor.rgb,fBlendFactor);
	if ( combine_mode == TCOMBINE_RGB_ADDITIVE )
 		baseColor.rgb += fBlendFactor * detailColor.rgb;
	if ( combine_mode == TCOMBINE_DETAIL_OVER_BASE )
	{
		HALF fblend=fBlendFactor * detailColor.a;
		baseColor.rgb = lerp( baseColor.rgb, detailColor.rgb, fblend);
	}
	if ( combine_mode == TCOMBINE_FADE )
	{
		baseColor = lerp( baseColor, detailColor, fBlendFactor);
	}
	if ( combine_mode == TCOMBINE_BASE_OVER_DETAIL )
	{
		HALF fblend=fBlendFactor * (1-baseColor.a);
		baseColor.rgb = lerp( baseColor.rgb, detailColor.rgb, fblend );
		baseColor.a = detailColor.a;
	}
	if ( combine_mode == TCOMBINE_MULTIPLY )
	{
		baseColor = lerp( baseColor, baseColor*detailColor, fBlendFactor);
	}

	if (combine_mode == TCOMBINE_MASK_BASE_BY_DETAIL_ALPHA )
	{
		baseColor.a = lerp( baseColor.a, baseColor.a*detailColor.a, fBlendFactor );
	}
	if ( combine_mode == TCOMBINE_SSBUMP_NOBUMP )
	{
		baseColor.rgb = baseColor.rgb * dot( detailColor.rgb, 2.0h/3.0h );
	}
	return baseColor;
}

float3 lerp5(float3 f1, float3 f2, float i1, float i2, float x)
{
  return f1+(f2-f1)*(x-i1)/(i2-i1);
}

HALF3 TextureCombinePostLighting( HALF3 lit_baseColor, HALF4 detailColor, int combine_mode,
								   HALF fBlendFactor )
{
	if ( combine_mode == TCOMBINE_RGB_ADDITIVE_SELFILLUM )
 		lit_baseColor += fBlendFactor * detailColor.rgb;
	if ( combine_mode == TCOMBINE_RGB_ADDITIVE_SELFILLUM_THRESHOLD_FADE )
	{
 		// fade in an unusual way - instead of fading out color, remap an increasing band of it from
 		// 0..1
		if ( fBlendFactor > 0.5h)
			lit_baseColor += min(1, (1.0h/fBlendFactor)*max(0, detailColor.rgb-(1-fBlendFactor) ) );
		else
			lit_baseColor += 2*fBlendFactor*2*max(0, detailColor.rgb-.5h);
	}
	return lit_baseColor;
}

#if ( defined( _X360 ) || defined ( _PS3 ) )		
float SampleHardwareDepth( sampler DepthSampler, float2 vDepthSampleCoords )
{
	float flSceneProjZ = 0.0f;
	
	#if ( defined( _PS3 ) )
	{
		float3 vSceneDepth = tex2D( DepthSampler, vDepthSampleCoords ).xyz;
		// There's a slightly faster, but less precise way to recover Z here if we need it - see the Cgc docs.
		vSceneDepth = round( vSceneDepth.xyz * 255.0f );
		float3 vDepthFactorPrecise = float3( 65536.0/16777215.0, 256.0/16777215.0, 1.0/16777215.0 );
		flSceneProjZ = dot( vSceneDepth.xyz, vDepthFactorPrecise );
	}
	#elif ( defined( _X360 ) )
	{
		float4 vSampledDepths;
		asm 
		{
			tfetch2D vSampledDepths.x___, vDepthSampleCoords, DepthSampler, OffsetX=0.5, OffsetY=0.5, MinFilter=point, MagFilter=point, MipFilter=point
		};
		flSceneProjZ = vSampledDepths.x;
		#if ( defined( REVERSE_DEPTH_ON_X360 ) )
		{
			flSceneProjZ = 1.0f - flSceneProjZ;
		}
		#endif
    }
	#endif
	
	return flSceneProjZ;
}
#endif

float linearize_depth(float d, float zNear, float zFar)
{
	return (2.0 * zNear) / (zFar + zNear - d * (zFar - zNear));
	
	//float z_n = 2.0 * d - 1.0;
	//return 2.0 * zNear * zFar / (zFar + zNear - z_n * (zFar - zNear));
	
	//return zNear * zFar / (zFar + d * (zNear - zFar));
}

// Performs depth feathering.
// vDepthBlendConstants is:
//	x - depth feathering scale
//	y - nearz
//	z - farz
// 	w - nothing
// Value is set by SetDepthFeatheringPixelShaderConstant
HALF DepthFeathering( sampler DepthSampler, const float4 vProjPos, float4 vDepthBlendConstants )
{
	float flNearZ = vDepthBlendConstants.y;
	float flFarZ = vDepthBlendConstants.z;
	
	float3 vProjPosDivW = vProjPos.xyz / vProjPos.w;
	float2 vScreenPos = vProjPosDivW.xy * g_vDepthFeatherViewportMad.xy + g_vDepthFeatherViewportMad.zw;
	
	float flSceneDepth = tex2Dlod( DepthSampler, float4(vScreenPos.xy, 0, 0) ).r;
	flSceneDepth = linearize_depth(flSceneDepth, flNearZ, flFarZ);
	
	float flSpriteDepth = linearize_depth(vProjPosDivW.z, flNearZ, flFarZ);

	float flFeatheredAlpha = abs(flSpriteDepth - flSceneDepth) * vDepthBlendConstants.x;
	//flFeatheredAlpha = max( smoothstep( 0.75f, 1.0f, flSceneDepth ), flFeatheredAlpha ); //as the sprite approaches the edge of our compressed depth space, the math stops working. So as the sprite approaches the far depth, smoothly remove feathering.
	flFeatheredAlpha = saturate( flFeatheredAlpha );

	return flFeatheredAlpha;
}

HALF ComputeCameraFade( float4 vProjPos, float flNearPlane = 7.0f )
{
#if ( defined( _X360 ) || defined ( _PS3 ) )		
	// Compute viewspace Z and W, just like depth feathering (which is currently only supported on the consoles, 
	// which is why I'm only computing the factor in viewspace on the consoles as well).
	float flSurfViewZ = dot( vProjPos, g_vDepthFeatherProjToViewZW[0] );
	float flSurfViewW = dot( vProjPos, g_vDepthFeatherProjToViewZW[1] );
	// Project to W=1.
	flSurfViewZ /= flSurfViewW;
	// Compute fade factor from viewspace Z.
	float flFadeFactorScale = .06f;
	flSurfViewZ = saturate( ( -flSurfViewZ - flNearPlane  ) * flFadeFactorScale );
	return flSurfViewZ * flSurfViewZ;
#else
	return smoothstep( 0.0f, 1.0f, saturate( vProjPos.z * 0.025f ) );
#endif	
}

#define ORDERED_DITHER_MAGNITUDE .008f

float3 ScreenSpaceOrderedDither( float2 vScreenPos )
{
	if (0)
	{
		// No dithering.
		return float3(0.0f, 0.0f, 0.0f);
	}
	else if (1)
	{
		// Iestyn's RGB dither (3 extra instructions).
	    float3 vDither = dot( float2(171, 231), vScreenPos );
    	vDither = frac( vDither / float3( 103, 71, 97 ) ) - 0.5f;
		return ( vDither / 255 ) * .175f;
	}
	else if (0)
	{
		// 2x2 ordered dither.
		vScreenPos = frac( vScreenPos * .5f ) * 2.0f;
		return ( ( vScreenPos.y * 3.0f + ( vScreenPos.y * 2.0f - 1.0f ) * vScreenPos.x * -2.0f ) - 2.0f ) * ( ORDERED_DITHER_MAGNITUDE / 4.0f );
	}
	else		
	{
		// 2x2 ordered dither (unoptimized - ~5 extra instructions).
		float3 vOutput = float3(0, 0, 0);
		
		int2 vDitherPhase = frac(vScreenPos * .5f) * 2.0f;
		float flMagnitude = ORDERED_DITHER_MAGNITUDE * (1.0f/4.0f);
		if (vDitherPhase.x)
		{
			if (vDitherPhase.y)
			{
				// 11: 1
				vOutput.xyz += float3(1.0f, 1.0f, 1.0f) * flMagnitude;
			}
			else
			{
				// 10: 2
				vOutput.xyz += float3(2.0f, 2.0f, 2.0f) * flMagnitude;
			}
		}
		else
		{
			if (vDitherPhase.y)
			{
				// 01: 3
				vOutput.xyz += float3(3.0f, 3.0f, 3.0f) * flMagnitude;
			}
			else
			{
				// 00: 0
				//vOutput = float3(0.0f, 0.0f, 0.0f);
			}
		}
		// Output biasing to match Iestyn's dither.
		vOutput -= float3(2.0f, 2.0f, 2.0f) * flMagnitude;
		return vOutput;
	}		
}

// a "mipless tex2D" function, for sampling lightmaps, mainly. - Graham
float4 tex2Dnomip(sampler s, float2 uv)
{
	return tex2Dlod(s, float4(uv.x, uv.y, 0, 0));
}

#define PANEL_TOPLEFT		0
#define PANEL_TOPRIGHT		1
#define PANEL_BOTTOMLEFT	2
#define PANEL_BOTTOMRIGHT	3
// debug function, returns either 0, 1, 2 or 3, depending on the quadrant of the screen
//
//	int iPanel = Screenspace2x2Panel(i.baseCoords);
//	if (iPanel == PANEL_TOPLEFT)
//	{
//	}
//	else if (iPanel == PANEL_TOPRIGHT)
//	{
//	}
//	else if (iPanel == PANEL_BOTTOMLEFT)
//	{
//	}
//	else if (iPanel = PANEL_BOTTOMRIGHT)
//	{
//	}
int Screenspace2x2Panel(float2 vScreenSpaceTexCoord)
{
	return int(dot(floor(vScreenSpaceTexCoord * 2.0f), float2(1.0f, 2.0f)));
}

// Performs a cube lookup fix.
// Logic copied from CMFT.
// v - current lookup coordinates (texCUBElod flavor)
// cube_size - the current size of this cubemap (in pixels)
float4 FixCubeLookupSeams(float4 v, float cube_size)
{
    float ax = abs(v.x);
    float ay = abs(v.y);
    float az = abs(v.z);
    float vmax = max(max(ax, ay), az);
    float scale = 1.0 - exp2(v.w) / cube_size;
    if (ax != vmax) { v.x *= scale; }
    if (ay != vmax) { v.y *= scale; }
    if (az != vmax) { v.z *= scale; }
    return v;
}

// Performs a cube lookup fix.
// Logic copied from CMFT.
// v - current lookup coordinates (texCUBE flavor)
// lod - target LOD
// cube_size - the current size of this cubemap (in pixels)
float4 FixCubeLookupSeams(float3 v, float lod, float cube_size)
{
	return FixCubeLookupSeams(float4(v, lod), cube_size);
}

#endif //#ifndef COMMON_PS_FXC_H_


// Superellipse soft clipping
//
// Input:
//   - Point Q on the x-y plane
//   - The equations of two superellipses (with major/minor axes given by
//     a,b and A,B for the inner and outer ellipses, respectively)
//   - This is changed a bit from the original RenderMan code to be better vectorized
//
// Return value:
//   - 0 if Q was inside the inner ellipse
//   - 1 if Q was outside the outer ellipse
//   - smoothly varying from 0 to 1 in between
float2 ClipSuperellipse(float2 Q,			// Point on the xy plane
	float4 aAbB,		// Dimensions of superellipses
	float2 rounds)	// Same roundness for both ellipses
{
	float2 qr, Qabs = abs(Q);				// Project to +x +y quadrant

	float2 bx_Bx = Qabs.x * aAbB.zw;
	float2 ay_Ay = Qabs.y * aAbB.xy;

	qr.x = pow(pow(bx_Bx.x, rounds.x) + pow(ay_Ay.x, rounds.x), rounds.y);  // rounds.x = 2 / roundness
	qr.y = pow(pow(bx_Bx.y, rounds.x) + pow(ay_Ay.y, rounds.x), rounds.y);  // rounds.y = -roundness/2

	return qr * aAbB.xy * aAbB.zw;
}

// Volumetric light shaping
//
// Inputs:
//   - the point being shaded, in the local light space
//   - all information about the light shaping, including z smooth depth
//     clipping, superellipse xy shaping, and distance falloff.
// Return value:
//   - attenuation factor based on the falloff and shaping
float uberlight(float3 PL,					// Point in light space

	float3 smoothEdge0,			// edge0 for three smooth steps
	float3 smoothEdge1,			// edge1 for three smooth steps
	float3 smoothOneOverWidth,	// width of three smooth steps

	float2 shear,				// shear in X and Y
	float4 aAbB,				// Superellipse dimensions
	float2 rounds)				// two functions of roundness packed together
{
	float2 qr = ClipSuperellipse((PL.xy / PL.z) - shear, aAbB, rounds);

	smoothEdge0.x = qr.x;					// Fill in the dynamic parts of the smoothsteps
	smoothEdge1.x = qr.y;					// The other components are pre-computed outside of the shader
	smoothOneOverWidth.x = 1.0f / (qr.y - qr.x);
	float3 x = float3(1, PL.z, PL.z);

	float3 atten3 = smoothstep3(smoothEdge0, smoothEdge1, smoothOneOverWidth, x);

	// Modulate the three resulting attenuations (flipping the sense of the attenuation from the superellipse and the far clip)
	return (1.0f - atten3.x) * atten3.y * (1.0f - atten3.z);
}

#define FLASHLIGHT_SHADOW_TEXTURE_RESOLUTION ( 1024.0f )

// JasonM - TODO: remove this simpleton version
float DoShadow(sampler DepthSampler, float4 texCoord)
{
	const float g_flShadowBias = 0.0005f;
	float2 uoffset = float2(0.5f / FLASHLIGHT_SHADOW_TEXTURE_RESOLUTION, 0.0f);
	float2 voffset = float2(0.0f, 0.5f / FLASHLIGHT_SHADOW_TEXTURE_RESOLUTION);
	float3 projTexCoord = texCoord.xyz / texCoord.w;
	float4 flashlightDepth = float4(tex2D(DepthSampler, projTexCoord.xy + uoffset + voffset).x,
		tex2D(DepthSampler, projTexCoord.xy + uoffset - voffset).x,
		tex2D(DepthSampler, projTexCoord.xy - uoffset + voffset).x,
		tex2D(DepthSampler, projTexCoord.xy - uoffset - voffset).x);

#	if ( defined( REVERSE_DEPTH_ON_X360 ) )
	{
		flashlightDepth = 1.0f - flashlightDepth;
	}
#	endif

	float shadowed = 0.0f;
	float z = texCoord.z / texCoord.w;
	float4 dz = float4(z, z, z, z) - (flashlightDepth + float4(g_flShadowBias, g_flShadowBias, g_flShadowBias, g_flShadowBias));
	float4 shadow = float4(0.25f, 0.25f, 0.25f, 0.25f);

	if (dz.x <= 0.0f)
		shadowed += shadow.x;
	if (dz.y <= 0.0f)
		shadowed += shadow.y;
	if (dz.z <= 0.0f)
		shadowed += shadow.z;
	if (dz.w <= 0.0f)
		shadowed += shadow.w;

	return shadowed;
}


float DoShadowNvidiaRAWZOneTap(sampler DepthSampler, const float4 shadowMapPos)
{
	float ooW = 1.0f / shadowMapPos.w;								// 1 / w
	float3 shadowMapCenter_objDepth = shadowMapPos.xyz * ooW;		// Do both projections at once

	float2 shadowMapCenter = shadowMapCenter_objDepth.xy;			// Center of shadow filter
	float objDepth = shadowMapCenter_objDepth.z;					// Object depth in shadow space

	float fDepth = dot(tex2D(DepthSampler, shadowMapCenter).arg, float3(0.996093809371817670572857294849, 0.0038909914428586627756752238080039, 1.5199185323666651467481343000015e-5));

	return fDepth > objDepth;
}


float DoShadowNvidiaRAWZ(sampler DepthSampler, const float4 shadowMapPos)
{
	float fE = 1.0f / FLASHLIGHT_SHADOW_TEXTURE_RESOLUTION;	 // Epsilon

	float ooW = 1.0f / shadowMapPos.w;								// 1 / w
	float3 shadowMapCenter_objDepth = shadowMapPos.xyz * ooW;		// Do both projections at once

	float2 shadowMapCenter = shadowMapCenter_objDepth.xy;			// Center of shadow filter
	float objDepth = shadowMapCenter_objDepth.z;					// Object depth in shadow space

	float4 vDepths;
	vDepths.x = dot(tex2D(DepthSampler, shadowMapCenter + float2(fE, fE)).arg, float3(0.996093809371817670572857294849, 0.0038909914428586627756752238080039, 1.5199185323666651467481343000015e-5));
	vDepths.y = dot(tex2D(DepthSampler, shadowMapCenter + float2(-fE, fE)).arg, float3(0.996093809371817670572857294849, 0.0038909914428586627756752238080039, 1.5199185323666651467481343000015e-5));
	vDepths.z = dot(tex2D(DepthSampler, shadowMapCenter + float2(fE, -fE)).arg, float3(0.996093809371817670572857294849, 0.0038909914428586627756752238080039, 1.5199185323666651467481343000015e-5));
	vDepths.w = dot(tex2D(DepthSampler, shadowMapCenter + float2(-fE, -fE)).arg, float3(0.996093809371817670572857294849, 0.0038909914428586627756752238080039, 1.5199185323666651467481343000015e-5));

	return dot(vDepths > objDepth.xxxx, float4(0.25, 0.25, 0.25, 0.25));
}

float DoShadowNvidiaCheap(sampler DepthSampler, const float4 shadowMapPos)
{
	float fTexelEpsilon = 1.0f / FLASHLIGHT_SHADOW_TEXTURE_RESOLUTION;

	float ooW = 1.0f / shadowMapPos.w;								// 1 / w
	float3 shadowMapCenter_objDepth = shadowMapPos.xyz * ooW;		// Do both projections at once

	float2 shadowMapCenter = shadowMapCenter_objDepth.xy;			// Center of shadow filter
	float objDepth = shadowMapCenter_objDepth.z;					// Object depth in shadow space

	float4 vTaps;
	vTaps.x = tex2Dproj(DepthSampler, float4(shadowMapCenter + float2(fTexelEpsilon, fTexelEpsilon), objDepth, 1)).x;
	vTaps.y = tex2Dproj(DepthSampler, float4(shadowMapCenter + float2(-fTexelEpsilon, fTexelEpsilon), objDepth, 1)).x;
	vTaps.z = tex2Dproj(DepthSampler, float4(shadowMapCenter + float2(fTexelEpsilon, -fTexelEpsilon), objDepth, 1)).x;
	vTaps.w = tex2Dproj(DepthSampler, float4(shadowMapCenter + float2(-fTexelEpsilon, -fTexelEpsilon), objDepth, 1)).x;

	return dot(vTaps, float4(0.25, 0.25, 0.25, 0.25));
}

float DoShadowNvidiaPCF3x3Box(sampler DepthSampler, const float3 vProjCoords)
{
	float fTexelEpsilon = 1.0f / FLASHLIGHT_SHADOW_TEXTURE_RESOLUTION;

	//float ooW = 1.0f / shadowMapPos.w;								// 1 / w
	//float3 shadowMapCenter_objDepth = shadowMapPos.xyz * ooW;		// Do both projections at once
	float3 shadowMapCenter_objDepth = vProjCoords;

	float2 shadowMapCenter = shadowMapCenter_objDepth.xy;			// Center of shadow filter
	float objDepth = shadowMapCenter_objDepth.z;					// Object depth in shadow space

	float4 vOneTaps;
	vOneTaps.x = tex2Dproj(DepthSampler, float4(shadowMapCenter + float2(fTexelEpsilon, fTexelEpsilon), objDepth, 1)).x;
	vOneTaps.y = tex2Dproj(DepthSampler, float4(shadowMapCenter + float2(-fTexelEpsilon, fTexelEpsilon), objDepth, 1)).x;
	vOneTaps.z = tex2Dproj(DepthSampler, float4(shadowMapCenter + float2(fTexelEpsilon, -fTexelEpsilon), objDepth, 1)).x;
	vOneTaps.w = tex2Dproj(DepthSampler, float4(shadowMapCenter + float2(-fTexelEpsilon, -fTexelEpsilon), objDepth, 1)).x;
	float flOneTaps = dot(vOneTaps, float4(1.0f / 9.0f, 1.0f / 9.0f, 1.0f / 9.0f, 1.0f / 9.0f));

	float4 vTwoTaps;
	vTwoTaps.x = tex2Dproj(DepthSampler, float4(shadowMapCenter + float2(fTexelEpsilon, 0), objDepth, 1)).x;
	vTwoTaps.y = tex2Dproj(DepthSampler, float4(shadowMapCenter + float2(-fTexelEpsilon, 0), objDepth, 1)).x;
	vTwoTaps.z = tex2Dproj(DepthSampler, float4(shadowMapCenter + float2(0, -fTexelEpsilon), objDepth, 1)).x;
	vTwoTaps.w = tex2Dproj(DepthSampler, float4(shadowMapCenter + float2(0, -fTexelEpsilon), objDepth, 1)).x;
	float flTwoTaps = dot(vTwoTaps, float4(1.0f / 9.0f, 1.0f / 9.0f, 1.0f / 9.0f, 1.0f / 9.0f));

	float flCenterTap = tex2Dproj(DepthSampler, float4(shadowMapCenter, objDepth, 1)).x * (1.0f / 9.0f);

	// Sum all 9 Taps
	return flOneTaps + flTwoTaps + flCenterTap;
}

// 1 2 1
// 2 4 2
// 1 2 1
float DoShadowNvidiaPCF3x3Gaussian(sampler DepthSampler, const float3 shadowMapPos)
{
	float fTexelEpsilon = 1.0f / FLASHLIGHT_SHADOW_TEXTURE_RESOLUTION;

	float3 shadowMapCenter_objDepth = shadowMapPos.xyz;

	float2 shadowMapCenter = shadowMapCenter_objDepth.xy;			// Center of shadow filter
	float objDepth = shadowMapCenter_objDepth.z;					// Object depth in shadow space

	float4 vOneTaps;
	vOneTaps.x = tex2Dproj(DepthSampler, float4(shadowMapCenter + float2(fTexelEpsilon, fTexelEpsilon), objDepth, 1)).x;
	vOneTaps.y = tex2Dproj(DepthSampler, float4(shadowMapCenter + float2(-fTexelEpsilon, fTexelEpsilon), objDepth, 1)).x;
	vOneTaps.z = tex2Dproj(DepthSampler, float4(shadowMapCenter + float2(fTexelEpsilon, -fTexelEpsilon), objDepth, 1)).x;
	vOneTaps.w = tex2Dproj(DepthSampler, float4(shadowMapCenter + float2(-fTexelEpsilon, -fTexelEpsilon), objDepth, 1)).x;
	float flOneTaps = dot(vOneTaps, float4(1.0f / 16.0f, 1.0f / 16.0f, 1.0f / 16.0f, 1.0f / 16.0f));

	float4 vTwoTaps;
	vTwoTaps.x = tex2Dproj(DepthSampler, float4(shadowMapCenter + float2(fTexelEpsilon, 0), objDepth, 1)).x;
	vTwoTaps.y = tex2Dproj(DepthSampler, float4(shadowMapCenter + float2(-fTexelEpsilon, 0), objDepth, 1)).x;
	vTwoTaps.z = tex2Dproj(DepthSampler, float4(shadowMapCenter + float2(0, -fTexelEpsilon), objDepth, 1)).x;
	vTwoTaps.w = tex2Dproj(DepthSampler, float4(shadowMapCenter + float2(0, fTexelEpsilon), objDepth, 1)).x;
	float flTwoTaps = dot(vTwoTaps, float4(2.0f / 16.0f, 2.0f / 16.0f, 2.0f / 16.0f, 2.0f / 16.0f));

	float flCenterTap = tex2Dproj(DepthSampler, float4(shadowMapCenter, objDepth, 1)).x * float(4.0f / 16.0f);

	// Sum all 9 Taps
	return flOneTaps + flTwoTaps + flCenterTap;
}

//
//	1	4	7	4	1
//	4	20	33	20	4
//	7	33	55	33	7
//	4	20	33	20	4
//	1	4	7	4	1
//
float DoShadowNvidiaPCF5x5GaussianPC(sampler DepthSampler, const float3 vProjCoords)
{
	float flTexelEpsilon = 1.0f / FLASHLIGHT_SHADOW_TEXTURE_RESOLUTION;
	float flTwoTexelEpsilon = 2.0f * flTexelEpsilon;

	//float ooW = 1.0f / shadowMapPos.w;								// 1 / w
	float3 shadowMapCenter_objDepth = vProjCoords;//shadowMapPos.xyz * ooW;		// Do both projections at once

	float2 shadowMapCenter = shadowMapCenter_objDepth.xy;			// Center of shadow filter
	float objDepth = shadowMapCenter_objDepth.z;					// Object depth in shadow space

	float4 c0 = float4(1.0f / 331.0f, 7.0f / 331.0f, 4.0f / 331.0f, 20.0f / 331.0f);
	float4 c1 = float4(33.0f / 331.0f, 55.0f / 331.0f, -flTexelEpsilon, 0.0f);
	float4 c2 = float4(flTwoTexelEpsilon, -flTwoTexelEpsilon, 0.0f, flTexelEpsilon);
	float4 c3 = float4(flTexelEpsilon, -flTexelEpsilon, flTwoTexelEpsilon, -flTwoTexelEpsilon);

	float4 vOneTaps;
	vOneTaps.x = tex2Dproj(DepthSampler, float4(shadowMapCenter + c2.xx, objDepth, 1)).x;	//  2  2
	vOneTaps.y = tex2Dproj(DepthSampler, float4(shadowMapCenter + c2.yx, objDepth, 1)).x;	// -2  2
	vOneTaps.z = tex2Dproj(DepthSampler, float4(shadowMapCenter + c2.xy, objDepth, 1)).x;	//  2 -2
	vOneTaps.w = tex2Dproj(DepthSampler, float4(shadowMapCenter + c2.yy, objDepth, 1)).x;	// -2 -2
	float flSum = dot(vOneTaps, c0.xxxx);

	float4 vSevenTaps;
	vSevenTaps.x = tex2Dproj(DepthSampler, float4(shadowMapCenter + c2.xz, objDepth, 1)).x;	//  2 0
	vSevenTaps.y = tex2Dproj(DepthSampler, float4(shadowMapCenter + c2.yz, objDepth, 1)).x;	// -2 0
	vSevenTaps.z = tex2Dproj(DepthSampler, float4(shadowMapCenter + c2.zx, objDepth, 1)).x;	// 0 2
	vSevenTaps.w = tex2Dproj(DepthSampler, float4(shadowMapCenter + c2.zy, objDepth, 1)).x;	// 0 -2
	flSum += dot(vSevenTaps, c0.yyyy);

	float4 vFourTapsA, vFourTapsB;
	vFourTapsA.x = tex2Dproj(DepthSampler, float4(shadowMapCenter + c2.xw, objDepth, 1)).x;	// 2 1
	vFourTapsA.y = tex2Dproj(DepthSampler, float4(shadowMapCenter + c2.wx, objDepth, 1)).x;	// 1 2
	vFourTapsA.z = tex2Dproj(DepthSampler, float4(shadowMapCenter + c3.yz, objDepth, 1)).x;	// -1 2
	vFourTapsA.w = tex2Dproj(DepthSampler, float4(shadowMapCenter + c3.wx, objDepth, 1)).x;	// -2 1
	vFourTapsB.x = tex2Dproj(DepthSampler, float4(shadowMapCenter + c3.wy, objDepth, 1)).x;	// -2 -1
	vFourTapsB.y = tex2Dproj(DepthSampler, float4(shadowMapCenter + c3.yw, objDepth, 1)).x;	// -1 -2
	vFourTapsB.z = tex2Dproj(DepthSampler, float4(shadowMapCenter + c3.xw, objDepth, 1)).x;	// 1 -2
	vFourTapsB.w = tex2Dproj(DepthSampler, float4(shadowMapCenter + c3.zy, objDepth, 1)).x;	// 2 -1
	flSum += dot(vFourTapsA, c0.zzzz);
	flSum += dot(vFourTapsB, c0.zzzz);

	float4 v20Taps;
	v20Taps.x = tex2Dproj(DepthSampler, float4(shadowMapCenter + c3.xx, objDepth, 1)).x;	// 1 1
	v20Taps.y = tex2Dproj(DepthSampler, float4(shadowMapCenter + c3.yx, objDepth, 1)).x;	// -1 1
	v20Taps.z = tex2Dproj(DepthSampler, float4(shadowMapCenter + c3.xy, objDepth, 1)).x;	// 1 -1
	v20Taps.w = tex2Dproj(DepthSampler, float4(shadowMapCenter + c3.yy, objDepth, 1)).x;	// -1 -1
	flSum += dot(v20Taps, c0.wwww);

	float4 v33Taps;
	v33Taps.x = tex2Dproj(DepthSampler, float4(shadowMapCenter + c2.wz, objDepth, 1)).x;	// 1 0
	v33Taps.y = tex2Dproj(DepthSampler, float4(shadowMapCenter + c1.zw, objDepth, 1)).x;	// -1 0
	v33Taps.z = tex2Dproj(DepthSampler, float4(shadowMapCenter + c1.wz, objDepth, 1)).x;	// 0 -1
	v33Taps.w = tex2Dproj(DepthSampler, float4(shadowMapCenter + c2.zw, objDepth, 1)).x;	// 0 1
	flSum += dot(v33Taps, c1.xxxx);

	flSum += tex2Dproj(DepthSampler, float4(shadowMapCenter, objDepth, 1)).x * c1.yyyy;

	flSum = pow(flSum, 1.4f);

	return flSum;
}

float DoShadowATICheap(sampler DepthSampler, const float4 shadowMapPos)
{
	float2 shadowMapCenter = shadowMapPos.xy / shadowMapPos.w;
	float objDepth = shadowMapPos.z / shadowMapPos.w;
	float fSampleDepth = tex2D(DepthSampler, shadowMapCenter).x;

	objDepth = min(objDepth, 0.99999); //HACKHACK: On 360, surfaces at or past the far flashlight plane have an abrupt cutoff. This is temp until a smooth falloff is implemented

	return fSampleDepth > objDepth;
}


// Smooth filter using ATI Fetch 4
float DoShadowATIFetch4(sampler DepthSampler, const float3 vProjCoords)
{
	// This should only ever get run on a ps_3_0 part
#if ( !defined( SHADER_MODEL_PS_3_0 ) )
	{
		return 1.0f;
	}
#endif

	float4  shadowMapVals[4];
	float4	shadowMapWeights[4];
	// Important: This shader was originally in DoTA. To get this shader working in Portal2, I had to eliminate the -.5f offsets and weird swizzle.
	// I'm not positive, but the min/mag filter settings must differ between the two titles, which might account for the difference?
	float4  quadOffsets[4] =
	{
		{ -1.0f, -1.0f, 0, 0 },
		{  1.0f, -1.0f, 0, 0 },
		{ -1.0f,  1.0f, 0, 0 },
		{  1.0f,  1.0f, 0, 0 },
	};

	float3 shadowMapCenter_objDepth = vProjCoords;
	float2 shadowMapCenter = shadowMapCenter_objDepth.xy;			// Center of shadow filter
	float objDepth = shadowMapCenter_objDepth.z;					// Object depth in shadow space
	float4 vFullTexelOffset = float4(1.0 / FLASHLIGHT_SHADOW_TEXTURE_RESOLUTION, 1.0 / FLASHLIGHT_SHADOW_TEXTURE_RESOLUTION, 0.0, 0.0);

	float2 vTexRes = float2(FLASHLIGHT_SHADOW_TEXTURE_RESOLUTION, FLASHLIGHT_SHADOW_TEXTURE_RESOLUTION);

	// Fetch 4 2x2 quads
	shadowMapVals[0] = tex2D(DepthSampler, shadowMapCenter + (vFullTexelOffset * quadOffsets[0]));
	shadowMapVals[1] = tex2D(DepthSampler, shadowMapCenter + (vFullTexelOffset * quadOffsets[1]));
	shadowMapVals[2] = tex2D(DepthSampler, shadowMapCenter + (vFullTexelOffset * quadOffsets[2]));
	shadowMapVals[3] = tex2D(DepthSampler, shadowMapCenter + (vFullTexelOffset * quadOffsets[3]));

	// Fraction component of projected coordinates
	float2 pFrac = frac(shadowMapCenter * vTexRes);

	shadowMapWeights[0] = float4(1, 1 - pFrac.x, 1, 1 - pFrac.x);
	shadowMapWeights[1] = float4(pFrac.x, 1, pFrac.x, 1);
	shadowMapWeights[2] = float4(1, 1 - pFrac.x, 1, 1 - pFrac.x);
	shadowMapWeights[3] = float4(pFrac.x, 1, pFrac.x, 1);

	shadowMapWeights[0] *= float4(1 - pFrac.y, 1, 1, 1 - pFrac.y);
	shadowMapWeights[1] *= float4(1 - pFrac.y, 1, 1, 1 - pFrac.y);
	shadowMapWeights[2] *= float4(1, pFrac.y, pFrac.y, 1);
	shadowMapWeights[3] *= float4(1, pFrac.y, pFrac.y, 1);

	// Projective distance from z plane in view coords
	float flDist = objDepth - 0.005;
	float4 dist = float4(flDist, flDist, flDist, flDist);

	float4 inLight = (dist < shadowMapVals[0]);
	float percentInLight = dot(inLight, shadowMapWeights[0]);

	inLight = (dist < shadowMapVals[1]);
	percentInLight += dot(inLight, shadowMapWeights[1]);

	inLight = (dist < shadowMapVals[2]);
	percentInLight += dot(inLight, shadowMapWeights[2]);

	inLight = (dist < shadowMapVals[3]);
	percentInLight += dot(inLight, shadowMapWeights[3]);

	// Sum of weights is 9 since border taps are bilinearly filtered
	return (1.0f / 9.0f) * percentInLight;
}

// Bilinear Percentage Closer Filtering, fetching depths and manually doing the four compares and the bilerp
float DoShadowATIBilinear(sampler DepthSampler, const float3 vProjCoords)
{
	float2 vPositionLs = vProjCoords.xy;
	float flComparisonDepth = vProjCoords.z;

	// Emulate bilinear PCF - shader originally from source2 (src/shaders/include/sun_shadowing.fxc).
	float flSunShadowingShadowTextureWidth = FLASHLIGHT_SHADOW_TEXTURE_RESOLUTION;
	float flSunShadowingShadowTextureHeight = FLASHLIGHT_SHADOW_TEXTURE_RESOLUTION;
	float flSunShadowingInvShadowTextureWidth = 1.0f / FLASHLIGHT_SHADOW_TEXTURE_RESOLUTION;
	float flSunShadowingInvShadowTextureHeight = 1.0f / FLASHLIGHT_SHADOW_TEXTURE_RESOLUTION;

	float2 vFracPositionLs = frac(vPositionLs * float2(flSunShadowingShadowTextureWidth, flSunShadowingShadowTextureHeight));
	float2 vSamplePositionLs = vPositionLs - vFracPositionLs * float2(flSunShadowingInvShadowTextureWidth, flSunShadowingInvShadowTextureHeight);

	float4 vCmpSamples;
	vCmpSamples.x = tex2D(DepthSampler, vSamplePositionLs + float2(0.0f * flSunShadowingInvShadowTextureWidth, 0.0f * flSunShadowingInvShadowTextureHeight));
	vCmpSamples.y = tex2D(DepthSampler, vSamplePositionLs + float2(1.0f * flSunShadowingInvShadowTextureWidth, 0.0f * flSunShadowingInvShadowTextureHeight));
	vCmpSamples.z = tex2D(DepthSampler, vSamplePositionLs + float2(0.0f * flSunShadowingInvShadowTextureWidth, 1.0f * flSunShadowingInvShadowTextureHeight));
	vCmpSamples.w = tex2D(DepthSampler, vSamplePositionLs + float2(1.0f * flSunShadowingInvShadowTextureWidth, 1.0f * flSunShadowingInvShadowTextureHeight));

	vCmpSamples = vCmpSamples > flComparisonDepth;

	float4 vFactors = float4((1.0f - vFracPositionLs.x) * (1.0f - vFracPositionLs.y), vFracPositionLs.x * (1.0f - vFracPositionLs.y),
		(1.0f - vFracPositionLs.x) * vFracPositionLs.y, vFracPositionLs.x * vFracPositionLs.y);

	return dot(vCmpSamples, vFactors);
}

// Poisson disc, randomly rotated at different UVs
float DoShadowPoisson16Sample(sampler DepthSampler, sampler RandomRotationSampler, const float3 vProjCoords, const float2 vScreenPos, const float4 vShadowTweaks, bool bNvidiaHardwarePCF, bool bFetch4)
{
	float2 vPoissonOffset[8] = { float2(0.3475f,  0.0042f), float2(0.8806f,  0.3430f), float2(-0.0041f, -0.6197f), float2(0.0472f,  0.4964f),
								 float2(-0.3730f,  0.0874f), float2(-0.9217f, -0.3177f), float2(-0.6289f,  0.7388f), float2(0.5744f, -0.7741f) };

	float flScaleOverMapSize = vShadowTweaks.x * 2;		// Tweak parameters to shader
	float2 vNoiseOffset = vShadowTweaks.zw;
	float4 vLightDepths = 0, accum = 0.0f;
	float2 rotOffset = 0;

	float2 shadowMapCenter = vProjCoords.xy;			// Center of shadow filter
	float objDepth = min(vProjCoords.z, 0.99999);		// Object depth in shadow space

	// 2D Rotation Matrix setup
	float3 RMatTop = 0, RMatBottom = 0;
#if defined(SHADER_MODEL_PS_2_0) || defined(SHADER_MODEL_PS_2_B) || defined(SHADER_MODEL_PS_3_0)
	RMatTop.xy = tex2D(RandomRotationSampler, cFlashlightScreenScale.xy * (vScreenPos * 0.5 + 0.5) + vNoiseOffset) * 2.0 - 1.0;
	RMatBottom.xy = float2(-1.0, 1.0) * RMatTop.yx;	// 2x2 rotation matrix in 4-tuple
#endif

	RMatTop *= flScaleOverMapSize;				// Scale up kernel while accounting for texture resolution
	RMatBottom *= flScaleOverMapSize;

	RMatTop.z = shadowMapCenter.x;				// To be added in d2adds generated below
	RMatBottom.z = shadowMapCenter.y;

	float fResult = 0.0f;

	if (bNvidiaHardwarePCF)
	{
		rotOffset.x = dot(RMatTop.xy, vPoissonOffset[0].xy) + RMatTop.z;
		rotOffset.y = dot(RMatBottom.xy, vPoissonOffset[0].xy) + RMatBottom.z;
		vLightDepths.x += tex2Dproj(DepthSampler, float4(rotOffset, objDepth, 1)).x;

		rotOffset.x = dot(RMatTop.xy, vPoissonOffset[1].xy) + RMatTop.z;
		rotOffset.y = dot(RMatBottom.xy, vPoissonOffset[1].xy) + RMatBottom.z;
		vLightDepths.y += tex2Dproj(DepthSampler, float4(rotOffset, objDepth, 1)).x;

		rotOffset.x = dot(RMatTop.xy, vPoissonOffset[2].xy) + RMatTop.z;
		rotOffset.y = dot(RMatBottom.xy, vPoissonOffset[2].xy) + RMatBottom.z;
		vLightDepths.z += tex2Dproj(DepthSampler, float4(rotOffset, objDepth, 1)).x;

		rotOffset.x = dot(RMatTop.xy, vPoissonOffset[3].xy) + RMatTop.z;
		rotOffset.y = dot(RMatBottom.xy, vPoissonOffset[3].xy) + RMatBottom.z;
		vLightDepths.w += tex2Dproj(DepthSampler, float4(rotOffset, objDepth, 1)).x;

		rotOffset.x = dot(RMatTop.xy, vPoissonOffset[4].xy) + RMatTop.z;
		rotOffset.y = dot(RMatBottom.xy, vPoissonOffset[4].xy) + RMatBottom.z;
		vLightDepths.x += tex2Dproj(DepthSampler, float4(rotOffset, objDepth, 1)).x;

		rotOffset.x = dot(RMatTop.xy, vPoissonOffset[5].xy) + RMatTop.z;
		rotOffset.y = dot(RMatBottom.xy, vPoissonOffset[5].xy) + RMatBottom.z;
		vLightDepths.y += tex2Dproj(DepthSampler, float4(rotOffset, objDepth, 1)).x;

		rotOffset.x = dot(RMatTop.xy, vPoissonOffset[6].xy) + RMatTop.z;
		rotOffset.y = dot(RMatBottom.xy, vPoissonOffset[6].xy) + RMatBottom.z;
		vLightDepths.z += tex2Dproj(DepthSampler, float4(rotOffset, objDepth, 1)).x;

		rotOffset.x = dot(RMatTop.xy, vPoissonOffset[7].xy) + RMatTop.z;
		rotOffset.y = dot(RMatBottom.xy, vPoissonOffset[7].xy) + RMatBottom.z;
		vLightDepths.w += tex2Dproj(DepthSampler, float4(rotOffset, objDepth, 1)).x;

		// This should actually be float4( 0.125, 0.125, 0.125, 0.125) but we've tuned so many shots in the SFM
		// relying on this bug that it doesn't seem right to fix until we have done something like move
		// this code out to a staging branch for a shipping game.
		// This is certainly one source of difference between ATI and nVidia in SFM layoffs
		return dot(vLightDepths, float4(0.25, 0.25, 0.25, 0.25));
	}
	else if (bFetch4)
	{
		for (int i = 0; i < 8; i++)
		{
			rotOffset.x = dot(RMatTop.xy, vPoissonOffset[i].xy) + RMatTop.z;
			rotOffset.y = dot(RMatBottom.xy, vPoissonOffset[i].xy) + RMatBottom.z;
			vLightDepths = tex2D(DepthSampler, rotOffset.xy);
			accum += (vLightDepths > objDepth.xxxx);
		}

		return dot(accum, float4(1.0f / 32.0f, 1.0f / 32.0f, 1.0f / 32.0f, 1.0f / 32.0f));
	}
	else	// ATI vanilla hardware shadow mapping
	{
		for (int i = 0; i < 2; i++)
		{
			rotOffset.x = dot(RMatTop.xy, vPoissonOffset[4 * i + 0].xy) + RMatTop.z;
			rotOffset.y = dot(RMatBottom.xy, vPoissonOffset[4 * i + 0].xy) + RMatBottom.z;
			vLightDepths.x = tex2D(DepthSampler, rotOffset.xy).x;

			rotOffset.x = dot(RMatTop.xy, vPoissonOffset[4 * i + 1].xy) + RMatTop.z;
			rotOffset.y = dot(RMatBottom.xy, vPoissonOffset[4 * i + 1].xy) + RMatBottom.z;
			vLightDepths.y = tex2D(DepthSampler, rotOffset.xy).x;

			rotOffset.x = dot(RMatTop.xy, vPoissonOffset[4 * i + 2].xy) + RMatTop.z;
			rotOffset.y = dot(RMatBottom.xy, vPoissonOffset[4 * i + 2].xy) + RMatBottom.z;
			vLightDepths.z = tex2D(DepthSampler, rotOffset.xy).x;

			rotOffset.x = dot(RMatTop.xy, vPoissonOffset[4 * i + 3].xy) + RMatTop.z;
			rotOffset.y = dot(RMatBottom.xy, vPoissonOffset[4 * i + 3].xy) + RMatBottom.z;
			vLightDepths.w = tex2D(DepthSampler, rotOffset.xy).x;

			accum += (vLightDepths > objDepth.xxxx);
		}

		return dot(accum, float4(0.125, 0.125, 0.125, 0.125));
	}
}

float AmountShadowed_1Tap_NVidiaPCF(sampler DepthSampler, float3 vProjPos)
{
	float2 shadowMapCenter = vProjPos.xy;
	float objDepth = vProjPos.z;

	return tex2Dproj(DepthSampler, float4(shadowMapCenter, objDepth, 1)).x;
}

float AmountShadowed_4Tap_NVidiaPCF(sampler DepthSampler, float3 vProjPos)
{
	float fTexelEpsilon = 1.0f / FLASHLIGHT_SHADOW_TEXTURE_RESOLUTION;

	float2 shadowMapCenter = vProjPos.xy;
	float objDepth = vProjPos.z;

	float4 s;
	s.x = tex2Dproj(DepthSampler, float4(shadowMapCenter + float2(-1.0f, .5f) * fTexelEpsilon, objDepth, 1)).x;
	s.y = tex2Dproj(DepthSampler, float4(shadowMapCenter + float2(-.5f, -1.0f) * fTexelEpsilon, objDepth, 1)).x;
	s.z = tex2Dproj(DepthSampler, float4(shadowMapCenter + float2(.5f, -1.0f) * fTexelEpsilon, objDepth, 1)).x;
	s.w = tex2Dproj(DepthSampler, float4(shadowMapCenter + float2(1.0f, -.5f) * fTexelEpsilon, objDepth, 1)).x;

	return dot(s, float4(.25f, .25f, .25f, .25f));
}

float AmountShadowed_5Tap_NVidiaPCF(sampler DepthSampler, float3 vProjPos)
{
	float2 vShadowMapCenter = vProjPos.xy;
	float4 vTexelEpsilon = float4(-1.0f / FLASHLIGHT_SHADOW_TEXTURE_RESOLUTION, 1.0f / FLASHLIGHT_SHADOW_TEXTURE_RESOLUTION, 0.0f, 1.0f);

	half4 r;
	r.x = tex2D(DepthSampler, float3(vShadowMapCenter + vTexelEpsilon.xz, vProjPos.z)).x;
	r.y = tex2D(DepthSampler, float3(vShadowMapCenter + vTexelEpsilon.yz, vProjPos.z)).y;
	r.z = tex2D(DepthSampler, float3(vShadowMapCenter + vTexelEpsilon.zx, vProjPos.z)).z;
	r.w = tex2D(DepthSampler, float3(vShadowMapCenter + vTexelEpsilon.zy, vProjPos.z)).w;
	half flSum = dot(r, half4(.175f, .175f, .175f, .175f));

	flSum += (half)(tex2D(DepthSampler, float3(vShadowMapCenter, vProjPos.z)).x * (half)(.3f));

	return flSum;
}



HALF DoFlashlightShadow(sampler DepthSampler, sampler RandomRotationSampler, float3 vProjCoords, float2 vScreenPos, int nShadowLevel, float4 vShadowTweaks, float nDotL = 1.0f)
{
	HALF flShadow = 1.0h;

	if (nShadowLevel == NVIDIA_PCF)
	{
		flShadow = DoShadowNvidiaPCF5x5GaussianPC(DepthSampler, vProjCoords); // NVIDIA ps_3 parts and ATI DX10 parts
	}
	else if (nShadowLevel == ATI_NO_PCF_FETCH4)
	{
		flShadow = DoShadowATIFetch4(DepthSampler, vProjCoords);				// ATI DX9 ps_3_0 parts 
	}
	else if (nShadowLevel == NVIDIA_PCF_CHEAP)
	{
		flShadow = AmountShadowed_1Tap_NVidiaPCF(DepthSampler, vProjCoords);	// Low-end NVIDIA parts and low-end Macs
	}
	else if (nShadowLevel == ATI_NOPCF)
	{
		flShadow = DoShadowATIBilinear(DepthSampler, vProjCoords);			// ATI ps_2_b parts
	}

	return flShadow;
}

float3 SpecularLight(const float3 vWorldNormal, const float3 vLightDir, const float fSpecularExponent,
	const float3 vEyeDir, const bool bDoSpecularWarp, in sampler specularWarpSampler, float fFresnel)
{
	float3 result = float3(0.0f, 0.0f, 0.0f);

	float3 vReflect = reflect(-vEyeDir, vWorldNormal);			// Reflect view through normal
	float3 vSpecular = saturate(dot(vReflect, vLightDir));		// L.R	(use half-angle instead?)
	vSpecular = pow(vSpecular.x, fSpecularExponent);				// Raise to specular power

	// Optionally warp as function of scalar specular and fresnel
	if (bDoSpecularWarp)
		vSpecular *= tex2D(specularWarpSampler, float2(vSpecular.x, fFresnel)).rgb; // Sample at { (L.R)^k, fresnel }

	return vSpecular;
}

float3 SpecularLight(const float3 vWorldNormal, const float3 vLightDir, const float3 vEyeDir)
{
	float3 result = float3(0.0f, 0.0f, 0.0f);

	float3 vReflect = reflect(-vEyeDir, vWorldNormal);			// Reflect view through normal
	float3 vSpecular = pow(saturate(dot(vReflect, vLightDir)), 0.1);		// L.R	(use half-angle instead?)
	
	return vSpecular;
}

float RemapNormalizedValClamped(float val, float A, float B)
{
	return saturate((val - A) / (B - A));
}

void DoSpecularFlashlight(float3 flashlightPos, float3 worldPos, float4 flashlightSpacePosition, float3 worldNormal,
	float3 attenuationFactors, float farZ, sampler FlashlightSampler, sampler FlashlightDepthSampler, sampler RandomRotationSampler,
	int nShadowLevel, bool bDoShadows, const float2 vScreenPos, const float fSpecularExponent, const float3 vEyeDir,
	const bool bDoDiffuseWarp, sampler DiffuseWarpSampler, const bool bDoSpecularWarp, sampler specularWarpSampler, float fFresnel, float4 vShadowTweaks,

	// Outputs of this shader...separate shadowed diffuse and specular from the flashlight
	out float3 diffuseLighting, out float3 specularLighting)
{
	float3 vProjCoords = flashlightSpacePosition.xyz / flashlightSpacePosition.w;
	float3 flashlightColor = float3(1, 1, 1);

	flashlightColor = tex2D(FlashlightSampler, vProjCoords).rgb;

#if defined(SHADER_MODEL_PS_2_B) || defined(SHADER_MODEL_PS_3_0)
	flashlightColor *= flashlightSpacePosition.www > float3(0, 0, 0);	// Catch back projection (ps2b and up)
#endif

#if defined(SHADER_MODEL_PS_2_0) || defined(SHADER_MODEL_PS_2_B) || defined(SHADER_MODEL_PS_3_0)
	flashlightColor *= cFlashlightColor.xyz;						// Flashlight color
#endif

	float3 delta = flashlightPos - worldPos;
	float3 L = normalize(delta);
	float distSquared = dot(delta, delta);
	float dist = sqrt(distSquared);

	float endFalloffFactor = RemapNormalizedValClamped(dist, farZ, 0.6f * farZ);

	// Attenuation for light and to fade out shadow over distance
	float fAtten = saturate(dot(attenuationFactors, float3(1.0f, 1.0f / dist, 1.0f / distSquared)));

	float NdotL = dot(L.xyz, worldNormal.xyz);

	// Shadowing and coloring terms
#if (defined(SHADER_MODEL_PS_2_B) || defined(SHADER_MODEL_PS_3_0))
	if (bDoShadows)
	{
		float flShadow = DoFlashlightShadow(FlashlightDepthSampler, RandomRotationSampler, vProjCoords, vScreenPos, nShadowLevel, vShadowTweaks, NdotL);
		float flAttenuated = lerp(flShadow, 1.0f, vShadowTweaks.y);	// Blend between fully attenuated and not attenuated
		flShadow = saturate(lerp(flAttenuated, flShadow, fAtten));	// Blend between shadow and above, according to light attenuation
		flashlightColor *= flShadow;									// Shadow term
	}
#endif

	diffuseLighting = fAtten;

	// JasonM - experimenting with light-warping the flashlight
	if (false)//bDoDiffuseWarp )
	{
		float warpCoord = saturate(NdotL * 0.5f + 0.5f);								// 0..1
		diffuseLighting *= tex2D(DiffuseWarpSampler, float2(warpCoord, 0.0f)).rgb;	// Look up warped light
	}
	else // common path
	{
#if defined(SHADER_MODEL_PS_2_0) || defined(SHADER_MODEL_PS_2_B) || defined(SHADER_MODEL_PS_3_0)
		NdotL += flFlashlightNoLambertValue;
#endif
		diffuseLighting *= saturate(NdotL); // Lambertian term
	}

	diffuseLighting *= flashlightColor;
	diffuseLighting *= endFalloffFactor;

	// Specular term (masked by diffuse)
	specularLighting = diffuseLighting * SpecularLight(worldNormal, L, fSpecularExponent, vEyeDir, bDoSpecularWarp, specularWarpSampler, fFresnel);
}

// Diffuse only version
HALF3 DoFlashlight(float3 flashlightPos, float3 worldPos, float4 flashlightSpacePosition, float3 worldNormal,
	float3 attenuationFactors, float farZ, sampler FlashlightSampler, sampler FlashlightDepthSampler,
	sampler RandomRotationSampler, int nShadowLevel, bool bDoShadows,
	const float2 vScreenPos, bool bClip, float4 vShadowTweaks = float4(3.0f / FLASHLIGHT_SHADOW_TEXTURE_RESOLUTION, 0.0005f, 0.0f, 0.0f), bool bHasNormal = true)
{
	float3 vProjCoords = flashlightSpacePosition.xyz / flashlightSpacePosition.w;
	// rg - Always fetching the flashlight texture on X360 so the GPU computes the LOD factors used to select the mipmap level properly. 
	// Otherwise, if we fetch after the [branch] we'll sometimes get edge artifacts because the GPU fetches from a lower mipmap level when it shouldn't.
	HALF3 flashlightColor = h3tex2D(FlashlightSampler, vProjCoords).rgb;

#if ( defined( _X360 ) )
	{
		float3 ltz = vProjCoords.xyz < float3(0.0f, 0.0f, 0.0f);
		ltz.z = 0.0f; // don't clip the near plane per pixel since we don't do that on the PC.
		float3 gto = vProjCoords.xyz > float3(1.0f, 1.0f, 1.0f);

		[branch]
		if (dot(ltz + gto, float3(1, 1, 1)) > 0)
		{
			if (bClip)
			{
				clip(-1);
			}
			return float3(0, 0, 0);
		}
	}
#endif

#if	( defined(SHADER_MODEL_PS_2_B) || defined(SHADER_MODEL_PS_3_0) )
	flashlightColor *= (HALF)(flashlightSpacePosition.www > float3(0, 0, 0));	// Catch back projection (ps2b and up)
#endif

#if defined(SHADER_MODEL_PS_2_0) || defined(SHADER_MODEL_PS_2_B) || defined(SHADER_MODEL_PS_3_0)
	{
		flashlightColor *= (HALF3)cFlashlightColor.xyz;						// Flashlight color
	}
#endif

	float3 delta = flashlightPos - worldPos;
	HALF3 L = normalize(delta);
	float distSquared = dot(delta, delta);
	float dist = sqrt(distSquared);

	HALF endFalloffFactor = RemapNormalizedValClamped(dist, farZ, 0.6f * farZ);

	// Attenuation for light and to fade out shadow over distance
	HALF fAtten = saturate(dot(attenuationFactors, float3(1.0f, 1.0f / dist, 1.0f / distSquared)));

	HALF flLDotWorldNormal;
	if (bHasNormal)
	{
		flLDotWorldNormal = dot(L.xyz, (HALF3)worldNormal.xyz);
	}
	else
	{
		flLDotWorldNormal = 1.0h;
	}

	// Shadowing and coloring terms
#if (defined(SHADER_MODEL_PS_2_B) || defined(SHADER_MODEL_PS_3_0))
	if (bDoShadows)
	{
		HALF flShadow = DoFlashlightShadow(FlashlightDepthSampler, RandomRotationSampler, vProjCoords, vScreenPos, nShadowLevel, vShadowTweaks, flLDotWorldNormal);
		HALF flAttenuated = lerp(saturate(flShadow), 1.0h, (HALF)vShadowTweaks.y);	// Blend between fully attenuated and not attenuated
		flShadow = saturate(lerp(flAttenuated, flShadow, (HALF)fAtten));	// Blend between shadow and above, according to light attenuation
		flashlightColor *= flShadow;									// Shadow term
	}
#endif

	HALF3 diffuseLighting = fAtten;

#if defined(SHADER_MODEL_PS_2_0) || defined(SHADER_MODEL_PS_2_B) || defined(SHADER_MODEL_PS_3_0)
	diffuseLighting *= saturate(flLDotWorldNormal + (HALF)flFlashlightNoLambertValue); // Lambertian term
#else
	diffuseLighting *= saturate(flLDotWorldNormal); // Lambertian (not Half-Lambert) term
#endif

	diffuseLighting *= flashlightColor;
	diffuseLighting *= endFalloffFactor;

	return diffuseLighting;
}

#endif //#ifndef COMMON_FLASHLIGHT_FXC_H_
#define PIXELSHADER
//===================== Copyright (c) Valve Corporation. All Rights Reserved. ======================

void GetBaseTextureAndNormal( sampler base, sampler base2, sampler base3, sampler base4, sampler bump, bool bBump,
							  float3 coords, float2 bumpcoords, float4 uvScales23, float2 uvScales4, HALF3 vWeights,
							 out HALF4 vResultBase, out HALF4 vResultBase2, out HALF4 vResultBase3, out HALF4 vResultBase4, out HALF4 vResultBump )
{
	vResultBase = 0;
	vResultBase2 = 0;
	vResultBase3 = 0;
	vResultBase4 = 0;
	vResultBump = 0;

	if ( !bBump )
	{
		vResultBump = HALF4(0, 0, 1, 1);
	}

#if SEAMLESS

	vResultBase  += vWeights.x * h4tex2D( base, coords.zy );
	vResultBase2 += vWeights.x * h4tex2D( base2, coords.zy * uvScales23.xy );
	vResultBase3 += vWeights.x * h4tex2D( base3, coords.zy * uvScales23.zw );
	vResultBase4 += vWeights.x * h4tex2D( base4, coords.zy * uvScales4.xy  );
	if ( bBump )
	{
		vResultBump  += vWeights.x * h4tex2D( bump, coords.zy );
	}

	vResultBase  += vWeights.y * h4tex2D( base, coords.xz );
	vResultBase2 += vWeights.y * h4tex2D( base2, coords.xz * uvScales23.xy );
	vResultBase3 += vWeights.y * h4tex2D( base3, coords.xz * uvScales23.zw );
	vResultBase4 += vWeights.y * h4tex2D( base4, coords.xz * uvScales4.xy  );
	if ( bBump )
	{
		vResultBump  += vWeights.y * h4tex2D( bump, coords.xz );
	}

	vResultBase  += vWeights.z * h4tex2D( base, coords.xy );
	vResultBase2 += vWeights.z * h4tex2D( base2, coords.xy * uvScales23.xy );
	vResultBase3 += vWeights.z * h4tex2D( base3, coords.xy * uvScales23.zw );
	vResultBase4 += vWeights.z * h4tex2D( base4, coords.xy * uvScales4.xy  );
	if ( bBump )
	{
		vResultBump  += vWeights.z * h4tex2D( bump, coords.xy );
	}

#else  // not seamless

	vResultBase  = h4tex2D( base, coords.xy );
	vResultBase2 = h4tex2D( base2, coords.xy * uvScales23.xy );
	vResultBase3 = h4tex2D( base3, coords.xy * uvScales23.zw  );
	vResultBase4 = h4tex2D( base4, coords.xy * uvScales4.xy  );
	if ( bBump )
	{
		vResultBump  = h4tex2D( bump, bumpcoords.xy );
	}

#endif
}


HALF4 LightMapSample( sampler LightmapSampler, float2 vTexCoord )
{
	#if ( !defined( _X360 ) || !defined( USE_32BIT_LIGHTMAPS_ON_360 ) )
	{
		HALF4 sample = h4tex2D( LightmapSampler, vTexCoord );
		return sample;
	}
	#else
	{
		#if 0 //1 for cheap sampling, 0 for accurate scaling from the individual samples
		{
			float4 sample = tex2D( LightmapSampler, vTexCoord );

			return HALF4( sample.rgb * sample.a, 1.0 );
		}
		#else
		{
			float4 Weights;
			float4 samples_0; //no arrays allowed in inline assembly
			float4 samples_1;
			float4 samples_2;
			float4 samples_3;
			
			asm {
				tfetch2D samples_0, vTexCoord.xy, LightmapSampler, OffsetX = -0.5, OffsetY = -0.5, MinFilter=point, MagFilter=point, MipFilter=keep, UseComputedLOD=false
				tfetch2D samples_1, vTexCoord.xy, LightmapSampler, OffsetX =  0.5, OffsetY = -0.5, MinFilter=point, MagFilter=point, MipFilter=keep, UseComputedLOD=false
				tfetch2D samples_2, vTexCoord.xy, LightmapSampler, OffsetX = -0.5, OffsetY =  0.5, MinFilter=point, MagFilter=point, MipFilter=keep, UseComputedLOD=false
				tfetch2D samples_3, vTexCoord.xy, LightmapSampler, OffsetX =  0.5, OffsetY =  0.5, MinFilter=point, MagFilter=point, MipFilter=keep, UseComputedLOD=false

				getWeights2D Weights, vTexCoord.xy, LightmapSampler
			};

			Weights = float4( (1-Weights.x)*(1-Weights.y), Weights.x*(1-Weights.y), (1-Weights.x)*Weights.y, Weights.x*Weights.y );

			float3 result;
			result.rgb  = samples_0.rgb * (samples_0.a * Weights.x);
			result.rgb += samples_1.rgb * (samples_1.a * Weights.y);
			result.rgb += samples_2.rgb * (samples_2.a * Weights.z);
			result.rgb += samples_3.rgb * (samples_3.a * Weights.w);
		
			return float4( result, 1.0 );
		}
		#endif
	}
	#endif
}

#ifdef PIXELSHADER
	#define VS_OUTPUT PS_INPUT
#endif

struct VS_OUTPUT
{
	#ifndef PIXELSHADER
		float4 projPos					: POSITION;	
		#if !defined( _X360 ) && !defined( SHADER_MODEL_VS_3_0 )
			float  fog						: FOG;
		#endif
	#endif

	#if SEAMLESS
		#if HARDWAREFOGBLEND || DOPIXELFOG
			float3 SeamlessTexCoord_fogFactorW         : TEXCOORD0;            // zy xz
		#else
			float4 SeamlessTexCoord_fogFactorW         : TEXCOORD0;            // zy xz
		#endif
	#else
		#if HARDWAREFOGBLEND || DOPIXELFOG
			float2 baseTexCoord_fogFactorZ				: TEXCOORD0;
		#else
			float3 baseTexCoord_fogFactorZ				: TEXCOORD0;
		#endif
	#endif

	// Detail textures and bumpmaps are mutually exclusive so that we have enough texcoords.
	float4 detailOrBumpAndEnvmapMaskTexCoord : TEXCOORD1;   // envmap mask
	float4 lightmapTexCoord1And2	: TEXCOORD2_centroid;
	float4 lightmapTexCoord3		: TEXCOORD3_centroid;
	float4 worldPos_projPosZ		: TEXCOORD4;
	float3x3 tangentSpaceTranspose	: TEXCOORD5;
	// tangentSpaceTranspose		: TEXCOORD6
	// tangentSpaceTranspose		: TEXCOORD7
	float4 vertexColor				: COLOR0;
	float4 vertexBlend				: COLOR1;

	// Extra iterators on 360, used in flashlight combo
	#if ( defined( _X360 ) || defined( _PS3 ) ) && FLASHLIGHT
		float4 flashlightSpacePos		: TEXCOORD8;
		float4 vProjPos					: TEXCOORD9;
	#endif
	
	#if defined( PIXELSHADER ) && defined( _X360 )
		 float2 vScreenPos : VPOS;
	#endif
};

#define DETAILCOORDS detailOrBumpAndEnvmapMaskTexCoord.xy
#define DETAILORBUMPCOORDS DETAILCOORDS
#define ENVMAPMASKCOORDS detailOrBumpAndEnvmapMaskTexCoord.wz

#if DETAILTEXTURE && BUMPMAP && !SELFILLUM
	#define BUMPCOORDS lightmapTexCoord3.wz
#elif DETAILTEXTURE
	#define BUMPCOORDS baseTexCoord_fogFactorZ.xy
#else
	// This is the SEAMLESS case too since we skip SEAMLESS && DETAILTEXTURE
	#define BUMPCOORDS detailOrBumpAndEnvmapMaskTexCoord.xy
#endif

#if SEAMLESS
	// don't use BASETEXCOORD in the SEAMLESS case
#else
	#define BASETEXCOORD baseTexCoord_fogFactorZ.xy
#endif

#if SEAMLESS
	#define USE_FAST_PATH 1
#else
	#define USE_FAST_PATH FASTPATH
#endif

const float4 g_EnvmapTint						: register( c0 );

// 4WayBlend specific constants
const float3 g_BumpBlendFactors					: register( c1 );
const float4 g_LumStartEnd12					: register( c5 );
const float4 g_LumStartEnd34					: register( c28 );
const float4 g_BlendStartEnd23					: register( c15 );
const float4 g_uvScales23						: register( c16 );
const float4 g_BlendStartEnd4_uvScales4			: register( c17 );
const float3 g_LumBlends						: register( c18 );

#if ( USE_FAST_PATH == 1 )

	#if FASTPATHENVMAPCONTRAST == 0
		static const float3 g_EnvmapContrast = { 0.0f, 0.0f, 0.0f };
	#else
		static const float3 g_EnvmapContrast = { 1.0f, 1.0f, 1.0f };
	#endif
	static const float3 g_EnvmapSaturation = { 1.0f, 1.0f, 1.0f };
	static const float g_FresnelReflection = 1.0f;
	static const float g_OneMinusFresnelReflection = 0.0f;
	static const float4 g_SelfIllumTint = { 1.0f, 1.0f, 1.0f, 1.0f };

#else // ( USE_FAST_PATH == 0 )

	const float3 g_EnvmapContrast				: register( c2 );
	const float3 g_EnvmapSaturation				: register( c3 );
	const float4 g_FresnelReflectionReg			: register( c4 );
	#define g_FresnelReflection g_FresnelReflectionReg.a
	#define g_OneMinusFresnelReflection g_FresnelReflectionReg.b
	const float4 g_SelfIllumTint				: register( c7 );

#endif

const float3 g_DetailTint						: register( c8 );
const float4 g_DetailBlendFactors				: register( c9 );

const float3 g_EyePos							: register( c10 );
const float4 g_FogParams						: register( c11 );
const float4 g_TintValuesTimesLightmapScale		: register( c12 );

const float4 g_FlashlightAttenuationFactors		: register( c13 );
const float3 g_FlashlightPos					: register( c14 );

const float4 g_ShadowTweaks						: register( c19 );

#if !defined( SHADER_MODEL_PS_2_0 ) && ( FLASHLIGHT == 0 )
	#define g_cAmbientColor cFlashlightScreenScale.rgb
	//const float3 g_cAmbientColor				: register( c31 );
#endif

#if ( ( CUBEMAP == 2 ) || ( ENVMAPANISOTROPY ) )
	const float4 g_envMapParams : register( c20 );
#endif

#if ( CUBEMAP == 2 )
	#define g_DiffuseCubemapScale g_envMapParams.y
	#define g_fvDiffuseCubemapMin float3( g_envMapParams.z, g_envMapParams.z, g_envMapParams.z )
	#define g_fvDiffuseCubemapMax float3( g_envMapParams.w, g_envMapParams.w, g_envMapParams.w )
#endif

#if ( ENVMAPANISOTROPY )
	#define g_EnvmapAnisotropyScale g_envMapParams.x
#endif

const float3 g_TintValuesWithoutLightmapScale	: register( c21 );

// c22 - c27 available

sampler BaseTextureSampler			: register( s0 );
sampler LightmapSampler				: register( s1 );
samplerCUBE EnvmapSampler			: register( s2 );

#if DETAILTEXTURE
sampler DetailSampler				: register( s12 );
#endif

sampler BumpmapSampler				: register( s4 );

#if BUMPMAP2 == 1
sampler BumpmapSampler2				: register( s5 );
#else
sampler EnvmapMaskSampler			: register( s5 );
#endif

sampler BaseTextureSampler2			: register( s7 );
sampler BaseTextureSampler3			: register( s8 );
sampler BaseTextureSampler4			: register( s11 );
#if PUNT_TERRAIN_PROJECTOR
sampler TerrainProjectorSampler			: register( s13 );
sampler TerrainProjectorDepthSampler		: register( s14 );
sampler TerrainProjectorNoiseSampler		: register( s15 );
const float4x4 g_TerrainProjectorMatrix		: register( c41 );
const float4 g_TerrainProjectorScreen		: register( c45 );
#if UBERLIGHT
const float3 g_TerrainProjectorEdge0			: register( c46 );
const float3 g_TerrainProjectorEdge1			: register( c47 );
const float3 g_TerrainProjectorEdgeOOW		: register( c48 );
const float4 g_TerrainProjectorShearRound	: register( c49 );
const float4 g_TerrainProjectorAABB			: register( c50 );
const float4x4 g_TerrainProjectorWorldToLight	: register( c51 );
#endif
#endif

float Luminance( float3 cColor )
{
	// Formula for calculating luminance based on NTSC standard
	return dot( cColor.rgb, float3( 0.2125, 0.7154, 0.0721 ) );
}

//-----------------------------------------------------------------------------------------------------------------------------

#if ( CASCADED_SHADOW_MAPPING )
	sampler CSMDepthAtlasSampler : register( s15 );
	
	#define CSM_LIGHTMAPPEDGENERIC

// ==================================================
// Copyright LunchHouse Software, 2021
// Purpose: Common CSM functions.
// ==================================================

#ifndef CSM_COMMON_FXH
#define CSM_COMMON_FXH

#define CSM_MODE_VERY_LOW_OR_LOW 	(0)		// use Low/Very Low mode
#define CSM_MODE_MEDIUM 			(1)		// use Medium mode
#define CSM_MODE_HIGH 				(2)		// use High mode
#define CSM_MODE_ATI_FETCH4 		(3)		// use ATI Fetch4

// =====================================================================================

const float4 g_vCSMLightColor 					: register( c64 );
const float4 g_vCSMLightDir 					: register( c65 );
const float4 g_vCSMTexParams					: register( c66 );
const float4 g_vCSMTexParams2					: register( c67 );
const float4 g_vCSMTexParams3					: register( c68 );
const float4x4 g_matWorldToShadowTexMatrices[4] : register( c69 );
//												: register( c70 );
//												: register( c71 );
//												: register( c72 );
//												: register( c73 );
//												: register( c74 );
//												: register( c75 );
//												: register( c76 );
//												: register( c77 );
//												: register( c78 );
//												: register( c79 );
//												: register( c80 );
//												: register( c81 );
//												: register( c82 );
//												: register( c83 );
//												: register( c84 );
const float4 g_vCascadeAtlasUVOffsets[4] 		: register( c85 );
//												: register( c86 );
//												: register( c87 );
//												: register( c88 );
const float4 g_vCamPosition						: register( c89 );

#define g_flSunShadowingInvShadowTextureWidth		g_vCSMTexParams.x
#define g_flSunShadowingInvShadowTextureHeight		g_vCSMTexParams.y
#define g_flSunShadowingHalfInvShadowTextureWidth	g_vCSMTexParams.z
#define g_flSunShadowingHalfInvShadowTextureHeight	g_vCSMTexParams.w
#define g_flSunShadowingShadowTextureWidth			g_vCSMTexParams2.x
#define g_flSunShadowingShadowTextureHeight			g_vCSMTexParams2.y
#define g_flSunShadowingSplitLerpFactorBase			g_vCSMTexParams2.z
#define g_flSunShadowingSplitLerpFactorInvRange		g_vCSMTexParams2.w
#define g_flSunShadowingZLerpFactorBase				g_vCSMTexParams3.x
#define g_flSunShadowingZLerpFactorRange			g_vCSMTexParams3.y

// =====================================================================================

// Hi! Graham here. Geldrich is a fucking twit but that's a story for another time.
// This is absolutely asinine, and fixing it is a matter of changing some values.
// Because this is so incredibly stupid, I'm going to take the liberty of just making
// these macros backwards-compat.
#define CSM_DEPTH_TEXTURE_RESOLUTION_VERY_LOW 			( g_flSunShadowingShadowTextureWidth )
#define CSM_DEPTH_TEXTURE_RESOLUTION_LOW 				( g_flSunShadowingShadowTextureWidth )
#define CSM_DEPTH_TEXTURE_RESOLUTION_MEDIUM_OR_HIGH		( g_flSunShadowingShadowTextureWidth )

// =====================================================================================

// Responsible for one (1) PCF tap to the CSM depth atlas sampler.
float CSMSampleShadowBuffer_PCFTap(float2 base_uv, float u, float v, float2 shadowMapSizeInv, float depth) {

    float2 uv = base_uv + float2(u, v) * shadowMapSizeInv;
	return tex2Dlod(CSMDepthAtlasSampler, float4(uv.x, uv.y, depth, 0)).r;
}

// =====================================================================================

// Bilinear Percentage Closer Filtering with ATI Fetch4
// This works on real ATI X1000-series hardware that uses a DX9-style FETCH4 swizzle.
float CSMSampleShadowBuffer1TapATIBilinear( float2 vPositionLs, float flComparisonDepth )
{
	float flSunShadowingShadowTextureWidth = CSM_DEPTH_TEXTURE_RESOLUTION_VERY_LOW;
	float flSunShadowingShadowTextureHeight = CSM_DEPTH_TEXTURE_RESOLUTION_VERY_LOW;
	float flSunShadowingInvShadowTextureWidth = 1.0f / CSM_DEPTH_TEXTURE_RESOLUTION_VERY_LOW;
	float flSunShadowingInvShadowTextureHeight = 1.0f / CSM_DEPTH_TEXTURE_RESOLUTION_VERY_LOW;
	
	float2 vFracPositionLs = frac( vPositionLs * float2( flSunShadowingShadowTextureWidth, flSunShadowingShadowTextureHeight ) );
	//float2 vSamplePositionLs = vPositionLs - vFracPositionLs * float2( flSunShadowingInvShadowTextureWidth, flSunShadowingInvShadowTextureHeight );
	//vSamplePositionLs += .00125f/CSM_DEPTH_TEXTURE_RESOLUTION_VERY_LOW;
	float2 vSamplePositionLs = vPositionLs;
	
	float4 vCmpSamples = tex2D( CSMDepthAtlasSampler, vSamplePositionLs.xy ).argb;
		
	vCmpSamples = vCmpSamples > flComparisonDepth;
	
	float4 vFactors = float4( ( 1.0f - vFracPositionLs.x ) * ( 1.0f - vFracPositionLs.y ), vFracPositionLs.x   * ( 1.0f - vFracPositionLs.y ),
							  ( 1.0f - vFracPositionLs.x ) *          vFracPositionLs.y,   vFracPositionLs.x   *          vFracPositionLs.y );
		 		
	return dot( vCmpSamples, vFactors );
}

// Single-tap CSM buffer tap.
float CSMSampleShadowBuffer1Tap( float2 vPositionLs, float flComparisonDepth )
{
	// Non-gameconsole
	return tex2Dlod( CSMDepthAtlasSampler, float4( vPositionLs.x, vPositionLs.y, flComparisonDepth, 0.0f ) ).x;
}

// 9-tap (3x3) buffer access.
float CSMSampleShadowBuffer9Taps( float2 shadowMapCenter, float objDepth )
{
	float fTexelEpsilon = (1.0f / CSM_DEPTH_TEXTURE_RESOLUTION_MEDIUM_OR_HIGH) * 2;
	
	float4 vSampleBase = float4( shadowMapCenter, objDepth, 0.0f );

	float4 vOneTaps;
	vOneTaps.x = tex2Dlod( CSMDepthAtlasSampler, vSampleBase + float4(  fTexelEpsilon,  fTexelEpsilon, 0, 0 ) ).x;
	vOneTaps.y = tex2Dlod( CSMDepthAtlasSampler, vSampleBase + float4( -fTexelEpsilon,  fTexelEpsilon, 0, 0 ) ).x;
	vOneTaps.z = tex2Dlod( CSMDepthAtlasSampler, vSampleBase + float4(  fTexelEpsilon, -fTexelEpsilon, 0, 0 ) ).x;
	vOneTaps.w = tex2Dlod( CSMDepthAtlasSampler, vSampleBase + float4( -fTexelEpsilon, -fTexelEpsilon, 0, 0 ) ).x;
	float flOneTaps = dot( vOneTaps, float4(1.0f / 16.0f, 1.0f / 16.0f, 1.0f / 16.0f, 1.0f / 16.0f));

	float4 vTwoTaps;
	vTwoTaps.x = tex2Dlod( CSMDepthAtlasSampler, vSampleBase + float4(  fTexelEpsilon,  0, 0, 0 ) ).x;
	vTwoTaps.y = tex2Dlod( CSMDepthAtlasSampler, vSampleBase + float4( -fTexelEpsilon,  0, 0, 0 ) ).x;
	vTwoTaps.z = tex2Dlod( CSMDepthAtlasSampler, vSampleBase + float4(  0, -fTexelEpsilon, 0, 0 ) ).x;
	vTwoTaps.w = tex2Dlod( CSMDepthAtlasSampler, vSampleBase + float4(  0,  fTexelEpsilon, 0, 0 ) ).x;
	float flTwoTaps = dot( vTwoTaps, float4(2.0f / 16.0f, 2.0f / 16.0f, 2.0f / 16.0f, 2.0f / 16.0f));

	float flCenterTap = tex2Dlod( CSMDepthAtlasSampler, vSampleBase ).x * float(4.0f / 16.0f);

	// Sum all 9 Taps
	return flOneTaps + flTwoTaps + flCenterTap;
}

// 25-tap (5x5) PCF buffer access.
float CSMSampleShadowBuffer25Taps( float2 shadowMapCenter, float objDepth )
{
	float flTexelEpsilon    = 1.0f / CSM_DEPTH_TEXTURE_RESOLUTION_MEDIUM_OR_HIGH;
	float flTwoTexelEpsilon = 2.0f * flTexelEpsilon;

	float4 c0 = float4( 1.0f / 331.0f, 7.0f / 331.0f, 4.0f / 331.0f, 20.0f / 331.0f );
	float4 c1 = float4( 33.0f / 331.0f, 55.0f / 331.0f, -flTexelEpsilon, 0.0f );
	float4 c2 = float4( flTwoTexelEpsilon, -flTwoTexelEpsilon, 0.0f, flTexelEpsilon );
	float4 c3 = float4( flTexelEpsilon, -flTexelEpsilon, flTwoTexelEpsilon, -flTwoTexelEpsilon );

	float4 vOneTaps;
	vOneTaps.x = tex2Dlod( CSMDepthAtlasSampler, float4( shadowMapCenter + c2.xx, objDepth, 0 ) ).x;	//  2  2
	vOneTaps.y = tex2Dlod( CSMDepthAtlasSampler, float4( shadowMapCenter + c2.yx, objDepth, 0 ) ).x;	// -2  2
	vOneTaps.z = tex2Dlod( CSMDepthAtlasSampler, float4( shadowMapCenter + c2.xy, objDepth, 0 ) ).x;	//  2 -2
	vOneTaps.w = tex2Dlod( CSMDepthAtlasSampler, float4( shadowMapCenter + c2.yy, objDepth, 0 ) ).x;	// -2 -2
	float flSum = dot( vOneTaps, c0.xxxx );

	float4 vSevenTaps;
	vSevenTaps.x = tex2Dlod( CSMDepthAtlasSampler, float4( shadowMapCenter + c2.xz, objDepth, 0 ) ).x;	//  2 0
	vSevenTaps.y = tex2Dlod( CSMDepthAtlasSampler, float4( shadowMapCenter + c2.yz, objDepth, 0 ) ).x;	// -2 0
	vSevenTaps.z = tex2Dlod( CSMDepthAtlasSampler, float4( shadowMapCenter + c2.zx, objDepth, 0 ) ).x;	// 0 2
	vSevenTaps.w = tex2Dlod( CSMDepthAtlasSampler, float4( shadowMapCenter + c2.zy, objDepth, 0 ) ).x;	// 0 -2
	flSum += dot( vSevenTaps, c0.yyyy );

	float4 vFourTapsA, vFourTapsB;
	vFourTapsA.x = tex2Dlod( CSMDepthAtlasSampler, float4( shadowMapCenter + c2.xw, objDepth, 0 ) ).x;	// 2 1
	vFourTapsA.y = tex2Dlod( CSMDepthAtlasSampler, float4( shadowMapCenter + c2.wx, objDepth, 0 ) ).x;	// 1 2
	vFourTapsA.z = tex2Dlod( CSMDepthAtlasSampler, float4( shadowMapCenter + c3.yz, objDepth, 0 ) ).x;	// -1 2
	vFourTapsA.w = tex2Dlod( CSMDepthAtlasSampler, float4( shadowMapCenter + c3.wx, objDepth, 0 ) ).x;	// -2 1
	vFourTapsB.x = tex2Dlod( CSMDepthAtlasSampler, float4( shadowMapCenter + c3.wy, objDepth, 0 ) ).x;	// -2 -1
	vFourTapsB.y = tex2Dlod( CSMDepthAtlasSampler, float4( shadowMapCenter + c3.yw, objDepth, 0 ) ).x;	// -1 -2
	vFourTapsB.z = tex2Dlod( CSMDepthAtlasSampler, float4( shadowMapCenter + c3.xw, objDepth, 0 ) ).x;	// 1 -2
	vFourTapsB.w = tex2Dlod( CSMDepthAtlasSampler, float4( shadowMapCenter + c3.zy, objDepth, 0 ) ).x;	// 2 -1
	flSum += dot( vFourTapsA, c0.zzzz );
	flSum += dot( vFourTapsB, c0.zzzz );

	float4 v20Taps;
	v20Taps.x = tex2Dlod( CSMDepthAtlasSampler, float4( shadowMapCenter + c3.xx, objDepth, 0 ) ).x;	// 1 1
	v20Taps.y = tex2Dlod( CSMDepthAtlasSampler, float4( shadowMapCenter + c3.yx, objDepth, 0 ) ).x;	// -1 1
	v20Taps.z = tex2Dlod( CSMDepthAtlasSampler, float4( shadowMapCenter + c3.xy, objDepth, 0 ) ).x;	// 1 -1
	v20Taps.w = tex2Dlod( CSMDepthAtlasSampler, float4( shadowMapCenter + c3.yy, objDepth, 0 ) ).x;	// -1 -1
	flSum += dot( v20Taps, c0.wwww );

	float4 v33Taps;
	v33Taps.x = tex2Dlod( CSMDepthAtlasSampler, float4( shadowMapCenter + c2.wz, objDepth, 0 ) ).x;	// 1 0
	v33Taps.y = tex2Dlod( CSMDepthAtlasSampler, float4( shadowMapCenter + c1.zw, objDepth, 0 ) ).x;	// -1 0
	v33Taps.z = tex2Dlod( CSMDepthAtlasSampler, float4( shadowMapCenter + c1.wz, objDepth, 0 ) ).x;	// 0 -1
	v33Taps.w = tex2Dlod( CSMDepthAtlasSampler, float4( shadowMapCenter + c2.zw, objDepth, 0 ) ).x;	// 0 1
	flSum += dot( v33Taps, c1.xxxx );

	flSum += tex2Dlod( CSMDepthAtlasSampler, float4( shadowMapCenter, objDepth, 0 ) ).x * c1.y;
	
	return flSum;
}

// A faster version of the 25-tap (5x5) PCF, but faster.
// This was implemented with Andrew's help from http://the-witness.net/news/2013/09/shadow-mapping-summary-part-1/
// Note: this is unreadable lmao
float CSMSampleShadowBuffer25TapsFast(float2 vPositionLs, float flComparisonDepth)
{
	float2 flTexelEpsilon = g_vCSMTexParams.xy; // this is g_flSunShadowingInvShadowTextureWidth and g_flSunShadowingInvShadowTextureHeight
	
    float uw0 = (4 - 3 * vPositionLs.x);
    float uw1 = 7;
    float uw2 = (1 + 3 * vPositionLs.x);
	
    float u0 = (3 - 2 * vPositionLs.x) / uw0 - 2;
    float u1 = (3 + vPositionLs.x) / uw1;
    float u2 = vPositionLs.x / uw2 + 2;
	
    float vw0 = (4 - 3 * vPositionLs.y);
    float vw1 = 7;
    float vw2 = (1 + 3 * vPositionLs.y);
	
    float v0 = (3 - 2 * vPositionLs.y) / vw0 - 2;
    float v1 = (3 + vPositionLs.y) / vw1;
    float v2 = vPositionLs.y / vw2 + 2;
	
    float sum = 0;
	
    sum += uw0 * vw0 * CSMSampleShadowBuffer_PCFTap(vPositionLs, u0, v0, flTexelEpsilon, flComparisonDepth);
    sum += uw1 * vw0 * CSMSampleShadowBuffer_PCFTap(vPositionLs, u1, v0, flTexelEpsilon, flComparisonDepth);
    sum += uw2 * vw0 * CSMSampleShadowBuffer_PCFTap(vPositionLs, u2, v0, flTexelEpsilon, flComparisonDepth);
	
    sum += uw0 * vw1 * CSMSampleShadowBuffer_PCFTap(vPositionLs, u0, v1, flTexelEpsilon, flComparisonDepth);
    sum += uw1 * vw1 * CSMSampleShadowBuffer_PCFTap(vPositionLs, u1, v1, flTexelEpsilon, flComparisonDepth);
    sum += uw2 * vw1 * CSMSampleShadowBuffer_PCFTap(vPositionLs, u2, v1, flTexelEpsilon, flComparisonDepth);
	
    sum += uw0 * vw2 * CSMSampleShadowBuffer_PCFTap(vPositionLs, u0, v2, flTexelEpsilon, flComparisonDepth);
    sum += uw1 * vw2 * CSMSampleShadowBuffer_PCFTap(vPositionLs, u1, v2, flTexelEpsilon, flComparisonDepth);
    sum += uw2 * vw2 * CSMSampleShadowBuffer_PCFTap(vPositionLs, u2, v2, flTexelEpsilon, flComparisonDepth);

    sum *= 1.0f / 144;
	
	return sum;
}

float CSMSampleShadowBuffer( float2 vPositionLs, float flComparisonDepth )
{
	
#if (CSM_MODE == CSM_MODE_ATI_FETCH4 )
	return CSMSampleShadowBuffer1TapATIBilinear( vPositionLs, flComparisonDepth );
#elif ( CSM_MODE == CSM_MODE_VERY_LOW_OR_LOW )
	return CSMSampleShadowBuffer1Tap( vPositionLs, flComparisonDepth );
#else	
	return CSMSampleShadowBuffer25TapsFast( vPositionLs, flComparisonDepth );
#endif
	
}

// =====================================================================================

int CSMRangeTestExpanded( float2 vCoords )
{
	// Returns true if the coordinates are within [.02,.98] - purposely a little sloppy to prevent the shadow filter kernel from leaking outside the cascade's portion of the atlas.
	vCoords = vCoords * ( 1.0f / .96f ) - float2( .02f / .96f, .02f / .96f );
	return ( dot( saturate( vCoords.xy ) - vCoords.xy, float2( 1, 1 ) ) == 0.0f );
}

int CSMRangeTestNonExpanded( float2 vCoords )
{
	return ( dot( saturate( vCoords.xy ) - vCoords.xy, float2( 1, 1 ) ) == 0.0f );
}

float CSMComputeSplitLerpFactor( float2 vPositionToSampleLs )
{
	float2 vSplitLerpFactorTemp = float2( 1.0f, 1.0f ) - saturate( ( abs( vPositionToSampleLs.xy - float2( .5f, .5f ) ) - float2( g_flSunShadowingSplitLerpFactorBase, g_flSunShadowingSplitLerpFactorBase ) ) * float2( g_flSunShadowingSplitLerpFactorInvRange, g_flSunShadowingSplitLerpFactorInvRange ) );
	return vSplitLerpFactorTemp.x * vSplitLerpFactorTemp.y;
}

float4 CSMTransformLightToTexture( float4 pos, float4x4 mat )
{
	return mul( pos, mat );
}

// =====================================================================================

#if ( CSM_MODE == CSM_MODE_HIGH )
	// Each cascade is 1024x1024, sample from up to 2 cascades, 9 tap filtering for each sample, smoothly lerp between each, 3 total cascades
	float CSMComputeShadowing( float3 vPositionWs ) 
	{
		float flShadowScalar = 1.0f;
			
		float4 vPosition4Ws = float4( vPositionWs.xyz, 1.0f );

		float3 vPositionToSampleLs = float3( 0.0f, 0.0f, 0.0f );
       	int nCascadeIndex = 0;
		
		vPositionToSampleLs.xy = mul( vPosition4Ws.xyzw, g_matWorldToShadowTexMatrices[0] ).xy;

		// Non-expanded texcoord range tests because the 2D lerp will haved faded to the next cascade long before the filter kernels leaks outside the cascade's atlas region
		[flatten]
		if ( !CSMRangeTestNonExpanded( vPositionToSampleLs.xy ) )
		{
			nCascadeIndex = 1;
			vPositionToSampleLs.xy = mul( vPosition4Ws.xyzw, g_matWorldToShadowTexMatrices[1] ).xy;

			[flatten]			
			if ( !CSMRangeTestNonExpanded( vPositionToSampleLs.xy ) )
			{
				nCascadeIndex = 2;
				vPositionToSampleLs.xy = mul( vPosition4Ws.xyzw, g_matWorldToShadowTexMatrices[2] ).xy;
			}
		}
		
		vPositionToSampleLs.z = mul( vPosition4Ws.xyzw, g_matWorldToShadowTexMatrices[0] ).z;

		float flSplitLerpFactor = CSMComputeSplitLerpFactor( vPositionToSampleLs.xy );

		vPositionToSampleLs.xy = saturate( vPositionToSampleLs.xy ) * g_vCascadeAtlasUVOffsets[nCascadeIndex].zw + g_vCascadeAtlasUVOffsets[nCascadeIndex].xy;
		flShadowScalar = CSMSampleShadowBuffer( vPositionToSampleLs.xy, vPositionToSampleLs.z );

		[branch]
		if ( flSplitLerpFactor < 1.0f )
		{
			float flShadowScalar1 = 1.0f;

			[flatten]
			if ( nCascadeIndex < 2 )
			{
				float2 vPosition1Ls = mul( vPosition4Ws.xyzw, g_matWorldToShadowTexMatrices[nCascadeIndex + 1] ).xy;

				vPosition1Ls.xy = saturate( vPosition1Ls.xy ) * g_vCascadeAtlasUVOffsets[nCascadeIndex + 1].zw + g_vCascadeAtlasUVOffsets[nCascadeIndex + 1].xy;
				flShadowScalar1 = CSMSampleShadowBuffer( vPosition1Ls.xy, vPositionToSampleLs.z );				
			}
					
			flShadowScalar =  lerp( flShadowScalar1, flShadowScalar, saturate( flSplitLerpFactor ) );
		}
				
		float3 vCamDelta = vPositionWs - g_vCamPosition.xyz;
		float flZLerpFactor = saturate( dot( vCamDelta, vCamDelta ) * g_flSunShadowingZLerpFactorRange + g_flSunShadowingZLerpFactorBase );
		flShadowScalar = lerp( flShadowScalar, 1.0f, flZLerpFactor );

		return flShadowScalar;
	}
#elif ( ( CSM_MODE == CSM_MODE_VERY_LOW_OR_LOW ) || ( CSM_MODE == CSM_MODE_ATI_FETCH4 ) )
	// VERY_LOW = Each cascade is 640x640, sample from 1 cascade only, 2 total cascades
	// LOW = Each cascade is 768x768, sample from 1 cascade only, 2 total cascades
	float CSMComputeShadowing( float3 vPositionWs ) 
	{
		float4 vPosition4Ws = float4( vPositionWs.xyz, 1.0f );
	
		float3 vPositionToSampleLs = float3( 0.0f, 0.0f, CSMTransformLightToTexture( vPosition4Ws.xyzw, g_matWorldToShadowTexMatrices[0] ).z );
		
		float2 vCascadeUVOffset = g_vCascadeAtlasUVOffsets[1].xy;//float2( .5f, 0.0f );
		vPositionToSampleLs.xy = CSMTransformLightToTexture( vPosition4Ws.xyzw, g_matWorldToShadowTexMatrices[1] ).xy;

		[flatten]
		if ( !CSMRangeTestExpanded( vPositionToSampleLs.xy ) )
		{
			vCascadeUVOffset = g_vCascadeAtlasUVOffsets[2].xy;
			vPositionToSampleLs.xy = CSMTransformLightToTexture( vPosition4Ws.xyzw, g_matWorldToShadowTexMatrices[2] ).xy;
		}
		
		float flShadowScalar = CSMSampleShadowBuffer( saturate( vPositionToSampleLs.xy ) * .5f + vCascadeUVOffset, vPositionToSampleLs.z );

		float3 vCamDelta = vPositionWs - g_vCamPosition.xyz;
		float flZLerpFactor = saturate( dot( vCamDelta, vCamDelta ) * g_flSunShadowingZLerpFactorRange + g_flSunShadowingZLerpFactorBase );
		flShadowScalar = lerp( flShadowScalar, 1.0f, flZLerpFactor );

		return flShadowScalar;
	}
#elif ( CSM_MODE == CSM_MODE_MEDIUM )
	// MEDIUM = Each cascade is 1024x1024, sample from 1 cascade only, 9 tap filtering, 3 cascades on vertexlit/phong, 2 cascades on lightmappedgeneric, 3 total cascades
	float CSMComputeShadowing( float3 vPositionWs ) 
	{
		float flShadowScalar = 1.0f;

		float4 vPosition4Ws = float4( vPositionWs.xyz, 1.0f );
	
		float3 vPositionToSampleLs = float3( 0.0f, 0.0f, CSMTransformLightToTexture( vPosition4Ws.xyzw, g_matWorldToShadowTexMatrices[0] ).z );
		float2 vCascadeAtlasUVOffset = g_vCascadeAtlasUVOffsets[0].xy;
		float flLerpFactorDisable = 1.0f;

		vPositionToSampleLs.xy = CSMTransformLightToTexture( vPosition4Ws.xyzw, g_matWorldToShadowTexMatrices[0] ).xy;

		[flatten]
		if ( !CSMRangeTestExpanded( vPositionToSampleLs.xy ) )
		{
			vCascadeAtlasUVOffset = g_vCascadeAtlasUVOffsets[1].xy;
			vPositionToSampleLs.xy = CSMTransformLightToTexture( vPosition4Ws.xyzw, g_matWorldToShadowTexMatrices[1] ).xy;

			[flatten]
			if ( !CSMRangeTestExpanded( vPositionToSampleLs.xy ) )
			{
				flLerpFactorDisable = 0.0f;
				vCascadeAtlasUVOffset = g_vCascadeAtlasUVOffsets[2].xy;
				vPositionToSampleLs.xy = CSMTransformLightToTexture( vPosition4Ws.xyzw, g_matWorldToShadowTexMatrices[2] ).xy;
			}
		}
		
		flShadowScalar = CSMSampleShadowBuffer( saturate( vPositionToSampleLs.xy ) * .5f + vCascadeAtlasUVOffset, vPositionToSampleLs.z );

		float2 vSplitLerpFactorTemp = float2( 1.0f, 1.0f ) - saturate( ( abs( vPositionToSampleLs.xy - float2( .5f, .5f ) ) - float2( g_flSunShadowingSplitLerpFactorBase, g_flSunShadowingSplitLerpFactorBase ) ) * float2( g_flSunShadowingSplitLerpFactorInvRange, g_flSunShadowingSplitLerpFactorInvRange ) );
		float flSplitLerpFactor = vSplitLerpFactorTemp.x * vSplitLerpFactorTemp.y;
		flShadowScalar = lerp( 1.0f, flShadowScalar, saturate( flSplitLerpFactor + flLerpFactorDisable ) );

		float3 vCamDelta = vPositionWs - g_vCamPosition.xyz;
		float flZLerpFactor = saturate( dot( vCamDelta, vCamDelta ) * g_flSunShadowingZLerpFactorRange + g_flSunShadowingZLerpFactorBase );
		flShadowScalar = lerp( flShadowScalar, 1.0f, flZLerpFactor );

		return flShadowScalar;
	}
#else
	// Return no shadowing.
	float CSMComputeShadowing( float3 vPositionWs )
	{
		return 1.0f;
	}
	
#endif

#endif // CSM_COMMON_FXH
// ==================================================
// Copyright LunchHouse Software, 2021
// Purpose: Blend lightmaps with CSM.
// ==================================================

#ifndef CSM_BLENDING_FXH
#define CSM_BLENDING_FXH

#ifndef CSM_COMMON_FXH
#error Included csm_blending.fxh without including csm_common.fxh!
#endif // CSM_COMMON_FXH

HALF3 BlendDiffuseLightmapWithCSM( HALF3 diffuseLighting, HALF a, float3 worldPos,
								   out float flShadow, out float flSunAmount )
{
#if (!CASCADED_SHADOW_MAPPING)
	return diffuseLighting;
#endif // CASCADED_SHADOW_MAPPING

	HALF3 blendedDiffuseLighting = diffuseLighting;

	flShadow = 1.0f;
	flSunAmount = a;

	// Can't enable dynamic jumps around the Fetch4 shader, because it can't use tex2dlod()
#if (CSM_MODE != CSM_MODE_ATI_FETCH4)
	[branch]
#endif // (CSM_MODE != CSM_MODE_ATI_FETCH4)
	if ( flSunAmount > 0.0f )
	{
		flShadow = CSMComputeShadowing( worldPos );
	
		float3 direct = a * g_vCSMLightColor.rgb;
		float3 indirect = diffuseLighting.rgb - direct;
	
		// Apply csm shadows
		blendedDiffuseLighting.rgb = ( direct * flShadow ) + indirect;
	}

	return blendedDiffuseLighting;
}

HALF3 BlendBumpDiffuseLightmapWithCSM( HALF3 diffuseLighting, HALF a1, HALF a2, HALF a3, HALF3 dp, float3 worldPos,
									   out float flShadow, out float flSunAmount )
{
#if (!CASCADED_SHADOW_MAPPING)
	return diffuseLighting;
#endif // CASCADED_SHADOW_MAPPING

	HALF3 blendedDiffuseLighting = diffuseLighting;

	flShadow = 1.0f;
	flSunAmount = 0.0f;

	// modify/correct diffuse lighting using CSM
	flSunAmount = ( a1 + a2 + a3 );

	// Can't enable dynamic jumps around the Fetch4 shader, because it can't use tex2dlod()
#if ( CSM_MODE != CSM_MODE_ATI_FETCH4 )
	[branch]
#endif // (CSM_MODE != CSM_MODE_ATI_FETCH4)
	if ( flSunAmount > 0.0f )
	{
		flShadow = CSMComputeShadowing( worldPos );

		// reconstruct direct lighting from CSM light in the bump basis
		float3 directCSM = g_vCSMLightColor.rgb * ( dp.x * a1 + dp.y * a2 + dp.z * a3 );

		// blend CSM shadows with static lighting by removing the direct CSM light where there is CSM shadow
		blendedDiffuseLighting -= directCSM * ( 1.0f - flShadow );
	}

	return blendedDiffuseLighting;
}

#endif // CSM_BLENDING_FXH
#endif

//-----------------------------------------------------------------------------------------------------------------------------

#if PUNT_TERRAIN_PROJECTOR
float4_color_return_type main( PS_INPUT i, float2 screenPosition : VPOS ) : COLOR
#elif LIGHTING_PREVIEW == 2
LPREVIEW_PS_OUT main( PS_INPUT i )
#else
float4_color_return_type main( PS_INPUT i ) : COLOR
#endif
{
	bool bDetailTexture = DETAILTEXTURE ? true : false;
	bool bBumpmap = BUMPMAP ? true : false;
	bool bEnvmapMask = ENVMAPMASK ? true : false;
	bool bBaseAlphaEnvmapMask = BASEALPHAENVMAPMASK ? true : false;
	bool bSelfIllum = SELFILLUM ? true : false;

	HALF4 baseColor = 0.0h;
	HALF4 baseColor2 = 0.0h;
	HALF4 baseColor3 = 0.0h;
	HALF4 baseColor4 = 0.0h;

	HALF4 vNormal = HALF4(0, 0, 1, 1);
	float3 baseTexCoords = float3(0,0,0);
	float3 worldPos = i.worldPos_projPosZ.xyz;
	HALF3x3 tangenttranspose = (HALF3x3)i.tangentSpaceTranspose;

	float3 worldVertToEyeVector = g_EyePos - worldPos;
	#if SEAMLESS
		baseTexCoords = i.SeamlessTexCoord_fogFactorW.xyz;
	#else
		baseTexCoords.xy = i.BASETEXCOORD.xy;
	#endif

	float3 coords = baseTexCoords;

	float2 detailTexCoord = 0.0f;
	float2 bumpmapTexCoord = 0.0f;
	float2 bumpmap2TexCoord = 0.0f;

	#if ( DETAILTEXTURE == 1 )
		detailTexCoord = i.DETAILCOORDS;
	#endif

	#if BUMPMAP
		bumpmapTexCoord = i.BUMPCOORDS;
	#endif

	GetBaseTextureAndNormal( BaseTextureSampler, BaseTextureSampler2, BaseTextureSampler3, BaseTextureSampler4, BumpmapSampler,
							 bBumpmap, coords, bumpmapTexCoord, g_uvScales23, g_BlendStartEnd4_uvScales4.zw,
							 (HALF3)i.vertexColor.rgb, baseColor, baseColor2, baseColor3, baseColor4, vNormal );
	#if ( ENVMAPANISOTROPY )
		HALF anisotropyFactor = g_EnvmapAnisotropyScale;
	#endif
	#if BUMPMAP == 1	// not ssbump
		vNormal.xyz = vNormal.xyz * 2.0h - 1.0h;					// make signed if we're not ssbump
		HALF3 vThisReallyIsANormal = vNormal.xyz;
		#if ( ENVMAPANISOTROPY )
			anisotropyFactor *= (HALF)vNormal.a;
		#endif
	#endif

	HALF4 lightmapColor1 = HALF4( 1.0, 1.0, 1.0, 1.0 );
	HALF4 lightmapColor2 = HALF4( 1.0, 1.0, 1.0, 1.0 );
	HALF4 lightmapColor3 = HALF4( 1.0, 1.0, 1.0, 1.0 );

	#if LIGHTING_PREVIEW == 0
		if ( bBumpmap )
		{
			float2 bumpCoord1;
			float2 bumpCoord2;
			float2 bumpCoord3;
			ComputeBumpedLightmapCoordinates( i.lightmapTexCoord1And2, i.lightmapTexCoord3.xy,
				bumpCoord1, bumpCoord2, bumpCoord3 );

			lightmapColor1 = LightMapSample( LightmapSampler, bumpCoord1 );
			lightmapColor2 = LightMapSample( LightmapSampler, bumpCoord2 );
			lightmapColor3 = LightMapSample( LightmapSampler, bumpCoord3 );
		}
		else
		{
			float2 bumpCoord1 = ComputeLightmapCoordinates( i.lightmapTexCoord1And2, i.lightmapTexCoord3.xy );
			lightmapColor1 = LightMapSample( LightmapSampler, bumpCoord1 );
		}
	#endif

	float2 envmapMaskTexCoord = i.ENVMAPMASKCOORDS;

	HALF4 detailColor = HALF4( 1.0f, 1.0f, 1.0f, 1.0f );

	#if DETAILTEXTURE
		#if SHADER_MODEL_PS_2_0
			detailColor = h4tex2D( DetailSampler, detailTexCoord );
		#else
			detailColor = HALF4( g_DetailTint, 1.0h ) * h4tex2D( DetailSampler, detailTexCoord );
		#endif
	#endif

	float lum1 = smoothstep( g_LumStartEnd12.x, g_LumStartEnd12.y, Luminance( baseColor.rgb ) );
	float lum2 = smoothstep( g_LumStartEnd12.z, g_LumStartEnd12.w, Luminance( baseColor2.rgb ) );
	float lum3 = smoothstep( g_LumStartEnd34.x, g_LumStartEnd34.y, Luminance( baseColor3.rgb ) );
	float lum4 = smoothstep( g_LumStartEnd34.z, g_LumStartEnd34.w, Luminance( baseColor4.rgb ) );

	float lum = lerp( 1-lum1, lum2, g_LumBlends.x );
	float blendfactor1 = i.vertexBlend.g * lum + i.vertexBlend.g;
	blendfactor1 = smoothstep( g_BlendStartEnd23.x, g_BlendStartEnd23.y, blendfactor1 );
	
	float lums = lerp( lum1, lum2, blendfactor1 );
	lum = lerp( 1-lums, lum3, g_LumBlends.y );
	float blendfactor2 = i.vertexBlend.b * lum + i.vertexBlend.b;
	blendfactor2 = smoothstep( g_BlendStartEnd23.z, g_BlendStartEnd23.w, blendfactor2 );

	lums = lerp( lums, lum3, blendfactor2 );
	lum = lerp( 1-lums, lum4, g_LumBlends.z );
	float blendfactor3 = i.vertexBlend.a * lum + i.vertexBlend.a;
	blendfactor3 = smoothstep( g_BlendStartEnd4_uvScales4.x, g_BlendStartEnd4_uvScales4.y, blendfactor3 );

//#if LIGHTING_PREVIEW == 0
//	return float4(blendfactor3, blendfactor3, blendfactor3, 1.0f);
//#endif

	baseColor = lerp( baseColor, baseColor2, blendfactor1 );

	#if ( TEXTURE3_BLENDMODE == 0 ) // blend
		baseColor = lerp( baseColor, baseColor3, blendfactor2 );
	#endif
 	#if ( TEXTURE3_BLENDMODE == 1 ) // multiply 2x
 		baseColor *= lerp( 1, baseColor3 + baseColor3, blendfactor2 );
 	#endif

	#if ( TEXTURE4_BLENDMODE == 0 ) // blend
		baseColor = lerp( baseColor, baseColor4, blendfactor3 );
	#endif
	#if ( TEXTURE4_BLENDMODE == 1 ) // multiply 2x
		baseColor *= lerp( 1, baseColor4 + baseColor4, blendfactor3 );
	#endif

	HALF3 specularFactor = 1.0h;
	if ( bBumpmap )
	{
		float fBumpBlendFactor = 1.0f;
		#if ( BUMPMAP2 == 1 )
		{
			float2 b2TexCoord = bumpmapTexCoord * g_uvScales23.xy;

			HALF4 vNormal2;
			#if ( BUMPMAP == 2 ) // ssbump mode
			{
				vNormal2 = h4tex2D( BumpmapSampler2, b2TexCoord );
				vNormal.xyz = lerp( vNormal.xyz, vNormal2.xyz, blendfactor1 );
			}
			#else
			{
				HALF4 normalTexel = h4tex2D( BumpmapSampler2, b2TexCoord );
				vNormal2 = HALF4( normalTexel.xyz * 2.0h - 1.0h, normalTexel.a );
				vNormal.xyz = normalize( lerp( vNormal.xyz, vNormal2.xyz, blendfactor1 ) );
			}
			#endif
		}
		#else
			fBumpBlendFactor = lerp( fBumpBlendFactor, g_BumpBlendFactors.x, blendfactor1 );
		#endif // BUMPMAP2 == 1

		fBumpBlendFactor = lerp( fBumpBlendFactor, g_BumpBlendFactors.y, blendfactor2 );
		fBumpBlendFactor = lerp( fBumpBlendFactor, g_BumpBlendFactors.z, blendfactor3 );

		#if ( BUMPMAP == 2 ) // ssbump mode
		{
			vNormal.xyz = lerp( float3( 0, 0, 0 ), vNormal.xyz, fBumpBlendFactor );
		}
		#else
		{
			vNormal.xyz = normalize( lerp( float3( 0, 0, 1 ), vNormal.xyz, fBumpBlendFactor ) );
		}
		#endif
	}

	#if ( BUMPMAP2 == 0 )
		if ( bEnvmapMask )
		{
			specularFactor *= h3tex2D( EnvmapMaskSampler, envmapMaskTexCoord ).xyz;	
		}
	#endif

	if ( bBaseAlphaEnvmapMask )
	{
		specularFactor *= 1.0h - baseColor.a; // Reversing alpha blows!
	}

	HALF4 albedo = HALF4( 1.0f, 1.0f, 1.0f, 1.0f );
	HALF alpha = 1.0h;
	albedo *= baseColor;
	if ( !bBaseAlphaEnvmapMask && !bSelfIllum )
	{
		alpha *= baseColor.a;
	}

	float detailBlendFactor = 0.0f;
	if ( bDetailTexture )
	{
		float detailBlendFactor = g_DetailBlendFactors.x;
		detailBlendFactor = lerp( detailBlendFactor, g_DetailBlendFactors.y, blendfactor1 );
		detailBlendFactor = lerp( detailBlendFactor, g_DetailBlendFactors.z, blendfactor2 );
		detailBlendFactor = lerp( detailBlendFactor, g_DetailBlendFactors.w, blendfactor3 );

		albedo = TextureCombine( albedo, detailColor, DETAIL_BLEND_MODE, detailBlendFactor );
		#if ( ( DETAIL_BLEND_MODE == TCOMBINE_MOD2X_SELECT_TWO_PATTERNS ) && !SELFILLUM )
		{
			// don't do this in the SELFILLUM case since we don't have enough instructions in ps20
			specularFactor *= 2.0h * lerp( detailColor.g, detailColor.b, baseColor.a );
		}
		#endif
	}

#if PUNT_TERRAIN_PROJECTOR
#if BUMPMAP == 2
	#if DETAIL_BLEND_MODE == TCOMBINE_SSBUMP_BUMP
		vNormal.xyz *= lerp( HALF3( 1, 1, 1 ), 2 * detailColor.xyz, alpha );
	#endif
	vNormal.xyz = bumpBasis[0] * vNormal.x + bumpBasis[1] * vNormal.y + bumpBasis[2] * vNormal.z;
#endif
	float3 worldNormal = mul( vNormal.xyz, tangenttranspose );
	#if BUMPMAP != 2
		worldNormal = normalize( worldNormal );
	#endif
	float4 projectedPosition = mul( float4( worldPos, 1.0 ), g_TerrainProjectorMatrix );
	float2 screen = screenPosition * g_TerrainProjectorScreen.xy + g_TerrainProjectorScreen.zw;
	HALF3 projector = DoFlashlight( g_FlashlightPos, worldPos, projectedPosition, worldNormal,
		g_FlashlightAttenuationFactors.xyz, g_FlashlightAttenuationFactors.w, TerrainProjectorSampler,
		TerrainProjectorDepthSampler, TerrainProjectorNoiseSampler, FLASHLIGHTDEPTHFILTERMODE,
		FLASHLIGHTSHADOWS != 0, screen, false, g_ShadowTweaks );
#if UBERLIGHT
	float3 lightSpace = mul( float4( worldPos, 1.0 ), g_TerrainProjectorWorldToLight ).yzx;
	projector *= uberlight( lightSpace, g_TerrainProjectorEdge0, g_TerrainProjectorEdge1,
		g_TerrainProjectorEdgeOOW, g_TerrainProjectorShearRound.xy, g_TerrainProjectorAABB, g_TerrainProjectorShearRound.zw );
#endif
	HALF fogFactor = CalcPixelFogFactor( PIXELFOGTYPE, g_FogParams, g_EyePos, worldPos, i.worldPos_projPosZ.w );
	return FinalOutput( float4( albedo.rgb * projector * g_TintValuesWithoutLightmapScale, alpha ),
		fogFactor, PIXELFOGTYPE, TONEMAP_SCALE_LINEAR );
#else

	// The vertex color contains the modulation color + vertex color combined
	#if ( SEAMLESS == 0 )
		albedo.rgb *= i.vertexColor.rgb;
	#endif

	alpha *= i.vertexColor.a;

	float flShadowScalar = 0.0;
	float flShadow = 1.0;

	// Save this off for single-pass flashlight, since we'll still need the SSBump vector, not a real normal
	HALF3 vSSBumpVector = vNormal.xyz;

	HALF3 diffuseLighting;
	if ( bBumpmap )
	{
		// ssbump
		#if ( BUMPMAP == 2 )
			#if ( DETAIL_BLEND_MODE == TCOMBINE_SSBUMP_BUMP )
				vNormal.xyz *= lerp( HALF3( 1, 1, 1 ), 2 * detailColor.xyz, alpha );
				vSSBumpVector = vNormal.xyz;
				alpha = 1;
			#endif
			diffuseLighting = vNormal.x * lightmapColor1.rgb +
				 vNormal.y * lightmapColor2.rgb +
				 vNormal.z * lightmapColor3.rgb;

			#if ( CASCADED_SHADOW_MAPPING )
				// currently not supporting CSM's with 4wayblend in ps2b/OSX since out of instructions/consts
				diffuseLighting = BlendBumpDiffuseLightmapWithCSM( diffuseLighting, lightmapColor1.a, lightmapColor2.a, lightmapColor3.a, vNormal.xyz, worldPos, flShadow, flShadowScalar );
			#endif

			// SSBump textures are created assuming the shader decodes lighting for each basis vector by taking dot( N, basis )*lightmap.
			// But the lightmaps are created assuming that the 3 coeffs sum to 1.0 and are more like barycentric coords than visibility
			// along the basis vector...so the lightmap math is really just a weighted average of the 3 directional light maps.  So a flat
			// normal should have 3 weights each = 0.333.  But since ssbump textures are created assuming the other math, a flat normal
			// converted into an ssbump texture generates 3 weights each = 0.578, so instead of all 3 weights summing to 1.0, they sum
			// to 1.733.  To adjust for this, I'm scaling these coefficients by 1 / 1.733 = 0.578. NOTE: I'm not scaling vNormal directly
			// since it is used elsewhere for flashlight computations and shouldn't be scaled for that code.
			diffuseLighting *= 0.57735025882720947h;

			diffuseLighting *= (HALF3)g_TintValuesTimesLightmapScale.rgb;
			// now, calculate vNormal for reflection purposes. if vNormal isn't needed, hopefully
			// the compiler will eliminate these calculations
			vNormal.xyz = normalize( bumpBasis[0]*vNormal.x + bumpBasis[1]*vNormal.y + bumpBasis[2]*vNormal.z);
		#else
			HALF3 dp;
			dp.x = saturate( dot( vNormal.xyz, bumpBasis[0] ) );
			dp.y = saturate( dot( vNormal.xyz, bumpBasis[1] ) );
			dp.z = saturate( dot( vNormal.xyz, bumpBasis[2] ) );
			dp *= dp;

			#if ( DETAIL_BLEND_MODE == TCOMBINE_SSBUMP_BUMP )
				dp *= 2*detailColor.rgb;
			#endif
			diffuseLighting = dp.x * lightmapColor1.rgb +
							  dp.y * lightmapColor2.rgb +
							  dp.z * lightmapColor3.rgb;
			HALF sum = dot( dp, HALF3( 1.0f, 1.0f, 1.0f ) );

			#if ( CASCADED_SHADOW_MAPPING )
				// currently not supporting CSM's with 4wayblend in ps2b/OSX since out of instructions/consts
				diffuseLighting = BlendBumpDiffuseLightmapWithCSM( diffuseLighting.rgb, lightmapColor1.a, lightmapColor2.a, lightmapColor3.a, dp, worldPos, flShadow, flShadowScalar );
			#endif

			diffuseLighting *= (HALF3)g_TintValuesTimesLightmapScale.rgb / sum;
		#endif
	}
	else
	{
		diffuseLighting = lightmapColor1.rgb;

		#if ( CASCADED_SHADOW_MAPPING )
			// currently not supporting CSM's with 4wayblend in ps2b/OSX since out of instructions/consts
			diffuseLighting = BlendDiffuseLightmapWithCSM( diffuseLighting, lightmapColor1.a, worldPos, flShadow, flShadowScalar );
		#endif

		diffuseLighting.rgb *= (HALF3)g_TintValuesTimesLightmapScale.rgb;
	}

	HALF3 worldSpaceNormal = mul( vNormal.xyz, tangenttranspose );
	#if !defined( SHADER_MODEL_PS_2_0 ) && ( FLASHLIGHT == 0 )
		diffuseLighting += (HALF3)g_cAmbientColor;
	#endif

	HALF3 diffuseComponent = albedo.rgb * diffuseLighting;

	#if ( defined( _X360 ) || defined( _PS3 ) ) && FLASHLIGHT
		// ssbump doesn't pass a normal to the flashlight...it computes shadowing a different way
		#if ( BUMPMAP == 2 )
			bool bHasNormal = false;

			float3 worldPosToLightVector = g_FlashlightPos - worldPos;

			HALF3 tangentPosToLightVector;
			tangentPosToLightVector.x = dot( worldPosToLightVector, tangenttranspose[0] );
			tangentPosToLightVector.y = dot( worldPosToLightVector, tangenttranspose[1] );
			tangentPosToLightVector.z = dot( worldPosToLightVector, tangenttranspose[2] );

			tangentPosToLightVector = normalize( tangentPosToLightVector );
			HALF nDotL = saturate( vSSBumpVector.x*dot( tangentPosToLightVector, bumpBasis[0]) +
									vSSBumpVector.y*dot( tangentPosToLightVector, bumpBasis[1]) +
									vSSBumpVector.z*dot( tangentPosToLightVector, bumpBasis[2]) );
		#else
			bool bHasNormal = true;
			HALF nDotL = 1.0h;
		#endif

		bool bShadows = FLASHLIGHTSHADOWS ? true : false;
	
		HALF3 flashlightColor = DoFlashlight( g_FlashlightPos, worldPos, i.flashlightSpacePos,
			worldSpaceNormal, g_FlashlightAttenuationFactors.xyz, 
			g_FlashlightAttenuationFactors.w, FlashlightSampler, ShadowDepthSampler,
			RandRotSampler, 0, bShadows, i.vProjPos.xy / i.vProjPos.w, false, g_ShadowTweaks, bHasNormal );

		diffuseComponent = albedo.xyz * ( diffuseLighting + ( flashlightColor * nDotL * (HALF3)g_TintValuesWithoutLightmapScale.rgb ) );
	#endif

	if ( bSelfIllum )
	{
		HALF3 selfIllumComponent = (HALF3)g_SelfIllumTint.xyz * albedo.xyz;
		diffuseComponent = lerp( diffuseComponent, selfIllumComponent, baseColor.a );
	}

	HALF3 specularLighting = HALF3( 0.0f, 0.0f, 0.0f );
	#if ( CUBEMAP )
	{
		float3 reflectVect = CalcReflectionVectorUnnormalized( worldSpaceNormal, worldVertToEyeVector );

		// Calc Fresnel factor
		HALF3 eyeVect = normalize(worldVertToEyeVector);
		HALF fresnel = 1.0h - dot( worldSpaceNormal, eyeVect );

		#if ( ENVMAPANISOTROPY ) // For anisotropic reflections on macroscopically rough sufaces like asphalt
			// Orthogonalize the view vector to the  surface normal, and use it as the anisotropy direction
			reflectVect = normalize( reflectVect );
			float3 rvec = cross( -eyeVect.xyz, worldSpaceNormal.xyz );
			float3 tang = cross( rvec, worldSpaceNormal.xyz );
				   rvec = cross( tang, reflectVect );
			float3 reflectVectAniso = normalize( cross( rvec, worldSpaceNormal.xyz ) );
			// Anisotropy amount is influenced by the view angle to the surface.  The more oblique the angle the more anisotropic the surface appears.
			anisotropyFactor *= dot( reflectVectAniso, -eyeVect );
			anisotropyFactor *= anisotropyFactor;
			reflectVect = normalize( lerp( reflectVect, reflectVectAniso, anisotropyFactor ) );
		#endif

		fresnel = max( 0, fresnel ); // precision issues on RSX cause this value to occasionally go negative, which results in a NaN presumably because of the exp(log(n)) operation
		fresnel = pow( fresnel, 4.0h ); //changing this to 4th power to save 2 cycles - visually it's very similar

		fresnel = fresnel * (HALF)g_OneMinusFresnelReflection + (HALF)g_FresnelReflection;
	
		specularLighting = (HALF)ENV_MAP_SCALE * h3texCUBE( EnvmapSampler, reflectVect ).rgb;

		#if (CUBEMAP == 2) //cubemap darkened by lightmap mode
			float3 cubemapLight = saturate( ( diffuseLighting - g_fvDiffuseCubemapMin ) * g_fvDiffuseCubemapMax );
			specularLighting = lerp( specularLighting, specularLighting * cubemapLight, (HALF)g_DiffuseCubemapScale ); //reduce the cubemap contribution when the pixel is in shadow
		#endif

		specularLighting *= specularFactor;
		specularLighting *= (HALF3)g_EnvmapTint.rgb;

		HALF3 specularLightingSquared = specularLighting * specularLighting;
		specularLighting = lerp( specularLighting, specularLightingSquared, (HALF)g_EnvmapContrast );
		HALF3 greyScale = dot( specularLighting, HALF3( 0.299f, 0.587f, 0.114f ) );
		specularLighting = lerp( greyScale, specularLighting, (HALF)g_EnvmapSaturation );

		specularLighting *= fresnel;
	}
	#endif

	if ( bDetailTexture )
	{
		diffuseComponent = TextureCombinePostLighting( diffuseComponent, detailColor, DETAIL_BLEND_MODE, detailBlendFactor );
	}

	HALF3 result = diffuseComponent + specularLighting;
	
	#if ( LIGHTING_PREVIEW == 3 )
	{
		return float4( worldSpaceNormal, i.worldPos_projPosZ.w );
	}
	#endif

	#if ( LIGHTING_PREVIEW == 1 )
	{
		float dotprod = 0.2 + abs( dot( normalize(worldSpaceNormal), normalize(worldVertToEyeVector) ) );
		return FinalOutput( float4( dotprod * albedo.xyz, alpha ), 0, PIXEL_FOG_TYPE_NONE, TONEMAP_SCALE_NONE );
	}
	#endif

	#if ( LIGHTING_PREVIEW == 2 )
	{
		LPREVIEW_PS_OUT ret;
		ret.color = float4( albedo.xyz,alpha );
		ret.normal = float4( worldSpaceNormal, i.worldPos_projPosZ.w );
		ret.position = float4( worldPos, alpha );
		ret.flags = float4( 1, 1, 1, alpha );
		return FinalOutput( ret, 0, PIXEL_FOG_TYPE_NONE, TONEMAP_SCALE_NONE );	
	}
	#endif

	#if ( LIGHTING_PREVIEW == 0 )
	{
		bool bWriteDepthToAlpha = false;

		// ps_2_b and beyond
		#if !(defined(SHADER_MODEL_PS_1_1) || defined(SHADER_MODEL_PS_1_4) || defined(SHADER_MODEL_PS_2_0))
			bWriteDepthToAlpha = ( WRITE_DEPTH_TO_DESTALPHA != 0 ) && ( WRITEWATERFOGTODESTALPHA == 0 );
		#endif

		HALF flVertexFogFactor = 0.0h;
		#if !HARDWAREFOGBLEND && !DOPIXELFOG
		{
			#if ( SEAMLESS )
			{
				flVertexFogFactor = i.SeamlessTexCoord_fogFactorW.w;
			}
			#else
			{
				flVertexFogFactor = i.baseTexCoord_fogFactorZ.z;
			}
			#endif
		}
		#endif

		HALF fogFactor = CalcPixelFogFactorSupportsVertexFog( PIXELFOGTYPE, g_FogParams, g_EyePos.xyz, worldPos, i.worldPos_projPosZ.w, flVertexFogFactor );
		#if WRITEWATERFOGTODESTALPHA && (PIXELFOGTYPE == PIXEL_FOG_TYPE_HEIGHT)
			alpha = fogFactor;
		#endif

		float4_color_return_type vOutput = FinalOutputHalf( HALF4( result.rgb, alpha ), fogFactor, PIXELFOGTYPE, TONEMAP_SCALE_LINEAR, bWriteDepthToAlpha, i.worldPos_projPosZ.w );

		#if ( defined( _X360 ) )
		{
			vOutput.xyz += ScreenSpaceOrderedDither( i.vScreenPos );
		}
		#endif

		return vOutput;
	}
	#endif
#endif
}
                                

