//========= Copyright © 1996-2010, Valve Corporation, All rights reserved. ============//
//
// Purpose: global dynamic light with cascaded shadow mapping
//
// $NoKeywords: $
//=============================================================================//

#include "cbase.h"
#include "lights.h"
#include "env_cascade_light.h"
#include "mapentities_shared.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

//#define CsmDbgMsg Msg
#define CsmDbgMsg(x)

ConVar cl_csm_auto_entity( "cl_csm_auto_entity", "1", 0, "" );

CCascadeLight *g_pCascadeLight;

LINK_ENTITY_TO_CLASS(env_cascade_light, CCascadeLight);

BEGIN_DATADESC( CCascadeLight )

	DEFINE_KEYFIELD( m_bEnabled,		FIELD_BOOLEAN, "enabled" ),
	DEFINE_KEYFIELD( m_bStartDisabled,	FIELD_BOOLEAN, "StartDisabled" ),
	DEFINE_FIELD( m_shadowDirection, FIELD_VECTOR ),
	DEFINE_FIELD( m_envLightShadowDirection, FIELD_VECTOR ),
	DEFINE_FIELD( m_bUseLightEnvAngles, FIELD_BOOLEAN ),
	DEFINE_FIELD( m_bUseLightEnvColor, FIELD_BOOLEAN ),
	DEFINE_FIELD( m_EntityLightColor, FIELD_COLOR32 ),
	DEFINE_FIELD( m_flMaxShadowDist, FIELD_FLOAT ),
	DEFINE_FIELD( m_LightColor, FIELD_COLOR32 ), 
	DEFINE_FIELD( m_LightColorScale, FIELD_INTEGER ),

// Inputs

	DEFINE_INPUTFUNC( FIELD_COLOR32, "LightColor", InputSetLightColor ),
	DEFINE_INPUTFUNC( FIELD_INTEGER, "LightColorScale", InputSetLightColorScale ),
	DEFINE_INPUTFUNC( FIELD_STRING, "SetAngles", InputSetAngles ),
	DEFINE_INPUTFUNC( FIELD_VOID, "Enable", InputEnable ),
	DEFINE_INPUTFUNC( FIELD_VOID, "Disable", InputDisable ),

END_DATADESC()

IMPLEMENT_SERVERCLASS_ST_NOBASE(CCascadeLight, DT_CascadeLight)
	SendPropVector(SENDINFO(m_shadowDirection), -1,  SPROP_NOSCALE ),
	SendPropVector(SENDINFO(m_envLightShadowDirection), -1,  SPROP_NOSCALE ),
	SendPropBool(SENDINFO(m_bEnabled) ),
	SendPropBool(SENDINFO(m_bUseLightEnvAngles) ),
	SendPropInt(SENDINFO(m_LightColor), 32, SPROP_UNSIGNED, SendProxy_Color32ToInt32 ),
	SendPropInt(SENDINFO(m_LightColorScale), 32, 0, SendProxy_Int32ToInt32 ),
	SendPropFloat(SENDINFO(m_flMaxShadowDist), 0, SPROP_NOSCALE ),
END_SEND_TABLE()

float CCascadeLight::m_flEnvLightShadowPitch;
QAngle CCascadeLight::m_EnvLightShadowAngles;
bool CCascadeLight::m_bEnvLightShadowValid;
bool CCascadeLight::m_bEnvLightColorValid;
color32 CCascadeLight::m_EnvLightColor;
int CCascadeLight::m_EnvLightColorScale;

void CCascadeLight::ResetEnvironmentLight()
{
	m_flEnvLightShadowPitch = 0.0f;
	m_EnvLightShadowAngles.Init();
	m_bEnvLightShadowValid = false;
	m_bEnvLightColorValid = false;
	m_EnvLightColor.r = m_EnvLightColor.g = m_EnvLightColor.b = m_EnvLightColor.a = 0;
	m_EnvLightColorScale = 0;
}

CCascadeLight::CCascadeLight() : 
	CBaseEntity()
{
	CsmDbgMsg( "CCascadeLight::CCascadeLight\n" );

	m_bEnabled = true;

	color32 tmp = { 255, 255, 255, 1 };
	m_LightColor = tmp;
	m_EntityLightColor = tmp;
	m_bUseLightEnvColor = true;
	m_bStartDisabled = false;

	m_LightColorScale = 255;
		
	QAngle angles;
	angles.Init( 50, 43, 0 );
	Vector vForward;
	AngleVectors( angles, &vForward );
	m_shadowDirection = vForward;
	//m_shadowDirection.Init( 0.0f, 0.0f, -1.0f );
		
	m_envLightShadowDirection = m_shadowDirection;
	m_bUseLightEnvAngles = true;
	
	m_flMaxShadowDist = 400.0f;

	g_pCascadeLight = this;
}

CCascadeLight::~CCascadeLight()
{
	if ( g_pCascadeLight == this )
		g_pCascadeLight = NULL;

	CsmDbgMsg( "CCascadeLight::~CCascadeLight\n" );
}

//------------------------------------------------------------------------------
// Purpose : Send even though we don't have a model
//------------------------------------------------------------------------------
int CCascadeLight::UpdateTransmitState()
{
	// ALWAYS transmit to all clients.
	return SetTransmitState( FL_EDICT_ALWAYS );
}


bool CCascadeLight::KeyValue( const char *szKeyName, const char *szValue )
{
	if ( FStrEq( szKeyName, "color" ) )
	{
		int r, g, b, a = 1;
		if ( sscanf( szValue, "%d %d %d %d", &r, &g, &b, &a ) < 3 )
			return false;
		m_EntityLightColor.r = clamp( r, 0, 255 );
		m_EntityLightColor.g = clamp( g, 0, 255 );
		m_EntityLightColor.b = clamp( b, 0, 255 );
		m_EntityLightColor.a = clamp( a, 0, 255 );
		UpdateEnvLight();
		return true;
	}
	else if ( FStrEq( szKeyName, "uselightenvcolor" ) )
	{
		m_bUseLightEnvColor = atoi( szValue ) != 0;
		UpdateEnvLight();
		return true;
	}
	else if ( FStrEq( szKeyName, "angles" ) )
	{
		QAngle angles;
		UTIL_StringToVector( angles.Base(), szValue );
		if (angles == vec3_angle)
		{
			angles.Init( 50, 43, 0 );
		}
		Vector vForward;
		AngleVectors( angles, &vForward );
		m_shadowDirection = vForward;
		return true;
	}
	else if ( FStrEq( szKeyName, "uselightenvangles" ) )
	{
		m_bUseLightEnvAngles = ( atoi( szValue ) != 0 );
		return true;
	}
	else if ( FStrEq( szKeyName, "maxshadowdistance" ) )
	{
		m_flMaxShadowDist = atof( szValue );
		return true;
	}
	
	return BaseClass::KeyValue( szKeyName, szValue );
}

bool CCascadeLight::GetKeyValue( const char *szKeyName, char *szValue, int iMaxLen )
{
	if ( FStrEq( szKeyName, "color" ) )
	{
		Q_snprintf( szValue, iMaxLen, "%d %d %d %d", m_LightColor.GetR(), m_LightColor.GetG(), m_LightColor.GetB(), m_LightColor.GetA() );
		return true;
	}
	return BaseClass::GetKeyValue( szKeyName, szValue, iMaxLen );
}

//------------------------------------------------------------------------------
// Purpose :
//------------------------------------------------------------------------------
void CCascadeLight::Spawn( void )
{
	Precache();
	SetSolid( SOLID_NONE );

	if( m_bStartDisabled )
	{
		m_bEnabled = false;
	}
	else
	{
		m_bEnabled = true;
	}

	UpdateEnvLight();

	//SetClassname( "cascadelight" );

	BaseClass::Spawn();
}

static bool HasLightDirection( const Vector &direction )
{
	return direction.IsValid() && IsFinite( direction.LengthSqr() ) && direction.LengthSqr() > 1e-8f;
}

void CCascadeLight::OnRestore()
{
	BaseClass::OnRestore();

	const bool needLight = !HasLightDirection( m_shadowDirection );
	const bool needEnv = !HasLightDirection( m_envLightShadowDirection );
	if ( !needLight && !needEnv )
		return;

	char value[MAPKEY_MAXLENGTH];
	const char *light = NULL;
	const char *environment = NULL;
	const char *singleLight = NULL;
	int count = 0;
	for ( const char *data = engine->GetMapEntitiesString(); data; data = MapEntity_SkipToNextEntity( data, value ) )
	{
		data = MapEntity_ParseToken( data, value );
		if ( !data || value[0] != '{' )
			break;
		if ( !MapEntity_ExtractValue( data, "classname", value ) )
			continue;
		if ( FStrEq( value, "light_environment" ) )
			environment = data;
		else if ( FStrEq( value, "env_cascade_light" ) )
		{
			++count;
			singleLight = data;
			if ( GetHammerID() > 0 && MapEntity_ExtractValue( data, "hammerid", value ) && atoi( value ) == GetHammerID() )
				light = data;
		}
	}
	if ( !light && count == 1 )
		light = singleLight;

	if ( needLight )
	{
		if ( light && MapEntity_ExtractValue( light, "angles", value ) )
			KeyValue( "angles", value );
		if ( !HasLightDirection( m_shadowDirection ) )
			KeyValue( "angles", "50 43 0" );
	}

	if ( needLight && needEnv )
	{
		m_bUseLightEnvAngles = !light || !MapEntity_ExtractValue( light, "uselightenvangles", value ) || atoi( value ) != 0;
		if ( m_flMaxShadowDist <= 0.0f && light && MapEntity_ExtractValue( light, "maxshadowdistance", value ) )
			KeyValue( "maxshadowdistance", value );
	}

	if ( needEnv )
	{
		Vector direction = m_shadowDirection;
		if ( environment )
		{
			QAngle angles( 0, 0, 0 );
			if ( MapEntity_ExtractValue( environment, "angles", value ) )
				UTIL_StringToVector( angles.Base(), value );
			angles.x = MapEntity_ExtractValue( environment, "pitch", value ) ? -atof( value ) : 0.0f;
			angles.z = 0;
			if ( angles.IsValid() )
				AngleVectors( angles, &direction );
		}
		m_envLightShadowDirection = direction;
	}
}

void CCascadeLight::Release( void )
{
	g_pCascadeLight = NULL;
}



//------------------------------------------------------------------------------
// Purpose :
//------------------------------------------------------------------------------
void CCascadeLight::OnActivate()
{
}

//------------------------------------------------------------------------------
// Purpose :
//------------------------------------------------------------------------------
void CCascadeLight::OnDeactivate()
{
}

//------------------------------------------------------------------------------
// Input values
//------------------------------------------------------------------------------
void CCascadeLight::InputSetAngles( inputdata_t &inputdata )
{
	const char *pAngles = inputdata.value.String();

	QAngle angles;
	UTIL_StringToVector( angles.Base(), pAngles );

	Vector vTemp;
	AngleVectors( angles, &vTemp );
	m_shadowDirection = vTemp;
	m_bUseLightEnvAngles = false;
}

//------------------------------------------------------------------------------
// Purpose : Input handlers
//------------------------------------------------------------------------------
void CCascadeLight::InputEnable( inputdata_t &inputdata )
{
	m_bEnabled = true;
}

void CCascadeLight::InputDisable( inputdata_t &inputdata )
{
	m_bEnabled = false;
}

void CCascadeLight::InputSetLightColor( inputdata_t &inputdata )
{
	m_bUseLightEnvColor = false;
	m_EntityLightColor = inputdata.value.Color32();
	m_LightColor = m_EntityLightColor;
}

void CCascadeLight::InputSetLightColorScale( inputdata_t &inputdata )
{
	m_LightColorScale = MAX( 0, inputdata.value.Int() );
}

void CCascadeLight::SetLightColor( int r, int g, int b, int a )
{
	m_bEnvLightColorValid = true;
	m_EnvLightColor.r = r;
	m_EnvLightColor.g = g;
	m_EnvLightColor.b = b;

	m_EnvLightColor.a = 0; // use light scale as potentially > 255

	m_EnvLightColorScale = a;

	if ( g_pCascadeLight )
	{
		g_pCascadeLight->UpdateEnvLight();
	}
}

void CCascadeLight::SetEnabled( bool bEnable )
{
	m_bEnabled = bEnable;
}

void CCascadeLight::UpdateEnvLight()
{
	// Color and direction are independent choices in the PUNT FGD.
	// Keep the authored color even when light_environment spawns first.
	if ( m_bUseLightEnvColor && m_bEnvLightColorValid )
	{
		m_LightColor = m_EnvLightColor;
		m_LightColorScale = m_EnvLightColorScale;
	}
	else
	{
		m_LightColor = m_EntityLightColor;
		m_LightColorScale = 255;
	}

	if ( !m_bEnvLightShadowValid )
		return;

	QAngle angles;
	angles.x = -m_flEnvLightShadowPitch;
	angles.y = m_EnvLightShadowAngles.y;
	angles.z = 0;
		
	Vector vForward;
	AngleVectors( angles, &vForward );
	m_envLightShadowDirection = vForward;
}

void CCascadeLight::SetEnvLightShadowPitch( float flPitch ) 
{ 
	m_flEnvLightShadowPitch = flPitch; 
	m_bEnvLightShadowValid = true;

	if ( g_pCascadeLight )
	{
		g_pCascadeLight->UpdateEnvLight();
	}
}

void CCascadeLight::SetEnvLightShadowAngles( const QAngle &angles ) 
{ 
	m_EnvLightShadowAngles = angles; 
	m_bEnvLightShadowValid = true;

	if ( g_pCascadeLight )
	{
		g_pCascadeLight->UpdateEnvLight();
	}
}

class CCSMLightManager : public CAutoGameSystemPerFrame
{
public:
	CCSMLightManager()
	{
	}
	
	virtual ~CCSMLightManager()
	{
	}

	virtual void LevelInitPreEntity()
	{
		CsmDbgMsg( "**** LevelInitPreEntity\n" );
		CCascadeLight::ResetEnvironmentLight();
	}

	virtual void LevelInitPostEntity()
	{
		CsmDbgMsg( "**** LevelInitPostEntity\n" );

		if ( !cl_csm_auto_entity.GetBool() || !CCascadeLight::HasEnvironmentLight() )
			return;
		if ( g_pCascadeLight ) 
			return;
				
		// Supply cascaded shadows for the current map's environment light.
		CBaseEntity *entity = dynamic_cast< CBaseEntity * >( CreateEntityByName( "env_cascade_light" ) );
		if (entity)
		{
			entity->Precache();
			entity->KeyValue( "targetname", "cascadelight" );
			DispatchSpawn(entity);
		}
	}

	virtual void LevelShutdownPreEntity()
	{
		CsmDbgMsg( "**** LevelShutdownPreEntity\n" );
	}
	
	virtual void LevelShutdownPostEntity()
	{
		CsmDbgMsg( "**** LevelShutdownPostEntity\n" );
	}

	virtual void Shutdown()
	{
		CsmDbgMsg( "**** Shutdown\n" );
	}
};

CCSMLightManager g_CSMLightManager;

void C_CSM_Server_Status( const CCommand& args )
{
	Msg( "Entity exists: %u\n", g_pCascadeLight != NULL );
}

static ConCommand cl_csm_server_status("cl_csm_server_status", C_CSM_Server_Status, "Usage:\n cl_csm_server_status\n", 0);
