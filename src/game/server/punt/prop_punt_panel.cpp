#include "cbase.h"
#include "baseanimating.h"
#include "player_pickup.h"
#include "punt_collisiongroups.h"
#include "punt_convars.h"

#include "tier0/memdbgon.h"

#define PUNT_PANEL_MODEL	"models/props_gameplay/puntpanel_001.mdl"

enum
{
	PUNT_PANEL_SKIN_OFF = 0,
	PUNT_PANEL_SKIN_ON = 1,
	PUNT_PANEL_SKIN_TIMED = 2,
};

enum
{
	PUNT_INDICATOR_OFF = 0,
	PUNT_INDICATOR_ON = 1,
	PUNT_INDICATOR_TIMER = 2,
};

class CPuntIndicator : public CBaseAnimating, public CDefaultPlayerPickupVPhysics
{
public:
	DECLARE_CLASS( CPuntIndicator, CBaseAnimating );
	DECLARE_DATADESC();

	CPuntIndicator();

	virtual void Spawn();
	virtual void Precache();
	virtual void Think();
	virtual bool CreateVPhysics();
	virtual void OnPuntActivate();

	void InputActivate( inputdata_t &inputdata );
	void InputReset( inputdata_t &inputdata );
	void ResetThink();
	void CountDown();

private:
	void ActivatePanel( CBaseEntity *pActivator );
	void Deactivate( bool bIdleSkin );
	void SetIdleSkin() { m_nSkin = m_bIsTimed ? PUNT_PANEL_SKIN_TIMED : PUNT_PANEL_SKIN_OFF; }
	void SetPuntable( bool bPuntable );
	void SetIndicators( bool bOn );
	static void SetIndicatorGroup( string_t iszName, unsigned char nFrame );

	bool		m_bActive;
	bool		m_bIsTimed;
	bool		m_bWantsToBeLocked;
	bool		m_bIsLocked;
	float		m_flTimeAmount;
	bool		m_bIsDropperPanel;
	float		m_flActivationTime;
	float		m_flDeactivationTime;
	int			m_nSecondsLeft;
	bool		m_bInvertIndicatorOutput;
	bool		m_bInvertIndicatorOutput2;
	bool		m_bInvertIndicatorOutput3;
	string_t	m_iszIndicator2;
	string_t	m_iszIndicator3;

	COutputEvent m_OnActivate;
	COutputEvent m_OnDeactivate;
};

LINK_ENTITY_TO_CLASS( prop_punt_panel, CPuntIndicator );

BEGIN_DATADESC( CPuntIndicator )
	DEFINE_FIELD( m_bActive, FIELD_BOOLEAN ),
	DEFINE_KEYFIELD( m_bIsTimed, FIELD_BOOLEAN, "timed" ),
	DEFINE_KEYFIELD( m_bWantsToBeLocked, FIELD_BOOLEAN, "locked" ),
	DEFINE_FIELD( m_bIsLocked, FIELD_BOOLEAN ),
	DEFINE_KEYFIELD( m_flTimeAmount, FIELD_FLOAT, "timeamount" ),
	DEFINE_KEYFIELD( m_bIsDropperPanel, FIELD_BOOLEAN, "dropperpanel" ),
	DEFINE_FIELD( m_flActivationTime, FIELD_TIME ),
	DEFINE_FIELD( m_flDeactivationTime, FIELD_TIME ),
	DEFINE_FIELD( m_nSecondsLeft, FIELD_INTEGER ),
	DEFINE_KEYFIELD( m_bInvertIndicatorOutput, FIELD_BOOLEAN, "invertindicator" ),
	DEFINE_KEYFIELD( m_bInvertIndicatorOutput2, FIELD_BOOLEAN, "invertindicator2" ),
	DEFINE_KEYFIELD( m_bInvertIndicatorOutput3, FIELD_BOOLEAN, "invertindicator3" ),
	DEFINE_KEYFIELD( m_iszIndicator2, FIELD_STRING, "indicator2" ),
	DEFINE_KEYFIELD( m_iszIndicator3, FIELD_STRING, "indicator3" ),

	DEFINE_OUTPUT( m_OnActivate, "OnActivate" ),
	DEFINE_OUTPUT( m_OnDeactivate, "OnDeactivate" ),

	DEFINE_INPUTFUNC( FIELD_VOID, "Reset", InputReset ),
	DEFINE_INPUTFUNC( FIELD_VOID, "Activate", InputActivate ),

	DEFINE_THINKFUNC( ResetThink ),
	DEFINE_THINKFUNC( CountDown ),
END_DATADESC()

CPuntIndicator::CPuntIndicator()
{
	m_bActive = false;
	m_bIsLocked = false;
	m_flActivationTime = 0.0f;
	m_flDeactivationTime = 0.0f;
	m_nSecondsLeft = 0;
}

void CPuntIndicator::Precache()
{
	PrecacheModel( PUNT_PANEL_MODEL );
	PrecacheScriptSound( "Punt.TickTock_Loop" );
	PrecacheScriptSound( "Punt.BoxActivate" );
	PrecacheScriptSound( "Punt.BoxDeactivate" );
}

void CPuntIndicator::Spawn()
{
	Precache();
	SetModel( PUNT_PANEL_MODEL );
	SetSolid( SOLID_VPHYSICS );
	SetPuntState( PUNTSTATE_ACTIVATION );
	SetCollisionGroup( PUNT_COLLISION_GROUP_SEMIPUNTABLE );
	AddEffects( EF_NOSHADOW );
	SetIdleSkin();
	CreateVPhysics();

	if ( m_bWantsToBeLocked )
		m_bIsLocked = true;

	SetNextThink( gpGlobals->curtime );
	SetContextThink( &CPuntIndicator::ResetThink, TICK_NEVER_THINK, "Timer" );
	SetContextThink( &CPuntIndicator::CountDown, TICK_NEVER_THINK, "CountDown" );
	AddFlag( FL_AIMTARGET );
}

bool CPuntIndicator::CreateVPhysics()
{
	VPhysicsInitNormal( SOLID_VPHYSICS, 0, false );
	SetMoveType( MOVETYPE_NONE );
	if ( VPhysicsGetObject() )
		VPhysicsGetObject()->EnableMotion( false );
	return true;
}

void CPuntIndicator::SetPuntable( bool bPuntable )
{
	if ( bPuntable )
	{
		SetPuntState( PUNTSTATE_ACTIVATION );
		SetCollisionGroup( PUNT_COLLISION_GROUP_SEMIPUNTABLE );
	}
	else
	{
		SetPuntState( PUNTSTATE_NOPUNT );
		SetCollisionGroup( PUNT_COLLISION_GROUP_UNPUNTABLE );
	}
}

void CPuntIndicator::SetIndicatorGroup( string_t iszName, unsigned char nFrame )
{
	for ( CBaseEntity *pEnt = gEntList.FindEntityByName( NULL, iszName ); pEnt; pEnt = gEntList.FindEntityByName( pEnt, iszName ) )
	{
		pEnt->SetTextureFrameIndex( nFrame );
	}
}

void CPuntIndicator::SetIndicators( bool bOn )
{
	SetIndicatorGroup( m_target, ( bOn != m_bInvertIndicatorOutput ) ? PUNT_INDICATOR_ON : PUNT_INDICATOR_OFF );
	SetIndicatorGroup( m_iszIndicator2, ( bOn != m_bInvertIndicatorOutput2 ) ? PUNT_INDICATOR_ON : PUNT_INDICATOR_OFF );
	SetIndicatorGroup( m_iszIndicator3, ( bOn != m_bInvertIndicatorOutput3 ) ? PUNT_INDICATOR_ON : PUNT_INDICATOR_OFF );
}

void CPuntIndicator::Think()
{
	BaseClass::Think();

	if ( !m_bActive )
	{
		SetIdleSkin();
		SetIndicators( false );
	}
	else if ( m_bIsTimed )
	{
		float flFrac = clamp( ( gpGlobals->curtime - m_flActivationTime ) / m_flTimeAmount, 0.0f, 1.0f );
		m_nSkin = (int)( floorf( ( 1.0f - flFrac ) * 9.0f ) + 2.0f );
	}

	if ( m_bIsTimed )
		m_bIsLocked = false;

	if ( filter_toggle.GetInt() != 0 && m_bActive && !m_bIsDropperPanel )
	{
		filter_player_act.SetValue( 1 );
		SetIdleSkin();
		SetPuntable( true );
		if ( m_bIsTimed && m_bActive ) StopSound( "Punt.TickTock_Loop" );
		EmitSound( "Punt.BoxDeactivate" );
		m_OnDeactivate.FireOutput( this, this );
		m_bActive = false;
		SetIndicators( false );
	}

	if ( !m_bActive )
		SetPuntable( filter_toggle.GetInt() == 0 );

	SetNextThink( gpGlobals->curtime );
}

void CPuntIndicator::ActivatePanel( CBaseEntity *pActivator )
{
	if ( m_bWantsToBeLocked )
		m_bIsLocked = true;

	if ( m_bActive )
		return;

	EmitSound( "Punt.BoxActivate" );
	SetPuntable( false );

	if ( !m_bIsTimed )
	{
		m_nSkin = PUNT_PANEL_SKIN_ON;
		m_OnActivate.FireOutput( pActivator, this );
		SetIndicators( true );
	}
	else
	{
		m_flActivationTime = gpGlobals->curtime;
		m_nSecondsLeft = (int)m_flTimeAmount;
		m_flDeactivationTime = m_flTimeAmount + gpGlobals->curtime;
		SetNextThink( gpGlobals->curtime + 1.0f, "CountDown" );
		EmitSound( "Punt.TickTock_Loop" );
		m_OnActivate.FireOutput( pActivator, this );
		SetNextThink( gpGlobals->curtime + m_flTimeAmount, "Timer" );
		SetIndicatorGroup( m_target, PUNT_INDICATOR_TIMER );
	}
	m_bActive = true;
}

void CPuntIndicator::OnPuntActivate()
{
	ActivatePanel( this );
}

void CPuntIndicator::InputActivate( inputdata_t &inputdata )
{
	ActivatePanel( inputdata.pActivator );
}

void CPuntIndicator::Deactivate( bool bIdleSkin )
{
	if ( m_bIsTimed && m_bActive ) StopSound( "Punt.TickTock_Loop" );
	if ( bIdleSkin )
		SetIdleSkin();
	else
		m_nSkin = PUNT_PANEL_SKIN_OFF;
	SetPuntable( true );
	m_OnDeactivate.FireOutput( this, this );
	EmitSound( "Punt.BoxDeactivate" );
	m_bActive = false;
	SetIndicators( false );
}

void CPuntIndicator::InputReset( inputdata_t &inputdata )
{
	Deactivate( false );
}

void CPuntIndicator::ResetThink()
{
	if ( m_bActive )
		Deactivate( true );
}

void CPuntIndicator::CountDown()
{
	m_nSecondsLeft--;
	if ( m_nSecondsLeft > 1 )
		SetNextThink( gpGlobals->curtime + 1.0f, "CountDown" );
}
