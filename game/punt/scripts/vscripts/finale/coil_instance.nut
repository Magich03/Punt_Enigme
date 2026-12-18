// ==================================================
// Copyright LunchHouse Software, 2022
// Purpose: A script that manages the spawning of
//			individual coil objects per instance.
// ==================================================

bInArena <- false;
bPowered <- false;

// The instance must use a scope instead of a standard
scope_coil_superposition <- null;

// EntityGroup[0] is the prop_punt_coil belonging to this instance.
// EntityGroup[1] is the spawner.

function SpawnCoil()
{
	// TODO: Fully implement
	if(!bPowered)
	{
		// GREGHACK: Because templated entites don't play well with EntityGroup[], we have to do this massive, evil hack, to propely
		//			 create / destroy the instanced coils.
		EntFireByHandle(EntityGroup[1], "ForceSpawn", "", 0, null, self);
		
	}
}

function DeleteCoil()
{
	if(!bInArena)
	{
		// delete the coil
		// TODO: Fully implement
		scope_coil_superposition.DestroySelf();
	}
}

// called whenever we want to delete our corresponding coil when this coil is destroyed
function DeleteCoilDestroyed()
{
	
	// TODO: Fully implement
}