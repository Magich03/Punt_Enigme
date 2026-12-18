// ==============================================================
// Copyright LunchHouse Software, 2023
// Purpose: Player balance animation.
//			Attached to a trigger_multiple.
// ==============================================================

self.ConnectOutput("OnStartTouch", "OnPipeWalk");
self.ConnectOutput("OnEndTouch", "OffPipeWalk");

// Player walks onto the balance pipe.
function OnPipeWalk()
{
	if(!g_Weapon)
		return;

	g_Weapon.SetSpeed(41.0, 0.75);
	g_Weapon.SetBalancePose(1.0, 0.75);	// 1.3s
}

// Player walks off the balance pipe.
function OffPipeWalk()
{
	if(!g_Weapon)
		return;
		
	g_Weapon.SetSpeed(75.0, 0.75);
	g_Weapon.SetBalancePose(0.0, 0.75);
}