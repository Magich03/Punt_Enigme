// ==============================================================
// Copyright LunchHouse Software, 2023
// Purpose: House Fall Anim Code, runs on the vehicle
// ==============================================================

// This time must be EXACTLY how long the entry animation is!
const ENTRY_ANIM_START_TIME = 1.5;

// -------- Output Connections --------
self.ConnectOutput("PlayerOn", "OnPlayerEnter");
function OnPlayerEnter()
{
	//printl("VEHICLE: Started main animation...");
	DoEntFire("@vehicle_body_home", "CallScriptFunction", "ShowArms", 0.4, null, self);
	DoEntFire("@vehicle_body_home", "CallScriptFunction", "ShowBody", ENTRY_ANIM_START_TIME + 0.56, null, self);
	DoEntFire("@home_model", "SetAnimation", "ending_wasteland_home_play", 0.0, null, null);
	DoEntFire("@vehicle_body_home", "SetAnimation", "a_scripted_ending_wasteland_home_mid", ENTRY_ANIM_START_TIME, null, null);
	DoEntFire("@vehicle_body_home", "UseAttachmentEyes", "1", ENTRY_ANIM_START_TIME, null, null);
}

function ShowArms()
{
	self.SetBodygroup(0, 1)
	self.SetBodygroup(1, 1)
}

function ShowBody()
{
	ShowArms()
	self.SetBodygroup(2, 1)
}
