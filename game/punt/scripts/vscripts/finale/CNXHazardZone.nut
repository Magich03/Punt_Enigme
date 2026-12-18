// ==================================================
// Copyright LunchHouse Software, 2022
// Purpose: An area in which an attack will occur
// ==================================================

// ===========================================
// BEGIN INCLUDES
// ===========================================
const ZONESECTORS = 9; // Narthex enums 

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

enum effectLevel_t
{

}

class CNXHazardZone
{
	// Constructor
	constructor(ownscope)
	{
		m_bPlayerEntered = false;
		
		// Because of how classes work, we cant use the 'self' keyword inside of class functions, presumably because they are set on compile time.
		m_scopeContainerScope = ownscope;
	}

	// Member Variables
	m_bPlayerEntered = null;
	m_scopeTriggerScope = null;
	
	m_scopeContainerScope = null;
	
}

// =================================================================================
// Functions
// =================================================================================
function CNXHazardZone::ToggleEnteredState()
{
	m_bPlayerEntered = (m_bPlayerEntered == true) ? false : true;
	
	printl("======CNXHazardZone====== Changing state of " + m_bPlayerEntered);
	
	// If the player walks into us while we are attacking, we should hurt them.
	// TODO: Implement
}

function CNXHazardZone::GetTriggerScope()
{
	return m_scopeTriggerScope;
}

function CNXHazardZone::LinkTriggerToUs(trigger_scope)
{
	// This is VERY dangerous!
	m_scopeTriggerScope = trigger_scope;	// this will be the trigger's scope
}

// =====================================================
// Purpose: Tells the linked trigger what our scope is.
// =====================================================
function CNXHazardZone::SetTriggerScope()
{
	m_scopeTriggerScope.SetLinkedHazardZone(m_scopeContainerScope);
}
