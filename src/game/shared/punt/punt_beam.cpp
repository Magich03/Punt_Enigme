#include "cbase.h"
#ifdef CLIENT_DLL
#include "particle_property.h"
#include "particles_new.h"
#endif

#include "tier0/memdbgon.h"

#ifdef CLIENT_DLL
#define CPuntBeam C_PuntBeam
#endif

#define PUNT_BEAM_ATTACHMENT_LEN 64

class CPuntBeam : public CBaseEntity
{
public:
	DECLARE_CLASS( CPuntBeam, CBaseEntity );
	DECLARE_NETWORKCLASS();

#ifdef CLIENT_DLL
	virtual void OnDataChanged( DataUpdateType_t updateType )
	{
		BaseClass::OnDataChanged( updateType );
		if ( updateType == DATA_UPDATE_CREATED )
			SetNextClientThink( CLIENT_THINK_ALWAYS );
	}

	virtual void ClientThink()
	{
		C_BaseEntity *pEntity = ClientEntityList().GetBaseEntity( m_nAttachEntity );
		// The shooter's view model is not sent to the co-op partner; start the beam at the world model instead.
		if ( !pEntity || pEntity->IsDormant() )
		{
			C_BaseEntity *pWeapon = GetOwnerEntity();
			if ( pWeapon && pWeapon->GetBaseAnimating() && pWeapon->GetBaseAnimating()->LookupAttachment( m_szAttachment ) > 0 )
				pEntity = pWeapon;
			else
				pEntity = NULL;
		}
		if ( pEntity )
		{
			CNewParticleEffect *pEffect = pEntity->ParticleProp()->Create( "puntgun_fire", PATTACH_POINT_FOLLOW, m_szAttachment );
			if ( pEffect )
				pEffect->SetControlPoint( 1, m_vecEndPos );
		}
		SetNextClientThink( CLIENT_THINK_NEVER );
	}
#else
	DECLARE_DATADESC();

	virtual void Precache()
	{
		PrecacheParticleSystem( "puntgun_fire" );
	}

	virtual void Spawn()
	{
		Precache();
		BaseClass::Spawn();
		SetThink( &CBaseEntity::SUB_Remove );
		SetNextThink( gpGlobals->curtime + 6.0f );
	}

	virtual int UpdateTransmitState()
	{
		return SetTransmitState( FL_EDICT_ALWAYS );
	}

	void SetAttachment( int nEntity, const char *pszAttachment )
	{
		m_nAttachEntity = nEntity;
		Q_strncpy( m_szAttachment.GetForModify(), pszAttachment, PUNT_BEAM_ATTACHMENT_LEN );
	}

	void SetEndPos( const Vector &vecEnd )
	{
		m_vecEndPos = vecEnd;
	}
#endif

	CNetworkVar( int, m_nAttachEntity );
	CNetworkString( m_szAttachment, PUNT_BEAM_ATTACHMENT_LEN );
	CNetworkVector( m_vecEndPos );
};

IMPLEMENT_NETWORKCLASS_ALIASED( PuntBeam, DT_PuntBeam )

BEGIN_NETWORK_TABLE( CPuntBeam, DT_PuntBeam )
#ifdef CLIENT_DLL
	RecvPropInt( RECVINFO( m_nAttachEntity ) ),
	RecvPropString( RECVINFO( m_szAttachment ) ),
	RecvPropVector( RECVINFO( m_vecEndPos ) ),
#else
	SendPropInt( SENDINFO( m_nAttachEntity ), MAX_EDICT_BITS + 1 ),
	SendPropString( SENDINFO( m_szAttachment ) ),
	SendPropVector( SENDINFO( m_vecEndPos ), -1, SPROP_COORD ),
#endif
END_NETWORK_TABLE()

#ifdef CLIENT_DLL
LINK_ENTITY_TO_CLASS( punt_beam, C_PuntBeam );
#else
LINK_ENTITY_TO_CLASS( punt_beam, CPuntBeam );
#endif

#ifndef CLIENT_DLL
BEGIN_DATADESC( CPuntBeam )
	DEFINE_FIELD( m_nAttachEntity, FIELD_INTEGER ),
	DEFINE_AUTO_ARRAY( m_szAttachment, FIELD_CHARACTER ),
	DEFINE_FIELD( m_vecEndPos, FIELD_POSITION_VECTOR ),
END_DATADESC()

void PuntBeam_Setup( CBaseEntity *pBeam, int nAttachEntity, const char *pszAttachment, const Vector &vecEnd )
{
	CPuntBeam *pPuntBeam = dynamic_cast< CPuntBeam * >( pBeam );
	if ( !pPuntBeam )
		return;
	pPuntBeam->SetAttachment( nAttachEntity, pszAttachment );
	pPuntBeam->SetEndPos( vecEnd );
}
#endif
