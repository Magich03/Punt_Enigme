//========= Copyright © 1996-2009, Valve Corporation, All rights reserved. ============//
//
//=============================================================================//
#include "cbase.h"
#include "particles_new.h"
#include "portalsimulation.h"
#include "c_portal_beam_helper.h"
#ifdef PUNT
#include "punt/punt_collisiongroups.h"
#include "debugoverlay_shared.h"
#endif

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

// max number of split beams per portal laser
#define MAX_PORTAL_LASER_SPLIT 10

const char* LASER_SPARK_EFFECT_NAME = "discouragement_beam_sparks";

#ifdef PUNT
#define PORTAL_LASER_COLLISION_GROUP PUNT_COLLISION_GROUP_LASER
#define PORTAL_LASER_TRACE_MASK ( CONTENTS_SOLID | CONTENTS_MOVEABLE | CONTENTS_MONSTER )

static const char LASER_HIT_WALL_EFFECT[] = "laser_hit_wall";
static const char LASER_HIT_CATCHER_EFFECT[] = "laser_hit_catcher";
static const char LASER_CATCHER_MODEL_NAME[] = "models/props_gameplay/laser_catcher.mdl";

static ConVar cl_debug_laser( "cl_debug_laser", "0", FCVAR_CHEAT );
static ConVar cl_laser_addnoise( "cl_laser_addnoise", "0", FCVAR_ARCHIVE );
static ConVar cl_laser_noise_intensity( "cl_laser_noise_intensity", "0.5", FCVAR_ARCHIVE );
#else
#define PORTAL_LASER_COLLISION_GROUP COLLISION_GROUP_NONE
#define PORTAL_LASER_TRACE_MASK ( MASK_SHOT & ~( CONTENTS_WINDOW | CONTENTS_GRATE ) )
#endif

class C_PortalLaser : public C_BaseAnimating
{
	DECLARE_CLASS( C_PortalLaser, C_BaseAnimating );
	DECLARE_CLIENTCLASS();

public:
	C_PortalLaser();
	
	virtual void Precache( void );
	virtual void Spawn( void );
	virtual void UpdateOnRemove( void );

	virtual void OnDataChanged( DataUpdateType_t updateType );

	virtual void ClientThink();

private:
	void CreateSparkEffect();
	void UpdateSparkEffect( const Vector& vSparkPosition, const Vector& vSparkNormal );
#ifdef PUNT
	void StopHitEffect();
	void UpdateHitEffect( const trace_t &tr, const Vector &vDir );

	CUtlReference<CNewParticleEffect> m_pHitEffect;
	EHANDLE m_hHitEntity;
	bool m_bHitEffectValid;
#endif

	// laser beam
	C_PortalBeamHelper m_beamHelper;

	EHANDLE m_hReflector;

	CUtlReference<CNewParticleEffect> m_pSparkEffect;

	Vector m_vStartPoint;
	Vector m_vEndPoint;

	bool m_bLaserOn;
	bool m_bIsLethal;
	bool m_bIsAutoAiming;
	bool m_bShouldSpark;
	bool m_bUseParentDir;
	QAngle m_angParentAngles;
};


IMPLEMENT_CLIENTCLASS_DT( C_PortalLaser, DT_PortalLaser, CPortalLaser )
	RecvPropEHandle( RECVINFO( m_hReflector ) ),
	RecvPropVector( RECVINFO( m_vStartPoint ) ),
	RecvPropVector( RECVINFO( m_vEndPoint ) ),
	RecvPropBool( RECVINFO( m_bLaserOn ) ),
	RecvPropBool( RECVINFO( m_bIsLethal ) ),
	RecvPropBool( RECVINFO( m_bIsAutoAiming ) ),
	RecvPropBool( RECVINFO( m_bShouldSpark ) ),
	RecvPropBool( RECVINFO( m_bUseParentDir ) ),
	RecvPropQAngles( RECVINFO( m_angParentAngles ) ),
END_RECV_TABLE()

LINK_ENTITY_TO_CLASS( env_portal_laser, C_PortalLaser );


C_PortalLaser::C_PortalLaser()
			: m_pSparkEffect( NULL ),
			  m_hReflector( NULL ),
			  m_bLaserOn( false ),
			  m_bShouldSpark( false ),
			  m_vStartPoint( vec3_origin ),
			  m_vEndPoint( vec3_origin )
{
#ifdef PUNT
	m_pHitEffect = NULL;
	m_bHitEffectValid = false;
#endif
}


void C_PortalLaser::Precache( void )
{
	PrecacheParticleSystem( LASER_SPARK_EFFECT_NAME );
#ifdef PUNT
	PrecacheParticleSystem( LASER_HIT_WALL_EFFECT );
	PrecacheParticleSystem( LASER_HIT_CATCHER_EFFECT );
#endif

	BaseClass::Precache();
}


void C_PortalLaser::Spawn( void )
{
	Precache();

	// init beam helper
	CBeam* pBeamTemplate = NULL;
#ifdef PUNT
	pBeamTemplate = CBeam::BeamCreate( "sprites/purplelaser1.vmt", 8.f );
	pBeamTemplate->SetBrightness( 255 );
	if ( cl_laser_addnoise.GetBool() )
		pBeamTemplate->SetNoise( cl_laser_noise_intensity.GetFloat() );
#else
	if ( m_bIsLethal )
	{
		pBeamTemplate = CBeam::BeamCreate( "sprites/laserbeam.vmt", 2.f );
		pBeamTemplate->SetColor( 100, 255, 100 );
	}
	else
	{
		pBeamTemplate = CBeam::BeamCreate( "sprites/purplelaser1.vmt", 32.f );
	}
#endif
	m_beamHelper.Init( pBeamTemplate );

	BaseClass::Spawn();

}


void C_PortalLaser::UpdateOnRemove( void )
{
	if ( m_pSparkEffect )
	{
		ParticleProp()->StopEmission( m_pSparkEffect );
		m_pSparkEffect = NULL;
	}
#ifdef PUNT
	StopHitEffect();
#endif

	BaseClass::UpdateOnRemove();
}


CEG_NOINLINE void C_PortalLaser::OnDataChanged( DataUpdateType_t updateType )
{
	if( m_bShouldSpark )
	{
		if( !m_pSparkEffect.IsValid() )
			CreateSparkEffect();
	}
	else
	{
		if ( m_pSparkEffect.IsValid() )
		{
			ParticleProp()->StopEmission( m_pSparkEffect );
			m_pSparkEffect = NULL;
		}
	}

	if ( m_bLaserOn )
	{
		m_beamHelper.TurnOn();
		SetNextClientThink( CLIENT_THINK_ALWAYS );
	}
	else
	{
		// FIXME: This test appears to be dragging down performance when CEG is enabled. For the moment we're removing it
		// CEG_PROTECT_MEMBER_FUNCTION( C_PortalLaser_OnDataChanged );

		m_beamHelper.TurnOff();
#ifdef PUNT
		StopHitEffect();
#endif

		SetNextClientThink( CLIENT_THINK_NEVER );
	}

	BaseClass::OnDataChanged( updateType );
}


void C_PortalLaser::CreateSparkEffect()
{
	m_pSparkEffect = ParticleProp()->Create( LASER_SPARK_EFFECT_NAME, PATTACH_CUSTOMORIGIN );
}


void C_PortalLaser::UpdateSparkEffect( const Vector& vSparkPosition, const Vector& vSparkNormal )
{
	if( m_pSparkEffect.IsValid() )
	{
		//Set the position of the particles
		m_pSparkEffect->SetControlPoint( 0, vSparkPosition );

		//Set the orientation of the particles
		Vector vecRight, vecUp;
		VectorVectors( vSparkNormal, vecRight, vecUp );

		RANDOM_CEG_TEST_SECRET()

		m_pSparkEffect->SetControlPointOrientation( 0, vSparkNormal, vecRight, vecUp );
	}
}

#ifdef PUNT
void C_PortalLaser::StopHitEffect()
{
	if ( m_pHitEffect.IsValid() )
		ParticleProp()->StopEmission( m_pHitEffect );
	m_pHitEffect = NULL;
	m_hHitEntity = NULL;
	m_bHitEffectValid = false;
}

void C_PortalLaser::UpdateHitEffect( const trace_t &tr, const Vector &vDir )
{
	C_BaseEntity *pHit = tr.m_pEnt;
	if ( !m_bHitEffectValid || pHit != m_hHitEntity.Get() || !m_pHitEffect.IsValid() )
	{
		if ( m_pHitEffect.IsValid() )
			ParticleProp()->StopEmission( m_pHitEffect );
		const char *pszModel = pHit ? modelinfo->GetModelName( pHit->GetModel() ) : NULL;
		const bool bCatcher = pszModel && !V_stricmp( pszModel, LASER_CATCHER_MODEL_NAME );
		m_pHitEffect = ParticleProp()->Create( bCatcher ? LASER_HIT_CATCHER_EFFECT : LASER_HIT_WALL_EFFECT, PATTACH_CUSTOMORIGIN );
		m_hHitEntity = pHit;
		m_bHitEffectValid = true;
	}
	if ( !m_pHitEffect.IsValid() )
		return;

	Vector vecRight, vecUp;
	VectorVectors( vDir, vecRight, vecUp );
	m_pHitEffect->SetControlPoint( 0, tr.endpos );
	m_pHitEffect->SetControlPointOrientation( 0, vDir, vecRight, vecUp );
}
#endif


void C_PortalLaser::ClientThink()
{
	CBaseEntity *pReflector = m_hReflector.Get();

	unsigned int fMask = PORTAL_LASER_TRACE_MASK;

#ifdef PUNT
	CTraceFilterSimpleClassnameList traceFilter( pReflector ? pReflector : this, PORTAL_LASER_COLLISION_GROUP );
#else
	CTraceFilterSimpleClassnameList traceFilter( pReflector, PORTAL_LASER_COLLISION_GROUP );
#endif
	traceFilter.AddClassnameToIgnore( "projected_wall_entity" );
#ifndef PUNT
	traceFilter.AddClassnameToIgnore( "player" );
#endif
	traceFilter.AddClassnameToIgnore( "point_laser_target" );

	trace_t tr;
	if ( pReflector )
	{
		Vector vDir;

		if ( m_bUseParentDir )
		{
			AngleVectors( m_angParentAngles, &vDir );
		}
		else
		{
			AngleVectors( pReflector->GetAbsAngles(), &vDir );
		}

		Vector vStart = pReflector->WorldSpaceCenter() + ( vDir * 22.0f );

		//Detect and handle the case where our attachment is behind a portal
		{
			CPortalSimulator *pSimulator = CPortalSimulator::GetSimulatorThatOwnsEntity( pReflector );
			if( pSimulator && pSimulator->EntityIsInPortalHole( pReflector ) )
			{
				if( (pSimulator->GetInternalData().Placement.PortalPlane.DistTo( vStart ) < 0.0f) && 
					(pSimulator->GetInternalData().Placement.PortalPlane.DistTo( pReflector->WorldSpaceCenter() ) > 0.0f) )
				{
					vStart = pSimulator->GetInternalData().Placement.matThisToLinked * vStart;
					vDir = pSimulator->GetInternalData().Placement.matThisToLinked.ApplyRotation( vDir );
				}
			}
		}

		if ( m_bIsAutoAiming )
		{
			vDir = ( m_vEndPoint - vStart ).Normalized();
		}
		else
		{
			UTIL_Portal_Laser_Prevent_Tilting( vDir );
		}

		m_beamHelper.UpdatePointDirection( vStart, vDir, fMask, &traceFilter, &tr );
	}
	else
	{
		m_beamHelper.UpdatePoints( m_vStartPoint, m_vEndPoint, fMask, &traceFilter, &tr );
	}

#ifdef PUNT
	if ( cl_debug_laser.GetBool() )
		NDebugOverlay::Line( m_vStartPoint, m_vEndPoint, 0, 255, 0, true, 0.1f );
	UpdateHitEffect( tr, ( m_vEndPoint - m_vStartPoint ).Normalized() );
#endif

	if ( m_bShouldSpark )
	{
		UpdateSparkEffect( tr.endpos, tr.plane.normal );
	}

	SetNextClientThink( CLIENT_THINK_ALWAYS );
}
