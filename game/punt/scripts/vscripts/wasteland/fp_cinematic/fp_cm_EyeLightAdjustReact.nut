// ==============================================================
// Copyright LunchHouse Software, 2023
// Purpose: Script to slow down the player, and play the shield
//			gesture. Attached to a trigger_multiple.
// ==============================================================

self.ConnectOutput("OnStartTouch", "OnVistaApproach");
self.ConnectOutput("OnEndTouch", "OnVistaDescend");

function OnVistaApproach()
{
	if(!g_Weapon)
		return;
	
	g_Weapon.SetSpeed(50.0, 0.3);
	g_Weapon.PlayGesture(57, true);
}

function OnVistaDescend()
{
	if(!g_Weapon) 
		return;
		
	g_Weapon.SetSpeed(75.0, 1.5);
}