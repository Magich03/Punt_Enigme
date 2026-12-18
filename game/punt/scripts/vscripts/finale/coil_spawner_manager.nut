// ==================================================
// Copyright LunchHouse Software, 2022
// Purpose: A script that manages all of the coil
//			spawner instances.
// ==================================================

// EntityGroup[0 ... 3] are the spawner script containers (coil_instance.nut)

const coil_amount = 4;

function SpawnCoils()
{
	for(local i = 0; i < coil_amount; i++)
	{
		EntFireByHandle(EntityGroup[i], "RunScriptCode", "SpawnCoil();", 0, null, null);
	}
}

function DestroyCoils()
{
	for(local i = 0; i < coil_amount; i++)
	{
		EntFireByHandle(EntityGroup[i], "RunScriptCode", "DeleteCoil();", 0, null, null);
	}
}