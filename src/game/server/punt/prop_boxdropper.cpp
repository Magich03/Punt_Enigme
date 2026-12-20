#include "cbase.h"
#include "baseanimating.h"
#include "physics_bone_follower.h"
#include "punt_box.h"
#include "physics.h"
#include "collisionutils.h"
#include "debugoverlay_shared.h"

#include "tier0/memdbgon.h"

#define BOXDROPPER_MODEL		"models/props_gameplay/boxshoot.mdl"
#define BOXDROPPER_LADY_MODEL	"models/characters/lobbylady/lobbylady.mdl"
#define BOXDROPPER_THINK		0.1f

ConVar punt_boxdropper_force( "punt_boxdropper_force", "3025", FCVAR_NONE, "Force a box dropper pushes its cube out with while the doors open." );
ConVar punt_boxdropper_offset( "punt_boxdropper_offset", "170", FCVAR_NONE, "How far from the dropper's origin along its launch direction the cube spawns." );
ConVar punt_boxdropper_intersect_tolerance( "punt_boxdropper_intersect_tolerance", "0.0f", FCVAR_NONE, "" );
ConVar punt_boxdropper_lady( "punt_boxdropper_lady", "0", FCVAR_CHEAT, "Have a lady" );

extern ConVar developer;

class CPropBoxDropper : public CBaseAnimating
{
public:
	DECLARE_CLASS( CPropBoxDropper, CBaseAnimating );
	DECLARE_DATADESC();

	CPropBoxDropper();

	virtual void Precache();
	virtual void Spawn();
	virtual void Activate();
	virtual bool CreateVPhysics();
	virtual void UpdateOnRemove();
	virtual bool TestCollision( const Ray_t &ray, unsigned int mask, trace_t &trace );

	void DispenseEntity( const char *pszClassname );
	void ReleaseSpawnedEntity();
	void CloseDoors();
	void AnimateThink();
	bool IsOpen() const { return m_bIsOpen; }
	bool IsClosed() const { return !m_bIsOpen; }
	void OnOpen();
	void OnClose();

	void InputSpawnSelected( inputdata_t &inputdata );
	void InputDispenseEntity( inputdata_t &inputdata );
	void InputDissolveSpawnedEntity( inputdata_t &inputdata );
	void InputKillSpawnedEntity( inputdata_t &inputdata );
	void InputSetCubeType( inputdata_t &inputdata );

	COutputEvent	m_OnSpawn;
	COutputEvent	m_OnCubeDissolved;
	COutputEvent	m_OnOpen;
	COutputEvent	m_OnClose;
	COutputEvent	m_OnFullyOpen;
	COutputEvent	m_OnFullyClosed;
	COutputEvent	m_OnSpawnedObjectPickup;
	COutputEvent	m_OnSpawnedObjectDrop;

private:
	void CreateLight();
	Vector LaunchDirection();
	Vector SpawnPosition();
	void PushSpawnedEntity( CBaseEntity *pEntity );
	bool IsCubeCrushed( CBaseEntity *pCube );
	void OpenDoors();

	int		m_nSequenceOpen;
	int		m_nSequenceOpenIdle;
	int		m_nSequenceClose;
	int		m_nSequenceCloseIdle;
	int		m_intBoxType;
	bool	m_bIsOpen;
	bool	m_bIsAnimating;
	bool	m_bIsLocked;
	bool	m_bShouldClose;
	float	m_fShouldCloseTimer;
	bool	m_bEditorDropper;
	bool	m_bEditorFrontFacing;
	bool	m_bDisableAutoDrop;
	bool	m_bDisableAutoRespawn;
	bool	m_bEditorHasSpawned;

	CBoneFollowerManager	m_BoneFollowerManager;

	EHANDLE		m_pSpawnedEntity;
	EHANDLE		m_hLight;
	EHANDLE		m_hLightPrev;
	EHANDLE		m_pBaseAnim;
	EHANDLE		m_pPUNTBox;
	EHANDLE		m_hLastSpawned;
	string_t	m_szSpawnedEntityName;
};

LINK_ENTITY_TO_CLASS( prop_boxdropper, CPropBoxDropper );

BEGIN_DATADESC( CPropBoxDropper )
	DEFINE_KEYFIELD( m_intBoxType, FIELD_INTEGER, "BoxType" ),
	DEFINE_KEYFIELD( m_bEditorDropper, FIELD_BOOLEAN, "EditorDropper" ),
	DEFINE_KEYFIELD( m_bEditorFrontFacing, FIELD_BOOLEAN, "EditorFrontFacing" ),
	DEFINE_KEYFIELD( m_bDisableAutoDrop, FIELD_BOOLEAN, "DisableAutoDrop" ),
	DEFINE_KEYFIELD( m_bDisableAutoRespawn, FIELD_BOOLEAN, "DisableAutoRespawn" ),
	DEFINE_FIELD( m_bEditorHasSpawned, FIELD_BOOLEAN ),
	DEFINE_FIELD( m_nSequenceOpen, FIELD_INTEGER ),
	DEFINE_FIELD( m_nSequenceOpenIdle, FIELD_INTEGER ),
	DEFINE_FIELD( m_nSequenceClose, FIELD_INTEGER ),
	DEFINE_FIELD( m_nSequenceCloseIdle, FIELD_INTEGER ),
	DEFINE_FIELD( m_bIsOpen, FIELD_BOOLEAN ),
	DEFINE_FIELD( m_bIsAnimating, FIELD_BOOLEAN ),
	DEFINE_FIELD( m_bIsLocked, FIELD_BOOLEAN ),
	DEFINE_FIELD( m_bShouldClose, FIELD_BOOLEAN ),
	DEFINE_FIELD( m_fShouldCloseTimer, FIELD_FLOAT ),
	DEFINE_FIELD( m_pBaseAnim, FIELD_EHANDLE ),
	DEFINE_FIELD( m_pSpawnedEntity, FIELD_EHANDLE ),
	DEFINE_FIELD( m_pPUNTBox, FIELD_EHANDLE ),
	DEFINE_FIELD( m_hLastSpawned, FIELD_EHANDLE ),
	DEFINE_FIELD( m_hLight, FIELD_EHANDLE ),
	DEFINE_FIELD( m_hLightPrev, FIELD_EHANDLE ),

	DEFINE_THINKFUNC( AnimateThink ),
	DEFINE_KEYFIELD( m_szSpawnedEntityName, FIELD_STRING, "SpawnedEntityName" ),

	DEFINE_INPUTFUNC( FIELD_VOID, "SpawnSelected", InputSpawnSelected ),
	DEFINE_INPUTFUNC( FIELD_STRING, "DispenseEntity", InputDispenseEntity ),
	DEFINE_INPUTFUNC( FIELD_VOID, "DissolveSpawnedEntity", InputDissolveSpawnedEntity ),
	DEFINE_INPUTFUNC( FIELD_VOID, "KillSpawnedEntity", InputKillSpawnedEntity ),
	DEFINE_INPUTFUNC( FIELD_STRING, "SetCubeType", InputSetCubeType ),

	DEFINE_EMBEDDED( m_BoneFollowerManager ),

	DEFINE_OUTPUT( m_OnSpawn, "OnSpawn" ),
	DEFINE_OUTPUT( m_OnCubeDissolved, "OnCubeDissolved" ),
	DEFINE_OUTPUT( m_OnOpen, "OnOpen" ),
	DEFINE_OUTPUT( m_OnClose, "OnClose" ),
	DEFINE_OUTPUT( m_OnFullyOpen, "OnFullyOpen" ),
	DEFINE_OUTPUT( m_OnFullyClosed, "OnFullyClosed" ),
	DEFINE_OUTPUT( m_OnSpawnedObjectPickup, "OnSpawnedObjectPickup" ),
	DEFINE_OUTPUT( m_OnSpawnedObjectDrop, "OnSpawnedObjectDrop" ),
END_DATADESC()

CPropBoxDropper::CPropBoxDropper()
{
	m_intBoxType = 0;
	m_nSequenceOpen = m_nSequenceOpenIdle = m_nSequenceClose = m_nSequenceCloseIdle = -1;
	m_bIsOpen = m_bIsAnimating = m_bIsLocked = m_bShouldClose = false;
	m_fShouldCloseTimer = 0.0f;
	m_szSpawnedEntityName = NULL_STRING;
	m_bEditorDropper = m_bEditorFrontFacing = m_bEditorHasSpawned = false;
	m_bDisableAutoDrop = m_bDisableAutoRespawn = true;
}

void PuntBoxDropper_OnSpawnedObjectPickup( CBaseEntity *pDropper, CBaseEntity *pActivator )
{
	CPropBoxDropper *pBoxDropper = dynamic_cast<CPropBoxDropper *>( pDropper );
	if ( pBoxDropper )
		pBoxDropper->m_OnSpawnedObjectPickup.FireOutput( pActivator, pBoxDropper );
}

void PuntBoxDropper_OnSpawnedObjectDrop( CBaseEntity *pDropper, CBaseEntity *pActivator )
{
	CPropBoxDropper *pBoxDropper = dynamic_cast<CPropBoxDropper *>( pDropper );
	if ( pBoxDropper )
		pBoxDropper->m_OnSpawnedObjectDrop.FireOutput( pActivator, pBoxDropper );
}

void CPropBoxDropper::Precache()
{
	PrecacheModel( BOXDROPPER_MODEL );
	PrecacheScriptSound( "Punt.Door1Open" );
	PrecacheScriptSound( "Punt.Door1Close" );
	PrecacheScriptSound( "Punt.Door1StopClose" );

	UTIL_PrecacheOther( "prop_punt_box" );
	UTIL_PrecacheOther( "prop_box_bomb" );
}

void CPropBoxDropper::Spawn()
{
	Precache();
	SetMoveType( MOVETYPE_NONE );
	SetSolid( SOLID_VPHYSICS );
	AddEffects( EF_NOSHADOW );
	if ( m_bEditorDropper && !m_bEditorFrontFacing )
	{
		Vector right, up;
		AngleVectors( GetLocalAngles(), NULL, &right, &up );
		QAngle angles;
		VectorAngles( right, up, angles );
		SetLocalAngles( angles );
		m_bEditorFrontFacing = true;
	}

	SetModel( BOXDROPPER_MODEL );
	CreateVPhysics();

	m_nSequenceOpen = LookupSequence( "open" );
	m_nSequenceClose = LookupSequence( "close" );
	m_nSequenceOpenIdle = LookupSequence( "opened" );
	m_nSequenceCloseIdle = LookupSequence( "closed" );

	ResetSequence( m_nSequenceOpen );
	m_bSequenceFinished = false;
	SetPlaybackRate( 0.0f );
	AddEffects( EF_MARKED_FOR_FAST_REFLECTION );
	SetFadeDistance( -1.0f, 0.0f );
	SetGlobalFadeScale( 0.0f );
}

void CPropBoxDropper::Activate()
{
	BaseClass::Activate();
	SetThink( &CPropBoxDropper::AnimateThink );
	SetNextThink( gpGlobals->curtime + BOXDROPPER_THINK );
}

bool CPropBoxDropper::CreateVPhysics()
{
	if ( !m_BoneFollowerManager.GetNumBoneFollowers() )
	{
		KeyValues *pModelKV = modelinfo->GetModelKeyValues( GetModel() );
		if ( pModelKV )
		{
			KeyValues *pkvBoneFollowers = pModelKV->FindKey( "bone_followers" );
			if ( pkvBoneFollowers )
			{
				for ( KeyValues *pBone = pkvBoneFollowers->GetFirstSubKey(); pBone; pBone = pBone->GetNextKey() )
					m_BoneFollowerManager.AddBoneFollower( this, pBone->GetString() );
			}
		}

		if ( !m_BoneFollowerManager.GetNumBoneFollowers() )
		{
			vcollide_t *pCollide = modelinfo->GetVCollide( GetModelIndex() );
			if ( pCollide && pCollide->solidCount > 1 )
				CreateBoneFollowersFromRagdoll( this, &m_BoneFollowerManager, pCollide );
		}

		if ( !m_BoneFollowerManager.GetNumBoneFollowers() )
		{
			VPhysicsInitStatic();
			return true;
		}
	}

	if ( GetSolidFlags() & FSOLID_NOT_SOLID )
	{
		for ( int i = 0; i < m_BoneFollowerManager.GetNumBoneFollowers(); i++ )
		{
			CBaseEntity *pFollower = m_BoneFollowerManager.GetBoneFollower( i )->hFollower;
			if ( pFollower )
				pFollower->AddSolidFlags( FSOLID_NOT_SOLID );
		}
	}

	AddSolidFlags( FSOLID_NOT_SOLID );
	AddSolidFlags( FSOLID_CUSTOMRAYTEST | FSOLID_CUSTOMBOXTEST );
	return true;
}

bool CPropBoxDropper::TestCollision( const Ray_t &ray, unsigned int mask, trace_t &trace )
{
	if ( IsSolidFlagSet( FSOLID_NOT_SOLID ) && IsSolidFlagSet( FSOLID_CUSTOMRAYTEST ) && IsSolidFlagSet( FSOLID_CUSTOMBOXTEST ) )
	{
		for ( int i = 0; i < m_BoneFollowerManager.GetNumBoneFollowers(); i++ )
		{
			CBaseEntity *pEntity = m_BoneFollowerManager.GetBoneFollower( i )->hFollower;
			if ( pEntity && pEntity->TestCollision( ray, mask, trace ) )
				return true;
		}
	}
	return BaseClass::TestCollision( ray, mask, trace );
}

void CPropBoxDropper::UpdateOnRemove()
{
	m_BoneFollowerManager.DestroyBoneFollowers();
	BaseClass::UpdateOnRemove();
}

void CPropBoxDropper::OnOpen()
{
	m_OnOpen.FireOutput( this, this );
	EmitSound( "Punt.Door1Open" );
}

void CPropBoxDropper::OnClose()
{
	m_OnClose.FireOutput( this, this );
	EmitSound( "Punt.Door1Close" );
}

void CPropBoxDropper::OpenDoors()
{
	m_bSequenceFinished = false;
	SetPlaybackRate( 1.0f );
	m_bIsOpen = true;
	m_bIsAnimating = true;
	OnOpen();
}

void CPropBoxDropper::CloseDoors()
{
	m_fShouldCloseTimer = 0.0f;
	m_bShouldClose = false;
	if ( IsClosed() || m_bIsLocked )
		return;

	m_bSequenceFinished = false;
	SetPlaybackRate( -1.0f );
	m_bIsOpen = false;
	m_bIsAnimating = true;
	OnClose();
}

void CPropBoxDropper::AnimateThink()
{
	StudioFrameAdvance();
	DispatchAnimEvents( this );
	m_BoneFollowerManager.UpdateBoneFollowers( this );

	if ( m_bIsAnimating && m_bSequenceFinished )
	{
		if ( !m_bIsOpen )
		{
			m_OnFullyClosed.FireOutput( this, this );

			for ( CBaseEntity *pEnt = gEntList.FindEntityByClassname( NULL, "prop_punt_box" ); pEnt; pEnt = gEntList.FindEntityByClassname( pEnt, "prop_punt_box" ) )
			{
				if ( IsCubeCrushed( pEnt ) )
					UTIL_Remove( pEnt );
			}

			m_hLightPrev = m_hLight;
			if ( m_hLight )
			{
				UTIL_Remove( m_hLight );
				m_hLight = NULL;
			}
			EmitSound( "Punt.Door1StopClose" );
		}
		else
		{
			m_OnFullyOpen.FireOutput( this, this );
			m_bShouldClose = true;
			m_fShouldCloseTimer = 0.0f;
		}
		m_bIsAnimating = false;
	}

	if ( !m_bEditorDropper && m_bIsOpen && !m_bShouldClose && m_pSpawnedEntity )
		PushSpawnedEntity( m_pSpawnedEntity );

	if ( m_bShouldClose )
	{
		if ( m_pSpawnedEntity && m_pSpawnedEntity->VPhysicsGetObject() )
			m_pSpawnedEntity->VPhysicsGetObject()->EnableGravity( true );

		if ( m_fShouldCloseTimer > 1.0f )
			CloseDoors();
		m_fShouldCloseTimer += BOXDROPPER_THINK;
	}

	if ( m_pSpawnedEntity && ( m_pSpawnedEntity->GetFlags() & FL_DISSOLVING ) )
		ReleaseSpawnedEntity();

	if ( m_bEditorDropper && IsClosed() && !m_bIsAnimating && !m_bIsLocked && !m_pSpawnedEntity
		&& ( !m_bDisableAutoDrop || ( m_bEditorHasSpawned && !m_bDisableAutoRespawn ) ) )
	{
		m_bDisableAutoDrop = true;
		m_bEditorHasSpawned = false;
		variant_t value;
		AcceptInput( "SpawnSelected", this, this, value, 0 );
	}

	SetThink( &CPropBoxDropper::AnimateThink );
	SetNextThink( gpGlobals->curtime + BOXDROPPER_THINK );
}

bool CPropBoxDropper::IsCubeCrushed( CBaseEntity *pCube )
{
	if ( !edict() || !pCube->edict() || !pCube->IsSolid() )
		return false;

	Vector vecEnd, vecStart;
	QAngle angDummy;
	GetAttachment( "boundEND", vecEnd, angDummy );
	WorldToEntitySpace( vecEnd, &vecEnd );
	GetAttachment( "boundSTART", vecStart, angDummy );
	WorldToEntitySpace( vecStart, &vecStart );

	Vector vecMins = vecEnd.Min( vecStart );
	Vector vecMaxs = vecEnd.Max( vecStart );

	QAngle angCube = CollisionProp()->GetCollisionAngles();
	angCube.z = 0.0f;

	bool bCrushed = IsOBBIntersectingOBB( CollisionProp()->GetCollisionOrigin(), CollisionProp()->GetCollisionAngles(), vecMins, vecMaxs,
		pCube->CollisionProp()->GetCollisionOrigin(), angCube, pCube->CollisionProp()->OBBMins(), pCube->CollisionProp()->OBBMaxs(), 0.0f );

	if ( developer.GetInt() )
	{
		NDebugOverlay::BoxAngles( CollisionProp()->GetCollisionOrigin(), vecMins, vecMaxs, CollisionProp()->GetCollisionAngles(), 255, 0, 255, 10, 3.0f );
		NDebugOverlay::BoxAngles( pCube->CollisionProp()->GetCollisionOrigin(), pCube->CollisionProp()->OBBMins(), pCube->CollisionProp()->OBBMaxs(),
			pCube->CollisionProp()->GetCollisionAngles(), bCrushed ? 0 : 255, bCrushed ? 255 : 0, 0, 100, 3.0f );
	}
	return bCrushed;
}

Vector CPropBoxDropper::LaunchDirection()
{
	Vector direction;
	if ( m_bEditorDropper && m_bEditorFrontFacing )
		GetVectors( &direction, NULL, NULL );
	else
		GetVectors( NULL, &direction, NULL );
	return direction;
}

Vector CPropBoxDropper::SpawnPosition()
{
	return GetAbsOrigin() + LaunchDirection() * punt_boxdropper_offset.GetFloat();
}

void CPropBoxDropper::PushSpawnedEntity( CBaseEntity *pEntity )
{
	IPhysicsObject *pPhys = pEntity->VPhysicsGetObject();
	if ( !pPhys )
		return;
	const float flForce = punt_boxdropper_force.GetFloat();
	Vector vecForce = LaunchDirection() * ( m_bEditorDropper ? flForce : -flForce );
	pPhys->ApplyForceCenter( vecForce );
}

void CPropBoxDropper::CreateLight()
{
	if ( m_hLightPrev )
		return;
	Vector vecPos = SpawnPosition();
	m_hLight = CBaseEntity::Create( "env_projectedtexture", vecPos + Vector( 0, 0, 30.0f ), GetAbsAngles(), this );
}

void CPropBoxDropper::ReleaseSpawnedEntity()
{
	CBaseEntity *pEntity = m_pSpawnedEntity.Get();
	m_pSpawnedEntity = NULL;
	m_pBaseAnim = NULL;
	m_pPUNTBox = NULL;
	m_hLastSpawned = NULL;
	if ( pEntity && ( pEntity->GetFlags() & FL_DISSOLVING ) &&
		( FClassnameIs( pEntity, "prop_punt_box" ) || FClassnameIs( pEntity, "prop_box_bomb" ) ) )
		m_OnCubeDissolved.FireOutput( pEntity, this );
}

void CPropBoxDropper::DispenseEntity( const char *pszClassname )
{
	if ( IsOpen() || m_bIsLocked )
		return;

	m_hLightPrev = m_hLight;
	if ( !m_hLightPrev )
		CreateLight();

	OpenDoors();

	CBaseEntity *pPrev = m_pBaseAnim;
	if ( pPrev && !pPrev->IsMarkedForDeletion() )
	{
		CBaseAnimating *pAnim = dynamic_cast<CBaseAnimating *>( pPrev );
		if ( pAnim )
			pAnim->Dissolve( NULL, gpGlobals->curtime, false, 0 );
		else
			UTIL_Remove( pPrev );
		ReleaseSpawnedEntity();
	}

	if ( !pszClassname || !pszClassname[0] )
		return;

	Vector vecPos = SpawnPosition();
	if ( developer.GetInt() )
		NDebugOverlay::BoxAngles( vecPos, Vector( -4, -4, -4 ), Vector( 4, 4, 4 ), GetAbsAngles(), 0, 0, 255, 255, 2.0f );

	CBaseEntity *pEntity = CBaseEntity::Create( pszClassname, vecPos, GetAbsAngles() );
	m_pSpawnedEntity = pEntity;
	m_pBaseAnim = pEntity;
	m_pPUNTBox = dynamic_cast<CPuntBox *>( pEntity );
	m_hLastSpawned = NULL;
	if ( !pEntity )
		return;

	if ( m_szSpawnedEntityName != NULL_STRING && STRING( m_szSpawnedEntityName )[0] )
		pEntity->SetName( m_szSpawnedEntityName );

	PushSpawnedEntity( pEntity );
	if ( pEntity->VPhysicsGetObject() )
		pEntity->VPhysicsGetObject()->EnableGravity( false );
	pEntity->SetOwnerEntity( this );
	m_OnSpawn.FireOutput( pEntity, this );
}

void CPropBoxDropper::InputSpawnSelected( inputdata_t &inputdata )
{
	if ( !m_hLightPrev )
		CreateLight();
	else
	{
		variant_t emptyVariant;
		m_hLightPrev->AcceptInput( "TurnOn", this, this, emptyVariant, 0 );
	}

	CPuntBox *pOldCube = dynamic_cast<CPuntBox *>( m_pPUNTBox.Get() );
	CBaseEntity *pOldLast = m_hLastSpawned;

	if ( m_pSpawnedEntity && pOldCube && pOldCube->GetBoxType() == PUNTBOX_TYPE_FLIP )
		pOldCube->ReleaseFlipGravity();

	if ( IsOpen() || m_bIsLocked )
		return;

	OpenDoors();

	if ( m_pSpawnedEntity )
	{
		if ( m_pSpawnedEntity->VPhysicsGetObject() )
		{
			if ( pOldCube )
				pOldCube->InputDissolve( inputdata );
			else if ( pOldLast )
				pOldLast->AcceptInput( "Dissolve", inputdata.pActivator, this, inputdata.value, 0 );
			else if ( CBaseAnimating *pAnim = dynamic_cast<CBaseAnimating *>( m_pBaseAnim.Get() ) )
				pAnim->Dissolve( NULL, gpGlobals->curtime, false, 0 );
		}
		ReleaseSpawnedEntity();
	}

	Vector vecPos = SpawnPosition();
	if ( developer.GetInt() )
		NDebugOverlay::BoxAngles( vecPos, Vector( -4, -4, -4 ), Vector( 4, 4, 4 ), GetAbsAngles(), 0, 0, 255, 255, 2.0f );

	CBaseEntity *pEntity = NULL;
	if ( !punt_boxdropper_lady.GetBool() )
	{
		const char *pszClassName = m_intBoxType == PUNTBOX_TYPE_BOMB ? "prop_box_bomb" : "prop_punt_box";
		pEntity = CBaseEntity::Create( pszClassName, vecPos, GetAbsAngles(), this );
	}
	else
	{
		pEntity = CBaseEntity::CreateNoSpawn( "prop_ragdoll", vecPos, GetAbsAngles() );
		if ( pEntity )
		{
			PrecacheModel( BOXDROPPER_LADY_MODEL );
			pEntity->SetModelName( AllocPooledString( BOXDROPPER_LADY_MODEL ) );
			DispatchSpawn( pEntity );
		}
	}

	m_pSpawnedEntity = pEntity;
	m_pBaseAnim = pEntity;
	m_pPUNTBox = pEntity;
	m_hLastSpawned = pEntity;
	if ( !pEntity )
		return;
	m_bEditorHasSpawned = m_bEditorDropper;

	if ( m_szSpawnedEntityName != NULL_STRING && STRING( m_szSpawnedEntityName )[0] )
		pEntity->SetName( m_szSpawnedEntityName );

	CPuntBox *pCube = dynamic_cast<CPuntBox *>( pEntity );
	if ( pCube )
	{
		switch ( m_intBoxType )
		{
		case 0:
			pCube->MakeCubeNormal();
			break;
		case 1:
			pCube->MakeCubeFlip();
			break;
		case 2:
			pCube->MakeCubePause();
			break;
		case 4:
			pCube->MakeCubeVapor();
			break;
		case 5:
			pCube->MakeCubeInversion();
			break;
		default:
			DevMsg( "ERROR!! Invalid Cube Type Specified. Proper input is as follows:\n" );
			DevMsg( " 0 (normal)\n" );
			DevMsg( " 1 (flip)\n" );
			DevMsg( " 2 (pause)\n" );
			DevMsg( " 3 (bomb)\n" );
			DevMsg( " 4 (vapor)\n" );
			DevMsg( " 5 (inversion)\n" );
			DevMsg( "Please input the value as a number, corresponding to the table above.\n" );
			pCube->MakeCubeNormal();
			break;
		}
	}

	PushSpawnedEntity( pEntity );
	if ( pEntity->VPhysicsGetObject() )
		pEntity->VPhysicsGetObject()->EnableGravity( false );
	m_OnSpawn.FireOutput( pEntity, this );
}

void CPropBoxDropper::InputDispenseEntity( inputdata_t &inputdata )
{
	DispenseEntity( inputdata.value.String() );
}

void CPropBoxDropper::InputDissolveSpawnedEntity( inputdata_t &inputdata )
{
	if ( m_pBaseAnim && m_pSpawnedEntity && !m_pSpawnedEntity->IsMarkedForDeletion() )
	{
		CPuntBox *pCube = dynamic_cast<CPuntBox *>( m_pPUNTBox.Get() );
		if ( pCube )
		{
			if ( pCube->GetBoxType() == PUNTBOX_TYPE_FLIP )
				pCube->ReleaseFlipGravity();
			pCube->DissolveCube();
		}
		else if ( CBaseAnimating *pAnim = dynamic_cast<CBaseAnimating *>( m_pBaseAnim.Get() ) )
		{
			pAnim->Dissolve( NULL, gpGlobals->curtime, false, 0 );
		}
	}
	ReleaseSpawnedEntity();
}

void CPropBoxDropper::InputKillSpawnedEntity( inputdata_t &inputdata )
{
	CPuntBox *pCube = dynamic_cast<CPuntBox *>( m_pPUNTBox.Get() );
	if ( pCube )
	{
		if ( pCube->GetBoxType() == PUNTBOX_TYPE_FLIP )
		{
			pCube->ReleaseFlipGravity();
			PuntGravity_SetFlipped( false );
			if ( physenv )
				physenv->SetGravity( Vector( 0, 0, -600.0f ) );
		}
		else if ( pCube->GetBoxType() == PUNTBOX_TYPE_INVERSION )
		{
			PuntInversion_SetActive( false );
		}
		pCube->KillCube();
	}
	ReleaseSpawnedEntity();
}

void CPropBoxDropper::InputSetCubeType( inputdata_t &inputdata )
{
	m_intBoxType = atoi( inputdata.value.String() );
}
