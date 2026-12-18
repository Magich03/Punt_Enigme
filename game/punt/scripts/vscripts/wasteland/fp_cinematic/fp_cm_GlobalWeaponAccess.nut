// ==============================================================
// Copyright LunchHouse Software, 2023
// Purpose: Global point of access for the player's weapon,
//			to make cinematic scripting a bit easier.
// ==============================================================

// GREGNOTE: for debug, simply run:
//			 ent_fire !self RunScriptFile "wasteland/fp_cinematic/fp_cm_GlobalWeaponAccess"
//
// Speed and gesture call will not be performed until AFTER the weapon is finished playing it's draw animation!

// We run this script file on the player just after they teleport into the wasteland.
// Create a global point of access for the players weapon.
::g_Weapon <- self.GetActiveWeapon();