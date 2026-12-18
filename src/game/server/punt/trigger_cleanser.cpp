#include "cbase.h"
#include "triggers.h"
#include "punt_box.h"
#include "punt_convars.h"
#include "punt_collisiongroups.h"
#include "punt_shareddefs.h"
#include "tier0/memdbgon.h"

class CTriggerCleanser : public CTriggerMultiple
{
public:
	DECLARE_CLASS( CTriggerCleanser, CTriggerMultiple );
	DECLARE_DATADESC();
	void Precache() override
	{
		PrecacheScriptSound( "Punt.Fizzle" );
		PrecacheScriptSound( "Punt.Filterloop" );
		PrecacheScriptSound( "Punt.FilterActivate" );
		PrecacheScriptSound( "Punt.FilterDeactivate" );
		PrecacheScriptSound( "PUNT.Dissolve" );
		BaseClass::Precache();
	}
	void Spawn() override
	{
		Precache();
		BaseClass::Spawn();
		ApplyState();
	}
	void Activate() override
	{
		BaseClass::Activate();
		ApplyState();
		if ( m_bHum && !m_bDisabled ) EmitSound( "Punt.Filterloop" );
	}
	void Enable() override
	{
		if ( !m_bDisabled ) return;
		BaseClass::Enable();
		ApplyState();
		EmitSound( "Punt.FilterActivate" );
		if ( m_bHum ) EmitSound( "Punt.Filterloop" );
	}
	void Disable() override
	{
		if ( m_bDisabled ) return;
		BaseClass::Disable();
		StopSound( "Punt.Filterloop" );
		EmitSound( "Punt.FilterDeactivate" );
		ApplyState();
	}
	void Touch( CBaseEntity *pOther ) override
	{
		if ( m_bDisabled || !pOther || !PassesTriggerFilters( pOther ) ) return;
		if ( pOther->IsPlayer() )
		{
			if ( m_nFilterType == 0 ) filter_toggle.SetValue( 1 );
			if ( m_nFilterType == 2 ) pOther->TakeDamage( CTakeDamageInfo( this, this, 1000.0f, DMG_BURN ) );
			return;
		}
		if ( m_nFilterType != 0 ) return;
		CBaseAnimating *pAnimating = pOther->GetBaseAnimating();
		if ( !pAnimating || pAnimating->IsDissolving() ) return;
		CPuntBox *pBox = dynamic_cast<CPuntBox *>( pOther );
		bool bBox = pBox || FClassnameIs( pOther, "prop_box_bomb" );
		if ( !bBox && !FClassnameIs( pOther, "prop_physics" ) ) return;
		if ( bBox )
		{
			IPhysicsObject *pPhysics = pOther->VPhysicsGetObject();
			if ( !pPhysics ) return;
			pPhysics->EnableGravity( false );
			pOther->SetCollisionGroup( PUNT_COLLISION_GROUP_UNPUNTABLE );
			pOther->SetPuntState( PUNTSTATE_NOPUNT );
		}
		if ( pBox ) pBox->DissolveCube();
		pAnimating->Dissolve( NULL, gpGlobals->curtime, false, m_nDissolveType );
		if ( bBox ) m_OnDissolveBox.FireOutput( this, this );
	}
	void EndTouch( CBaseEntity *pOther ) override
	{
		if ( pOther && pOther->IsPlayer() ) filter_toggle.SetValue( 0 );
		BaseClass::EndTouch( pOther );
	}
	void UpdateOnRemove() override
	{
		StopSound( "Punt.Filterloop" );
		BaseClass::UpdateOnRemove();
	}
private:
	void ApplyState()
	{
		if ( m_bDisabled ) AddEffects( EF_NODRAW ); else RemoveEffects( EF_NODRAW );
		if ( m_nFilterType == 1 ) SetSolid( m_bDisabled ? SOLID_NONE : SOLID_BSP );
	}
	int m_nDissolveType;
	int m_nFilterType;
	bool m_bHum;
	COutputEvent m_OnDissolveBox;
};
LINK_ENTITY_TO_CLASS( trigger_cleanser, CTriggerCleanser );
BEGIN_DATADESC( CTriggerCleanser )
	DEFINE_KEYFIELD( m_nDissolveType, FIELD_INTEGER, "dissolvetype" ),
	DEFINE_KEYFIELD( m_nFilterType, FIELD_INTEGER, "filtertype" ),
	DEFINE_KEYFIELD( m_bHum, FIELD_BOOLEAN, "Hum" ),
	DEFINE_OUTPUT( m_OnDissolveBox, "OnDissolveBox" ),
END_DATADESC()
