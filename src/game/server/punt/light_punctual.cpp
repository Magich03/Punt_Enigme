#include "cbase.h"
#include "tier0/memdbgon.h"

class CLightPunctual : public CBaseEntity
{
public:
	DECLARE_CLASS( CLightPunctual, CBaseEntity );
	DECLARE_SERVERCLASS();
	DECLARE_DATADESC();
	CLightPunctual() : m_strLightCol( NULL_STRING )
	{
		m_vLightColor.Init( 1, 1, 1 );
		m_flLightRadius = 0;
		m_flLinearAttn = 1;
		m_flQuadraticAttn = 0;
		m_bDiffuseEnabled = m_bSpecularEnabled = true;
	}
	int UpdateTransmitState() { return SetTransmitState( FL_EDICT_ALWAYS ); }
	void Spawn()
	{
		BaseClass::Spawn();
		float r = 0, g = 0, b = 0, brightness = 255;
		int count = sscanf( STRING( m_strLightCol ), "%f %f %f %f", &r, &g, &b, &brightness );
		if ( count == 1 ) g = b = r;
		if ( ( count != 1 && count != 3 && count != 4 ) || r < 0 || g < 0 || b < 0 || brightness < 0 )
			m_vLightColor.Init();
		else
			m_vLightColor.Init( powf( r / 255.0f, 2.2f ) * brightness,
				powf( g / 255.0f, 2.2f ) * brightness, powf( b / 255.0f, 2.2f ) * brightness );
		SetSolid( SOLID_NONE );
		SetMoveType( GetMoveParent() ? MOVETYPE_NOCLIP : MOVETYPE_NONE );
	}
	string_t m_strLightCol;
	CNetworkVector( m_vLightColor );
	CNetworkVar( float, m_flLightRadius );
	CNetworkVar( float, m_flLinearAttn );
	CNetworkVar( float, m_flQuadraticAttn );
	CNetworkVar( bool, m_bDiffuseEnabled );
	CNetworkVar( bool, m_bSpecularEnabled );
};

BEGIN_DATADESC( CLightPunctual )
	DEFINE_KEYFIELD( m_strLightCol, FIELD_STRING, "_light" ),
	DEFINE_FIELD( m_vLightColor, FIELD_VECTOR ),
	DEFINE_KEYFIELD( m_flLightRadius, FIELD_FLOAT, "_radius" ),
	DEFINE_KEYFIELD( m_flLinearAttn, FIELD_FLOAT, "_linear_attn" ),
	DEFINE_KEYFIELD( m_flQuadraticAttn, FIELD_FLOAT, "_quadratic_attn" ),
	DEFINE_KEYFIELD( m_bDiffuseEnabled, FIELD_BOOLEAN, "_diffuse_enabled" ),
	DEFINE_KEYFIELD( m_bSpecularEnabled, FIELD_BOOLEAN, "_specular_enabled" ),
END_DATADESC()

IMPLEMENT_SERVERCLASS_ST( CLightPunctual, DT_LightPunctual )
	SendPropVector( SENDINFO( m_vLightColor ), -1, SPROP_NOSCALE ),
	SendPropFloat( SENDINFO( m_flLightRadius ), 0, SPROP_NOSCALE ),
	SendPropFloat( SENDINFO( m_flLinearAttn ), 0, SPROP_NOSCALE ),
	SendPropFloat( SENDINFO( m_flQuadraticAttn ), 0, SPROP_NOSCALE ),
	SendPropBool( SENDINFO( m_bDiffuseEnabled ) ),
	SendPropBool( SENDINFO( m_bSpecularEnabled ) ),
END_SEND_TABLE()

class CLightPunctualPoint : public CLightPunctual
{
public:
	DECLARE_CLASS( CLightPunctualPoint, CLightPunctual );
	DECLARE_SERVERCLASS();
};
LINK_ENTITY_TO_CLASS( light_punctual, CLightPunctualPoint );
IMPLEMENT_SERVERCLASS_ST( CLightPunctualPoint, DT_LightPunctualPoint )
END_SEND_TABLE()

class CLightPunctualSpot : public CLightPunctual
{
public:
	DECLARE_CLASS( CLightPunctualSpot, CLightPunctual );
	DECLARE_SERVERCLASS();
	DECLARE_DATADESC();
	CLightPunctualSpot() { m_flLightInnerCone = m_flLightOuterCone = 64; }
	CNetworkVar( float, m_flLightInnerCone );
	CNetworkVar( float, m_flLightOuterCone );
};
LINK_ENTITY_TO_CLASS( light_punctual_spot, CLightPunctualSpot );
BEGIN_DATADESC( CLightPunctualSpot )
	DEFINE_KEYFIELD( m_flLightInnerCone, FIELD_FLOAT, "_inner_cone" ),
	DEFINE_KEYFIELD( m_flLightOuterCone, FIELD_FLOAT, "_cone" ),
END_DATADESC()
IMPLEMENT_SERVERCLASS_ST( CLightPunctualSpot, DT_LightPunctualSpot )
	SendPropFloat( SENDINFO( m_flLightInnerCone ), 0, SPROP_NOSCALE ),
	SendPropFloat( SENDINFO( m_flLightOuterCone ), 0, SPROP_NOSCALE ),
END_SEND_TABLE()
