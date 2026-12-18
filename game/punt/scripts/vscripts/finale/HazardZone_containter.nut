// ==============================================================
// Copyright LunchHouse Software, 2022
// Purpose: A container for an instance of CNXHazardZone.
//			Every sector in the arena will have one of these.
// ==============================================================

// Include the Core & HazardZone classes
DoIncludeScript("finale/CNXCore", this);
DoIncludeScript("finale/CNXHazardZone", this);

// Our instance of the HZ class
c_Zone <- CNXHazardZone( this );

//handle_relayWarn <- EntityGroup[1];
//handle_relayAttack <- EntityGroup[2];

// EntityGroups
// [0] is the detection trigger
// [1] is the warning relay.
// [2] is the attack relay.
// [3] is the cleanup relay.

function OnPostSpawn()
{
	EntityGroup[0].ValidateScriptScope();
	local triggerScope = EntityGroup[0].GetScriptScope();
	if ( !( "SetLinkedHazardZone" in triggerScope ) )
		DoIncludeScript( "finale/HazardZone_trigger", triggerScope );
	
	c_Zone.LinkTriggerToUs( triggerScope );
	c_Zone.SetTriggerScope();

	Assert(c_Zone.m_scopeTriggerScope.scope_linkedHazardZone != null, "HazardZone_container: The linked trigger doesn't have our scope!");
}

function FireWarnRelay()
{
	printl("Firing warning from " + self.GetName() );
    EntFireByHandle( EntityGroup[1], "Trigger", "", 0, null, null );
}

function FireAttackRelay()
{
	printl("Firing attack from " + self.GetName() );
    EntFireByHandle( EntityGroup[2], "Trigger", "", 0, null, null );
}

function FireCleanupRelay()
{
	printl("Firing cleanup from " + self.GetName() );
    EntFireByHandle( EntityGroup[3], "Trigger", "", 0, null, null );
}

