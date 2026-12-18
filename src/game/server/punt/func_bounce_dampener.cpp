#include "cbase.h"
#include "triggers.h"
#include "punt_collisiongroups.h"
#include "tier0/memdbgon.h"

class CFuncBounceDampener : public CTriggerMultiple
{
public:
 DECLARE_CLASS( CFuncBounceDampener, CTriggerMultiple );
 DECLARE_DATADESC();
 void Spawn() override
 {
  AddEffects( EF_NODRAW );
  BaseClass::Spawn();
 }
 void StartTouch( CBaseEntity *pOther ) override
 {
  if ( pOther && pOther->IsPlayer() ) return;
  if ( pOther && pOther->VPhysicsGetObject() && pOther->GetCollisionGroup() != PUNT_COLLISION_GROUP_VAPOR )
   pOther->VPhysicsGetObject()->SetVelocity( &vec3_origin, NULL );
  BaseClass::StartTouch( pOther );
 }
 void Enable() override { if ( m_bDisabled ) BaseClass::Enable(); }
 void Disable() override { if ( !m_bDisabled ) BaseClass::Disable(); }
};
LINK_ENTITY_TO_CLASS( func_bounce_dampener, CFuncBounceDampener );
BEGIN_DATADESC( CFuncBounceDampener )
END_DATADESC()
