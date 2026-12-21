#include "cbase.h"
#include "punt_box.h"
#include "punt_collisiongroups.h"
#include "punt_shareddefs.h"
#include "punt_convars.h"
#include "isaverestore.h"
#include "saverestore.h"
#include "movevars_shared.h"
#include "particle_parse.h"
#include "physics.h"
#include "triggers.h"
#include "touchlink.h"

#include "tier0/memdbgon.h"

ConVar puntbox_show_particles( "puntbox_show_particles", "1", FCVAR_NONE, "prop_punt_box" );

extern ConVar developer;

class CPropBoxDropper;

static bool s_bPuntGravityFlipped;
static bool s_bPuntInversionActive;

static void PuntGravity_Apply( bool bFlipped )
{
	if ( !physenv )
		return;
	float flGravity = sv_gravity.GetFloat();
	physenv->SetGravity( Vector( 0, 0, bFlipped ? flGravity : -flGravity ) );
}

bool PuntGravity_IsFlipped()
{
	return s_bPuntGravityFlipped;
}

void PuntGravity_SetFlipped( bool bFlipped )
{
	PuntGravity_Apply( bFlipped );
	s_bPuntGravityFlipped = bFlipped;
}

bool PuntInversion_IsActive()
{
	return s_bPuntInversionActive;
}

void PuntInversion_SetActive( bool bActive )
{
	s_bPuntInversionActive = bActive;
}

class CPuntSaveRestoreBlockHandler : public CDefSaveRestoreBlockHandler
{
public:
	virtual const char *GetBlockName() { return "PuntPhysicsContext"; }

	virtual void Save( ISave *pSave )
	{
		pSave->WriteBool( &s_bPuntGravityFlipped );
		pSave->WriteBool( &s_bPuntInversionActive );
	}

	virtual void Restore( IRestore *pRestore, bool fCreatePlayers )
	{
		bool bFlipped = false, bInversion = false;
		pRestore->ReadBool( &bFlipped );
		pRestore->ReadBool( &bInversion );
		PuntGravity_SetFlipped( bFlipped );
		s_bPuntInversionActive = bInversion;
	}
};

static CPuntSaveRestoreBlockHandler s_PuntSaveRestoreBlockHandler;

ISaveRestoreBlockHandler *GetPuntSaveRestoreBlockHandler()
{
	return &s_PuntSaveRestoreBlockHandler;
}

class CPuntWorldStateSystem : public CAutoGameSystem
{
public:
	CPuntWorldStateSystem() : CAutoGameSystem( "CPuntWorldStateSystem" ) {}
	virtual void LevelInitPreEntity()
	{
		s_bPuntGravityFlipped = false;
		s_bPuntInversionActive = false;
	}
};

static CPuntWorldStateSystem s_PuntWorldStateSystem;

LINK_ENTITY_TO_CLASS( prop_punt_box, CPuntBox );

BEGIN_DATADESC( CPuntBox )
	DEFINE_FIELD( m_bisToggled, FIELD_BOOLEAN ),
	DEFINE_KEYFIELD( m_intBoxType, FIELD_INTEGER, "BoxType" ),
	DEFINE_KEYFIELD( m_bReady, FIELD_BOOLEAN, "enablepunt" ),
	DEFINE_FIELD( m_nFlipCount, FIELD_INTEGER ),
	DEFINE_FIELD( m_bDissolving, FIELD_BOOLEAN ),
	DEFINE_FIELD( m_hBomb, FIELD_EHANDLE ),

	DEFINE_INPUTFUNC( FIELD_VOID, "Activate", InputActivate ),
	DEFINE_INPUTFUNC( FIELD_VOID, "Deactivate", InputDeactivate ),
	DEFINE_INPUTFUNC( FIELD_VOID, "Dissolve", InputDissolve ),
	DEFINE_INPUTFUNC( FIELD_VOID, "SilentDissolve", InputSilentDissolve ),
	DEFINE_INPUTFUNC( FIELD_VOID, "EnablePunt", InputEnablePunting ),
	DEFINE_INPUTFUNC( FIELD_VOID, "DisablePunt", InputDisablePunting ),
	DEFINE_INPUTFUNC( FIELD_VOID, "IncrementCubeType", InputIncrementCubeType ),
	DEFINE_INPUTFUNC( FIELD_VOID, "Kill", InputKill ),
	DEFINE_INPUTFUNC( FIELD_VOID, "MakeCubeNormal", InputMakeCubeNormal ),
	DEFINE_INPUTFUNC( FIELD_VOID, "MakeCubeFlip", InputMakeCubeFlip ),
	DEFINE_INPUTFUNC( FIELD_VOID, "MakeCubePause", InputMakeCubePause ),
	DEFINE_INPUTFUNC( FIELD_VOID, "MakeCubeBomb", InputMakeCubeBomb ),
	DEFINE_INPUTFUNC( FIELD_VOID, "MakeCubeVapor", InputMakeCubeVapor ),
	DEFINE_INPUTFUNC( FIELD_VOID, "MakeCubeLunch", InputMakeCubeLunch ),
	DEFINE_INPUTFUNC( FIELD_VOID, "MakeCubeInversion", InputMakeCubeInversion ),
	DEFINE_INPUTFUNC( FIELD_VOID, "SpeakState", InputSpeakState ),

	DEFINE_OUTPUT( m_OnExplode, "OnExplode" ),
	DEFINE_OUTPUT( m_OnFizzled, "OnFizzled" ),
	DEFINE_OUTPUT( m_OnPhysGunPunt, "OnPhysGunPunt" ),
	DEFINE_OUTPUT( m_OffPhysGunPunt, "OffPhysGunPunt" ),
	DEFINE_OUTPUT( m_OnPhysGunDrop, "OnPhysGunDrop" ),
	DEFINE_OUTPUT( m_OnLaserPunt, "OnLaserPunt" ),
	DEFINE_OUTPUT( m_OffLaserPunt, "OffLaserPunt" ),
	DEFINE_OUTPUT( m_OnPlayerUse, "OnPlayerUse" ),
	DEFINE_OUTPUT( m_OnPlayerPickup, "OnPlayerPickup" ),
	DEFINE_OUTPUT( m_OnPhysGunPickup, "OnPhysGunPickup" ),

	DEFINE_THINKFUNC( PuntboxThink ),
END_DATADESC()

CPuntBox::CPuntBox()
{
	SetPickupState( 0 );
	m_intBoxType = PUNTBOX_TYPE_NORMAL;
	m_bisToggled = false;
	m_nFlipCount = 0;
	m_bReady = true;
	m_bDissolving = false;
}

void CPuntBox::Precache()
{
	PrecacheModel( PUNT_BOX_MODEL );
	PrecacheParticleSystem( "punt_efx_hit-on" );
	PrecacheParticleSystem( "punt_efx_hit-off" );
	PrecacheParticleSystem( "punt_efx_hit-bomb" );
	PrecacheScriptSound( "Punt.BoxActivate" );
	PrecacheScriptSound( "Punt.BoxDeactivate" );
	PrecacheScriptSound( "Punt.Fizzle" );
	PrecacheScriptSound( "PUNT.Dissolve" );
	BaseClass::Precache();
}

void CPuntBox::Spawn()
{
	Precache();
	SetModel( PUNT_BOX_MODEL );
	SetBoxType( m_intBoxType );
	if ( IsMarkedForDeletion() )
		return;

	SetSolid( SOLID_VPHYSICS );
	CreateVPhysics();

	RegisterThinkContext( "PuntboxThink" );
	SetContextThink( &CPuntBox::PuntboxThink, gpGlobals->curtime + 0.1f, "PuntboxThink" );

	m_bisToggled = false;
	m_bDissolving = false;

	IPhysicsObject *pPhys = VPhysicsGetObject();
	if ( pPhys )
		pPhys->SetGameFlags( pPhys->GetGameFlags() | FVPHYSICS_NO_IMPACT_DMG );
}

bool CPuntBox::CreateVPhysics()
{
	VPhysicsInitNormal( SOLID_VPHYSICS, 0, false );
	return true;
}

int CPuntBox::ObjectCaps()
{
	const int caps = BaseClass::ObjectCaps();
	if ( m_intBoxType == PUNTBOX_TYPE_VAPOR || GetCollisionGroup() == COLLISION_GROUP_PLAYER_HELD )
		return caps;
	return caps | FCAP_MUST_SPAWN;
}

void CPuntBox::UpdateOnRemove()
{
	BaseClass::UpdateOnRemove();
}

void CPuntBox::Use( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value )
{
	if ( !developer.GetInt() )
		return;
	if ( m_bisToggled )
		DeactivateCube();
	int nType = m_intBoxType + 1;
	if ( nType >= PUNTBOX_TYPE_COUNT )
		nType = PUNTBOX_TYPE_NORMAL;
	if ( nType == PUNTBOX_TYPE_BOMB )
		nType = PUNTBOX_TYPE_VAPOR;
	SetBoxType( nType );
}

void CPuntBox::HitEffect( const char *pszParticle )
{
	DispatchParticleEffect( pszParticle, GetAbsOrigin(), vec3_angle );
}

void CPuntBox::OnPuntActivate()
{
	OnPuntActivate( gpGlobals->maxClients == 1 ? UTIL_GetLocalPlayer() : NULL );
}

void CPuntBox::OnPuntActivate( CBasePlayer *pPlayer )
{
	if ( !m_bisToggled )
	{
		m_OnPhysGunPunt.FireOutput( pPlayer, this );
		if ( m_intBoxType == PUNTBOX_TYPE_NORMAL )
			return;
		if ( puntbox_show_particles.GetBool() )
		{
			if ( m_intBoxType == PUNTBOX_TYPE_BOMB )
				HitEffect( "punt_efx_hit-bomb" );
			else if ( m_intBoxType != PUNTBOX_TYPE_INVERSION )
				HitEffect( "punt_efx_hit-on" );
		}
		EmitSound( "Punt.BoxActivate" );
		m_bisToggled = true;
		ActivateCube();
	}
	else
	{
		m_OffPhysGunPunt.FireOutput( pPlayer, this );
		if ( puntbox_show_particles.GetBool() && m_intBoxType != PUNTBOX_TYPE_INVERSION )
			HitEffect( "punt_efx_hit-off" );
		EmitSound( "Punt.BoxDeactivate" );
		m_bisToggled = false;
		DeactivateCube();
	}
}

void CPuntBox::SetBoxType( int nType )
{
	switch ( nType )
	{
	case PUNTBOX_TYPE_NORMAL:		MakeCubeNormal(); break;
	case PUNTBOX_TYPE_FLIP:			MakeCubeFlip(); break;
	case PUNTBOX_TYPE_PAUSE:		MakeCubePause(); break;
	case PUNTBOX_TYPE_BOMB:			MakeCubeBomb(); break;
	case PUNTBOX_TYPE_VAPOR:		MakeCubeVapor(); break;
	case PUNTBOX_TYPE_INVERSION:	MakeCubeInversion(); break;
	case PUNTBOX_TYPE_LUNCH:		MakeCubeLunch(); break;
	}
}

void CPuntBox::MakeCubeNormal()
{
	m_intBoxType = PUNTBOX_TYPE_NORMAL;
	SetSkin( PUNTBOX_SKIN_NORMAL );
	SetPuntState( PUNTSTATE_NOPUNT );
	SetCollisionGroup( PUNT_COLLISION_GROUP_PHYSICSPROP );
}

void CPuntBox::MakeCubeFlip()
{
	m_intBoxType = PUNTBOX_TYPE_FLIP;
	SetSkin( PUNTBOX_SKIN_FLIP_INACTIVE );
	SetPuntState( PUNTSTATE_ACTIVATION );
	SetCollisionGroup( PUNT_COLLISION_GROUP_SEMIPUNTABLE );
}

void CPuntBox::MakeCubePause()
{
	m_intBoxType = PUNTBOX_TYPE_PAUSE;
	SetSkin( PUNTBOX_SKIN_PAUSE_INACTIVE );
	SetPuntState( PUNTSTATE_ACTIVATION );
	SetCollisionGroup( PUNT_COLLISION_GROUP_SEMIPUNTABLE );
}

void CPuntBox::MakeCubeBomb()
{
	m_intBoxType = PUNTBOX_TYPE_BOMB;
	SetSkin( PUNTBOX_SKIN_BOMB );
	SetPuntState( PUNTSTATE_ACTIVATION );
	SetCollisionGroup( PUNT_COLLISION_GROUP_SEMIPUNTABLE );

	CBaseEntity *pBomb = CreateEntityByName( "prop_box_bomb" );
	if ( pBomb )
	{
		pBomb->SetAbsOrigin( GetLocalOrigin() );
		DispatchSpawn( pBomb );
	}
	UTIL_Remove( this );
}

void CPuntBox::MakeCubeVapor()
{
	m_intBoxType = PUNTBOX_TYPE_VAPOR;
	SetSkin( PUNTBOX_SKIN_VAPOR_INACTIVE );
	SetPuntState( PUNTSTATE_ACTIVATION );
	SetCollisionGroup( PUNT_COLLISION_GROUP_SEMIPUNTABLE );
}

void CPuntBox::MakeCubeLunch()
{
	m_intBoxType = PUNTBOX_TYPE_LUNCH;
	SetSkin( PUNTBOX_SKIN_LUNCH_INACTIVE );
	SetPuntState( PUNTSTATE_ACTIVATION );
	SetCollisionGroup( PUNT_COLLISION_GROUP_PUNTABLE );
}

void CPuntBox::MakeCubeInversion()
{
	m_intBoxType = PUNTBOX_TYPE_INVERSION;
	SetSkin( PUNTBOX_SKIN_INVERSION_INACTIVE );

	bool bAnyActive = false;
	for ( CBaseEntity *pEnt = gEntList.FindEntityByClassname( NULL, "prop_punt_box" ); pEnt; pEnt = gEntList.FindEntityByClassname( pEnt, "prop_punt_box" ) )
	{
		CPuntBox *pBox = static_cast<CPuntBox *>( pEnt );
		if ( pBox == this || pBox->m_intBoxType == PUNTBOX_TYPE_NORMAL )
			continue;
		if ( pBox->m_intBoxType == PUNTBOX_TYPE_INVERSION && pBox->m_bisToggled )
			bAnyActive = true;
	}
	if ( bAnyActive )
		SetSkin( PUNTBOX_SKIN_INVERSION_ACTIVE );

	SetPuntState( PUNTSTATE_ACTIVATION );
	SetCollisionGroup( PUNT_COLLISION_GROUP_SEMIPUNTABLE );
}

void CPuntBox::ActivateCube()
{
	m_bisToggled = true;
	switch ( m_intBoxType )
	{
	case PUNTBOX_TYPE_FLIP:
		EmitSound( "Punt.BoxActivate" );
		if ( m_bReady )
		{
			SetSkin( PUNTBOX_SKIN_FLIP_ACTIVE );
			PuntGravity_SetFlipped( true );
		}
		break;
	case PUNTBOX_TYPE_PAUSE:
		EmitSound( "Punt.BoxActivate" );
		if ( m_bReady )
		{
			SetSkin( PUNTBOX_SKIN_PAUSE_ACTIVE );
			if ( VPhysicsGetObject() )
				VPhysicsGetObject()->EnableMotion( false );
		}
		break;
	case PUNTBOX_TYPE_VAPOR:
		EmitSound( "Punt.BoxActivate" );
		ActivateVapor();
		break;
	case PUNTBOX_TYPE_INVERSION:
		EmitSound( "Punt.BoxActivate" );
		ToggleInversion( true );
		break;
	case PUNTBOX_TYPE_LUNCH:
		EmitSound( "Punt.BoxActivate" );
		SetSkin( PUNTBOX_SKIN_LUNCH_ACTIVE );
		break;
	}
	WakeAllPuntPhysics();
}

void CPuntBox::DeactivateCube()
{
	m_bisToggled = false;
	switch ( m_intBoxType )
	{
	case PUNTBOX_TYPE_FLIP:
		EmitSound( "Punt.BoxDeactivate" );
		ReleaseFlipGravity();
		break;
	case PUNTBOX_TYPE_PAUSE:
		EmitSound( "Punt.BoxDeactivate" );
		SetSkin( PUNTBOX_SKIN_PAUSE_INACTIVE );
		if ( VPhysicsGetObject() )
			VPhysicsGetObject()->EnableMotion( true );
		break;
	case PUNTBOX_TYPE_VAPOR:
		EmitSound( "Punt.BoxDeactivate" );
		DeactivateVapor();
		break;
	case PUNTBOX_TYPE_INVERSION:
		EmitSound( "Punt.BoxActivate" );
		ToggleInversion( false );
		break;
	case PUNTBOX_TYPE_LUNCH:
		EmitSound( "Punt.BoxDeactivate" );
		SetSkin( PUNTBOX_SKIN_LUNCH_INACTIVE );
		break;
	}
	WakeAllPuntPhysics();
}

void CPuntBox::ReleaseFlipGravity()
{
	SetSkin( PUNTBOX_SKIN_FLIP_INACTIVE );
	for ( CBaseEntity *pEnt = gEntList.FindEntityByClassname( NULL, "prop_punt_box" ); pEnt; pEnt = gEntList.FindEntityByClassname( pEnt, "prop_punt_box" ) )
	{
		CPuntBox *pBox = static_cast<CPuntBox *>( pEnt );
		if ( pBox->m_intBoxType == PUNTBOX_TYPE_FLIP && pBox->m_bisToggled )
			return;
	}
	PuntGravity_SetFlipped( false );
}

void CPuntBox::ResetFlipGravity()
{
	SetSkin( PUNTBOX_SKIN_FLIP_INACTIVE );
	PuntGravity_SetFlipped( false );
}

int CPuntBox::CountActiveFlipCubes()
{
	int nCount = 0;
	for ( CBaseEntity *pEnt = gEntList.FindEntityByClassname( NULL, "prop_punt_box" ); pEnt; pEnt = gEntList.FindEntityByClassname( pEnt, "prop_punt_box" ) )
	{
		CPuntBox *pBox = static_cast<CPuntBox *>( pEnt );
		if ( pBox->m_intBoxType == PUNTBOX_TYPE_FLIP && pBox->m_bisToggled )
			nCount++;
	}
	return nCount;
}

void CPuntBox::ActivateVapor()
{
	SetSkin( PUNTBOX_SKIN_VAPOR_ACTIVE );
	SetCollisionGroup( PUNT_COLLISION_GROUP_VAPOR );
	SetRenderMode( kRenderTransAlpha );
	m_nRenderFX = kRenderFxNone;
	SetRenderAlpha( 215 );
	AddEffects( EF_NOSHADOW );
	IPhysicsObject *pPhys = VPhysicsGetObject();
	if ( pPhys )
	{
		pPhys->Wake();
		pPhys->RecheckContactPoints();
	}

	for ( CBaseEntity *pEnt = gEntList.FindEntityByClassname( NULL, "trigger_portal_button" ); pEnt; pEnt = gEntList.FindEntityByClassname( pEnt, "trigger_portal_button" ) )
	{
		CBaseTrigger *pTrigger = dynamic_cast<CBaseTrigger *>( pEnt );
		if ( !pTrigger || !pTrigger->IsTouching( this ) )
			continue;
		pTrigger->EndTouch( this );
	}
}

void CPuntBox::DeactivateVapor()
{
	SetSkin( PUNTBOX_SKIN_VAPOR_INACTIVE );
	SetCollisionGroup( PUNT_COLLISION_GROUP_SEMIPUNTABLE );
	SetPuntState( PUNTSTATE_ACTIVATION );
	SetMoveType( MOVETYPE_VPHYSICS );
	SetRenderMode( kRenderNormal );
	m_nRenderFX = kRenderFxNone;
	SetRenderAlpha( 255 );
	RemoveEffects( EF_NOSHADOW );
	IPhysicsObject *pPhys = VPhysicsGetObject();
	if ( pPhys )
	{
		pPhys->Wake();
		pPhys->RecheckContactPoints();
	}

	PhysicsTouchTriggers();
	const touchlink_t *pRoot = static_cast< const touchlink_t * >( GetDataObject( TOUCHLINK ) );
	if ( !pRoot )
		return;

	for ( const touchlink_t *pLink = pRoot->nextLink; pLink != pRoot; pLink = pLink->nextLink )
	{
		CBaseEntity *pEntity = pLink->entityTouched;
		if ( !pEntity || pEntity->IsMarkedForDeletion() || !FClassnameIs( pEntity, "trigger_portal_button" ) )
			continue;

		CBaseTrigger *pTrigger = static_cast< CBaseTrigger * >( pEntity );
		if ( !pTrigger->IsTouching( this ) )
			pTrigger->StartTouch( this );
	}
}

void CPuntBox::ToggleInversion( bool bOn )
{
	if ( PuntInversion_IsActive() == bOn )
	{
		ToggleInversion( !bOn );
		return;
	}
	PuntInversion_SetActive( bOn );

	CUtlVector<CPuntBox *> others;
	for ( CBaseEntity *pEnt = gEntList.FindEntityByClassname( NULL, "prop_punt_box" ); pEnt; pEnt = gEntList.FindEntityByClassname( pEnt, "prop_punt_box" ) )
	{
		CPuntBox *pBox = static_cast<CPuntBox *>( pEnt );
		if ( pBox != this && pBox->m_intBoxType != PUNTBOX_TYPE_NORMAL )
			others.AddToTail( pBox );
	}
	for ( int i = 0; i < others.Count(); i++ )
	{
		if ( others[i]->m_intBoxType == PUNTBOX_TYPE_INVERSION )
			continue;
		if ( !others[i]->m_bisToggled )
			others[i]->ActivateCube();
		else
			others[i]->DeactivateCube();
	}
}

void CPuntBox::ClearInversion()
{
	if ( PuntInversion_IsActive() )
		ToggleInversion( false );
}

void CPuntBox::WakeAllPuntPhysics()
{
	for ( CBaseEntity *pEnt = gEntList.FirstEnt(); pEnt; pEnt = gEntList.NextEnt( pEnt ) )
	{
		if ( !pEnt->VPhysicsGetObject() )
			continue;
		if ( dynamic_cast<CPuntBox *>( pEnt ) || pEnt->ClassMatches( "prop_punt_coil" ) )
			pEnt->VPhysicsGetObject()->Wake();
	}
}

void CPuntBox::ConvertToBomb()
{
	m_intBoxType = PUNTBOX_TYPE_BOMB;
	SetSkin( PUNTBOX_SKIN_BOMB );
	if ( m_hBomb )
		m_hBomb->Dissolve( NULL, gpGlobals->curtime, false, 0 );

	CBaseEntity *pBomb = CBaseEntity::Create( "prop_box_bomb", GetAbsOrigin(), GetAbsAngles(), this );
	m_hBomb = dynamic_cast<CBaseAnimating *>( pBomb );
	if ( pBomb )
	{
		pBomb->SetLocalOrigin( GetLocalOrigin() );
		pBomb->SetAbsAngles( GetAbsAngles() );
		if ( pBomb->VPhysicsGetObject() )
		{
			Vector vecForce = GetAbsVelocity();
			pBomb->VPhysicsGetObject()->ApplyForceCenter( vecForce );
		}
	}

	SetCollisionGroup( COLLISION_GROUP_NONE );
	SetSolid( SOLID_NONE );
	SetRenderMode( kRenderNone );
	m_nRenderFX = kRenderFxNone;
	SetRenderAlpha( 215 );
	AddEffects( EF_NODRAW | EF_NOSHADOW );
	if ( VPhysicsGetObject() )
		VPhysicsGetObject()->EnableMotion( false );
}

void CPuntBox::DissolveCube()
{
	SetCollisionGroup( COLLISION_GROUP_DISSOLVING );
	SetMoveType( MOVETYPE_VPHYSICS );
	SetSolid( SOLID_VPHYSICS );

	static const int s_IdleSkins[PUNTBOX_TYPE_COUNT] =
	{
		PUNTBOX_SKIN_NORMAL, PUNTBOX_SKIN_FLIP_INACTIVE, PUNTBOX_SKIN_PAUSE_INACTIVE, PUNTBOX_SKIN_BOMB,
		PUNTBOX_SKIN_VAPOR_INACTIVE, PUNTBOX_SKIN_INVERSION_INACTIVE, PUNTBOX_SKIN_LUNCH_INACTIVE,
	};
	SetSkin( ( m_intBoxType >= 0 && m_intBoxType < PUNTBOX_TYPE_COUNT ) ? s_IdleSkins[m_intBoxType] : PUNTBOX_SKIN_NORMAL );
	m_nRenderFX = kRenderFxNone;
	RemoveEffects( EF_NOSHADOW );

	if ( m_intBoxType == PUNTBOX_TYPE_BOMB && m_hBomb )
	{
		m_hBomb->Dissolve( NULL, gpGlobals->curtime, false, 0 );
		SetCollisionGroup( COLLISION_GROUP_NONE );
		SetSolid( SOLID_NONE );
		SetRenderMode( kRenderNone );
		m_nRenderFX = kRenderFxNone;
		SetRenderAlpha( 215 );
		AddEffects( EF_NODRAW | EF_NOSHADOW );
		if ( VPhysicsGetObject() )
			VPhysicsGetObject()->EnableMotion( false );
		m_OnFizzled.FireOutput( this, this );
		return;
	}
	if ( m_bDissolving )
		return;

	m_OffPhysGunPunt.FireOutput( this, this );
	m_OnFizzled.FireOutput( this, this );
	Dissolve( NULL, gpGlobals->curtime, false, 0 );
	m_bDissolving = true;
	SetPuntState( PUNTSTATE_NOPUNT );
	m_bisToggled = false;

	m_nFlipCount = 1 + CountActiveFlipCubes();
	if ( m_nFlipCount == 1 && m_intBoxType == PUNTBOX_TYPE_FLIP )
	{
		ResetFlipGravity();
		DevMsg( "This should only trigger when one flip cube is active.\n" );
	}
	if ( m_intBoxType == PUNTBOX_TYPE_INVERSION )
		ClearInversion();
	if ( VPhysicsGetObject() )
		VPhysicsGetObject()->EnableGravity( false );
}

void CPuntBox::InputDissolve( inputdata_t &inputdata )
{
	if ( m_intBoxType == PUNTBOX_TYPE_INVERSION )
		ToggleInversion( false );
	DissolveCube();
}

void CPuntBox::KillCube()
{
	m_nFlipCount = CountActiveFlipCubes();
	if ( m_nFlipCount == 1 && m_intBoxType == PUNTBOX_TYPE_FLIP )
	{
		ResetFlipGravity();
		DevMsg( "This should only trigger when one flip cube is active.\n" );
	}
	if ( m_intBoxType == PUNTBOX_TYPE_INVERSION )
		ClearInversion();
	m_OffPhysGunPunt.FireOutput( this, this );
	UTIL_Remove( this );
}

void CPuntBox::InputEnablePunting( inputdata_t &inputdata )
{
	if ( m_intBoxType != PUNTBOX_TYPE_NORMAL )
		SetPuntState( PUNTSTATE_ACTIVATION );
	m_bReady = true;
}

void CPuntBox::InputDisablePunting( inputdata_t &inputdata )
{
	if ( m_intBoxType != PUNTBOX_TYPE_NORMAL )
		SetPuntState( PUNTSTATE_NOPUNT );
	m_bReady = false;
}

void CPuntBox::InputIncrementCubeType( inputdata_t &inputdata )
{
	int nType = m_intBoxType + 1;
	if ( nType > PUNTBOX_TYPE_VAPOR )
		nType = PUNTBOX_TYPE_NORMAL;
	m_intBoxType = nType;
}

void CPuntBox::InputSpeakState( inputdata_t &inputdata )
{
	DevMsg( "Current type is %d \n", m_intBoxType );
	DevMsg( m_bisToggled ? "I'm toggled ON!\n" : "I'm toggled OFF!\n" );
}

void CPuntBox::OnPhysGunPickup( CBasePlayer *pPlayer )
{
	if ( GetMoveParent() )
		SetParent( NULL );
	if ( GetOwnerEntity() )
		PuntBoxDropper_OnSpawnedObjectPickup( GetOwnerEntity(), pPlayer );
	m_OnPhysGunPickup.FireOutput( pPlayer, this );
}

void CPuntBox::OnPhysGunDrop( CBasePlayer *pPlayer )
{
	if ( GetOwnerEntity() )
		PuntBoxDropper_OnSpawnedObjectDrop( GetOwnerEntity(), pPlayer );
	m_OnPhysGunDrop.FireOutput( pPlayer, this );
	DevMsg( "Player Dropped me\n" );
}

void CPuntBox::PuntboxThink()
{
	if ( PuntGravity_IsFlipped() && VPhysicsGetObject() )
		VPhysicsGetObject()->Wake();

	if ( m_intBoxType == PUNTBOX_TYPE_INVERSION )
	{
		if ( !PuntInversion_IsActive() )
		{
			if ( m_nSkin == PUNTBOX_SKIN_INVERSION_ACTIVE )
			{
				m_nSkin = PUNTBOX_SKIN_INVERSION_INACTIVE;
				HitEffect( "punt_efx_hit-off" );
			}
		}
		else if ( m_nSkin == PUNTBOX_SKIN_INVERSION_INACTIVE )
		{
			m_nSkin = PUNTBOX_SKIN_INVERSION_ACTIVE;
			HitEffect( "punt_efx_hit-on" );
		}
	}

	bool bSkipEnable = false;
	if ( filter_toggle.GetInt() )
	{
		if ( m_bisToggled )
		{
			DevMsg( "Walked" );
			filter_player_act.SetValue( 1 );
			m_OffPhysGunPunt.FireOutput( this, this );
			EmitSound( "Punt.BoxDeactivate" );
			if ( m_intBoxType == PUNTBOX_TYPE_FLIP )
			{
				ResetFlipGravity();
				if ( puntbox_show_particles.GetBool() )
					HitEffect( "punt_efx_hit-off" );
			}
			if ( m_intBoxType == PUNTBOX_TYPE_PAUSE )
			{
				SetSkin( PUNTBOX_SKIN_PAUSE_INACTIVE );
				if ( VPhysicsGetObject() )
				{
					VPhysicsGetObject()->EnableMotion( true );
					VPhysicsGetObject()->Wake();
				}
				if ( puntbox_show_particles.GetBool() )
					HitEffect( "punt_efx_hit-off" );
			}
			if ( m_intBoxType == PUNTBOX_TYPE_VAPOR )
			{
				DeactivateVapor();
				if ( puntbox_show_particles.GetBool() )
					HitEffect( "punt_efx_hit-off" );
			}
			if ( m_intBoxType == PUNTBOX_TYPE_INVERSION && PuntInversion_IsActive() )
			{
				ToggleInversion( false );
				if ( puntbox_show_particles.GetBool() )
					HitEffect( "punt_efx_hit-off" );
			}
			m_bisToggled = false;
		}
		if ( filter_toggle.GetInt() )
		{
			if ( !m_bisToggled )
				SetPuntState( PUNTSTATE_NOPUNT );
			bSkipEnable = true;
		}
	}
	if ( !bSkipEnable && !m_bisToggled && m_intBoxType != PUNTBOX_TYPE_NORMAL )
		SetPuntState( PUNTSTATE_ACTIVATION );

	SetNextThink( gpGlobals->curtime + 0.01f, "PuntboxThink" );
}

int CPuntBox::DrawDebugTextOverlays()
{
	int text_offset = BaseClass::DrawDebugTextOverlays();
	if ( !( m_debugOverlays & OVERLAY_TEXT_BIT ) )
		return text_offset;

	static const char *s_TypeNames[PUNTBOX_TYPE_COUNT] =
		{ "TYPE_NORMAL", "TYPE_FLIP", "TYPE_PAUSE", "TYPE_BOMB", "TYPE_VAPOR", "TYPE_INVERSION", "TYPE_LUNCH" };
	static const char *s_SkinNames[] =
	{
		"SKIN_NORMAL", "SKIN_FLIP_INACTIVE", "SKIN_FLIP_ACTIVE", "SKIN_PAUSE_INACTIVE", "SKIN_PAUSE_ACTIVE",
		"SKIN_BOMB", "SKIN_CORRUPTED", "SKIN_VAPOR_INACTIVE", "SKIN_VAPOR_ACTIVE", "SKIN_LUNCH_INACTIVE",
		"SKIN_LUNCH_ACTIVE", "SKIN_INVERSION_INACTIVE", "SKIN_INVERSION_ACTIVE",
	};
	static const char *s_StateNames[] =
		{ "PUNTSTATE_NOPUNT", "PUNTSTATE_ACTIVATION", "PUNTSTATE_NORECOIL", "PUNTSTATE_NOTHING_SPECIAL" };

	char tempstr[512];
	EntityText( text_offset++, "--------------------", 0 );
	Q_snprintf( tempstr, sizeof( tempstr ), "Box Type         : %s (%i)",
		( m_intBoxType >= 0 && m_intBoxType < PUNTBOX_TYPE_COUNT ) ? s_TypeNames[m_intBoxType] : "TYPE UNKNOWN!", m_intBoxType );
	EntityText( text_offset++, tempstr, 0 );
	int nSkin = m_nSkin;
	Q_snprintf( tempstr, sizeof( tempstr ), "Model Skin       : %s (%i)",
		( nSkin >= 0 && nSkin < ARRAYSIZE( s_SkinNames ) ) ? s_SkinNames[nSkin] : "SKIN UNKNOWN!", nSkin );
	EntityText( text_offset++, tempstr, 0 );
	Q_snprintf( tempstr, sizeof( tempstr ), "Is Toggled?      : %s", m_bisToggled ? "true" : "false" );
	EntityText( text_offset++, tempstr, 0 );
	Q_snprintf( tempstr, sizeof( tempstr ), "Flip Count       : %i", m_nFlipCount );
	EntityText( text_offset++, tempstr, 0 );
	Q_snprintf( tempstr, sizeof( tempstr ), "Ready?           : %s", m_bReady ? "true" : "false" );
	EntityText( text_offset++, tempstr, 0 );
	Q_snprintf( tempstr, sizeof( tempstr ), "Dissolving?      : %s", m_bDissolving ? "true" : "false" );
	EntityText( text_offset++, tempstr, 0 );

	const char *pszGroup = "OTHER";
	switch ( GetCollisionGroup() )
	{
	case PUNT_COLLISION_GROUP_PUNTABLE:		pszGroup = "PUNTABLE"; break;
	case PUNT_COLLISION_GROUP_SEMIPUNTABLE:	pszGroup = "SEMIPUNTABLE"; break;
	case PUNT_COLLISION_GROUP_UNPUNTABLE:	pszGroup = "UNPUNTABLE"; break;
	case PUNT_COLLISION_GROUP_VAPOR:		pszGroup = "VAPOR"; break;
	case PUNT_COLLISION_GROUP_PHYSICSPROP:	pszGroup = "PHYSICSPROP"; break;
	}
	Q_snprintf( tempstr, sizeof( tempstr ), "Collision Group  : %s", pszGroup );
	EntityText( text_offset++, tempstr, 0 );
	int nState = GetPuntState();
	Q_snprintf( tempstr, sizeof( tempstr ), "PUNTState        : %s", ( nState >= 0 && nState < 4 ) ? s_StateNames[nState] : "?" );
	EntityText( text_offset++, tempstr, 0 );
	return text_offset;
}
