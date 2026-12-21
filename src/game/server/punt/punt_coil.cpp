#include "cbase.h"
#include "baseanimating.h"
#include "func_break.h"
#include "physics.h"
#include "player.h"
#include "weapon_echo.h"
#include "punt_coil.h"
#include "punt_collisiongroups.h"
#include "punt_shareddefs.h"
#include "tier0/memdbgon.h"

template <class T>
class CBasePuntCoil : public T
{
public:
	void OnRestore() override
	{
		T::OnRestore();
		ResolveCoilSounds();
		this->SetPickupState( m_bUsePhysics ? 0 : 1 );
	}
	bool CreateVPhysics() override
	{
		this->VPhysicsInitNormal( SOLID_VPHYSICS, 0, false );
		if ( !this->GetMoveParent() && !m_bUsePhysics )
		{
			this->SetMoveType( MOVETYPE_NONE );
			if ( this->VPhysicsGetObject() ) this->VPhysicsGetObject()->EnableMotion( false );
		}
		return true;
	}
	void Think() override
	{
		if ( m_bIsTimed )
		{
			CBaseAnimating *pAnimating = this->GetBaseAnimating();
			if ( m_bActive && pAnimating && IsTimerModel() )
			{
				const float fraction = clamp( ( gpGlobals->curtime - m_flActivationTime ) / MAX( m_flTimeAmount, 0.001f ), 0.0f, 1.0f );
				pAnimating->m_nSkin = int( floorf( ( 1.0f - fraction ) * 9.0f ) ) + 2;
			}
			this->SetNextThink( gpGlobals->curtime );
			return;
		}
		if ( m_bLocked ) SetPuntable( false );
		else if ( m_bShouldTickDown ) DischargeStep();
		this->SetNextThink( gpGlobals->curtime + m_DischargeRate );
	}
	void DischargeStep()
	{
		if ( m_nCharge <= 0 ) return;
		--m_nCharge;
		if ( m_nCharge == 0 )
		{
			PlaySound( m_FullyDischargedSound );
			m_OnFullyDischarged.FireOutput( this, this );
		}
		else
		{
			PlaySound( m_PartialDischargedSound );
			m_OnPartialDischarge.FireOutput( this, this );
		}
	}
	void InputForceTickUp( inputdata_t & )
	{
		if ( m_bIsTimed ? m_bActive : m_nCharge >= m_intActivationLevel ) return;
		OnPuntActivate();
	}
	void InputForceTickDown( inputdata_t & )
	{
		if ( !m_bIsTimed )
		{
			DischargeStep();
			return;
		}
		if ( !m_bActive ) return;
		this->SetNextThink( TICK_NEVER_THINK, "CountDown" );
		this->SetNextThink( TICK_NEVER_THINK, "Timer" );
		TimerReset();
	}
	void OnPuntActivate() override
	{
		if ( m_bIsTimed )
		{
			m_bActive = true;
			m_nSecondsLeft = int( m_flTimeAmount );
			m_flActivationTime = float( int( gpGlobals->curtime ) );
			this->SetNextThink( gpGlobals->curtime + 1.0f, "CountDown" );
			m_OnPunt.FireOutput( this, this );
			this->EmitSound( "Punt.TickTock_Loop" );
			m_bLocked = true;
			SetPuntable( false );
			this->SetNextThink( gpGlobals->curtime + m_flTimeAmount, "Timer" );
			m_OnFullyActivated.FireOutput( this, this );
			return;
		}
		++m_nCharge;
		this->SetNextThink( gpGlobals->curtime + m_DischargeRate );
		if ( m_nCharge == m_intActivationLevel )
		{
			PlaySound( m_FullyActivatedSound );
			m_OnFullyActivated.FireOutput( this, this );
			m_bActive = true;
		}
		else
		{
			PlaySound( m_TickUpSound );
			m_OnPunt.FireOutput( this, this );
		}
	}
	void CountDown()
	{
		if ( m_bActive && --m_nSecondsLeft > 1 ) this->SetNextThink( gpGlobals->curtime + 1.0f, "CountDown" );
	}
	void TimerReset()
	{
		if ( m_bIsTimed && m_bActive ) this->StopSound( "Punt.TickTock_Loop" );
		CBaseAnimating *pAnimating = this->GetBaseAnimating();
		if ( pAnimating ) pAnimating->m_nSkin = m_bIsTimed ? 2 : 0;
		if ( !m_bActive ) return;
		if ( m_bIsTimed ) m_OnFullyDischarged.FireOutput( this, this );
		m_bLocked = false;
		SetPuntable( true );
		m_OnReset.FireOutput( this, this );
		this->EmitSound( "Punt.BoxDeactivate" );
		m_bActive = false;
	}
	void InputReset( inputdata_t &data )
	{
		if ( m_bIsTimed && m_bActive ) this->StopSound( "Punt.TickTock_Loop" );
		m_bActive = false;
		m_nCharge = 0;
		if ( !m_bLocked ) SetPuntable( true );
	}
	void InputLock( inputdata_t &data ) { m_bLocked = true; SetPuntable( false ); }
	void InputUnlock( inputdata_t &data ) { m_bLocked = false; SetPuntable( true ); }
	void InputSetMaxCharge( inputdata_t &data ) { m_intActivationLevel = data.value.Int(); }
	void InputEnableGravity( inputdata_t &data )
	{
		if ( this->VPhysicsGetObject() ) this->VPhysicsGetObject()->EnableGravity( true );
	}
	void InputDisableGravity( inputdata_t &data )
	{
		if ( this->VPhysicsGetObject() ) this->VPhysicsGetObject()->EnableGravity( false );
	}
	void InputDissolve( inputdata_t &data )
	{
		CBaseAnimating *pAnimating = this->GetBaseAnimating();
		if ( pAnimating ) pAnimating->Dissolve( NULL, gpGlobals->curtime, false, ENTITY_DISSOLVE_NORMAL );
		if ( m_bIsTimed && m_bActive ) this->StopSound( "Punt.TickTock_Loop" );
	}
	void InputSetPlacementHelper( inputdata_t &data )
	{
		m_pPlacementHelper = data.value.StringID();
		m_hPlacementHelper = gEntList.FindEntityByName( NULL, m_pPlacementHelper );
	}
	void InputSnapToPlacementHelper( inputdata_t &data )
	{
		for ( int i = 1; i <= gpGlobals->maxClients; ++i )
		{
			CBasePlayer *pPlayer = UTIL_PlayerByIndex( i );
			CWeaponECHO *pEcho = pPlayer ? dynamic_cast<CWeaponECHO *>( pPlayer->GetActiveWeapon() ) : NULL;
			if ( pEcho && pEcho->GetHeldObject() == this )
			{
				pEcho->DetachObject( false );
				break;
			}
		}
		CBaseEntity *pHelper = m_hPlacementHelper.Get();
		if ( !pHelper ) pHelper = gEntList.FindEntityByName( NULL, m_pPlacementHelper );
		if ( !pHelper ) return;
		const Vector velocity = pHelper->GetAbsVelocity();
		this->Teleport( &pHelper->GetAbsOrigin(), &pHelper->GetAbsAngles(), &velocity );
		m_OnSnapToPlacementHelper.FireOutput( this, this );
	}
	void NotifyPickup( CBasePlayer *pPlayer ) { m_OnPickedUp.FireOutput( this, this ); }
	void NotifyDrop( CBasePlayer *pPlayer ) { m_OnDropped.FireOutput( this, this ); }
	void UpdateOnRemove() override
	{
		if ( m_bIsTimed && m_bActive ) this->StopSound( "Punt.TickTock_Loop" );
		T::UpdateOnRemove();
	}
protected:
	static void ResolveSound( string_t &sound, const char *wave, const char *eventName )
	{
		if ( sound != NULL_STRING && !Q_stricmp( STRING( sound ), wave ) )
			sound = AllocPooledString( eventName );
	}
	void ResolveCoilSounds()
	{
		ResolveSound( m_TickUpSound, "ambient/energy/newspark02.wav", "Punt.CoilTickUp" );
		ResolveSound( m_FullyActivatedSound, "ambient/energy/zap3.wav", "Punt.CoilActivate" );
		ResolveSound( m_PartialDischargedSound, "ui/beepclear.wav", "Punt.CoilPartialDischarge" );
		ResolveSound( m_FullyDischargedSound, "ambient/machines/portal_fizzle2.wav", "Punt.BoxDeactivate" );
	}
	void CoilPrecache()
	{
		ResolveCoilSounds();
		const string_t sounds[] = { m_TickUpSound, m_FullyActivatedSound, m_PartialDischargedSound, m_FullyDischargedSound };
		for ( int i = 0; i < ARRAYSIZE( sounds ); ++i )
			if ( sounds[i] != NULL_STRING ) this->PrecacheScriptSound( STRING( sounds[i] ) );
		if ( m_bIsTimed ) this->PrecacheScriptSound( "Punt.TickTock_Loop" );
		this->PrecacheScriptSound( "Punt.BoxDeactivate" );
	}
	void CoilSpawn()
	{
		if ( m_intActivationLevel < 1 ) m_intActivationLevel = 1;
		m_bLocked = false;
		m_bActive = false;
		SetPuntable( true );
		this->SetPickupState( m_bUsePhysics ? 0 : 1 );
		if ( m_bIsTimed )
		{
			CBaseAnimating *pAnimating = this->GetBaseAnimating();
			if ( pAnimating && IsTimerModel() ) pAnimating->m_nSkin = 2;
			this->SetContextThink( &CBasePuntCoil<T>::CountDown, TICK_NEVER_THINK, "CountDown" );
			this->SetContextThink( &CBasePuntCoil<T>::TimerReset, TICK_NEVER_THINK, "Timer" );
		}
		this->SetNextThink( m_bIsTimed ? gpGlobals->curtime : gpGlobals->curtime + m_DischargeRate );
		this->AddFlag( FL_AIMTARGET );
	}
	void SetPuntable( bool enabled )
	{
		this->SetPuntState( enabled ? PUNTSTATE_ACTIVATION : PUNTSTATE_NOPUNT );
		this->SetCollisionGroup( enabled ? PUNT_COLLISION_GROUP_SEMIPUNTABLE : PUNT_COLLISION_GROUP_UNPUNTABLE );
	}
	bool IsTimerModel() const
	{
		const char *name = STRING( this->GetModelName() );
		return !Q_stricmp( name, "models/props_gameplay/puntpanel_001.mdl" ) || !Q_stricmp( name, "models/dev/coil_tester.mdl" );
	}
	void PlaySound( string_t sound ) { if ( sound != NULL_STRING ) this->EmitSound( STRING( sound ) ); }
	bool m_bUsePhysics, m_bShouldTickDown, m_bActive, m_bLocked, m_bIsTimed;
	int m_DischargeRate, m_intActivationLevel, m_nCharge, m_nSecondsLeft;
	float m_flTimeAmount, m_flActivationTime;
	string_t m_TickUpSound, m_FullyActivatedSound, m_PartialDischargedSound, m_FullyDischargedSound, m_pPlacementHelper;
	EHANDLE m_hPlacementHelper;
	COutputEvent m_OnFullyActivated, m_OnFullyDischarged, m_OnPartialDischarge, m_OnPunt, m_OnReset, m_OnSnapToPlacementHelper, m_OnPickedUp, m_OnDropped;
};

class CPropPUNTCoil : public CBasePuntCoil<CBaseAnimating>
{
public:
	DECLARE_CLASS( CPropPUNTCoil, CBasePuntCoil<CBaseAnimating> );
	DECLARE_DATADESC();
	void NotifyPickup( CBasePlayer *pPlayer )
	{
		if ( GetMoveParent() )
			SetParent( NULL );
		BaseClass::NotifyPickup( pPlayer );
	}
	void Precache() override
	{
		if ( m_studioModelName != NULL_STRING ) PrecacheModel( STRING( m_studioModelName ) );
		CoilPrecache();
		CBaseAnimating::Precache();
	}
	void Spawn() override
	{
		Precache();
		if ( m_studioModelName != NULL_STRING ) SetModel( STRING( m_studioModelName ) );
		CreateVPhysics();
		SetSolid( SOLID_VPHYSICS );
		CoilSpawn();
		if ( VPhysicsGetObject() ) PhysSetGameFlags( VPhysicsGetObject(), FVPHYSICS_NO_IMPACT_DMG );
		CBaseAnimating::Spawn();
	}
private:
	string_t m_studioModelName;
};
LINK_ENTITY_TO_CLASS( prop_punt_coil, CPropPUNTCoil );

class CFuncPUNTCoil : public CBasePuntCoil<CBreakable>
{
public:
	DECLARE_CLASS( CFuncPUNTCoil, CBasePuntCoil<CBreakable> );
	DECLARE_DATADESC();
	void Precache() override { CoilPrecache(); CBreakable::Precache(); }
	void Spawn() override
	{
		AddFlag( FL_WORLDBRUSH );
		CBreakable::Spawn();
		CoilSpawn();
	}
};
LINK_ENTITY_TO_CLASS( func_punt_coil, CFuncPUNTCoil );

BEGIN_DATADESC( CPropPUNTCoil )
	DEFINE_KEYFIELD( m_studioModelName, FIELD_MODELNAME, "model" ),
	DEFINE_KEYFIELD( m_TickUpSound, FIELD_SOUNDNAME, "tickupsound" ),
	DEFINE_KEYFIELD( m_bShouldTickDown, FIELD_BOOLEAN, "shouldtickdown" ),
	DEFINE_KEYFIELD( m_FullyActivatedSound, FIELD_SOUNDNAME, "fullyactivatesound" ),
	DEFINE_KEYFIELD( m_PartialDischargedSound, FIELD_SOUNDNAME, "partialdischargesound" ),
	DEFINE_KEYFIELD( m_FullyDischargedSound, FIELD_SOUNDNAME, "fullydischargesound" ),
	DEFINE_KEYFIELD( m_DischargeRate, FIELD_INTEGER, "dischargerate" ),
	DEFINE_KEYFIELD( m_intActivationLevel, FIELD_INTEGER, "activationlevel" ),
	DEFINE_KEYFIELD( m_bUsePhysics, FIELD_BOOLEAN, "usephysics" ),
	DEFINE_KEYFIELD( m_bIsTimed, FIELD_BOOLEAN, "istimed" ),
	DEFINE_KEYFIELD( m_flTimeAmount, FIELD_FLOAT, "timeamount" ),
	DEFINE_KEYFIELD( m_pPlacementHelper, FIELD_STRING, "placementhelper" ),
	DEFINE_FIELD( m_hPlacementHelper, FIELD_EHANDLE ),
	DEFINE_FIELD( m_bActive, FIELD_BOOLEAN ),
	DEFINE_FIELD( m_bLocked, FIELD_BOOLEAN ),
	DEFINE_FIELD( m_nCharge, FIELD_INTEGER ),
	DEFINE_FIELD( m_nSecondsLeft, FIELD_INTEGER ),
	DEFINE_FIELD( m_flActivationTime, FIELD_TIME ),
	DEFINE_INPUTFUNC( FIELD_VOID, "ForceTickUp", InputForceTickUp ),
	DEFINE_INPUTFUNC( FIELD_VOID, "ForceTickDown", InputForceTickDown ),
	DEFINE_INPUTFUNC( FIELD_VOID, "Reset", InputReset ),
	DEFINE_INPUTFUNC( FIELD_VOID, "Lock", InputLock ),
	DEFINE_INPUTFUNC( FIELD_VOID, "Unlock", InputUnlock ),
	DEFINE_INPUTFUNC( FIELD_VOID, "SnapToPlacementHelper", InputSnapToPlacementHelper ),
	DEFINE_INPUTFUNC( FIELD_STRING, "SetPlacementHelper", InputSetPlacementHelper ),
	DEFINE_INPUTFUNC( FIELD_VOID, "Dissolve", InputDissolve ),
	DEFINE_INPUTFUNC( FIELD_INTEGER, "SetMaxCharge", InputSetMaxCharge ),
	DEFINE_INPUTFUNC( FIELD_VOID, "DisableGravity", InputDisableGravity ),
	DEFINE_INPUTFUNC( FIELD_VOID, "EnableGravity", InputEnableGravity ),
	DEFINE_THINKFUNC( CountDown ),
	DEFINE_THINKFUNC( TimerReset ),
	DEFINE_OUTPUT( m_OnFullyActivated, "OnFullyActivated" ),
	DEFINE_OUTPUT( m_OnFullyDischarged, "OnFullyDischarged" ),
	DEFINE_OUTPUT( m_OnPartialDischarge, "OnPartialDischarge" ),
	DEFINE_OUTPUT( m_OnPunt, "OnPunt" ),
	DEFINE_OUTPUT( m_OnReset, "OnReset" ),
	DEFINE_OUTPUT( m_OnSnapToPlacementHelper, "OnSnapToPlacementHelper" ),
	DEFINE_OUTPUT( m_OnPickedUp, "OnPickedUp" ),
	DEFINE_OUTPUT( m_OnDropped, "OnDropped" ),
END_DATADESC()

BEGIN_DATADESC( CFuncPUNTCoil )
	DEFINE_KEYFIELD( m_TickUpSound, FIELD_SOUNDNAME, "tickupsound" ),
	DEFINE_KEYFIELD( m_bShouldTickDown, FIELD_BOOLEAN, "shouldtickdown" ),
	DEFINE_KEYFIELD( m_FullyActivatedSound, FIELD_SOUNDNAME, "fullyactivatesound" ),
	DEFINE_KEYFIELD( m_PartialDischargedSound, FIELD_SOUNDNAME, "partialdischargesound" ),
	DEFINE_KEYFIELD( m_FullyDischargedSound, FIELD_SOUNDNAME, "fullydischargesound" ),
	DEFINE_KEYFIELD( m_DischargeRate, FIELD_INTEGER, "dischargerate" ),
	DEFINE_KEYFIELD( m_intActivationLevel, FIELD_INTEGER, "activationlevel" ),
	DEFINE_KEYFIELD( m_bUsePhysics, FIELD_BOOLEAN, "usephysics" ),
	DEFINE_KEYFIELD( m_bIsTimed, FIELD_BOOLEAN, "istimed" ),
	DEFINE_KEYFIELD( m_flTimeAmount, FIELD_FLOAT, "timeamount" ),
	DEFINE_KEYFIELD( m_pPlacementHelper, FIELD_STRING, "placementhelper" ),
	DEFINE_FIELD( m_hPlacementHelper, FIELD_EHANDLE ),
	DEFINE_FIELD( m_bActive, FIELD_BOOLEAN ),
	DEFINE_FIELD( m_bLocked, FIELD_BOOLEAN ),
	DEFINE_FIELD( m_nCharge, FIELD_INTEGER ),
	DEFINE_FIELD( m_nSecondsLeft, FIELD_INTEGER ),
	DEFINE_FIELD( m_flActivationTime, FIELD_TIME ),
	DEFINE_INPUTFUNC( FIELD_VOID, "ForceTickUp", InputForceTickUp ),
	DEFINE_INPUTFUNC( FIELD_VOID, "ForceTickDown", InputForceTickDown ),
	DEFINE_INPUTFUNC( FIELD_VOID, "Reset", InputReset ),
	DEFINE_INPUTFUNC( FIELD_VOID, "Lock", InputLock ),
	DEFINE_INPUTFUNC( FIELD_VOID, "Unlock", InputUnlock ),
	DEFINE_INPUTFUNC( FIELD_VOID, "SnapToPlacementHelper", InputSnapToPlacementHelper ),
	DEFINE_INPUTFUNC( FIELD_STRING, "SetPlacementHelper", InputSetPlacementHelper ),
	DEFINE_INPUTFUNC( FIELD_VOID, "Dissolve", InputDissolve ),
	DEFINE_INPUTFUNC( FIELD_INTEGER, "SetMaxCharge", InputSetMaxCharge ),
	DEFINE_INPUTFUNC( FIELD_VOID, "DisableGravity", InputDisableGravity ),
	DEFINE_INPUTFUNC( FIELD_VOID, "EnableGravity", InputEnableGravity ),
	DEFINE_THINKFUNC( CountDown ),
	DEFINE_THINKFUNC( TimerReset ),
	DEFINE_OUTPUT( m_OnFullyActivated, "OnFullyActivated" ),
	DEFINE_OUTPUT( m_OnFullyDischarged, "OnFullyDischarged" ),
	DEFINE_OUTPUT( m_OnPartialDischarge, "OnPartialDischarge" ),
	DEFINE_OUTPUT( m_OnPunt, "OnPunt" ),
	DEFINE_OUTPUT( m_OnReset, "OnReset" ),
	DEFINE_OUTPUT( m_OnSnapToPlacementHelper, "OnSnapToPlacementHelper" ),
	DEFINE_OUTPUT( m_OnPickedUp, "OnPickedUp" ),
	DEFINE_OUTPUT( m_OnDropped, "OnDropped" ),
END_DATADESC()

void PuntCoil_OnPickup( CBaseEntity *pEntity, CBasePlayer *pPlayer )
{
	if ( CPropPUNTCoil *pCoil = dynamic_cast<CPropPUNTCoil *>( pEntity ) ) pCoil->NotifyPickup( pPlayer );
	else if ( CFuncPUNTCoil *pCoil = dynamic_cast<CFuncPUNTCoil *>( pEntity ) ) pCoil->NotifyPickup( pPlayer );
}
void PuntCoil_OnDrop( CBaseEntity *pEntity, CBasePlayer *pPlayer )
{
	if ( CPropPUNTCoil *pCoil = dynamic_cast<CPropPUNTCoil *>( pEntity ) ) pCoil->NotifyDrop( pPlayer );
	else if ( CFuncPUNTCoil *pCoil = dynamic_cast<CFuncPUNTCoil *>( pEntity ) ) pCoil->NotifyDrop( pPlayer );
}
