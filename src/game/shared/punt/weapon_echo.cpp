#include "cbase.h"
#include "weapon_echo.h"
#include "in_buttons.h"

#ifndef CLIENT_DLL
#include "portal_player.h"
#include "soundenvelope.h"
#include "triggers.h"
#include "trigger_portal_cleanser.h"
#include "collisionutils.h"
#include "ispatialpartition.h"
#include "shake.h"
#include "punt_box.h"
#include "punt_coil.h"
#include "punt_convars.h"
#include "punt_collisiongroups.h"
#include "punt_shareddefs.h"
#include "engine/IStaticPropMgr.h"
#include "model_types.h"
#include "world.h"
#include "physics_saverestore.h"
#endif

#include "tier0/memdbgon.h"

#define PUNTGUN_CVAR_FLAGS ( FCVAR_REPLICATED | FCVAR_CHEAT | FCVAR_DEVELOPMENTONLY )

ConVar puntgun_enabled( "puntgun_enabled", "1", FCVAR_REPLICATED | FCVAR_HIDDEN, "An atrocity that allows you to toggle the PUNT gun's enable/disable state." );
ConVar puntgun_delay( "puntgun_delay", "0.5", PUNTGUN_CVAR_FLAGS, "Configures the delay duration for PUNTing objects." );
ConVar puntgun_delay_secondary( "puntgun_delay_secondary", "1.0", PUNTGUN_CVAR_FLAGS, "Configures the delay duration for PUNTing the player." );
ConVar puntgun_strength_object( "puntgun_strength_object", "150000", PUNTGUN_CVAR_FLAGS, "Sets the strength with which objects are launched." );
ConVar puntgun_strength_player( "puntgun_strength_player", "650", PUNTGUN_CVAR_FLAGS, "Sets the strength with the player is launched." );
ConVar puntgun_falloff( "puntgun_falloff", "-1", PUNTGUN_CVAR_FLAGS, "Configures PUNTgun activation falloff." );
ConVar puntgun_echo_hull_size( "puntgun_echo_hull_size", "5", FCVAR_REPLICATED | FCVAR_CHEAT, "Sets traced-against hull size of PUNT gun - you should leave this alone." );
ConVar puntgun_pulldistance( "puntgun_pulldistance", "300", FCVAR_REPLICATED | FCVAR_CHEAT, "The distance at which the PUNT gun is allowed to pull an object." );
ConVar puntgun_launch_force( "puntgun_launch_force", "15.0f", PUNTGUN_CVAR_FLAGS, "Sets the force with which objects are launched." );
ConVar puntgun_launch_falloff( "puntgun_launch_falloff", "60.0f", PUNTGUN_CVAR_FLAGS, "Sets the falloff for PUNTing launched objects." );
ConVar puntgun_prevent_midair_punt( "puntgun_prevent_midair_punt", "1", PUNTGUN_CVAR_FLAGS, "Stop the player from PUNTing themselves in midair." );

IMPLEMENT_NETWORKCLASS_ALIASED( WeaponECHO, DT_WeaponEcho )

BEGIN_NETWORK_TABLE( CWeaponECHO, DT_WeaponEcho )
END_NETWORK_TABLE()

#ifdef CLIENT_DLL
LINK_ENTITY_TO_CLASS( weapon_echo, C_WeaponECHO );
#else
LINK_ENTITY_TO_CLASS( weapon_echo, CWeaponECHO );
#endif
PRECACHE_WEAPON_REGISTER( weapon_echo );

CWeaponECHO::CWeaponECHO()
{
#ifndef CLIENT_DLL
	m_pHoldLoop = NULL;
	m_bPulledFromFrozen = false;
	m_bSecondaryLatched = false;
	m_flRemoveTime = 0.0f;
#endif
}

#ifndef CLIENT_DLL

BEGIN_DATADESC( CWeaponECHO )
	DEFINE_EMBEDDED( m_grabController ),
	DEFINE_PHYSPTR( m_grabController.m_controller ),
	DEFINE_SOUNDPATCH( m_pHoldLoop ),
	DEFINE_FIELD( m_bPulledFromFrozen, FIELD_BOOLEAN ),
	DEFINE_FIELD( m_flRemoveTime, FIELD_TIME ),
	DEFINE_THINKFUNC( EchoThink ),
END_DATADESC()

CON_COMMAND_F( give_echo, "Gives the ECHO.", FCVAR_CHEAT )
{
	CBasePlayer *pPlayer = UTIL_GetCommandClient();
	if ( !pPlayer )
		pPlayer = UTIL_GetLocalPlayerOrListenServerHost();
	if ( pPlayer )
		pPlayer->GiveNamedItem( "weapon_echo", 0, true );
}

static void SetPuntgunEnabled( bool bEnabled )
{
	CBasePlayer *pPlayer = UTIL_GetLocalPlayerOrListenServerHost();
	CWeaponECHO *pEcho = pPlayer ? dynamic_cast< CWeaponECHO * >( pPlayer->Weapon_OwnsThisType( "weapon_echo" ) ) : NULL;
	if ( !pEcho )
		return;

	if ( bEnabled )
		pEcho->Enable();
	else
		pEcho->Disable();
}

CON_COMMAND( puntgun_disable, "Disables the Puntgun." )
{
	SetPuntgunEnabled( false );
}

CON_COMMAND( puntgun_enable, "Enables the Puntgun." )
{
	SetPuntgunEnabled( true );
}

// Early PUNT maps such as dev_testing send this through point_servercommand.
CON_COMMAND( puntgun_mode, "Legacy PUNT map command. 0 disables ECHO, 1 enables it." )
{
	if ( args.ArgC() != 2 || ( V_strcmp( args[1], "0" ) && V_strcmp( args[1], "1" ) ) )
	{
		Msg( "Usage: puntgun_mode <0|1>\n" );
		return;
	}
	SetPuntgunEnabled( args[1][0] == '1' );
}

#define PUNTGUN_TRACE_MASK ( CONTENTS_SOLID | CONTENTS_WINDOW | CONTENTS_MOVEABLE | CONTENTS_MONSTER | CONTENTS_DEBRIS )

class CTraceFilterECHO : public CTraceFilterSimple
{
public:
	DECLARE_CLASS( CTraceFilterECHO, CTraceFilterSimple );
	CTraceFilterECHO( CBaseEntity *pIgnore ) : CTraceFilterSimple( NULL, PUNT_COLLISION_GROUP_ECHO ), m_pIgnore( pIgnore ) {}

	virtual bool ShouldHitEntity( IHandleEntity *pHandleEntity, int contentsMask )
	{
		if ( pHandleEntity == m_pIgnore )
			return false;
		if ( staticpropmgr->IsStaticProp( pHandleEntity ) )
			return false;
		CBaseEntity *pEntity = EntityFromEntityHandle( pHandleEntity );
		if ( !pEntity )
			return false;

		bool bTranslucent = false;
		int nModelType = modelinfo->GetModelType( pEntity->GetModel() );
		if ( nModelType == mod_studio )
		{
			CBaseAnimating *pAnim = pEntity->GetBaseAnimating();
			CStudioHdr *pHdr = pAnim ? pAnim->GetModelPtr() : NULL;
			bTranslucent = pHdr && ( pHdr->flags() & STUDIOHDR_FLAGS_TRANSLUCENT_TWOPASS );
		}
		else if ( nModelType == mod_brush )
		{
			bTranslucent = ( modelinfo->GetModelContents( pEntity->GetModelIndex() ) & CONTENTS_GRATE ) != 0;
		}
		if ( !bTranslucent )
			return BaseClass::ShouldHitEntity( pHandleEntity, contentsMask );

		return dynamic_cast< CPhysicsProp * >( pEntity ) != NULL;
	}

private:
	CBaseEntity *m_pIgnore;
};

class CTraceFilterOnlyBrushes : public CTraceFilterSimple
{
public:
	CTraceFilterOnlyBrushes() : CTraceFilterSimple( NULL, PUNT_COLLISION_GROUP_ECHO ) {}
	virtual TraceType_t GetTraceType() const { return TRACE_WORLD_ONLY; }
};

static bool IsClass( CBaseEntity *pEntity, const char *pszClass )
{
	return pEntity && pEntity->ClassMatches( pszClass );
}

void CWeaponECHO::Precache()
{
	PrecacheScriptSound( "Weapon_echo.dryfire" );
	PrecacheScriptSound( "Weapon_echo.launch" );
	PrecacheScriptSound( "Weapon_echo.pickup" );
	PrecacheScriptSound( "Weapon_echo.tooheavy" );
	PrecacheScriptSound( "Weapon_echo.holdloop" );
	PrecacheParticleSystem( "puntgun_fire" );
	UTIL_PrecacheOther( "punt_beam" );
	BaseClass::Precache();
}

void CWeaponECHO::Spawn()
{
	Precache();

	if ( !m_pHoldLoop )
	{
		CReliableBroadcastRecipientFilter filter;
		CSoundEnvelopeController &controller = CSoundEnvelopeController::GetController();
		m_pHoldLoop = controller.SoundCreate( filter, entindex(), CHAN_STATIC, "Weapon_echo.holdloop", ATTN_NORM );
		controller.Play( m_pHoldLoop, 0.0f, 100.0f );
	}

	if ( puntgun_enabled.GetBool() )
		Enable();
	else
		Disable();

	SetWeaponIdleTime( gpGlobals->curtime + 0.1f );
	RegisterThinkContext( "Think" );
	SetContextThink( &CWeaponECHO::EchoThink, gpGlobals->curtime + 0.1f, "Think" );

	BaseClass::Spawn();
}

void CWeaponECHO::UpdateOnRemove()
{
	if ( IsHoldingObject() )
		DetachObject( false );
	if ( m_pHoldLoop )
	{
		CSoundEnvelopeController::GetController().SoundDestroy( m_pHoldLoop );
		m_pHoldLoop = NULL;
	}
	BaseClass::UpdateOnRemove();
}

void CWeaponECHO::OnRestore()
{
	m_grabController.OnRestore();
	BaseClass::OnRestore();
}

const char *CWeaponECHO::GetShootSound( int iIndex ) const
{
	switch ( iIndex )
	{
	case EMPTY:			return "Weapon_echo.dryfire";
	case SINGLE:		return "Weapon_echo.launch";
	case MELEE_MISS:	return "Weapon_echo.tooheavy";
	case SPECIAL1:		return "Weapon_echo.pickup";
	}
	return BaseClass::GetShootSound( iIndex );
}

void CWeaponECHO::Enable()
{
	DevMsg( "Enable.\n" );
	CBasePlayer *pOwner = ToBasePlayer( GetOwner() );
	if ( pOwner && pOwner->GetViewModel( m_nViewModelIndex ) )
		puntgun_enabled.SetValue( 1 );
}

void CWeaponECHO::Disable()
{
	DevMsg( "Disable.\n" );
	CBasePlayer *pOwner = ToBasePlayer( GetOwner() );
	if ( pOwner && pOwner->GetViewModel( m_nViewModelIndex ) )
		puntgun_enabled.SetValue( 0 );
}

bool CWeaponECHO::Deploy()
{
	bool bResult = BaseClass::Deploy();
	if ( puntgun_enabled.GetBool() )
		Enable();
	else
		Disable();
	return bResult;
}

void CWeaponECHO::EchoThink()
{
	if ( !IsHoldingObject() && GetActivity() == ACT_VM_PULLBACK )
		SendWeaponAnim( ACT_VM_RELEASE );
	SetNextThink( gpGlobals->curtime + 0.1f, "Think" );
}

void CWeaponECHO::ItemPreFrame()
{
	UpdateHeldObject();
	BaseClass::ItemPreFrame();
}

void CWeaponECHO::ItemPostFrame()
{
	HandleButtons();
}

void CWeaponECHO::HandleButtons()
{
	CBasePlayer *pOwner = ToBasePlayer( GetOwner() );
	if ( !pOwner )
		return;

	if ( m_flRemoveTime > 0.0f && m_flRemoveTime < gpGlobals->curtime )
		UTIL_Remove( this );

	if ( pOwner->m_nButtons & IN_ATTACK )
	{
		m_bSecondaryLatched = false;
		PrimaryAttack();
	}
	else if ( pOwner->m_nButtons & IN_ATTACK2 )
	{
		if ( !m_bSecondaryLatched )
			SecondaryAttack();
		if ( IsHoldingObject() )
			m_bSecondaryLatched = true;
	}
	else
	{
		m_bSecondaryLatched = false;
	}

	WeaponIdle();
}

void CWeaponECHO::WeaponIdle()
{
	if ( filter_player_act.GetBool() )
	{
		SendWeaponAnim( ACT_VM_FIZZLE );
		filter_player_act.SetValue( 0 );
		SetWeaponIdleTime( gpGlobals->curtime + GetViewModelSequenceDuration() );
		return;
	}

	if ( HasWeaponIdleTimeElapsed() )
	{
		if ( IsHoldingObject() )
			SendWeaponAnim( ACT_VM_PICKUP );
		else if ( GetActivity() != ACT_VM_IDLE )
			SendWeaponAnim( ACT_VM_IDLE );
		SetWeaponIdleTime( gpGlobals->curtime + GetViewModelSequenceDuration() );
	}

	Activity nActivity = GetSequenceActivity( GetSequence() );
	if ( nActivity == ACT_VM_RELEASE || nActivity == ACT_VM_PULLBACK )
		SetWeaponIdleTime( gpGlobals->curtime + GetViewModelSequenceDuration() );
}

bool CWeaponECHO::IsHoldingObject()
{
	CBaseEntity *pHeld = m_grabController.GetAttached();
	return pHeld && pHeld->VPhysicsGetObject() != NULL;
}

void CWeaponECHO::UpdateHeldObject()
{
	CBasePlayer *pOwner = ToBasePlayer( GetOwner() );
	if ( !pOwner || !m_grabController.GetAttached() )
		return;
	if ( !m_grabController.UpdateObject( pOwner, 12.0f ) )
		DetachObject( false );
}

bool CWeaponECHO::PickupObject( CBaseEntity *pEntity )
{
	if ( !pEntity )
		return false;
	if ( !IsClass( pEntity, "prop_box*" ) && !IsClass( pEntity, "prop_physics*" ) && !IsClass( pEntity, "func_physbox" ) &&
		 !IsClass( pEntity, "prop_punt_box" ) && !IsClass( pEntity, "func_punt_coil" ) && !IsClass( pEntity, "prop_punt_coil" ) )
		return false;

	IPhysicsObject *pPhys = pEntity->VPhysicsGetObject();
	CBasePlayer *pOwner = ToBasePlayer( GetOwner() );
	if ( !pPhys || !pOwner )
		return false;
	if ( GameRules()->IsMultiplayer() && ( pPhys->GetGameFlags() & FVPHYSICS_PLAYER_HELD ) )
		return false;

	m_grabController.SetAngleAlignment( 0.0f );
	m_grabController.SetIgnorePitch( false );
	m_grabController.AttachEntity( pOwner, pEntity, pPhys, false, pEntity->GetAbsOrigin(), true );
	WeaponSound( SPECIAL1 );
	if ( IsHoldingObject() )
		SendWeaponAnim( ACT_VM_PULLBACK );
	if ( m_pHoldLoop )
		CSoundEnvelopeController::GetController().SoundChangeVolume( m_pHoldLoop, 1.0f, 1.0f );

	CPuntBox *pBox = dynamic_cast< CPuntBox * >( pEntity );
	if ( pBox )
		pBox->OnPhysGunPickup( pOwner );
	else if ( pEntity->ClassMatches( "prop_box_bomb" ) )
		PuntBoxDropper_OnSpawnedObjectPickup( pEntity->GetOwnerEntity(), pOwner );
	PuntCoil_OnPickup( pEntity, pOwner );
	return true;
}

bool CWeaponECHO::DetachObject( bool bClearVelocity )
{
	CBaseEntity *pHeld = m_grabController.GetAttached();
	if ( pHeld )
	{
		if ( !m_grabController.DetachEntity( bClearVelocity ) )
			return false;

		CPuntBox *pBox = dynamic_cast< CPuntBox * >( pHeld );
		IPhysicsObject *pPhys = pHeld->VPhysicsGetObject();
		if ( pPhys && !pPhys->IsStatic() && pBox )
			pPhys->EnableMotion( !( m_bPulledFromFrozen && pBox->IsToggled() ) );
		m_bPulledFromFrozen = false;

		CBasePlayer *pPlayer = ToBasePlayer( GetOwner() );
		if ( pBox && pPlayer )
			pBox->OnPhysGunDrop( pPlayer );
		else if ( pPlayer && pHeld->ClassMatches( "prop_box_bomb" ) )
			PuntBoxDropper_OnSpawnedObjectDrop( pHeld->GetOwnerEntity(), pPlayer );
		PuntCoil_OnDrop( pHeld, pPlayer );
	}

	if ( m_pHoldLoop )
		CSoundEnvelopeController::GetController().SoundChangeVolume( m_pHoldLoop, 0.0f, 0.1f );
	return true;
}

bool CWeaponECHO::TraceCleansers( const trace_t &tr, const Vector &vecDir, trace_t &trOut, bool bNoEffect )
{
	Ray_t ray;
	ray.Init( tr.startpos, tr.endpos );

	CBaseEntity *pList[1024];
	CFlaggedEntitiesEnum rayEnum( pList, ARRAYSIZE( pList ), 0 );
	partition->EnumerateElementsAlongRay( PARTITION_ENGINE_SOLID_EDICTS | PARTITION_ENGINE_NON_STATIC_EDICTS, ray, false, &rayEnum );

	CBaseEntity *pBest = NULL;
	float flBestDistSqr = FLT_MAX;
	trace_t trBest;
	for ( int i = 0; i < rayEnum.GetCount(); i++ )
	{
		CBaseEntity *pEntity = pList[i];
		if ( pEntity == GetWorldEntity() )
			return true;
		if ( !pEntity->ClassMatches( "trigger_punt_cleanser" ) )
			continue;
		CBaseTrigger *pTrigger = dynamic_cast< CBaseTrigger * >( pEntity );
		if ( !pTrigger || pTrigger->m_bDisabled )
			continue;

		ICollideable *pCollide = pEntity->GetCollideable();
		trace_t trHit;
		if ( !IntersectRayWithOBB( tr.startpos, tr.endpos - tr.startpos, pCollide->GetCollisionOrigin(), pCollide->GetCollisionAngles(),
				pCollide->OBBMins(), pCollide->OBBMaxs(), 0.0f, &trHit ) )
			continue;
		float flDistSqr = ( trHit.endpos - trHit.startpos ).LengthSqr();
		if ( flDistSqr < flBestDistSqr )
		{
			flBestDistSqr = flDistSqr;
			pBest = pEntity;
			trBest = trHit;
		}
	}
	if ( !pBest )
		return false;

	trOut = trBest;
	trOut.plane.normal = -vecDir;
	if ( !bNoEffect )
	{
		CTriggerPortalCleanser *pCleanser = dynamic_cast<CTriggerPortalCleanser *>( pBest );
		if ( pCleanser )
			pCleanser->SetPortalShot();
	}
	return true;
}

void CWeaponECHO::CreateBeam( const Vector &vecMuzzle, const Vector &vecEnd )
{
	CBasePlayer *pOwner = ToBasePlayer( GetOwner() );
	CBaseEntity *pBeam = CreateEntityByName( "punt_beam" );
	if ( !pBeam || !pOwner )
		return;

	pBeam->SetAbsOrigin( vecMuzzle );
	pBeam->SetOwnerEntity( this );
	CBaseViewModel *pVM = pOwner->GetViewModel( 0 );
	extern void PuntBeam_Setup( CBaseEntity *pBeam, int nAttachEntity, const char *pszAttachment, const Vector &vecEnd );
	PuntBeam_Setup( pBeam, pVM ? pVM->entindex() : 0, "muzzle", vecEnd );
	DispatchSpawn( pBeam );
	pBeam->Activate();

	pOwner->DoMuzzleFlash();
}

void CWeaponECHO::RecoilPlayer( CBasePlayer *pPlayer, const Vector &vecForward )
{
	pPlayer->SetGroundEntity( NULL );
	pPlayer->ApplyAbsVelocityImpulse( -vecForward * puntgun_strength_player.GetFloat() );
	CPortal_Player *pPortalPlayer = ToPortalPlayer( pPlayer );
	if ( pPortalPlayer )
		pPortalPlayer->SetPuntedThisFrame( true );
}

void CWeaponECHO::PuntFlash( CBasePlayer *pPlayer )
{
	color32 green = { 120, 250, 120, 50 };
	UTIL_ScreenFade( pPlayer, green, 0.1f, 0.0f, FFADE_IN );
	WeaponSound( SINGLE );
}

void CWeaponECHO::DryFire( WeaponSound_t nSound )
{
	WeaponSound( nSound );
	SendWeaponAnim( ACT_VM_DRYFIRE );
	m_flNextPrimaryAttack = gpGlobals->curtime + GetViewModelSequenceDuration();
}

void CWeaponECHO::PrimaryAttack()
{
	if ( m_flNextPrimaryAttack > gpGlobals->curtime )
		return;
	CBasePlayer *pOwner = ToBasePlayer( GetOwner() );
	if ( !pOwner )
		return;

	Vector vecMuzzle = pOwner->Weapon_ShootPosition();
	CBaseViewModel *pVM = pOwner->GetViewModel( 0 );
	if ( pVM )
		pVM->GetAttachment( pVM->LookupAttachment( "muzzle" ), vecMuzzle );

	Vector vecForward;
	pOwner->EyeVectors( &vecForward );
	Vector vecStart = pOwner->Weapon_ShootPosition();
	Vector vecEnd = vecStart + vecForward * 65535.0f;
	const Vector vecObjectForce = vecForward * puntgun_strength_object.GetFloat();

	const float flHull = puntgun_echo_hull_size.GetFloat();
	const Vector vecHullMins( -flHull, -flHull, -flHull ), vecHullMaxs( flHull, flHull, flHull );

	trace_t tr;
	CTraceFilterECHO filter( pOwner );
	UTIL_TraceHull( vecStart, vecEnd, vecHullMins, vecHullMaxs, PUNTGUN_TRACE_MASK, &filter, &tr );
	trace_t trWorld;
	CTraceFilterOnlyBrushes filterWorld;
	UTIL_TraceHull( tr.startpos, tr.endpos, vecHullMins, vecHullMaxs, PUNTGUN_TRACE_MASK, &filterWorld, &trWorld );

	const bool bHitWorld = trWorld.DidHitWorld();
	trace_t trCleanser;
	const bool bHitCleanser = TraceCleansers( tr, vecForward, trCleanser, false );
	if ( bHitWorld || bHitCleanser )
	{
		Vector vecBeamEnd = vec3_origin;
		if ( bHitWorld )
			vecBeamEnd = trWorld.endpos;
		if ( bHitCleanser )
			vecBeamEnd = trCleanser.endpos;
		CreateBeam( vecMuzzle, vecBeamEnd );
		WeaponSound( SINGLE );
		SendWeaponAnim( ACT_VM_PRIMARYATTACK );
		m_flNextPrimaryAttack = gpGlobals->curtime + puntgun_delay.GetFloat();
		return;
	}

	const bool bEnabled = puntgun_enabled.GetBool();

	if ( IsHoldingObject() )
	{
		if ( !bEnabled )
			return;
		m_flNextSecondaryAttack = gpGlobals->curtime + puntgun_delay.GetFloat();
		CBaseEntity *pHeld = m_grabController.GetAttached();
		if ( !DetachObject( false ) )
			return;
		IPhysicsObject *pPhys = pHeld ? pHeld->VPhysicsGetObject() : NULL;
		if ( !pPhys )
			return;
		float flScale = puntgun_launch_falloff.GetFloat() * puntgun_launch_force.GetFloat() * 100.0f * pPhys->GetMass() * gpGlobals->frametime;
		Vector vecForce = vecForward * flScale;
		pPhys->ApplyForceCenter( vecForce );
		WeaponSound( SINGLE );
		SendWeaponAnim( ACT_VM_SECONDARYATTACK );
		m_flNextPrimaryAttack = gpGlobals->curtime + puntgun_delay_secondary.GetFloat();
		return;
	}

	CBaseEntity *pTarget = NULL;
	IPhysicsObject *pTargetPhys = NULL;
	if ( tr.m_pEnt && !tr.DidHitWorld() && tr.m_pEnt->VPhysicsGetObject() )
	{
		pTarget = tr.m_pEnt;
		pTargetPhys = pTarget->VPhysicsGetObject();
	}

	bool bDissolving = false;
	if ( puntgun_falloff.GetInt() >= 1 )
	{
		if ( !pTarget )
			return;
		float flDist = ( pTarget->GetAbsOrigin() - pOwner->GetAbsOrigin() ).Length();
		if ( flDist > puntgun_falloff.GetFloat() )
			return;
	}
	if ( pTarget )
		bDissolving = ( pTarget->GetFlags() & FL_DISSOLVING ) != 0;

	CPortal_Player *pPortalPlayer = ToPortalPlayer( pOwner );
	const int nAirState = pPortalPlayer ? pPortalPlayer->GetPuntAirState() : CPortal_Player::PUNT_AIR_GROUND;
	const bool bMayPunt = !bEnabled || !puntgun_prevent_midair_punt.GetBool() ||
		nAirState == CPortal_Player::PUNT_AIR_GROUND || nAirState == CPortal_Player::PUNT_AIR_JUMPING ||
		( pTarget && pTarget->GetPuntState() == PUNTSTATE_ACTIVATION );
	if ( !bMayPunt )
	{
		DryFire( EMPTY );
		return;
	}

	// Co-op: the ECHO launches the partner along the beam (and the shooter the other way) instead of hurting them.
	if ( bEnabled && pTarget && pTarget->IsPlayer() && GameRules()->IsMultiplayer() )
	{
		CBasePlayer *pPartner = ToBasePlayer( pTarget );
		RecoilPlayer( pOwner, vecForward );
		RecoilPlayer( pPartner, -vecForward );
		PuntFlash( pOwner );
		CreateBeam( vecMuzzle, tr.endpos );
		SendWeaponAnim( ACT_VM_SECONDARYATTACK );
		m_flNextPrimaryAttack = gpGlobals->curtime + puntgun_delay_secondary.GetFloat();
		return;
	}

	if ( pTarget )
	{
		if ( bEnabled && pTarget->GetPuntState() == PUNTSTATE_NOTHING_SPECIAL )
		{
			RecoilPlayer( pOwner, vecForward );
			PuntFlash( pOwner );
			CreateBeam( vecMuzzle, tr.endpos );
			SendWeaponAnim( ACT_VM_SECONDARYATTACK );
			m_flNextPrimaryAttack = gpGlobals->curtime + puntgun_delay_secondary.GetFloat();
			return;
		}
		if ( pTarget->GetPuntState() == PUNTSTATE_NOPUNT )
		{
			DryFire( EMPTY );
			return;
		}
	}

	if ( ( tr.surface.flags & SURF_SKY ) || bDissolving || IsClass( pTarget, "func_physbox" ) || IsClass( tr.m_pEnt, "func_physbox" ) )
	{
		DryFire( EMPTY );
		return;
	}

	if ( pTarget && pTarget->IsPlayer() && dynamic_cast< CBasePlayer * >( pTarget ) )
	{
		CTakeDamageInfo info( this, this, this, 1000.0f, DMG_GENERIC );
		pTarget->TakeDamage( info );
	}

	if ( bEnabled || ( pTarget && ( pTarget->GetPuntState() == PUNTSTATE_ACTIVATION || IsClass( pTarget, "func_punt_surface" ) ) ) )
		PuntFlash( pOwner );

	Vector vecBeamEnd = tr.endpos;
	if ( trWorld.fraction < 1.0f || trWorld.allsolid || trWorld.startsolid )
	{
		pTarget = NULL;
		pTargetPhys = NULL;
		vecBeamEnd = trWorld.endpos;
	}
	const bool bPuntSurface = IsClass( pTarget, "func_punt_surface" );

	if ( !bEnabled || ( pTarget && pTarget->GetPuntState() != PUNTSTATE_NOTHING_SPECIAL ) )
	{
		if ( pTarget )
		{
			if ( bPuntSurface )
			{
				CreateBeam( vecMuzzle, vecBeamEnd );
				SendWeaponAnim( ACT_VM_SECONDARYATTACK );
				m_flNextPrimaryAttack = gpGlobals->curtime + puntgun_delay_secondary.GetFloat();
			}
			else if ( pTarget->GetPuntState() == PUNTSTATE_ACTIVATION )
			{
				CreateBeam( vecMuzzle, vecBeamEnd );
				SendWeaponAnim( ACT_VM_PRIMARYATTACK );
				m_flNextPrimaryAttack = gpGlobals->curtime + puntgun_delay.GetFloat();
			}
			else if ( pTarget->GetPuntState() != PUNTSTATE_NORECOIL )
			{
				SendWeaponAnim( ACT_VM_DRYFIRE );
				WeaponSound( MELEE_MISS );
				m_flNextPrimaryAttack = gpGlobals->curtime + GetViewModelSequenceDuration();
			}
		}
	}
	else
	{
		CreateBeam( vecMuzzle, vecBeamEnd );
		SendWeaponAnim( ACT_VM_SECONDARYATTACK );
		m_flNextPrimaryAttack = gpGlobals->curtime + puntgun_delay_secondary.GetFloat();
	}

	if ( bEnabled && pTargetPhys && pTarget && pTarget->GetPuntState() != PUNTSTATE_ACTIVATION )
		pTargetPhys->ApplyForceCenter( vecObjectForce );
	else if ( !pTarget )
	{
		if ( bEnabled )
			RecoilPlayer( pOwner, vecForward );
		return;
	}

	if ( pTarget->GetPuntState() == PUNTSTATE_ACTIVATION )
	{
		if ( CPuntBox *pBox = dynamic_cast<CPuntBox *>( pTarget ) )
			pBox->OnPuntActivate( pOwner );
		else
			pTarget->OnPuntActivate();
		return;
	}
	if ( pTarget->GetPuntState() != PUNTSTATE_NORECOIL )
	{
		if ( bEnabled || bPuntSurface )
			RecoilPlayer( pOwner, vecForward );
		return;
	}
	if ( bEnabled )
	{
		CreateBeam( vecMuzzle, vecBeamEnd );
		SendWeaponAnim( ACT_VM_PRIMARYATTACK );
		m_flNextPrimaryAttack = gpGlobals->curtime + puntgun_delay.GetFloat();
		return;
	}
	SendWeaponAnim( ACT_VM_DRYFIRE );
	WeaponSound( MELEE_MISS );
	m_flNextPrimaryAttack = gpGlobals->curtime + GetViewModelSequenceDuration();
}

void CWeaponECHO::SecondaryAttack()
{
	if ( m_flNextSecondaryAttack > gpGlobals->curtime )
		return;

	if ( IsHoldingObject() )
	{
		m_flNextSecondaryAttack = gpGlobals->curtime + puntgun_delay.GetFloat();
		if ( DetachObject( false ) )
			SendWeaponAnim( ACT_VM_RELEASE );
		return;
	}

	CBasePlayer *pOwner = ToBasePlayer( GetOwner() );
	if ( !pOwner )
		return;

	Vector vecForward;
	pOwner->EyeVectors( &vecForward );
	Vector vecStart = pOwner->Weapon_ShootPosition();
	Vector vecEnd = vecStart + vecForward * 65535.0f;
	const float flHull = puntgun_echo_hull_size.GetFloat();
	const Vector vecHullMins( -flHull, -flHull, -flHull ), vecHullMaxs( flHull, flHull, flHull );

	trace_t tr;
	CTraceFilterECHO filter( pOwner );
	UTIL_TraceHull( vecStart, vecEnd, vecHullMins, vecHullMaxs, PUNTGUN_TRACE_MASK, &filter, &tr );

	trace_t trCleanser;
	if ( TraceCleansers( tr, vecForward, trCleanser, true ) )
	{
		m_flNextSecondaryAttack = gpGlobals->curtime + puntgun_delay.GetFloat();
		WeaponSound( EMPTY );
		SendWeaponAnim( ACT_VM_DRYFIRE );
		return;
	}

	if ( tr.m_pEnt )
	{
		trace_t trWorld;
		CTraceFilterOnlyBrushes filterWorld;
		UTIL_TraceHull( tr.startpos, tr.endpos, vecHullMins, vecHullMaxs, PUNTGUN_TRACE_MASK, &filterWorld, &trWorld );
		if ( trWorld.fraction < 1.0f || trWorld.allsolid || trWorld.startsolid )
			tr = trWorld;
	}

	CBaseEntity *pTarget = tr.m_pEnt;
	if ( !pTarget || pTarget == GetWorldEntity() )
		return;
	IPhysicsObject *pPhys = pTarget->VPhysicsGetObject();
	if ( !pPhys )
		return;

	m_flNextSecondaryAttack = gpGlobals->curtime + puntgun_delay.GetFloat();
	float flDist = pTarget->CollisionProp()->CalcDistanceFromPoint( pOwner->WorldSpaceCenter() );
	const bool bInRange = flDist <= puntgun_pulldistance.GetFloat();

	if ( pPhys->IsStatic() || !pPhys->IsMotionEnabled() )
	{
		if ( !pPhys->IsStatic() && IsClass( pTarget, "prop_punt_box" ) && pTarget->GetPickupState() == 0 && bInRange )
		{
			if ( pPhys->IsMotionEnabled() )
				return;
			pPhys->EnableMotion( true );
			m_bPulledFromFrozen = true;
			PickupObject( pTarget );
			return;
		}
		WeaponSound( EMPTY );
		SendWeaponAnim( ACT_VM_FIZZLE );
		return;
	}

	if ( bInRange && ( pTarget->GetPickupState() == 0 || IsClass( pTarget, "prop_box_bomb" ) || IsClass( pTarget, "func_physbox" ) ) )
	{
		if ( pTarget->GetCollisionGroup() == COLLISION_GROUP_DISSOLVING )
			return;
		PickupObject( pTarget );
		return;
	}

	WeaponSound( EMPTY );
	SendWeaponAnim( ACT_VM_DRYFIRE );
}

#endif
