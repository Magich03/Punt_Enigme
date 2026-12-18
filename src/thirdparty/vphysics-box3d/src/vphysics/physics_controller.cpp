#include "physics_controller.h"

#include "physics_environment.h"
#include "physics_object.h"

void CGravityController::Simulate( CPhysicsObject *pObject, float flTimestep )
{
#ifdef GAME_PORTAL2
	const CPhysicsEnvironment *pEnvironment = pObject->GetEnvironment();
	if ( pObject->UsesAlternateGravity() && pEnvironment->HasAlternateGravity() )
	{
		pObject->ApplyGravity( flTimestep, pEnvironment->GetIVPAlternateGravity(), true );
		return;
	}
#endif
	pObject->ApplyGravity( flTimestep, pObject->GetEnvironment()->GetIVPGravity(), true );
}

void CDragController::Simulate( CPhysicsObject *pObject, float flTimestep )
{
	pObject->ApplyDrag( flTimestep, pObject->GetEnvironment()->GetAirDensity() );
}
