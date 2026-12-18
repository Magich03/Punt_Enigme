// ===========================================
// BEGIN INCLUDES
// ===========================================
const ZONESECTORS = 8; // Narthex enums

enum bossPhase_t
{
	PREFIGHT,
	PHASE1,
	PHASE2,
	PHASE3,
	PHASE4,
	POSTFIGHT,
	PHASE_TRANSITION,
	
	PHASE_TOTAL
}

enum actionState_t
{
	IDLE,
	CURR_IDLE,
	
	PHASE1_AFTER_PICKUP_IDLE,
	PHASE2_AFTER_PICKUP_IDLE,
	PHASE3_AFTER_PICKUP_IDLE,
	
	ATTACKING,
	CURR_ATTACKING,
	
	COOLDOWN,
	
	HURT,
	
	ACTION_STATE_TOTAL
}


enum coilState_t
{
	DISCHARGED,
	CHARGING,
	CHARGED,
}

// ===========================================
// END INCLUDES
// ===========================================

scope_Container <- null;

function OnPostSpawn()
{
	EntFireByHandle(self, "Lock", "", 0, null, null);
}

function SetContainerScope(scope)
{
	scope_Container = scope;
}

self.ConnectOutput("OnFullyActivated", "OnFullyActivated");

function OnFullyActivated()
{

}
