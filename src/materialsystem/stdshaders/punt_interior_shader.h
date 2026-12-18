// PUNT's brush and model materials use two spellings for the room parameters.
static const ShaderComboSemantics_t s_InteriorVS = { "punt_interior_vs30", NULL, 0, NULL, 0 };
static const ShaderComboSemantics_t s_InteriorPS = { "punt_interior_ps30", NULL, 0, NULL, 0 };
static struct CInteriorRegistration
{
	CInteriorRegistration()
	{
		GetShaderDLL()->AddShaderComboInformation( &s_InteriorVS );
		GetShaderDLL()->AddShaderComboInformation( &s_InteriorPS );
	}
} s_RegisterInterior;

BEGIN_VS_SHADER( InteriorMapping, "PUNT parallax room atlas" )
	BEGIN_SHADER_PARAMS
		SHADER_PARAM( ROOM_WIDTH, SHADER_PARAM_TYPE_FLOAT, "1", "room width" )
		SHADER_PARAM( ROOM_DEPTH, SHADER_PARAM_TYPE_FLOAT, "1", "room depth" )
		SHADER_PARAM( ROOM_OFFSET, SHADER_PARAM_TYPE_FLOAT, "0", "room offset" )
		SHADER_PARAM( RANDOM_SEED, SHADER_PARAM_TYPE_FLOAT, "0", "random seed" )
		SHADER_PARAM( ROOMWIDTH, SHADER_PARAM_TYPE_FLOAT, "1", "roomwidth" )
		SHADER_PARAM( ROOMDEPTH, SHADER_PARAM_TYPE_FLOAT, "1", "roomdepth" )
		SHADER_PARAM( ROOMOFFSET, SHADER_PARAM_TYPE_FLOAT, "0", "roomoffset" )
		SHADER_PARAM( RANDOMSEED, SHADER_PARAM_TYPE_FLOAT, "0", "randomseed" )
		SHADER_PARAM( USE_WORLDPOS_AS_RANDOM_SEED, SHADER_PARAM_TYPE_FLOAT, "0", "use worldpos as random seed" )
		SHADER_PARAM( DEPTH_FADE, SHADER_PARAM_TYPE_FLOAT, "0", "depth fade" )
		SHADER_PARAM( DEPTH_FADE_START, SHADER_PARAM_TYPE_FLOAT, "0", "depth fade start" )
		SHADER_PARAM( DEPTH_FADE_END, SHADER_PARAM_TYPE_FLOAT, "10", "depth fade end" )
		SHADER_PARAM( DECORATION_LAYERS_MIN, SHADER_PARAM_TYPE_FLOAT, "0", "decoration layers min" )
		SHADER_PARAM( DECORATION_LAYERS_MAX, SHADER_PARAM_TYPE_FLOAT, "0", "decoration layers max" )
		SHADER_PARAM( DECORATION_LAYERS_DEPTH_MIN, SHADER_PARAM_TYPE_FLOAT, "0", "decoration layers depth min" )
		SHADER_PARAM( DECORATION_LAYERS_DEPTH_MAX, SHADER_PARAM_TYPE_FLOAT, "1", "decoration layers depth max" )
		SHADER_PARAM( DECORATION_ATLAS, SHADER_PARAM_TYPE_TEXTURE, "", "Four decoration tiles" )
		SHADER_PARAM( DEPTH_FADE_COLOR, SHADER_PARAM_TYPE_VEC4, "[0 0 0 1]", "Fog color" )
	END_SHADER_PARAMS

	SHADER_INIT_PARAMS()
	{
		if ( !params[ROOM_WIDTH]->IsDefined() ) params[ROOM_WIDTH]->SetFloatValue( 1.0f );
		if ( !params[ROOM_DEPTH]->IsDefined() ) params[ROOM_DEPTH]->SetFloatValue( 1.0f );
		if ( !params[ROOM_OFFSET]->IsDefined() ) params[ROOM_OFFSET]->SetFloatValue( 0.0f );
		if ( !params[RANDOM_SEED]->IsDefined() ) params[RANDOM_SEED]->SetFloatValue( 0.0f );
		if ( !params[ROOMWIDTH]->IsDefined() ) params[ROOMWIDTH]->SetFloatValue( 1.0f );
		if ( !params[ROOMDEPTH]->IsDefined() ) params[ROOMDEPTH]->SetFloatValue( 1.0f );
		if ( !params[ROOMOFFSET]->IsDefined() ) params[ROOMOFFSET]->SetFloatValue( 0.0f );
		if ( !params[RANDOMSEED]->IsDefined() ) params[RANDOMSEED]->SetFloatValue( 0.0f );
		if ( !params[USE_WORLDPOS_AS_RANDOM_SEED]->IsDefined() ) params[USE_WORLDPOS_AS_RANDOM_SEED]->SetFloatValue( 0.0f );
		if ( !params[DEPTH_FADE]->IsDefined() ) params[DEPTH_FADE]->SetFloatValue( 0.0f );
		if ( !params[DEPTH_FADE_START]->IsDefined() ) params[DEPTH_FADE_START]->SetFloatValue( 0.0f );
		if ( !params[DEPTH_FADE_END]->IsDefined() ) params[DEPTH_FADE_END]->SetFloatValue( 10.0f );
		if ( !params[DECORATION_LAYERS_MIN]->IsDefined() ) params[DECORATION_LAYERS_MIN]->SetFloatValue( 0.0f );
		if ( !params[DECORATION_LAYERS_MAX]->IsDefined() ) params[DECORATION_LAYERS_MAX]->SetFloatValue( 0.0f );
		if ( !params[DECORATION_LAYERS_DEPTH_MIN]->IsDefined() ) params[DECORATION_LAYERS_DEPTH_MIN]->SetFloatValue( 0.0f );
		if ( !params[DECORATION_LAYERS_DEPTH_MAX]->IsDefined() ) params[DECORATION_LAYERS_DEPTH_MAX]->SetFloatValue( 1.0f );
		if ( !params[DEPTH_FADE_COLOR]->IsDefined() )
			params[DEPTH_FADE_COLOR]->SetVecValue( 0, 0, 0, 1 );
	}

	SHADER_FALLBACK
	{
		if ( !g_pHardwareConfig->SupportsPixelShaders_3_0() )
			return "UnlitGeneric";
		return 0;
	}

	SHADER_INIT
	{
		LoadTexture( BASETEXTURE, TEXTUREFLAGS_SRGB );
		if ( params[DECORATION_ATLAS]->IsDefined() )
			LoadTexture( DECORATION_ATLAS, TEXTUREFLAGS_SRGB );
	}

	SHADER_DRAW
	{
		SHADOW_STATE
		{
			pShaderShadow->EnableSRGBWrite( true );
			pShaderShadow->EnableTexture( SHADER_SAMPLER0, true );
			pShaderShadow->EnableTexture( SHADER_SAMPLER1, true );
			pShaderShadow->EnableSRGBRead( SHADER_SAMPLER0, true );
			pShaderShadow->EnableSRGBRead( SHADER_SAMPLER1, true );
			pShaderShadow->VertexShaderVertexFormat( VERTEX_POSITION | VERTEX_FORMAT_COMPRESSED, 1, NULL, 0 );
			pShaderShadow->SetVertexShader( "punt_interior_vs30", 0 );
			pShaderShadow->SetPixelShader( "punt_interior_ps30", 0 );
		}
		DYNAMIC_STATE
		{
			const bool model = IS_FLAG_SET( MATERIAL_VAR_MODEL );
			const bool decor = params[DECORATION_ATLAS]->IsTexture();
			BindTexture( SHADER_SAMPLER0, TEXTURE_BINDFLAGS_SRGBREAD, BASETEXTURE );
			BindTexture( SHADER_SAMPLER1, TEXTURE_BINDFLAGS_SRGBREAD, decor ? int( DECORATION_ATLAS ) : int( BASETEXTURE ) );
			float c[5][4] = {};
			pShaderAPI->GetWorldSpaceCameraPosition( c[0] );
			c[1][0] = MAX( 0.001f, params[model ? ROOMWIDTH : ROOM_WIDTH]->GetFloatValue() );
			c[1][1] = MAX( 0.001f, params[model ? ROOMDEPTH : ROOM_DEPTH]->GetFloatValue() );
			c[1][2] = params[model ? ROOMOFFSET : ROOM_OFFSET]->GetFloatValue();
			c[1][3] = params[model ? RANDOMSEED : RANDOM_SEED]->GetFloatValue();
			c[2][0] = params[DEPTH_FADE_START]->GetFloatValue();
			c[2][1] = params[DEPTH_FADE_END]->GetFloatValue();
			c[2][2] = params[DEPTH_FADE]->GetFloatValue();
			c[2][3] = params[USE_WORLDPOS_AS_RANDOM_SEED]->GetFloatValue();
			params[DEPTH_FADE_COLOR]->GetVecValue( c[3], 4 );
			if ( decor )
			{
				c[4][0] = params[DECORATION_LAYERS_MIN]->GetFloatValue();
				c[4][1] = params[DECORATION_LAYERS_MAX]->GetFloatValue();
				c[4][2] = params[DECORATION_LAYERS_DEPTH_MIN]->GetFloatValue();
				c[4][3] = params[DECORATION_LAYERS_DEPTH_MAX]->GetFloatValue();
			}
			pShaderAPI->SetPixelShaderConstant( 0, c[0], 5 );
			pShaderAPI->SetVertexShaderIndex( 0 );
			pShaderAPI->SetPixelShaderIndex( 0 );
		}
		Draw();
	}
END_SHADER
