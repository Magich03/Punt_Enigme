// PURPOSE: This script is used in order to transition the player to the next map. 
// This is primarly so we don't have to manually set every map transition manually.

// Determine if needed
LOOP_TIMER <- 0

// What does this do? 
initialized <- false

// Set to 1 for debug outputs
DBG <- 1

FIRST_MAP_WITH_GUN <- "punt_sp_02"
FIRST_MAP_WITH_ENABLED_GUN <- "punt_sp_04"
LAST_PLAYTEST_MAP <- "punt_sp_finale"

// This is a list that stores each map, and checks whethor not we should have a puntgun or not.
GUN_MAPS <-
[
    { map = "punt_sp_00", gun = false, upgrade = false},
    { map = "punt_sp_01", gun = true, upgrade = false},
    { map = "punt_sp_02", gun = true, upgrade = false},
    { map = "punt_sp_03", gun = true, upgrade = false},
    { map = "punt_sp_04", gun = true, upgrade = true},
    { map = "punt_sp_05", gun = true, upgrade = true},
    { map = "punt_sp_06", gun = true, upgrade = true},
    { map = "punt_sp_07", gun = true, upgrade = true},
    //{ map = "punt_sp_07_short", gun = true, upgrade = true},
    { map = "punt_sp_08", gun = true, upgrade = true},
    { map = "punt_sp_09", gun = true, upgrade = true},
    { map = "punt_sp_10", gun = true, upgrade = true},
	//{ map = "punt_sp_11", gun = true, upgrade = true},
    { map = "punt_sp_11_1", gun = true, upgrade = true},
    { map = "punt_sp_11_2", gun = true, upgrade = true},
    { map = "punt_sp_12", gun = true, upgrade = true},
    { map = "punt_sp_13", gun = true, upgrade = true},
    { map = "punt_sp_14", gun = true, upgrade = true},
	{ map = "punt_sp_bts_00",  gun = true, upgrade = true},
	{ map = "punt_sp_bts_01", 	  gun = true, upgrade = true},
	{ map = "punt_sp_finale", 	  gun = true, upgrade = true}
]

// This is the order to play the maps
MapPlayOrder <- [

// ===================================================
// ==================== PUZZLES ======================
// ===================================================

// ---------------------------------------------------
// 	Lobby
// ---------------------------------------------------
"punt_sp_00",
"punt_sp_01",
"punt_sp_02", // Timer panel intro, fizzler deactivation intro, cube reinforcement

// Intermediate map goes here.

// ---------------------------------------------------
// 	Spring
// ---------------------------------------------------
//"styletest_station", // Testing transitions
"punt_sp_03", // Aquire upgrated puntgun, punt launch intro, launch reinforcement, object pull and launch
"punt_sp_04", // Flip intro, flip interaction, flip timer
"punt_sp_05", // Cube swapper, laser-box intro, laser-player throw box

// Intermediate map goes here.

// ---------------------------------------------------
// 	Summer
// ---------------------------------------------------
"punt_sp_06", // Pause intro, pause and flip interaction, beach
"punt_sp_07", // Intentional fizzle, vertical laser, (TOO MANY WINDOWS!)
//"punt_sp_07_short",
"punt_sp_08", // Flip momentum, box respawn onto button, shoot through door, fancy underwater ocean sunset (with caustics)

// Intermediate map goes here.

// ---------------------------------------------------
// Fall (WIP) -- day-night cycle will be reversed here to freak out the players (if they even notice)
// ---------------------------------------------------
"punt_sp_09", // Vapor intro, vapor laser, crossing lasers (antlion mush), nightfall
"punt_sp_10", // TODO: finish geometry rework, Vapor grate (field?) intro, the pit, vapor momentum (more encouragement?), vapor balcony, evening
//"punt_sp_11", // TODO: finish geometry rework, Vapor undershot, button dropper, fakout finale, mid-day
"punt_sp_11_1",
"punt_sp_11_2",

// Intermediate map goes here.

// ---------------------------------------------------
// Winter (WIP)
// ---------------------------------------------------
"punt_sp_12", // Gameplay complete, awaiting artpass
"punt_sp_13", // Gameplay complete, awaiting artpass
"punt_sp_14", // Gameplay complete, awaiting artpass

// ===================================================
// ====================== BTS ========================
// ===================================================

"punt_sp_bts_00",
"punt_sp_bts_01",
"punt_sp_finale"
]


// --------------------------------------------------------
// EntFire_MapLoopHelper
// --------------------------------------------------------
// TODO: Determine if this is actually needed for our case.
function EntFire_MapLoopHelper( classname, suffix, command, param, delay )
{
	// This calls EntFire on an entity of a given type, named with the given suffix.
	// This deals with instance name mangling (though it doesn't guarantee uniqueness)
	local suffix_len = suffix.len()
	for ( local ent = Entities.FindByClassname( null, classname ); ent != null; ent = Entities.FindByClassname( ent, classname ) )
	{
		local ent_name = ent.GetName()
		local suffix_offset = ent_name.find( suffix )
		if ( ( suffix_offset != null ) && ( suffix_offset == ( ent_name.len() - suffix_len ) ) )
		{
			EntFire( ent_name, command, param, delay )
			return
		}
	}
	printl( "MAPLOOP: ---- ERROR! Failed to find entity " + suffix + " while initiating map transition" );
}

// --------------------------------------------------------
// Think
// --------------------------------------------------------
function Think()
{	
	// Start the game loop if the cvar is set
    // Do we need this? - Greg
	if ( initialized && LoopSinglePlayerMaps() )
	{
		// initialize the timer
		if( LOOP_TIMER == 0 )
		{
			LOOP_TIMER = Time() + 10 // restart time in seconds
		}
		
		// transition to the next map if the timer has expired
		if ( LOOP_TIMER < Time() )
		{
			// reset loop timer
			LOOP_TIMER = 0

			printl( "\nMAPLOOP: timer expired, moving on..." )

			// Ensure point_viewcontrollers are disabled
			EntFire( "point_viewcontrol", "disable", 0, 0 )
		
			// Change the level (this sequence was originally in the 'transition_without_survey' logic_relay)
			EntFire_MapLoopHelper( "trigger_once",   "survey_trigger",    "Disable",       "",                    0.0 )
			EntFire_MapLoopHelper( "env_fade",       "exit_fade",         "Fade",          "",                    0.0 )
			EntFire_MapLoopHelper( "point_teleport", "exit_teleport",     "Teleport",      "",                    0.3 )
			EntFire_MapLoopHelper( "logic_script",   "transition_script", "RunScriptCode", "TransitionFromMap()", 0.4 )
		}
	}
	
	
	if (initialized || GetMapName() == "wasteland_finale")
	{
		return
	}
	initialized = true

	DumpMapList()

	local puntGunCommand = ""
	local puntGunSecondCommand = ""
	local foundMap = false
	
    // Give the player a puntgun
	foreach (index, map in MapPlayOrder)
	{
		if (MapPlayOrder[index] == FIRST_MAP_WITH_GUN)
		{
			puntGunCommand = "give_echo"
		}		
		else if (MapPlayOrder[index] == FIRST_MAP_WITH_ENABLED_GUN)
		{
			puntGunSecondCommand = "puntgun_enable"
		}
		/*else if (MapPlayOrder[index] == FIRST_MAP_WITH_POTATO_GUN)
		{
			puntGunSecondCommand = "upgrade_potatogun"
		}
        */
		
		if (GetMapName() == MapPlayOrder[index])
		{
			break
		}
	}

	//TryDisplayChapterTitle()
	
	if (puntGunCommand != "" && GetMapName() != "punt_sp_00" /*&& GetMapName() != "sp_a3_01"*/ )
	{
		printl( "=======================Trying to run " + puntGunCommand )
		EntFire( "command", "Command", puntGunCommand, 0.0 )
		EntFire( "@command", "Command", puntGunCommand, 0.0 )
	}

	if (puntGunSecondCommand != "")
	{
		printl( "=======================Trying to run " + puntGunSecondCommand )
		EntFire( "command", "Command", puntGunSecondCommand, 0.1 )
		EntFire( "@command", "Command", puntGunSecondCommand, 0.1 )
	}
	
}

// --------------------------------------------------------
// TransitionFromMap
// --------------------------------------------------------
function TransitionFromMap()
{
    //givePlayerPuntGun()
	local next_map = null
	foreach( index, map in MapPlayOrder )
	{
		if( GetMapName() == MapPlayOrder[index] )
		{
			// make good
            // Do we actually need this? - Greg
			local skipIndex = index
			for(local i=0;i<2;i+=1)
			{
				if( skipIndex + 1 < MapPlayOrder.len() )
				{
					if( MapPlayOrder[skipIndex + 1].find("@") != null )
					{
						skipIndex++
					}
					else
					{
						break
					}
				}
			}		
			
			if( ( skipIndex + 1 < MapPlayOrder.len() ) &&
			    ( GetMapName() != LAST_PLAYTEST_MAP  )    )
			{
				next_map = MapPlayOrder[ skipIndex + 1 ]
				if(DBG) printl( "Map " + GetMapName() + " connects to " + next_map )

				if ( Entities.FindByName( null, "@changelevel" ) == null )
				{
					if(DBG) printl( "('@changelevel' entity missing, using 'map' command instead)" )
					SendToConsole( "map " + next_map );
				}
				else
				{
                    printl("Attempting to changelevel...")
					DoEntFire( "@changelevel", "ChangeLevel", next_map, 0.0, self, self)			
				}
			}
		}
	}
	
	if ( next_map == null )
	{
		if(DBG) printl( "Map " + GetMapName() + " is the last map" )
		//EntFire( "end_of_playtest_text", "display", 0 )
		//EntFire( "@end_of_playtest_text", "display", 0 )
        

		// If we are in the map loop and at the end of the list, start over at the beginning
        // Would it be possible to instead display text to the player, and then boot them to the menu? - Greg
		if ( LoopSinglePlayerMaps() )
		{
			printl( "MAPLOOP: No more maps, restarting loop to first map." )
			next_map = MapPlayOrder[0]
			if ( Entities.FindByName( null, "@changelevel" ) == null )
			{
				SendToConsole( "map " + next_map );
			}
			else
			{
                //printl("Attempting to changelevel...")
				DoEntFire( "@changelevel", "ChangeLevel", next_map, 0.0, self, self)			
			}
		}
        
        // Disconnect if there is no next map.
        if (!LoopSinglePlayerMaps()) SendToConsole("disconnect");
	}

	printl( "" )
}

// --------------------------------------------------------
// givePlayerPuntGun
// --------------------------------------------------------
function givePlayerPuntGun()
{
    //printl( "Checking...")
    //SendToConsole("disconnect");
    
    foreach (index, level in GUN_MAPS)
    {
            
        if (level.map == GetMapName() )
        {
            if (level.gun == true)
                {
                    SendToConsole("give_echo")		
                    
                    if (level.upgrade != true)
                    {
                        SendToConsole("puntgun_disable")
                    
                    
                    }
                    else
                    {
                        SendToConsole("puntgun_enable")
                    }
                    
                }
            }
        }
        
}


// --------------------------------------------------------
// weaponNameDebug - Debug function used to figure out what weapon the player currently has (if any)
// --------------------------------------------------------
function weaponNameDebug()
{

	printl("Getting weapon...");
	local weapon = player.GetActiveWeapon();
	printl("The players current weapon is:" + weapon);
	

}




// --------------------------------------------------------
// holsterPuntGun - replaced 4/21/21
// --------------------------------------------------------

// TODO: If this function is triggered without the player having a weapon, the game will crash! - Greg
// We could probably get away with this since the player will probably never encounter this unless noclipping
function holsterPuntGun()
{
    /*
    
    //SendToConsole("impulse 200") 
    DoEntFire( "servercommand", "Command", "impulse 200", 0.0, self, self) // TODO: This has to be a dedicated function, we can't use this command otherwise since impulse is considered a cheat. I'll bug Graham to fix this by asking him to implement a dedicated function in vScript for weapon holstering. - Greg
    // ^ terrible
    //SendToConsole("ent_remove weapon_echo")
    DoEntFire( "clientcommand", "Command", "ent_remove weapon_echo", 1.0, self, self)
    //DoEntFire( "clientcommand", "Command", "ent_remove weapon_echo", 1.0, self, self)
    
    */
    //local player = null;
	//local weapon = null;

    //while(player = Entities.FindByClassname(player, "player"))
	local player = Entities.FindByClassname(null, "player")
    local weapon = player.GetActiveWeapon();
	
	
	if(player && (weapon != null))
	{
		// get the player's current weapon:
		printl("Getting weapon...");
		local weapon = player.GetActiveWeapon();
		printl("Holstering weapon...");
		weapon.Holster(); // play holster animation
		printl("Remove all items...");
		player.RemoveAllItems(true); // strip player weapons
		//break;
	}
	else // crash prevention (that doesnt seem to work...)
	{
		printl("Failed to get weapon!");
		//break;
	}
	printl("Function holsterPuntGun() has been run!");
    
    

}

// --------------------------------------------------------
// OnPostTransition - we just transitioned, set up entities.
// --------------------------------------------------------
function OnPostTransition()
{
    // TODO: see if we can use this somehow.
}

function ReceiveEquipment()
{
    if (GetMapName() != "punt_sp_01") return
    local p = Entities.FindByClassname(null, "player")
    if (!p || Entities.FindByClassname(null, "weapon_echo")) return
    DoEntFire("arrival_equipment", "Use", "", 0, p, self)
    EntFire("InstanceAuto62-server", "Command", "puntgun_disable", 0.05)
}
