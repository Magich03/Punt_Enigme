#include "cbase.h"
#include "baseanimating.h"
#include "physics.h"
#include "tier0/memdbgon.h"

class CPuntWallButton : public CBaseAnimating
{
public:
	DECLARE_CLASS( CPuntWallButton, CBaseAnimating );
	DECLARE_DATADESC();
	int ObjectCaps() override { return BaseClass::ObjectCaps() | FCAP_IMPULSE_USE; }
	void Precache() override
	{
		PrecacheModel( "models/props_gameplay/wall_button.mdl" );
		PrecacheScriptSound( "Punt.BoxActivate" );
		PrecacheScriptSound( "Punt.BoxDeactivate" );
		BaseClass::Precache();
	}
	void Spawn() override
	{
		Precache();
		BaseClass::Spawn();
		SetModel( "models/props_gameplay/wall_button.mdl" );
		SetMoveType( MOVETYPE_NONE );
		SetSolid( SOLID_VPHYSICS );
		VPhysicsInitStatic();
		ResetSequence( LookupSequence( "release_idle" ) );
		SetUse( &CPuntWallButton::UseButton );
		SetThink( &CPuntWallButton::Animate );
	}
	void Activate() override { BaseClass::Activate(); Indicators(); }
	void Indicators()
	{
		if ( m_target == NULL_STRING ) return;
		CBaseEntity *p = NULL;
		while ( ( p = gEntList.FindEntityByName( p, m_target ) ) != NULL )
			p->SetTextureFrameIndex( m_bPressed != m_bInvert ? 1 : 0 );
	}
	void Change( bool pressed, CBaseEntity *user )
	{
		if ( pressed == m_bPressed ) return;
		m_bPressed = pressed;
		m_nSkin = pressed ? 1 : 0;
		m_hUser = user;
		m_flRelease = gpGlobals->curtime + MAX( 0.05f, m_flDuration );
		ResetSequence( LookupSequence( pressed ? "press" : "release" ) );
		SetCycle( 0 );
		SetPlaybackRate( 1 );
		EmitSound( pressed ? "Punt.BoxActivate" : "Punt.BoxDeactivate" );
		Indicators();
		SetNextThink( gpGlobals->curtime + 0.03f );
		( pressed ? m_OnPressed : m_OnReleased ).FireOutput( user, this );
	}
	void UseButton( CBaseEntity *user, CBaseEntity *, USE_TYPE type, float )
	{
		if ( type == USE_OFF ) Change( false, user );
		else if ( type == USE_ON || m_bTimed ) Change( true, user );
		else Change( !m_bPressed, user );
	}
	void Animate()
	{
		StudioFrameAdvance();
		if ( m_bPressed && m_bTimed && gpGlobals->curtime >= m_flRelease )
		{
			Change( false, m_hUser.Get() );
			return;
		}
		if ( IsSequenceFinished() )
		{
			ResetSequence( LookupSequence( m_bPressed ? "press_idle" : "release_idle" ) );
			SetNextThink( m_bPressed && m_bTimed ? m_flRelease : TICK_NEVER_THINK );
		}
		else SetNextThink( gpGlobals->curtime + 0.03f );
	}
	void Press( inputdata_t &in ) { Change( true, in.pActivator ); }
	void ReleaseButton( inputdata_t &in ) { Change( false, in.pActivator ); }
private:
	bool m_bPressed, m_bTimed, m_bInvert;
	float m_flDuration = 1, m_flRelease;
	EHANDLE m_hUser;
	COutputEvent m_OnPressed, m_OnReleased;
};
LINK_ENTITY_TO_CLASS( prop_button_wall, CPuntWallButton );
BEGIN_DATADESC( CPuntWallButton )
	DEFINE_KEYFIELD( m_bTimed, FIELD_BOOLEAN, "timed" ),
	DEFINE_KEYFIELD( m_bInvert, FIELD_BOOLEAN, "invertindicator" ),
	DEFINE_KEYFIELD( m_flDuration, FIELD_FLOAT, "timeamount" ),
	DEFINE_FIELD( m_flRelease, FIELD_TIME ),
	DEFINE_FIELD( m_bPressed, FIELD_BOOLEAN ),
	DEFINE_FIELD( m_hUser, FIELD_EHANDLE ),
	DEFINE_OUTPUT( m_OnPressed, "OnPressed" ),
	DEFINE_OUTPUT( m_OnReleased, "OnReleased" ),
	DEFINE_INPUTFUNC( FIELD_VOID, "Press", Press ),
	DEFINE_INPUTFUNC( FIELD_VOID, "Release", ReleaseButton ),
	DEFINE_THINKFUNC( Animate ),
	DEFINE_USEFUNC( UseButton ),
END_DATADESC()
