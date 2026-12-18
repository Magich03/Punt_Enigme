// ==================================================
// Copyright LunchHouse Software, 2022
// Purpose: A passthorugh that is used to get the
//			script scope of the coil.
// ==================================================

// This script only exists because using the EntityGroup[] array with templated entities does not work.
// Instead, we have to pass the coils script scope all the way up to the logic_script entity.

scope_coil_instance_passthrough <- null;	// the script scope of the coil that this env_entity_maker spawns.

scope_coil_instance_script <- null;			// the script scope of the coil_manager_script entity

// We start the chain here. This is called (from coil_instance.nut) after we've spawned the coil.
function InputForceSpawn()
{
	caller.ValidateScriptScope();
	
	// We store its script scope in this variable.
	scope_coil_instance_script = caller.GetScriptScope();
	
	// Spawn the entity, which fires User1 on the spawned coil.
	// The coil hooks into this output in it's function OnRecieveSpawnerCallback()
	self.SpawnEntity();
}

// Finally we end up here...
function PassCoilScopeToInstance()
{
	// We pass the coil's script scope 
	// this should really be a function but this code works, and i'm not gonna touch it
	scope_coil_instance_script.scope_coil_superposition = scope_coil_instance_passthrough;
	
	// Also pass the script to the coil.
	scope_coil_instance_passthrough.RecieveCoilInstanceScope(scope_coil_instance_script);
}