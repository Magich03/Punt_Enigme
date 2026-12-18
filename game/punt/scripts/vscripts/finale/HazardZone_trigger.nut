// ==================================================
// Copyright LunchHouse Software, 2022
// Purpose: A hazard zone trigger that the CNXHazardZone
//			class works with.
// ==================================================
DoIncludeScript("finale/CNXHazardZone", this);

// -------- Output Connections --------
self.ConnectOutput( "OnStartTouch", "ToggleActivationState" );
self.ConnectOutput( "OnEndTouch", "ToggleActivationState" );

scope_linkedHazardZone <- null;

function GetTriggerOrigin()
{
    return self.GetOrigin();
}

function SetLinkedHazardZone(scope)
{
	Assert(scope != null, "SetLinkedHazardZone: passed scope is null!");
	scope_linkedHazardZone = scope;
}

function ToggleActivationState()
{
	scope_linkedHazardZone.c_Zone.ToggleEnteredState();
}