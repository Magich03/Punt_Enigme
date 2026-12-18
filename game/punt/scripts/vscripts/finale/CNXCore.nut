// ==================================================
// Copyright LunchHouse Software, 2022
// Purpose: Narthex Core Class
// ==================================================

//DoIncludeScript("vs_library", this);

// ===========================================
// BEGIN INCLUDES
// ===========================================
const ZONESECTORS = 8; // Narthex enums

const COREPRINTHEADER = "====CORE=====: "; // I really wish Squirrel supported compiler macros...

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

//====================================================================================
//	██████╗██╗      █████╗ ███████╗███████╗
//	██╔════╝██║     ██╔══██╗██╔════╝██╔════╝
//	██║     ██║     ███████║███████╗███████╗
//	██║     ██║     ██╔══██║╚════██║╚════██║
//	╚██████╗███████╗██║  ██║███████║███████║
//	 ╚═════╝╚══════╝╚═╝  ╚═╝╚══════╝╚══════╝
//====================================================================================
class CNXCore
{
	// Constructor
	constructor(ownscope, coilscope)
	{
		m_eCurrentPhase = bossPhase_t.PREFIGHT;
		m_eCurrentAction = actionState_t.IDLE;
		m_eCurrentCoilState = coilState_t.DISCHARGED;
		
		m_scopeCoilScope = coilscope;
		m_scopeContainerScope = ownscope;
		
		m_iZoneSectors = ZONESECTORS;
		
		//m_bFirstAttack = true;
	}

	// Member Variables
	m_iZoneSectors = null;		// the total number of sectors
	m_eCurrentPhase = null;		// the current phase of the boss
	m_eCurrentAction = null;	// the current action of the boss
	m_eCurrentCoilState= null;

	m_scopeContainerScope = null;

	// TODO: expose punt coil to VSCRIPT
	// should we use a scope or handle?
	m_scopeCoilScope = null;

	m_aHazardZoneScopes = null;

	//m_bFirstAttack = null;
	b_bCurrentlyAttacking = null;
}

//https://manytools.org/hacker-tools/ascii-banner/
//====================================================================================
//	███████╗██╗   ██╗███╗   ██╗ ██████╗████████╗██╗ ██████╗ ███╗   ██╗███████╗
//	██╔════╝██║   ██║████╗  ██║██╔════╝╚══██╔══╝██║██╔═══██╗████╗  ██║██╔════╝
//	█████╗  ██║   ██║██╔██╗ ██║██║        ██║   ██║██║   ██║██╔██╗ ██║███████╗
//	██╔══╝  ██║   ██║██║╚██╗██║██║        ██║   ██║██║   ██║██║╚██╗██║╚════██║
//	██║     ╚██████╔╝██║ ╚████║╚██████╗   ██║   ██║╚██████╔╝██║ ╚████║███████║
//	╚═╝      ╚═════╝ ╚═╝  ╚═══╝ ╚═════╝   ╚═╝   ╚═╝ ╚═════╝ ╚═╝  ╚═══╝╚══════╝
//====================================================================================

// ==================================================
// Purpose: Populate the m_aHazardZoneScopes array
//			with hazard zone scopes.
// ==================================================
function CNXCore::PopulateHazardZoneArray()
{
	m_aHazardZoneScopes = array(m_iZoneSectors);
	Assert( m_aHazardZoneScopes.len() == m_iZoneSectors, "m_aHazardZoneScopes does not have 9 slots!" );

	for(local i = 0; i < (m_iZoneSectors); i+=1 )
	{
		local ent = null;
		while(ent = Entities.FindByName(ent, ("@hazardZone_" + i ) ) )
		{
			// Make sure we have a valid scope
            printl("Populating " + ent.GetName() );
			ent.ValidateScriptScope();
			m_aHazardZoneScopes[i] = ent.GetScriptScope();

			Assert( m_aHazardZoneScopes[i] != null, "Attempted to populate hazard zone array with null scope!" );
			break;
		}
	}

}

// =========================================================================
// Purpose: Pick an index of sectors in which we want an attack
//			to occur.
//
// Inputs:	nIdealSectorNumber, int # of ideal sectors we would like to pick
//
// Returns:	aSelectedSectors, list of the selected sectors' scopes.
// =========================================================================

// GREGUPDATE: Turns out most of this overcomplicated crap is useless, fine by me.
function CNXCore::SelectAttackSectors( nIdealSectorNumber )
{
    return FindPlayerSectorScope();

	
}

// ======================================================
//	██████╗  █████╗ ████████╗████████╗██╗     ███████╗
//	██╔══██╗██╔══██╗╚══██╔══╝╚══██╔══╝██║     ██╔════╝
//	██████╔╝███████║   ██║      ██║   ██║     █████╗  
//	██╔══██╗██╔══██║   ██║      ██║   ██║     ██╔══╝  
//	██████╔╝██║  ██║   ██║      ██║   ███████╗███████╗
//	╚═════╝ ╚═╝  ╚═╝   ╚═╝      ╚═╝   ╚══════╝╚══════╝
// ======================================================

function CNXCore::StartPhase1()
{
	printl(COREPRINTHEADER + "Starting phase 1...");
	
	m_eCurrentPhase = bossPhase_t.PHASE1;
}

function CNXCore::Start1to2Transition()
{
	printl(COREPRINTHEADER + "Transitioning to phase 2 from 1...");
	
	// Disable glow
	EntFire("core_glow", "HideSprite");
	
	EntFire("scene_stability_25", "Start");
	EntFire("core_energyshield", "Enable");
	
	EntFire("shields", "Enable");
	
	EntFire("shield_rotatorX", "SetSpeed", "0");
	EntFire("shield_rotatorY", "SetSpeed", "0");

	m_eCurrentPhase = bossPhase_t.PHASE_TRANSITION;

}

function CNXCore::StartPhase2()
{
	printl(COREPRINTHEADER + "Starting phase 2...");
	
	EntFire("shield_rotatorX", "SetSpeed", "0.05");
	EntFire("shield_rotatorY", "SetSpeed", "0.05");
	
	m_eCurrentPhase = bossPhase_t.PHASE2;
	m_eCurrentAction = actionState_t.IDLE;
}

function CNXCore::Start2to3Transition()
{
	printl(COREPRINTHEADER + "Transitioning to phase 3 from 2...");
    
	// Disable glow
	EntFire("core_glow", "HideSprite");
	
	EntFire("scene_stability_50", "Start");
	EntFire("core_energyshield", "Enable");
	EntFire("shield_rotatorX", "SetSpeed", "0");
	EntFire("shield_rotatorY", "SetSpeed", "0");
    //EntFire( "shield_controller_script", "RunScriptCode", "ShowShields();", 1.0 );
    
    m_eCurrentPhase = bossPhase_t.PHASE_TRANSITION;
}

function CNXCore::StartPhase3()
{
	printl(COREPRINTHEADER + "Starting phase 3...");
    
    //EntFire( "core_coil", "Unlock" );
    //EntFire( "shield_controller_script", "RunScriptCode", "SetShieldSpeed(0.7);" );
	
	EntFire("shield_rotatorX", "SetSpeed", "0.6");
	EntFire("shield_rotatorY", "SetSpeed", "0.6");
    
    m_eCurrentPhase = bossPhase_t.PHASE3;
    m_eCurrentAction = actionState_t.IDLE;
}

function CNXCore::Start3to4Transition()
{
	printl(COREPRINTHEADER + "Transitioning to phase 4 from 3...");
	
	EntFire("scene_p4_intro", "Start");

	m_eCurrentPhase = bossPhase_t.PHASE_TRANSITION;
}

function CNXCore::StartPhase4()
{
	printl(COREPRINTHEADER + "Starting phase 4...");

	m_eCurrentPhase = bossPhase_t.PHASE4;
    m_eCurrentAction = actionState_t.IDLE;
}

function CNXCore::StartFinale()
{
	printl(COREPRINTHEADER + "Starting finale...");
	
	// Disable glow
	EntFire("core_glow", "HideSprite");
	
	EntFire("relay-phase4_kill-pause", "Trigger");
	
	VS.EventQueue.Dump();
    
    EntFire( "shield_controller_script", "RunScriptCode", "HideShields();" );
    
    for(local i = 1; i <= ZONESECTORS; i+=1)
    {
        EntFire( ("relay-HZ_startCleanup" + i), "Trigger" );
    }
    
    //EntFire( "fightend", "PlaySound" );
    
    m_eCurrentPhase = bossPhase_t.POSTFIGHT;
	
	//EntFire( "relay-rumble_start", "Trigger" );
	
	EntFire("shields", "Kill");
	EntFire("core_energyshield", "Kill");
	EntFire("core_coil", "Lock");
	
	//EntFire("scene_fightend", "Start");
	EntFire("scene_finale_pt1", "Start", "", 3);	// When this scene ends, it'll resume the generator and start the 30 second timer.
	
	// END FINALE SETUP
}

// ======== ENDTODO ========

// =====================================================================
//	██╗  ██╗███████╗██╗     ██████╗ ███████╗██████╗ ███████╗
//	██║  ██║██╔════╝██║     ██╔══██╗██╔════╝██╔══██╗██╔════╝
//	███████║█████╗  ██║     ██████╔╝█████╗  ██████╔╝███████╗
//	██╔══██║██╔══╝  ██║     ██╔═══╝ ██╔══╝  ██╔══██╗╚════██║
//	██║  ██║███████╗███████╗██║     ███████╗██║  ██║███████║
//	╚═╝  ╚═╝╚══════╝╚══════╝╚═╝     ╚══════╝╚═╝  ╚═╝╚══════╝
// =====================================================================

// ==================================================
// Purpose: Returns the scopes of the sectors that the
//			player currently is in.
// ==================================================
function CNXCore::FindPlayerSectorScope()
{
	local aActivatedSectors = [];	// contains the script scope of all the sectors the player is in

	// search through all of the sectors to find which one has the player
	foreach(sector in m_aHazardZoneScopes )
	{
		
		// GREGFIXME: currently, if the player is outside of all sector triggers,
		//			  this code will simply break. we can fix this by storing
		//			  the last sector the player was in, and acessing that if we can't find any other ones to attack.
		
		// each sector will have an instance of CNXHazardZone called zone
		if (sector.c_Zone.m_bPlayerEntered)
		{
			aActivatedSectors.append(sector);
		}
	}

	/*
	// If the player is between two sectors, find the one that is closest to them.
	if (aActivatedSectors.len() > 1 && aActivatedSectors.len() <= 2)
	{
		// TODO: Cache this in the core class on load?
		local player = Entities.FindByClassname(null, "player");

		local vPlayerOrigin = player.GetOrigin();

		local vOrigin1 = aActivatedSectors[0].c_Zone.GetTriggerScope().GetTriggerOrigin();
		local vOrigin2 = aActivatedSectors[1].c_Zone.GetTriggerScope().GetTriggerOrigin();
		
		// Adjust for origin height differences
		vOrigin1.z = vPlayerOrigin.z;
		vOrigin2.z = vPlayerOrigin.z;

		local fLength1 = (vPlayerOrigin - vOrigin1).Length();
		local fLength2 = (vPlayerOrigin - vOrigin2).Length();

		local closest_sector = (fLength1 > fLength2) ? aActivatedSectors[1] : aActivatedSectors[0];
		return closest_sector;
	}
	else
	{
		return aActivatedSectors[0];
	}
	*/
	
	return aActivatedSectors;
}

// ==================================================
// Purpose: Returns the index of the sector that
//          the player is in.
// ==================================================
function CNXCore::FindPlayerSectorIndex(scope)
{
	local sectorIndex = null;

	foreach(ind, sector in m_aHazardZoneScopes)
	{
		if(sector == scope)
		{
			sectorIndex = ind;
		}
	}
	Assert(sectorIndex != null, "Failed to find sector index ID");
	return sectorIndex;
}

// ===========================================================
//    ██████╗ ███████╗██████╗ ██╗   ██╗ ██████╗ 
//    ██╔══██╗██╔════╝██╔══██╗██║   ██║██╔════╝ 
//    ██║  ██║█████╗  ██████╔╝██║   ██║██║  ███╗
//    ██║  ██║██╔══╝  ██╔══██╗██║   ██║██║   ██║
//    ██████╔╝███████╗██████╔╝╚██████╔╝╚██████╔╝
//    ╚═════╝ ╚══════╝╚═════╝  ╚═════╝  ╚═════╝ 
// ===========================================================

function CNXCore::Debug()
{
    local scopeCurrentSector = FindPlayerSectorScope();
	local sectorIndex = FindPlayerSectorIndex(scopeCurrentSector);
    
    printl("Current Sector Location: " + sectorIndex);
}

function CNXCore::ChooseDebug()
{
    local sectorIDA = SelectAttackSectors(1);
    printl( "Chosen attack sector: " + sectorIDA[0] );
}
