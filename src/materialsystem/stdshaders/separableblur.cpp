#include "basevsshader.h"
#include "cpp_shader_constant_register_map.h"
#include "punt_separableblur_vs30.inc"
#include "tier0/memdbgon.h"

static const ShaderComboSemantics_t s_SeparableBlurPixelCombos =
{
 "punt_separableblur_ps30", NULL, 0, NULL, 0
};
class CSeparableBlurPixelRegistration
{
public:
 CSeparableBlurPixelRegistration() { GetShaderDLL()->AddShaderComboInformation( &s_SeparableBlurPixelCombos ); }
};
static CSeparableBlurPixelRegistration s_SeparableBlurPixelRegistration;

BEGIN_VS_SHADER( SeparableBlur, "Separable seven-tap blur" )
 BEGIN_SHADER_PARAMS
  SHADER_PARAM( OFFSET, SHADER_PARAM_TYPE_VEC4, "[0 0 0 0]", "Sample spacing in texture coordinates" )
 END_SHADER_PARAMS
 SHADER_INIT_PARAMS()
 {
  if ( !params[OFFSET]->IsDefined() ) params[OFFSET]->SetVecValue( 0, 0, 0, 0 );
 }
 SHADER_FALLBACK { return 0; }
 SHADER_INIT
 {
  if ( params[BASETEXTURE]->IsDefined() ) LoadTexture( BASETEXTURE, TEXTUREFLAGS_SRGB );
 }
 SHADER_DRAW
 {
  SHADOW_STATE
  {
   pShaderShadow->EnableDepthWrites( false );
   pShaderShadow->EnableTexture( SHADER_SAMPLER0, true );
   pShaderShadow->EnableSRGBRead( SHADER_SAMPLER0, true );
   pShaderShadow->EnableSRGBWrite( true );
   pShaderShadow->VertexShaderVertexFormat( VERTEX_POSITION, 1, NULL, 0 );
   DECLARE_STATIC_VERTEX_SHADER( punt_separableblur_vs30 );
   SET_STATIC_VERTEX_SHADER( punt_separableblur_vs30 );
   pShaderShadow->SetPixelShader( "punt_separableblur_ps30", 0 );
  }
  DYNAMIC_STATE
  {
   if ( params[BASETEXTURE]->IsTexture() ) BindTexture( SHADER_SAMPLER0, TEXTURE_BINDFLAGS_SRGBREAD, BASETEXTURE );
   else pShaderAPI->BindStandardTexture( SHADER_SAMPLER0, TEXTURE_BINDFLAGS_NONE, TEXTURE_BLACK );
   SetVertexShaderConstant( VERTEX_SHADER_SHADER_SPECIFIC_CONST_0, OFFSET );
   DECLARE_DYNAMIC_VERTEX_SHADER( punt_separableblur_vs30 );
   SET_DYNAMIC_VERTEX_SHADER( punt_separableblur_vs30 );
   pShaderAPI->SetPixelShaderIndex( 0 );
  }
  Draw();
 }
END_SHADER
