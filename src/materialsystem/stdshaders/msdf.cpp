#include "basevsshader.h"
#include "punt_msdf_vs30.inc"
#include "punt_msdf_ps30.inc"
#include "tier0/memdbgon.h"

BEGIN_VS_SHADER( MSDF, "Multi-channel signed distance field" )
 BEGIN_SHADER_PARAMS
  SHADER_PARAM( MSDFCOLOR, SHADER_PARAM_TYPE_COLOR, "[1 1 1]", "Distance field color" )
  SHADER_PARAM( BACKGROUNDCOLOR, SHADER_PARAM_TYPE_COLOR, "[0 0 0]", "Background color" )
  SHADER_PARAM( BACKGROUNDTEXTURE, SHADER_PARAM_TYPE_TEXTURE, "", "Background texture" )
  SHADER_PARAM( BACKGROUNDTEXTURE_COLORMOD, SHADER_PARAM_TYPE_COLOR, "[1 1 1]", "Background modulation" )
  SHADER_PARAM( BACKGROUNDTEXTURE_BASE_BY_ALPHA, SHADER_PARAM_TYPE_BOOL, "0", "Mask with background alpha" )
  SHADER_PARAM( DETAIL, SHADER_PARAM_TYPE_TEXTURE, "", "Detail texture" )
  SHADER_PARAM( DETAILBLENDMODE, SHADER_PARAM_TYPE_INTEGER, "12", "Detail blend mode" )
  SHADER_PARAM( DETAILBLENDFACTOR, SHADER_PARAM_TYPE_FLOAT, "1", "Detail blend factor" )
  SHADER_PARAM( DETAILTINT, SHADER_PARAM_TYPE_COLOR, "[1 1 1]", "Detail tint" )
 END_SHADER_PARAMS
 SHADER_INIT_PARAMS()
 {
  if ( !params[MSDFCOLOR]->IsDefined() ) params[MSDFCOLOR]->SetVecValue( 1, 1, 1 );
  if ( !params[BACKGROUNDCOLOR]->IsDefined() ) params[BACKGROUNDCOLOR]->SetVecValue( 0, 0, 0 );
  if ( !params[BACKGROUNDTEXTURE_COLORMOD]->IsDefined() ) params[BACKGROUNDTEXTURE_COLORMOD]->SetVecValue( 1, 1, 1 );
  if ( !params[DETAILTINT]->IsDefined() ) params[DETAILTINT]->SetVecValue( 1, 1, 1 );
  SET_PARAM_INT_IF_NOT_DEFINED( BACKGROUNDTEXTURE_BASE_BY_ALPHA, 0 );
  SET_PARAM_INT_IF_NOT_DEFINED( DETAILBLENDMODE, 12 );
  SET_PARAM_FLOAT_IF_NOT_DEFINED( DETAILBLENDFACTOR, 1 );
  SET_FLAGS2( MATERIAL_VAR2_SUPPORTS_HW_SKINNING );
 }
 SHADER_FALLBACK { return 0; }
 SHADER_INIT
 {
  if ( params[BASETEXTURE]->IsDefined() ) LoadTexture( BASETEXTURE );
  if ( params[BACKGROUNDTEXTURE]->IsDefined() ) LoadTexture( BACKGROUNDTEXTURE );
  if ( params[DETAIL]->IsDefined() ) LoadTexture( DETAIL );
 }
 SHADER_DRAW
 {
  bool vertexColor = IS_FLAG_SET( MATERIAL_VAR_VERTEXCOLOR ) || IS_FLAG_SET( MATERIAL_VAR_VERTEXALPHA );
  bool background = params[BACKGROUNDTEXTURE]->IsTexture();
  int detailMode = params[DETAIL]->IsTexture() ? clamp( params[DETAILBLENDMODE]->GetIntValue(), 0, 12 ) : 12;
  SHADOW_STATE
  {
   pShaderShadow->EnableTexture( SHADER_SAMPLER0, true );
   pShaderShadow->EnableSRGBRead( SHADER_SAMPLER0, false );
   pShaderShadow->EnableTexture( SHADER_SAMPLER1, background );
   pShaderShadow->EnableTexture( SHADER_SAMPLER2, true );
   pShaderShadow->EnableSRGBRead( SHADER_SAMPLER2, detailMode >= 2 && detailMode <= 4 );
   pShaderShadow->EnableSRGBWrite( true );
   pShaderShadow->EnableAlphaTest( IS_FLAG_SET( MATERIAL_VAR_ALPHATEST ) );
   if ( IS_FLAG_SET( MATERIAL_VAR_TRANSLUCENT ) )
   {
    pShaderShadow->EnableBlending( true );
    pShaderShadow->BlendFunc( SHADER_BLEND_SRC_ALPHA, IS_FLAG_SET( MATERIAL_VAR_ADDITIVE ) ? SHADER_BLEND_ONE : SHADER_BLEND_ONE_MINUS_SRC_ALPHA );
    pShaderShadow->EnableDepthWrites( false );
   }
   pShaderShadow->VertexShaderVertexFormat( VERTEX_POSITION | VERTEX_NORMAL | VERTEX_FORMAT_COMPRESSED | ( vertexColor ? VERTEX_COLOR : 0 ), 1, NULL, 0 );
   DECLARE_STATIC_VERTEX_SHADER( punt_msdf_vs30 );
   SET_STATIC_VERTEX_SHADER_COMBO( VERTEXCOLOR, vertexColor );
   SET_STATIC_VERTEX_SHADER( punt_msdf_vs30 );
   DECLARE_STATIC_PIXEL_SHADER( punt_msdf_ps30 );
   SET_STATIC_PIXEL_SHADER_COMBO( VERTEXCOLOR, vertexColor );
   SET_STATIC_PIXEL_SHADER_COMBO( BACKGROUNDTEXTURE, background );
   SET_STATIC_PIXEL_SHADER_COMBO( BACKGROUNDTEXTURE_MASK_BASE_BY_ALPHA, background && params[BACKGROUNDTEXTURE_BASE_BY_ALPHA]->GetIntValue() );
   SET_STATIC_PIXEL_SHADER_COMBO( DETAIL_BLEND_MODE, detailMode );
   SET_STATIC_PIXEL_SHADER( punt_msdf_ps30 );
  }
  DYNAMIC_STATE
  {
   float unitRange[4] = { 0, 0, 0, 0 };
   if ( params[BASETEXTURE]->IsTexture() )
   {
    ITexture *texture = params[BASETEXTURE]->GetTextureValue();
    size_t size = 0;
    const unsigned char *data = (const unsigned char *)texture->GetResourceData( 0x44534d, &size );
    if ( data && size == 32 ) V_memcpy( unitRange, data + 24, 2 * sizeof( float ) );
    BindTexture( SHADER_SAMPLER0, TEXTURE_BINDFLAGS_NONE, BASETEXTURE, FRAME );
   }
   else pShaderAPI->BindStandardTexture( SHADER_SAMPLER0, TEXTURE_BINDFLAGS_NONE, TEXTURE_WHITE );
   pShaderAPI->SetPixelShaderConstant( 0, unitRange );
   SetPixelShaderConstant( 1, MSDFCOLOR );
   SetPixelShaderConstant( 3, BACKGROUNDCOLOR );
   SetPixelShaderConstant( 4, BACKGROUNDTEXTURE_COLORMOD );
   float detail[4] = { 1, 1, 1, params[DETAILBLENDFACTOR]->GetFloatValue() };
   params[DETAILTINT]->GetVecValue( detail, 3 );
   pShaderAPI->SetPixelShaderConstant( 2, detail );
   if ( background ) BindTexture( SHADER_SAMPLER1, TEXTURE_BINDFLAGS_NONE, BACKGROUNDTEXTURE );
   if ( params[DETAIL]->IsTexture() ) BindTexture( SHADER_SAMPLER2, detailMode >= 2 && detailMode <= 4 ? TEXTURE_BINDFLAGS_SRGBREAD : TEXTURE_BINDFLAGS_NONE, DETAIL );
   else pShaderAPI->BindStandardTexture( SHADER_SAMPLER2, TEXTURE_BINDFLAGS_NONE, TEXTURE_WHITE );
   DECLARE_DYNAMIC_VERTEX_SHADER( punt_msdf_vs30 );
   SET_DYNAMIC_VERTEX_SHADER_COMBO( COMPRESSED_VERTS, (int)vertexCompression );
   SET_DYNAMIC_VERTEX_SHADER_COMBO( SKINNING, pShaderAPI->GetCurrentNumBones() > 0 );
   SET_DYNAMIC_VERTEX_SHADER( punt_msdf_vs30 );
   DECLARE_DYNAMIC_PIXEL_SHADER( punt_msdf_ps30 );
   SET_DYNAMIC_PIXEL_SHADER( punt_msdf_ps30 );
  }
  Draw();
 }
END_SHADER
