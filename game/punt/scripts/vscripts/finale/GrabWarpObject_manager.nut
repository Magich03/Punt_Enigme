// =====================================================
// Copyright LunchHouse Software, 2022
// Purpose: Manages all of the objects that circle
//          around the core in Phase 2.2 of the fight.
// =====================================================

// This list will contain all of the cores that will be circling around the core.
// Declared on the root table since we need to talk with it often.
::list_GrabWarpCoils <- [];

// EntityGroup[0 ... 3] are the coil spawners.

//const CORE_SPAWN_AMOUNT = 6;
//const CORE_SPAWN_RADIUS = 830.0;

function SpawnGrabWarpCoils()
{
    // NOTE: This is probably a terrible way of spawning stuff.
    for(local i = 0; i < CORE_SPAWN_AMOUNT; i+=1)
    {
        local vec_SpawnPosition = Vector();
        VS.RandomVectorOnUnitSphere(vec_SpawnPosition);
        vec_SpawnPosition.z = 0;
        vec_SpawnPosition.Norm();
        
        VS.VectorScale(vec_SpawnPosition, CORE_SPAWN_RADIUS, vec_SpawnPosition);
        //vec_SpawnPosition *= CORE_SPAWN_RADIUS;
        vec_SpawnPosition.z += 64;
        
        EntityGroup[0].SpawnEntityAtLocation( vec_SpawnPosition, Vector(0, 0, 0) );
    }
}

function DeleteWarpCoils()
{
    foreach(ind, scope in list_GrabWarpCoils)
    {
        scope.DestroySelf();
    }
    
    // Clear list_GrabWarpCoils
    list_GrabWarpCoils.clear();
}