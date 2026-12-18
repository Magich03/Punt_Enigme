#include "cbase.h"
#include "punt_display_prop.h"
#include "particle_parse.h"
#include "tier0/memdbgon.h"

BEGIN_DATADESC( CPuntDisplayProp )
	DEFINE_FIELD( m_flNextUse, FIELD_TIME ),
	DEFINE_USEFUNC( ActivateProp ),
	DEFINE_INPUTFUNC( FIELD_VOID, "Explode", Explode ),
END_DATADESC()

void CPuntDisplayProp::Precache()
{
	BaseClass::Precache();
	PrecacheModel( DisplayModel() );
	PrecacheScriptSound( DisplaySound() );
	PrecacheParticleSystem( "punt_efx_hit-on" );
}

void CPuntDisplayProp::Spawn()
{
	Precache();
	SetModel( DisplayModel() );
	SetSolid( SOLID_BBOX );
	SetMoveType( MOVETYPE_NONE );
	SetUse( &CPuntDisplayProp::ActivateProp );
	SetPuntState( PUNTSTATE_ACTIVATION );
}

void CPuntDisplayProp::ActivateProp( CBaseEntity *, CBaseEntity *, USE_TYPE, float )
{
	if ( gpGlobals->curtime >= m_flNextUse )
	{
		EmitSound( DisplaySound() );
		m_flNextUse = gpGlobals->curtime + 1;
	}
}

void CPuntDisplayProp::Explode( inputdata_t & )
{
	DispatchParticleEffect( "punt_efx_hit-on", WorldSpaceCenter(), GetAbsAngles() );
	UTIL_Remove( this );
}

void CPuntDisplayProp::UpdateOnRemove()
{
	StopSound( DisplaySound() );
	BaseClass::UpdateOnRemove();
}
