#include "cbase.h"
#include "baseanimating.h"
#include "physics_bone_follower.h"
#include "punt_collisiongroups.h"
#include "physics.h"
#include "tier0/memdbgon.h"

class CPropPuntGrate : public CBaseAnimating
{
public:
	DECLARE_CLASS( CPropPuntGrate, CBaseAnimating );
	DECLARE_DATADESC();
	void Precache() override
	{
		PrecacheModel( ModelName() );
		PrecacheScriptSound( "Punt.BulkheadMoving" );
		PrecacheScriptSound( "Punt.BulkheadStop" );
		BaseClass::Precache();
	}
	void Spawn() override
	{
		Precache();
		BaseClass::Spawn();
		SetModel( ModelName() );
		SetSolid( SOLID_VPHYSICS );
		SetMoveType( MOVETYPE_NONE );
		SetCollisionGroup( PUNT_COLLISION_GROUP_GRATE );
		CreateVPhysics();
		FindSequences();
		ResetSequence( m_nSequenceCloseIdle );
		m_bSequenceFinished = false;
		SetPlaybackRate( 0.0f );
		AddEffects( EF_MARKED_FOR_FAST_REFLECTION );
		SetFadeDistance( -1.0f, 0.0f );
		SetGlobalFadeScale( 0.0f );
	}
	void Activate() override
	{
		BaseClass::Activate();
		SetThink( &CPropPuntGrate::AnimateThink );
		SetNextThink( gpGlobals->curtime + 0.1f );
	}
	void UpdateOnRemove() override
	{
		m_BoneFollowerManager.DestroyBoneFollowers();
		BaseClass::UpdateOnRemove();
	}
	bool CreateVPhysics() override
	{
		if ( !m_BoneFollowerManager.GetNumBoneFollowers() )
		{
			KeyValues *pModelKV = modelinfo->GetModelKeyValues( GetModel() );
			KeyValues *pFollowers = pModelKV ? pModelKV->FindKey( "bone_followers" ) : NULL;
			if ( pFollowers )
			{
				for ( KeyValues *pBone = pFollowers->GetFirstSubKey(); pBone; pBone = pBone->GetNextKey() )
					m_BoneFollowerManager.AddBoneFollower( this, pBone->GetString() );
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
		if ( IsSolidFlagSet( FSOLID_NOT_SOLID ) )
		{
			for ( int i = 0; i < m_BoneFollowerManager.GetNumBoneFollowers(); ++i )
			{
				CBaseEntity *pFollower = m_BoneFollowerManager.GetBoneFollower( i )->hFollower;
				if ( pFollower ) pFollower->AddSolidFlags( FSOLID_NOT_SOLID );
			}
		}
		AddSolidFlags( FSOLID_NOT_SOLID | FSOLID_CUSTOMRAYTEST | FSOLID_CUSTOMBOXTEST );
		return true;
	}
	void InputOpen( inputdata_t &data )
	{
		if ( m_bIsOpen || m_bIsLocked ) return;
		FindSequences();
		ResetSequence( m_nSequenceOpen );
		m_bSequenceFinished = false;
		SetPlaybackRate( 1.0f );
		m_bIsOpen = true;
		m_bIsAnimating = true;
		m_OnOpen.FireOutput( this, this );
		EmitSound( "Punt.BulkheadMoving" );
	}
	void InputClose( inputdata_t &data )
	{
		if ( !m_bIsOpen || m_bIsLocked ) return;
		FindSequences();
		ResetSequence( m_nSequenceClose );
		m_bSequenceFinished = false;
		SetPlaybackRate( 1.0f );
		m_bIsOpen = false;
		m_bIsAnimating = true;
		m_OnClose.FireOutput( this, this );
		EmitSound( "Punt.BulkheadMoving" );
	}
	void AnimateThink()
	{
		StudioFrameAdvance();
		DispatchAnimEvents( this );
		m_BoneFollowerManager.UpdateBoneFollowers( this );
		if ( m_bIsAnimating && m_bSequenceFinished )
		{
			FindSequences();
			ResetSequence( m_bIsOpen ? m_nSequenceOpenIdle : m_nSequenceCloseIdle );
			if ( m_bIsOpen ) m_OnFullyOpen.FireOutput( this, this );
			else m_OnFullyClosed.FireOutput( this, this );
			m_bSequenceFinished = false;
			SetPlaybackRate( 1.0f );
			EmitSound( "Punt.BulkheadStop" );
			m_bIsAnimating = false;
		}
		SetNextThink( gpGlobals->curtime + 0.1f );
	}
private:
	const char *ModelName() const { return m_ModelName == NULL_STRING ? "models/props_gameplay/grate-128.mdl" : STRING( m_ModelName ); }
	void FindSequences()
	{
		m_nSequenceOpen = LookupSequence( "open" );
		m_nSequenceClose = LookupSequence( "close" );
		m_nSequenceOpenIdle = LookupSequence( "openidle" );
		m_nSequenceCloseIdle = LookupSequence( "closeidle" );
	}
	string_t m_ModelName;
	int m_nSequenceOpen, m_nSequenceClose, m_nSequenceOpenIdle, m_nSequenceCloseIdle;
	bool m_bIsOpen, m_bIsAnimating, m_bIsLocked;
	CBoneFollowerManager m_BoneFollowerManager;
	COutputEvent m_OnOpen, m_OnClose, m_OnFullyOpen, m_OnFullyClosed;
};
LINK_ENTITY_TO_CLASS( prop_punt_grate, CPropPuntGrate );
BEGIN_DATADESC( CPropPuntGrate )
	DEFINE_KEYFIELD( m_ModelName, FIELD_MODELNAME, "model" ),
	DEFINE_FIELD( m_nSequenceOpen, FIELD_INTEGER ),
	DEFINE_FIELD( m_nSequenceClose, FIELD_INTEGER ),
	DEFINE_FIELD( m_nSequenceOpenIdle, FIELD_INTEGER ),
	DEFINE_FIELD( m_nSequenceCloseIdle, FIELD_INTEGER ),
	DEFINE_FIELD( m_bIsOpen, FIELD_BOOLEAN ),
	DEFINE_FIELD( m_bIsAnimating, FIELD_BOOLEAN ),
	DEFINE_FIELD( m_bIsLocked, FIELD_BOOLEAN ),
	DEFINE_EMBEDDED( m_BoneFollowerManager ),
	DEFINE_THINKFUNC( AnimateThink ),
	DEFINE_INPUTFUNC( FIELD_VOID, "Open", InputOpen ),
	DEFINE_INPUTFUNC( FIELD_VOID, "Close", InputClose ),
	DEFINE_OUTPUT( m_OnOpen, "OnOpen" ),
	DEFINE_OUTPUT( m_OnClose, "OnClose" ),
	DEFINE_OUTPUT( m_OnFullyOpen, "OnFullyOpen" ),
	DEFINE_OUTPUT( m_OnFullyClosed, "OnFullyClosed" ),
END_DATADESC()
