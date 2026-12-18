#include "cbase.h"
#include "baseanimating.h"
#include "player_pickup.h"
#include "punt_box.h"
#include "punt_collisiongroups.h"
#include "punt_shareddefs.h"
#include "particle_parse.h"
#include "explode.h"
#include "te_effect_dispatch.h"
#include "itempents.h"
#include "soundent.h"
#include "decals.h"
#include "physics.h"
#include "props_shared.h"

#include "tier0/memdbgon.h"

ConVar punt_bomb_cube_radius( "punt_bomb_cube_radius", "100", FCVAR_NONE, "prop_box_bomb" );
ConVar punt_bomb_cube_magnitude( "punt_bomb_cube_magnitude", "400", FCVAR_NONE, "prop_box_bomb" );
ConVar punt_bomb_cube_force( "punt_bomb_cube_force", "90000", FCVAR_NONE, "prop_box_bomb" );
ConVar punt_bomb_cube_explode_others( "punt_bomb_cube_explode_others", "0", FCVAR_NONE, "prop_box_bomb" );
ConVar punt_bomb_cube_explode_on_impact( "punt_bomb_cube_explode_on_impact", "1", FCVAR_NONE, "prop_box_bomb" );
ConVar punt_bomb_cube_impact_minimum( "punt_bomb_cube_impact_minimum", "550", FCVAR_NONE, "prop_box_bomb" );

extern ConVar r_visualizetraces;

class CPUNTBaseCube : public CBaseAnimating, public CDefaultPlayerPickupVPhysics
{
public:
	DECLARE_CLASS( CPUNTBaseCube, CBaseAnimating );
	DECLARE_DATADESC();

	CPUNTBaseCube();

	virtual void Spawn();
	virtual void Precache();
	virtual bool CreateVPhysics();
	virtual void Use( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value );
	virtual void OnPuntActivate();
	virtual bool Dissolve( const char *pMaterialName, float flStartTime, bool bNPCOnly, int nDissolveType, Vector vDissolverOrigin, int iMagnitude );

	virtual bool IsActive() const { return m_bActive; }
	virtual bool IsBroken() const { return m_bBroken; }
	virtual void EnablePunt() { SetPuntState( PUNTSTATE_ACTIVATION ); }
	virtual void DisablePunt() { SetPuntState( PUNTSTATE_NOPUNT ); }
	virtual void Break();
	virtual void Fix();
	virtual void Toggle( CBaseEntity *pActivator );
	virtual void Activate( CBaseEntity *pActivator );
	virtual void Deactivate( CBaseEntity *pActivator );
	virtual void Fizzle();
	virtual bool DissolveCube( const char *pMaterialName, float flStartTime, bool bNPCOnly, int nDissolveType, Vector vDissolverOrigin, int iMagnitude );

	void InputDissolve( inputdata_t &inputdata ) { if ( !m_bBroken ) Fizzle(); }
	void InputEnablePunt( inputdata_t &inputdata ) { EnablePunt(); }
	void InputDisablePunt( inputdata_t &inputdata ) { DisablePunt(); }
	void InputActivateCube( inputdata_t &inputdata ) { if ( !m_bBroken ) Activate( inputdata.pActivator ); }
	void InputDeactivateCube( inputdata_t &inputdata ) { if ( !m_bBroken ) Deactivate( inputdata.pActivator ); }
	void InputBreakCube( inputdata_t &inputdata ) { Break(); }
	void InputFixCube( inputdata_t &inputdata ) { Fix(); }

protected:
	int			m_nActiveSkin;
	int			m_nInactiveSkin;
	bool		m_bBroken;
	bool		m_bActive;

	COutputEvent	m_OnDissolve;
	COutputEvent	m_OnActivate;
	COutputEvent	m_OnDeactivate;
};

BEGIN_DATADESC( CPUNTBaseCube )
	DEFINE_FIELD( m_nActiveSkin, FIELD_INTEGER ),
	DEFINE_FIELD( m_nInactiveSkin, FIELD_INTEGER ),
	DEFINE_FIELD( m_bBroken, FIELD_BOOLEAN ),
	DEFINE_FIELD( m_bActive, FIELD_BOOLEAN ),

	DEFINE_INPUTFUNC( FIELD_VOID, "Dissolve", InputDissolve ),
	DEFINE_INPUTFUNC( FIELD_VOID, "EnablePunt", InputEnablePunt ),
	DEFINE_INPUTFUNC( FIELD_VOID, "DisablePunt", InputDisablePunt ),
	DEFINE_INPUTFUNC( FIELD_VOID, "ActivateCube", InputActivateCube ),
	DEFINE_INPUTFUNC( FIELD_VOID, "DeactivateCube", InputDeactivateCube ),
	DEFINE_INPUTFUNC( FIELD_VOID, "BreakCube", InputBreakCube ),
	DEFINE_INPUTFUNC( FIELD_VOID, "FixCube", InputFixCube ),

	DEFINE_OUTPUT( m_OnDissolve, "OnDissolve" ),
	DEFINE_OUTPUT( m_OnActivate, "OnActivate" ),
	DEFINE_OUTPUT( m_OnDeactivate, "OnDeactivate" ),
END_DATADESC()

CPUNTBaseCube::CPUNTBaseCube()
{
	m_nActiveSkin = 0;
	m_nInactiveSkin = 0;
	m_bBroken = false;
	m_bActive = false;
	m_nSkin = 1;
}

void CPUNTBaseCube::Precache()
{
	PrecacheModel( PUNT_BOX_MODEL );
	PrecacheScriptSound( "PUNT.CubeActivate" );
	PrecacheScriptSound( "PUNT.CubeDeactivate" );
	BaseClass::Precache();
}

void CPUNTBaseCube::Spawn()
{
	Precache();
	m_nSkin = m_nInactiveSkin;
	SetModel( PUNT_BOX_MODEL );
	CreateVPhysics();
	SetPuntState( PUNTSTATE_ACTIVATION );
}

bool CPUNTBaseCube::CreateVPhysics()
{
	return VPhysicsInitNormal( SOLID_VPHYSICS, 0, false ) != NULL;
}

void CPUNTBaseCube::Use( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value )
{
	if ( !m_bBroken && GetPuntState() != PUNTSTATE_NOPUNT )
		Toggle( NULL );
}

void CPUNTBaseCube::OnPuntActivate()
{
	if ( !m_bBroken )
		Toggle( NULL );
}

void CPUNTBaseCube::Toggle( CBaseEntity *pActivator )
{
	if ( m_bActive )
		Deactivate( pActivator );
	else
		Activate( pActivator );
}

void CPUNTBaseCube::Activate( CBaseEntity *pActivator )
{
	m_nSkin = m_nActiveSkin;
	m_OnActivate.FireOutput( pActivator, this );
	m_bActive = true;
	EmitSound( "PUNT.CubeActivate" );
}

void CPUNTBaseCube::Deactivate( CBaseEntity *pActivator )
{
	m_nSkin = m_nInactiveSkin;
	m_OnDeactivate.FireOutput( pActivator, this );
	m_bActive = false;
	EmitSound( "PUNT.CubeDeactivate" );
}

void CPUNTBaseCube::Break()
{
	if ( m_bActive )
		Deactivate( NULL );
	m_bBroken = true;
	m_nSkin = PUNTBOX_SKIN_CORRUPTED;
}

void CPUNTBaseCube::Fix()
{
	m_bBroken = false;
	m_nSkin = m_nInactiveSkin;
}

void CPUNTBaseCube::Fizzle()
{
	if ( !m_bBroken )
		Dissolve( NULL, gpGlobals->curtime, false, 0, vec3_origin, 0 );
}

bool CPUNTBaseCube::Dissolve( const char *pMaterialName, float flStartTime, bool bNPCOnly, int nDissolveType, Vector vDissolverOrigin, int iMagnitude )
{
	m_OnDissolve.FireOutput( this, this );
	if ( m_bBroken )
		return false;
	return DissolveCube( pMaterialName, flStartTime, bNPCOnly, nDissolveType, vDissolverOrigin, iMagnitude );
}

bool CPUNTBaseCube::DissolveCube( const char *pMaterialName, float flStartTime, bool bNPCOnly, int nDissolveType, Vector vDissolverOrigin, int iMagnitude )
{
	if ( VPhysicsGetObject() )
		VPhysicsGetObject()->EnableGravity( false );
	DisablePunt();
	Deactivate( NULL );
	m_bBroken = true;
	return BaseClass::Dissolve( pMaterialName, flStartTime, bNPCOnly, nDissolveType, vDissolverOrigin, iMagnitude );
}

class CPUNTBombCube : public CPUNTBaseCube
{
public:
	DECLARE_CLASS( CPUNTBombCube, CPUNTBaseCube );
	DECLARE_DATADESC();

	CPUNTBombCube();

	virtual void Spawn();
	virtual void Precache();
	virtual int OnTakeDamage( const CTakeDamageInfo &info );
	virtual void VPhysicsCollision( int index, gamevcollisionevent_t *pEvent );
	virtual void Fizzle();
	virtual void Activate( CBaseEntity *pActivator );

	void CleanserThink();

private:
	void Explode();

	bool		m_bExploded;
	COutputEvent	m_OnExplode;
	COutputEvent	m_OnFizzle;
	bool		m_bFizzled;
};

LINK_ENTITY_TO_CLASS( prop_box_bomb, CPUNTBombCube );

BEGIN_DATADESC( CPUNTBombCube )
	DEFINE_FIELD( m_bExploded, FIELD_BOOLEAN ),
	DEFINE_FIELD( m_bFizzled, FIELD_BOOLEAN ),
	DEFINE_OUTPUT( m_OnExplode, "OnExplode" ),
	DEFINE_OUTPUT( m_OnFizzle, "OnFizzle" ),
	DEFINE_THINKFUNC( CleanserThink ),
END_DATADESC()

CPUNTBombCube::CPUNTBombCube()
{
	m_bExploded = false;
	m_bFizzled = false;
}

void CPUNTBombCube::Precache()
{
	BaseClass::Precache();
	PrecacheParticleSystem( "punt_efx_hit-bomb" );
	PrecacheScriptSound( "PUNT.Dissolve" );
	PrecacheScriptSound( "puntexplode_1" );
}

void CPUNTBombCube::Spawn()
{
	Precache();
	m_bFizzled = false;
	m_nInactiveSkin = PUNTBOX_SKIN_BOMB;
	m_nActiveSkin = PUNTBOX_SKIN_BOMB;
	BaseClass::Spawn();
	if ( !m_bExploded && !m_bFizzled && VPhysicsGetObject() )
		VPhysicsGetObject()->ApplyForceCenter( Vector( 0, 0, -1 ) );
	SetCollisionGroup( PUNT_COLLISION_GROUP_BOMBBOX );

	RegisterThinkContext( "CleanserThink" );
	SetContextThink( &CPUNTBombCube::CleanserThink, gpGlobals->curtime + 0.1f, "CleanserThink" );
}

void CPUNTBombCube::CleanserThink()
{
	if ( m_bExploded || m_bFizzled )
		return;
	if ( VPhysicsGetObject() )
		VPhysicsGetObject()->ApplyForceCenter( Vector( 0, 0, -1 ) );
	SetNextThink( gpGlobals->curtime + 0.1f, "CleanserThink" );
}

int CPUNTBombCube::OnTakeDamage( const CTakeDamageInfo &info )
{
	if ( info.GetDamage() > 1.0f )
	{
		Activate( NULL );
		return 9999;
	}
	return 0;
}

void CPUNTBombCube::VPhysicsCollision( int index, gamevcollisionevent_t *pEvent )
{
	if ( pEvent->pObjects[index]->GetGameFlags() & FVPHYSICS_PLAYER_HELD )
		return;

	if ( punt_bomb_cube_explode_on_impact.GetInt() && pEvent->collisionSpeed > punt_bomb_cube_impact_minimum.GetFloat() )
		Activate( NULL );
}

void CPUNTBombCube::Fizzle()
{
	m_bFizzled = true;
	m_bExploded = true;
	SetCollisionGroup( COLLISION_GROUP_DISSOLVING );
	SetMoveType( MOVETYPE_VPHYSICS );
	SetSolid( SOLID_VPHYSICS );
	m_nRenderFX = kRenderFxNone;
	RemoveEffects( EF_NOSHADOW );
	m_OnFizzle.FireOutput( this, this );
	CPUNTBaseCube::Dissolve( NULL, gpGlobals->curtime, false, 0, vec3_origin, 0 );
	m_nSkin = 0;
	SetPuntState( PUNTSTATE_NOPUNT );
	if ( VPhysicsGetObject() )
		VPhysicsGetObject()->EnableGravity( false );
}

void CPUNTBombCube::Activate( CBaseEntity *pActivator )
{
	Explode();
}

void CPUNTBombCube::Explode()
{
	if ( m_bExploded || m_bFizzled )
		return;
	m_bExploded = true;

	const Vector vecOrigin = GetAbsOrigin();
	int nRadius = punt_bomb_cube_radius.GetInt();
	int nForce = punt_bomb_cube_force.GetInt();

	CTakeDamageInfo info( this, GetOwnerEntity(), (float)nForce, DMG_BLAST );
	RadiusDamage( info, vecOrigin, (float)nRadius, CLASS_NONE, NULL );
	EmitSound( "puntexplode_1" );

	trace_t tr;
	UTIL_TraceLine( vecOrigin, vecOrigin - Vector( 0, 0, 128 ), MASK_SOLID_BRUSHONLY, this, COLLISION_GROUP_NONE, &tr );

	{
		CPASFilter filter( vecOrigin );
		te->Explosion( filter, 0.0f, &vecOrigin, g_sModelIndexFireball, 2.0f, 15, TE_EXPLFLAG_NOSOUND, nRadius, nForce, NULL, 'C' );
	}

	Vector vecForward;
	GetVectors( NULL, NULL, &vecForward );
	Vector vecGibOrigin = WorldSpaceCenter() + vecForward * 12.0f;
	CPVSFilter gibFilter( vecGibOrigin );
	for ( int i = 0; i < 4; i++ )
	{
		int nGibModel = modelinfo->GetModelIndex( g_PropDataSystem.GetRandomChunkModel( "MetalChunks" ) );
		Vector vecVelocity( RandomFloat( -100, 100 ), RandomFloat( -100, 100 ), RandomFloat( -100, 100 ) );
		te->BreakModel( gibFilter, 0.0f, vecGibOrigin, GetAbsAngles(), Vector( 40, 40, 40 ), vecVelocity, nGibModel, 150, 4, 2.5f, BREAK_METAL );
	}

	UTIL_DecalTrace( &tr, "Scorch" );
	DispatchParticleEffect( "punt_efx_hit-bomb", vecOrigin, vec3_angle );
	m_OnExplode.FireOutput( this, this );

	if ( punt_bomb_cube_explode_others.GetInt() )
	{
		for ( CBaseEntity *pEnt = gEntList.FindEntityByClassname( NULL, "prop_box_bomb" ); pEnt; pEnt = gEntList.FindEntityByClassname( pEnt, "prop_box_bomb" ) )
		{
			if ( pEnt == this )
				continue;
			trace_t trBomb;
			UTIL_TraceLine( vecOrigin, pEnt->GetAbsOrigin(), MASK_SHOT, this, COLLISION_GROUP_NONE, &trBomb );
			if ( r_visualizetraces.GetBool() )
				DebugDrawLine( trBomb.startpos, trBomb.endpos, 255, 0, 0, true, -1.0f );
			if ( trBomb.m_pEnt != pEnt )
				continue;
			if ( ( vecOrigin - pEnt->GetAbsOrigin() ).Length() < (float)nRadius )
				static_cast<CPUNTBombCube *>( pEnt )->Activate( NULL );
		}
	}

	UTIL_Remove( this );
}
