#include "pch_materialsystem.h"
#include "punctual_light.h"
#include "tier0/memdbgon.h"

class CPunctualLight : public IPunctualLight
{
public:
	PunctualLightDesc_t m_Desc;
	bool m_bAllocated;
	bool m_bHidden = false;
	float m_flInnerCos;

	CPunctualLight() : m_bAllocated( false ) { InitPoint( vec3_origin, Vector( 1, 1, 1 ), 0, 1, 0 ); }
	void InitPoint( const Vector &position, const Vector &color, float radius, float linearFalloff, float quadraticFalloff )
	{
		memset( &m_Desc, 0, sizeof( m_Desc ) );
		SetPosition( position );
		SetColor( color );
		SetRadius( radius );
		SetLinearFalloff( linearFalloff );
		SetQuadraticFalloff( quadraticFalloff );
		m_Desc.vSpotLightInnerOuterConeCosines.Init( -1, 2, 0, 0 );
		m_flInnerCos = -0.5f;
		SetDiffuseEnabled( true );
		SetSpecularEnabled( true );
	}
	void InitSpot( const Vector &position, const Vector &color, const Vector &direction, float radius,
		float outerAngle, float innerAngle, float linearFalloff, float quadraticFalloff )
	{
		InitPoint( position, color, radius, linearFalloff, quadraticFalloff );
		SetDirection( direction );
		SetOuterCone( outerAngle );
		SetInnerCone( innerAngle );
	}
	void SetPosition( const Vector &v ) { m_Desc.vLightPosition_flInvRadius.AsVector3D() = v; }
	void SetColor( const Vector &v ) { m_Desc.vLightColor.AsVector3D() = v; }
	void SetDirection( const Vector &v ) { m_Desc.vLightDirection.AsVector3D() = v; VectorNormalize( m_Desc.vLightDirection.AsVector3D() ); }
	void SetRadius( float r )
	{
		r = MAX( r, 0.0f );
		m_Desc.vLightPosition_flInvRadius.w = r > 0 ? 1.0f / r : 0;
		m_Desc.vLightFalloffParams.z = r * r;
	}
	void SetInnerCone( float angle ) { m_flInnerCos = cosf( DEG2RAD( clamp( angle, 0.0f, 180.0f ) ) ); UpdateCone(); }
	void SetOuterCone( float angle ) { m_Desc.vSpotLightInnerOuterConeCosines.x = cosf( DEG2RAD( clamp( angle, 0.0f, 180.0f ) ) ); UpdateCone(); }
	void SetLinearFalloff( float f ) { m_Desc.vLightFalloffParams.x = MAX( f, 0.0f ); }
	void SetQuadraticFalloff( float f ) { m_Desc.vLightFalloffParams.y = MAX( f, 0.0f ); }
	void SetDiffuseEnabled( bool b ) { m_Desc.vLightShadowIndex_vLightParams.z = b ? 1.0f : 0.0f; }
	void SetSpecularEnabled( bool b ) { m_Desc.vLightShadowIndex_vLightParams.w = b ? 1.0f : 0.0f; }
private:
	void UpdateCone() { m_Desc.vSpotLightInnerOuterConeCosines.y = 1.0f / MAX( m_flInnerCos - m_Desc.vSpotLightInnerOuterConeCosines.x, 0.0001f ); }
};

class CPunctualLightsMgr : public IPunctualLightsMgr
{
public:
	CPunctualLight m_Lights[MAX_PUNCTUAL_LIGHTS];
	IPunctualLight *CreateLight()
	{
		for ( int i = 0; i < MAX_PUNCTUAL_LIGHTS; ++i )
		{
			if ( m_Lights[i].m_bAllocated ) continue;
			m_Lights[i].InitPoint( vec3_origin, Vector( 1, 1, 1 ), 0, 1, 0 );
			m_Lights[i].m_bAllocated = true;
			m_Lights[i].m_bHidden = false;
			return &m_Lights[i];
		}
		Warning( "Maximum of %d punctual lights reached.\n", MAX_PUNCTUAL_LIGHTS );
		return NULL;
	}
	bool DestroyLight( IPunctualLight *pLight )
	{
		for ( int i = 0; i < MAX_PUNCTUAL_LIGHTS; ++i )
		{
			if ( pLight == &m_Lights[i] && m_Lights[i].m_bAllocated )
			{
				m_Lights[i].m_bAllocated = false;
				return true;
			}
		}
		return false;
	}
	bool IsFull() const
	{
		for ( int i = 0; i < MAX_PUNCTUAL_LIGHTS; ++i )
			if ( !m_Lights[i].m_bAllocated ) return false;
		return true;
	}
	void GetState( PunctualLightingState_t &state ) const
	{
		state = PunctualLightingState_t();
		for ( int i = 0; i < MAX_PUNCTUAL_LIGHTS; ++i )
			if ( m_Lights[i].m_bAllocated && !m_Lights[i].m_bHidden ) state.m_Lights[i] = m_Lights[i].m_Desc;
	}
};

static CPunctualLightsMgr s_PunctualLights;
IPunctualLightsMgr *PunctualLightsMgr() { return &s_PunctualLights; }
static ConVar mat_plights_always_recompile( "mat_plights_always_recompile", "0", FCVAR_CHEAT, "Rebuild punctual light constants every frame." );
static bool s_ForceRecompile = true;
void GetPunctualLightingState( PunctualLightingState_t &state )
{
	static PunctualLightingState_t cached;
	bool rebuild = s_ForceRecompile || mat_plights_always_recompile.GetBool();
	for ( int i = 0; i < MAX_PUNCTUAL_LIGHTS && !rebuild; ++i )
	{
		const CPunctualLight &light = s_PunctualLights.m_Lights[i];
		static const PunctualLightingState_t empty;
		const PunctualLightDesc_t &expected = ( light.m_bAllocated && !light.m_bHidden ) ? light.m_Desc : empty.m_Lights[i];
		rebuild = memcmp( &cached.m_Lights[i], &expected, sizeof( expected ) ) != 0;
	}
	if ( rebuild ) s_PunctualLights.GetState( cached );
	s_ForceRecompile = false;
	state = cached;
}

static IPunctualLight *s_TestLights[MAX_PUNCTUAL_LIGHTS] = {};
static void ClearTestLights()
{
	for ( int i = 0; i < MAX_PUNCTUAL_LIGHTS; ++i )
	{
		s_PunctualLights.DestroyLight( s_TestLights[i] );
		s_TestLights[i] = NULL;
	}
}

static void AddTestLight( const CCommand &args )
{
	if ( args.ArgC() != 8 && args.ArgC() != 12 )
	{
		Msg( "Usage: %s x y z radius r g b [pitch yaw inner outer]\n", args[0] );
		return;
	}
	for ( int i = 0; i < MAX_PUNCTUAL_LIGHTS; ++i )
	{
		if ( s_TestLights[i] ) continue;
		IPunctualLight *pLight = s_PunctualLights.CreateLight();
		if ( !pLight ) return;
		s_TestLights[i] = pLight;
		Vector position( atof( args[1] ), atof( args[2] ), atof( args[3] ) );
		Vector color( atof( args[5] ), atof( args[6] ), atof( args[7] ) );
		float radius = atof( args[4] );
		if ( args.ArgC() == 12 )
		{
			Vector direction;
			AngleVectors( QAngle( atof( args[8] ), atof( args[9] ), 0 ), &direction );
			pLight->InitSpot( position, color, direction, radius, atof( args[11] ), atof( args[10] ), 1, 0 );
		}
		else pLight->InitPoint( position, color, radius, 1, 0 );
		Msg( "Created punctual test light %d\n", i );
		return;
	}
}

CON_COMMAND_F( mat_punctual_test_add, "Add a point or spot light.", FCVAR_CHEAT ) { AddTestLight( args ); }
CON_COMMAND_F( mat_punctual_test_clear, "Remove manual lights.", FCVAR_CHEAT ) { ClearTestLights(); }
CON_COMMAND_F( mat_plights_add, "Add a light: x y z radius r g b [pitch yaw inner outer].", FCVAR_CHEAT ) { AddTestLight( args ); }
CON_COMMAND_F( mat_plights_remove_all, "Remove manual lights and hide entity lights until restored.", FCVAR_CHEAT )
{
	ClearTestLights();
	// Entities retain pointers to their own slots until UpdateOnRemove.
	for ( auto &light : s_PunctualLights.m_Lights ) light.m_bHidden = light.m_bAllocated;
}
CON_COMMAND_F( mat_plights_restore, "Restore entity lights hidden by mat_plights_remove_all.", FCVAR_CHEAT )
{
	for ( auto &light : s_PunctualLights.m_Lights ) light.m_bHidden = false;
}
CON_COMMAND_F( mat_plights_force_recompile, "Rebuild punctual lighting on the next frame.", FCVAR_CHEAT )
{
	s_ForceRecompile = true;
}
CON_COMMAND_F( mat_plights_spew, "List point and spot lights.", FCVAR_CHEAT )
{
	int count = 0;
	for ( int i = 0; i < MAX_PUNCTUAL_LIGHTS; ++i )
	{
		const auto &light = s_PunctualLights.m_Lights[i];
		if ( !light.m_bAllocated ) continue;
		const auto &p = light.m_Desc.vLightPosition_flInvRadius;
		const auto &c = light.m_Desc.vLightColor;
		Msg( "Punctual light %d at %.1f %.1f %.1f radius %.1f RGB %.2f %.2f %.2f%s\n",
			i, p.x, p.y, p.z, p.w ? 1.f / p.w : 0.f, c.x, c.y, c.z, light.m_bHidden ? " hidden" : "" );
		++count;
	}
	Msg( "%d of %d punctual light slots allocated\n", count, MAX_PUNCTUAL_LIGHTS );
}
