// ==============================================================
// Copyright LunchHouse Software, 2022
// Purpose: A container for the core.
// ==============================================================

DoIncludeScript("vs_library", this);

DoIncludeScript("finale/CNXCore", this);
DoIncludeScript("finale/CNXHazardZone", this);
DoIncludeScript("finale/CNXPlayer", this);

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
	CHARGED
}
// ===========================================
// END INCLUDES
// ===========================================

// Create the container's instance of CNXCore.
::c_Core <- CNXCore(this, null); // null coil scope for now.

function OnPostSpawn()
{
    // Precache the zone scopes.
    c_Core.PopulateHazardZoneArray();
}

fightStep <- 0

function AdvanceFight()
{
    if (IsAttackingPhase())
    {
        VS.EventQueue.CancelEventsByInput(ChangeStateToAttack)
        StopSectorEffects()
    }
    switch (fightStep)
    {
    case 0:
        fightStep = 1;
        EntFire("@music_script", "CallScriptFunction", "ProgressCycle");
        c_Core.StartPhase1();
        break;
    case 1:
        fightStep = 2;
        EntFire("@music_script", "CallScriptFunction", "ProgressCycle");
        g_FightTimer.InterruptTimer();
        c_Core.Start1to2Transition();
        VS.EventQueue.AddEvent( FinishPhaseTransition, 5.0, [this, fightStep] );
        break;
    case 2:
        fightStep = 3;
        EntFire("@music_script", "CallScriptFunction", "ProgressCycle");
        c_Player.SetHealthAmount(3);
        c_Core.StartPhase2();
        EntFire("relay-phase2-enable_wells", "Trigger");
        g_FightTimer.StartTimer();
        break;
    case 3:
        fightStep = 4;
        EntFire("relay-phase2-disable_wells", "Trigger");
        EntFire("@music_script", "CallScriptFunction", "ProgressCycle");
        c_Core.Start2to3Transition();
        g_FightTimer.InterruptTimer();
        VS.EventQueue.AddEvent( FinishPhaseTransition, 5.0, [this, fightStep] );
        break;
    case 4:
        fightStep = 5;
        EntFire("relay-pass-enable_electric_floor", "Trigger");
        EntFire("@music_script", "CallScriptFunction", "ProgressCycle");
        EntFire("relay-phase3-enable_wells", "Trigger");
        c_Player.SetHealthAmount(3);
        c_Core.StartPhase3();
        g_FightTimer.StartTimer();
        break;
    case 5:
        fightStep = 6;
        c_Core.Start3to4Transition();
        g_FightTimer.InterruptTimer();
        VS.EventQueue.AddEvent( FinishPhaseTransition, 5.0, [this, fightStep] );
        break;
    case 6:
        fightStep = 7;
        c_Player.SetHealthAmount(3);
        c_Core.StartPhase4();
        g_FightTimer.StartTimer();
        break;
    case 7:
        fightStep = 8;
        EntFire("relay-phase3-disable_wells", "Trigger");
        EntFire("@music_script", "CallScriptFunction", "ProgressCycle");
        g_FightTimer.InterruptTimer();
        VS.EventQueue.Clear();
        StopCoreAttacks();
        c_Core.StartFinale();
        break;
    case 8:
    case 9:
        ++fightStep;
        VS.EventQueue.CancelEventsByInput( CorePostBossTimerEnd );
        VS.EventQueue.AddEvent( CorePostBossTimerEnd, 30.0, [this] );
        break;
    }
}

function StopCoreAttacks()
{
    StopSectorEffects()
    EntFire("nx_discharge", "Disable")
    EntFire("relay-pass-disable_electric_floor", "Trigger")
    EntFire("attack_hurt_trigger", "Disable")
    EntFire("attack_chargeSound", "StopSound")
    EntFire("attack_sound", "StopSound")
    EntFire("relay-fake_attack", "Disable")
    foreach (name in ["strike_core", "strike_beam", "pulse_inner", "pulse_outer", "attack_chargeSound", "attack_sound"])
    {
        if (Entities.FindByName(null, name))
            EntFire(name, "Kill")
    }
}

function EndFight(success)
{
    if (fightStep >= 11) return
    if (fightStep < 8 || Entities.FindByName(null, "pulse_inner")) StopCoreAttacks()
    fightStep = success ? 11 : 12
    g_FightTimer.StopTimer()
    VS.EventQueue.CancelEventsByInput(CorePostBossTimerEnd)
    EntFire("core", "RunScriptCode", "VS.EventQueue.Clear()")
    EntFire("arena_sector_*", "TurnOff")
    EntFire("phase2_weird_particles", "Stop")
    EntFire("phase3_weird_particles", "Stop")
    EntFire("warning_light_fake", "TurnOff")
    local p = Entities.FindByClassname(null, "player")
    if (p && success) DoEntFire("final_lock", "ModifySpeed", "0", 0.0, p, self)
    if (p && !success) DoEntFire("!activator", "SetHealth", "0", 1.0, p, self)
    EntFire(success ? "shutdown_complete" : "shutdown_failed", "Trigger")
}

function FinishFight()
{
    EndFight(true)
}

function CorePostBossTimerEnd()
{
    EndFight(false)
}

function BackToMenu()
{
    SendToConsole("disconnect")
}

// The attack cycle rougly goes as follows:
{
/*
Narthex Boss Notes:
GENERAL NOTES:
- Has two shields:
    - Metal shield that rotates around the core
    - An energy overshield 
- Inserting the coil disrupts the energy shield until the next attack. The metal shields remain.
- Punting the core causes damage and progresses to the next phase.
- Energy shield is restored between phases. Core cannot be harmed whilst energy shield is active.
- Once the metal shields start to spin rapidly, the core cannot be harmed in this state unless a pause cube is active.
- Pause cubes do not fully stop the spinning, but slow it down to a point that the core can be fired at. (due to the intense speed, the 'time pause' isn't a full time pause in lore, so on)
- Cubes are reset and fizzled between stages.

CONTROL ROOM (STAGE 00):
- Big 'core shutdown' button (punt panel). It doesn't work. A big punt-beam style effect is played from below the control room.
- Core reacts badly, attacking the room, boss demonstrating how it works, player is safe. Scripted attack that does not real/permanent harm.
- Dialogue states that the shields need to be deactivated first.
- Blast door to the right opens, but gets stuck, requiring punting over.
STAGE 01:
- Has some amount of cover. Attack can only harm the player if they're shot by it out of cover.
- Coil is hovering in the air, roughly static
- Teach the player how to place the coils under pressure. 
- Ideally uses box/button combo with the coil or a punt panel that is out of cover to open the coil socket
- All cubes are fizzled and reset
STAGE 02:
- Use the flip cube to open the coil socket
- Less cover.
- Coil is moving back and forth somewhere.
- All cubes are fizzled and reset
- Core metal shields start to spin wildly, core can no longer be harmed
STAGE 03:
- Coil flying along a path
- Open the coil socket by using a flip cube and a pause cube
- Uses pause cube to stop the boss' metal shield shield from spinning
- All cubes are fizzled and reset
- Metal shields are spinning wildly, and prevent damage
STAGE 04: 
- Pause cube is spawned, floating around the boss in an orbit, with the pause symbol always facing outwards toward the room
- Pause cube slows the core down so it can be hit. This pause cube is potentially on a timer (tick tock noise)
- All cubes are fizzled and reset
BOSS ENDER: 
- Once punted, the core is now strange. The core slows right down, the lights in the room go dark. Doors to the control room re-open.
- Player enters the control room. Doors close.
- Player is told to hit the shutdown button again.
- Punt beam is fired from below the control room again. This time, the core collapses.

TRANSITION TO ENDING
*/
}

// ATTACK TIMES
const ATTACK_PHASE1_DURATION = 6.0;
const ATTACK_PHASE1_TIME = 5.0;
const ATTACK_PHASE1_IDLETIME = 10.0;

const ATTACK_PHASE2_DURATION = 4.5;
const ATTACK_PHASE2_TIME = 4.0;
const ATTACK_PHASE2_IDLETIME = 6.0;

const ATTACK_PHASE3_DURATION = 3.5;	// 7.0
const ATTACK_PHASE3_TIME = 3;		// 6.0
const ATTACK_PHASE3_IDLETIME = 3.5;

//const FrameTime() = 0.03;	// change to 0.01?

bSpawnObjects <- false;
bOutOfControlRoom <- false;
bAfterPickupIdleBegin <- true;

bFirstIdle <- true;

// TODO: Update this with Cay's design changes!
function AttackThink()
{
    if (fightStep >= 11) return 1.0;
	// Don't do anything before the battle begins for now, or if we've just beat it.
	if(c_Core.m_eCurrentPhase == bossPhase_t.PREFIGHT || c_Core.m_eCurrentPhase == bossPhase_t.POSTFIGHT)
		return FrameTime();
	
	//==========================================================
	//	PHASE 1
	//==========================================================
	if( c_Core.m_eCurrentPhase == bossPhase_t.PHASE1 )
	{
		if( c_Core.m_eCurrentAction == actionState_t.IDLE )
		{
			if(bSpawnObjects)
			{
				// spawn the one coil
				EntFire("coil1_particle_weird", "Stop", "", 0.25);
				EntFire("coil1_crackle_loop", "StopSound", "", 0.25);
				EntFire("coil1_spawn_sound", "PlaySound", "", 0.25);
				EntFire("phase1_coil_spawner", "ForceSpawn", "", 0.25);
				
				// Create event to go to attack.
				VS.EventQueue.AddEvent(ChangeStateToAttack, ATTACK_PHASE1_IDLETIME);
			}
			
			c_Core.m_eCurrentAction = actionState_t.CURR_IDLE;
			return FrameTime();
		}
		
		if( c_Core.m_eCurrentAction == actionState_t.CURR_IDLE )
		{
			if(bOutOfControlRoom)
			{
				c_Core.m_eCurrentAction = actionState_t.ATTACKING
				bSpawnObjects= true;
				bOutOfControlRoom = false;
			}
			
			return FrameTime();
		}
		
		if( c_Core.m_eCurrentAction == actionState_t.ATTACKING )
		{
			EntFire("phase1_coil", "Dissolve");
			
			EntFire("coil1_particle_weird", "Start");
			EntFire("coil1_crackle_loop", "PlaySound");

			// Three attacks and one to return to idle
			//VS.EventQueue.AddEvent( Phase2Attack, FrameTime(), [this, ATTACK_PHASE1_TIME] );
			Phase2Attack(ATTACK_PHASE1_TIME);
			VS.EventQueue.AddEvent( Phase2Attack, ATTACK_PHASE1_DURATION, [this, ATTACK_PHASE1_TIME] );
			VS.EventQueue.AddEvent( Phase2Attack, ATTACK_PHASE1_DURATION * 2, [this, ATTACK_PHASE1_TIME] );
			VS.EventQueue.AddEvent(ChangeStateToIdle, ATTACK_PHASE1_DURATION * 3);
			
			c_Core.m_eCurrentAction = actionState_t.CURR_ATTACKING;
			
			return FrameTime();
		}
		
		if( c_Core.m_eCurrentAction == actionState_t.CURR_ATTACKING )
		{
			return FrameTime();
		}
		
		// Idle state that starts right after picking up any of the objects in the area.
		if( c_Core.m_eCurrentAction == actionState_t.PHASE1_AFTER_PICKUP_IDLE )
		{
			if(bAfterPickupIdleBegin)
			{
				// execute once
				bAfterPickupIdleBegin = false;
			}
			
			return FrameTime();
		}
		
	}
	
	//==========================================================
	//	PHASE 2
	//==========================================================
	if( c_Core.m_eCurrentPhase == bossPhase_t.PHASE2 )
	{
		if( c_Core.m_eCurrentAction == actionState_t.IDLE )
		{
			if(bFirstIdle)
			{
				printl("First idle...");
				ChangeStateToAttack();
				bFirstIdle = false;
			}
			else
			{
				// Spawn the coil and flip cube
				// TODO: break into two seperate EntFire calls so they don't spawn all at once?
				EntFire("phase2_weird_particles", "Stop");
				EntFire("phsae2_crackle_loop", "StopSound");
				EntFire("relay-dbg-spawn_phsae2_objs", "Trigger");
				VS.EventQueue.AddEvent(ChangeStateToAttack, ATTACK_PHASE2_IDLETIME);
				c_Core.m_eCurrentAction = actionState_t.CURR_IDLE;
			}
			
			return FrameTime();
		}
		
		if( c_Core.m_eCurrentAction == actionState_t.CURR_IDLE )
		{
			return FrameTime();
		}
		
		if( c_Core.m_eCurrentAction == actionState_t.ATTACKING )
		{
			EntFire("phase2_weird_particles", "Start");
			EntFire("phsae2_crackle_loop", "PlaySound");
			EntFire("relay-dbg-kill_phsae2_objs", "Trigger");
			
			// Three attacks and one to return to idle
			//VS.EventQueue.AddEvent( Phase2Attack, FrameTime(), [this, ATTACK_PHASE2_TIME] );
			Phase2Attack(ATTACK_PHASE2_TIME);
			VS.EventQueue.AddEvent( Phase2Attack, ATTACK_PHASE2_DURATION, [this, ATTACK_PHASE2_TIME] );
			VS.EventQueue.AddEvent( Phase2Attack, ATTACK_PHASE2_DURATION * 2, [this, ATTACK_PHASE2_TIME] );
			VS.EventQueue.AddEvent(ChangeStateToIdle, ATTACK_PHASE2_DURATION * 3);
		
			c_Core.m_eCurrentAction = actionState_t.CURR_ATTACKING;
			return FrameTime();
		}
		
		if( c_Core.m_eCurrentAction == actionState_t.CURR_ATTACKING )
		{
			return FrameTime();
		}
		
		if( c_Core.m_eCurrentAction == actionState_t.PHASE2_AFTER_PICKUP_IDLE )
		{
			return FrameTime();
		}
	}
	
	//==========================================================
	//	PHASE 3
	//==========================================================
	if( c_Core.m_eCurrentPhase == bossPhase_t.PHASE3 )
	{
		if( c_Core.m_eCurrentAction == actionState_t.IDLE )
		{
			if(bFirstIdle)
			{
				printl("First idle...");
				ChangeStateToAttack();
				bFirstIdle = false;
			}
			else
			{
				// Spawn the coil, flip, and pause
				
				EntFire("phase3_weird_particles", "Stop");
				EntFire("phase3_crackle_loop", "StopSound");
				
				EntFire("relay-dbg-spawn_phase3_objs", "Trigger");
				VS.EventQueue.AddEvent(ChangeStateToAttack, ATTACK_PHASE3_IDLETIME);
				c_Core.m_eCurrentAction = actionState_t.CURR_IDLE;
			}
			
			return FrameTime();
			
		}
		
		if( c_Core.m_eCurrentAction == actionState_t.CURR_IDLE )
		{
			return FrameTime();
		}
		
		if( c_Core.m_eCurrentAction == actionState_t.ATTACKING )
		{
			EntFire("relay-dbg-kill_phase3_objs", "Trigger");
			
			EntFire("phase3_weird_particles", "Start");
			EntFire("phase3_crackle_loop", "PlaySound");
			
			// Three attacks and one to return to idle
			//VS.EventQueue.AddEvent( Phase2Attack, FrameTime(), [this, ATTACK_PHASE3_TIME] );
			Phase2Attack(ATTACK_PHASE3_TIME);
			VS.EventQueue.AddEvent( Phase2Attack, ATTACK_PHASE3_DURATION, [this, ATTACK_PHASE3_TIME] );
			VS.EventQueue.AddEvent( Phase2Attack, ATTACK_PHASE3_DURATION * 2, [this, ATTACK_PHASE3_TIME] );
			VS.EventQueue.AddEvent(ChangeStateToIdle, ATTACK_PHASE3_DURATION * 3);
		
			c_Core.m_eCurrentAction = actionState_t.CURR_ATTACKING;
			return FrameTime();
		}
		
		if( c_Core.m_eCurrentAction == actionState_t.CURR_ATTACKING )
		{
			return FrameTime();
		}
		
		if( c_Core.m_eCurrentAction == actionState_t.PHASE3_AFTER_PICKUP_IDLE )
		{
			return FrameTime();
		}
	}
	
	//==========================================================
	//	PHASE 4
	//==========================================================
	if( c_Core.m_eCurrentPhase == bossPhase_t.PHASE4 )
	{
		if( c_Core.m_eCurrentAction == actionState_t.IDLE )
		{
			EntFire("phase4-pause_maker", "ForceSpawn");
			c_Core.m_eCurrentAction = actionState_t.CURR_IDLE;
			return FrameTime();
		}
		
		if( c_Core.m_eCurrentAction == actionState_t.CURR_IDLE )
		{
			return FrameTime();
		}
	}	
	
}

// A list of selected sectors. Defined as such so that the EventQueue can use it as a function parameter. Used for both phase 2 and 3.
aSelected <- null;

// Shared attack function
attackAim <- null

function IsAttackingPhase()
{
    return fightStep == 1 || fightStep == 3 || fightStep == 5
}

function StopSectorEffects()
{
    foreach (sector in c_Core.m_aHazardZoneScopes)
        if (sector != null) sector.FireCleanupRelay()
    EntFire("attack_chargeSound", "StopSound")
    attackAim = null
}

function FireCoreBeam(target, player)
{
    local center = Vector(0, 0, 704)
    local dir = target - center
    if (dir.Length() < 355) return
    local source = center + dir * (340.0 / dir.Length())
    local hit = TraceLine(source, target, player)
    local contact = source + (target - source) * hit
    local offset = dir * (1.0 / dir.Length())
    foreach (name in ["nx_origin", "nx_cap", "nx_impact", "nx_burn", "nx_flash", "nx_hotmetal"])
    {
        local e = Entities.FindByName(null, name)
        if (!e) return
        if (name == "nx_origin") e.SetOrigin(center + offset * 210)
        else if (name == "nx_cap") e.SetOrigin(center + offset * 258)
        else if (name == "nx_flash") e.SetOrigin(contact - offset * 18)
        else e.SetOrigin(contact - offset * 2)
    }
    EntFire("nx_discharge", "Trigger")
}

function AttackShared(sectors)
{
    if (!IsAttackingPhase() || attackAim == null) return
    foreach (sector in sectors) sector.FireAttackRelay()
	DoEntFire("attack_chargeSound", "Volume", "0", 0, null, null);
	DoEntFire("attack_sound", "PlaySound", "", 0, null, null);
	
	local bInAttackArea = false;
	local arrPlayerLocations = c_Core.FindPlayerSectorScope();
	
	foreach(ind, sector in sectors)
	{
        foreach(location in arrPlayerLocations)
		{
			if(sector == location)
			{
				bInAttackArea = true;
				break;
			}
		}
	}
	
	local victim = Entities.FindByClassname(null, "player")
    if (!victim) return
    local target = bInAttackArea ? victim.GetOrigin() + Vector(0, 0, 28) : attackAim
    FireCoreBeam(target, victim)

    if(bInAttackArea)
	{
		local player = Entities.FindByClassname(null, "player");
		local vPlayerOrigin = player.GetOrigin();
		
		vPlayerOrigin += Vector(0, 0, 28);	// trace to around the middle of the player
		
		local vPointOrigin = Vector(0, 0, 704);
		
		// ugh
		//TODO: less binary method of checking if the player is in cover?
		local traced_sheilds = TraceLine(vPointOrigin, vPlayerOrigin, EntityGroup[2]);
		local traced_core = TraceLine(vPointOrigin, vPlayerOrigin, EntityGroup[0]);
		local traced_energysheild = TraceLine(vPointOrigin, vPlayerOrigin, EntityGroup[1]);
		
		if(traced_sheilds == 1 || traced_core == 1 || traced_energysheild == 1)
		{
			EntFire("attack_hurt_trigger", "Enable");
			EntFire("attack_hurt_trigger", "Disable", "", 0.25);
			
			EntFire("attack_shake", "StartShake");
			
			c_Player.SubtractHealth();
            
			// The player's health has reached 0, end the fight.
			if(c_Player.m_nHealth == 0)
				EntFire("player", "SetHealth", "0");
		}
		else
		{
			EntFire("attack_shake_cover", "StartShake");
		}
	}
}

//==========================================================
//    ██████╗ ██╗  ██╗ █████╗ ███████╗███████╗    ██████╗ 
//    ██╔══██╗██║  ██║██╔══██╗██╔════╝██╔════╝    ╚════██╗
//    ██████╔╝███████║███████║███████╗█████╗       █████╔╝
//    ██╔═══╝ ██╔══██║██╔══██║╚════██║██╔══╝      ██╔═══╝ 
//    ██║     ██║  ██║██║  ██║███████║███████╗    ███████╗
//    ╚═╝     ╚═╝  ╚═╝╚═╝  ╚═╝╚══════╝╚══════╝    ╚══════╝
//==========================================================
// ent_fire core RunScriptCode "Phase2Attack(5)"
function Phase2Attack(fTotalAttackTime)
{
	local fWarmupTime = fTotalAttackTime * 0.5;		// 50% of the attack time will be a warmup.
	local fCooldownTime = fWarmupTime + 0.35;		//GREGTODO: Make this sooner?
	
	// Pick our attack sectors.
	// For phase 2 attacks, we will simply pick 3 sectors near the player.
	// Right now, this just picks one for now.
	aSelected = c_Core.SelectAttackSectors(3);
	
	//VS.EventQueue.AddEvent( Phase2Warmup, FrameTime(), [this, aSelected] );
	Phase2Warmup(aSelected);
	VS.EventQueue.AddEvent( Phase2PerformAttack, fWarmupTime, [this, aSelected] );
	VS.EventQueue.AddEvent( Phase2Cooldown, fCooldownTime, [this, aSelected] );
}

function Phase2Warmup(sectors)
{
    if (!IsAttackingPhase()) return
    local player = Entities.FindByClassname(null, "player")
    if (!player) return
    attackAim = player.GetOrigin() + Vector(0, 0, 28)
	// Play the charge sound
	DoEntFire("attack_chargeSound", "Volume", "10", 0, null, null);
	DoEntFire("attack_chargeSound", "PlaySound", "", 0, null, null);

	// Start warning the player.
	foreach(ind, sector in sectors)
	{
		sector.FireWarnRelay();
	}
}

function Phase2PerformAttack(sectors)
{
	AttackShared(sectors)
}

function Phase2Cooldown(sectors)
{
	foreach(ind, sector in sectors)
	{
		sector.FireCleanupRelay();
	}
	
	aSelected = null;
} 

//==========================================================
//    ██████╗ ██╗  ██╗ █████╗ ███████╗███████╗    ██████╗ 
//    ██╔══██╗██║  ██║██╔══██╗██╔════╝██╔════╝    ╚════██╗
//    ██████╔╝███████║███████║███████╗█████╗       █████╔╝
//    ██╔═══╝ ██╔══██║██╔══██║╚════██║██╔══╝       ╚═══██╗
//    ██║     ██║  ██║██║  ██║███████║███████╗    ██████╔╝
//    ╚═╝     ╚═╝  ╚═╝╚═╝  ╚═╝╚══════╝╚══════╝    ╚═════╝ 
//==========================================================

function Phase3Attack(fTotalAttackTime)
{
    local fWarmupTime = fTotalAttackTime * 0.75;		// 50% of the attack time will be a warmup.
	local fCooldownTime = fWarmupTime + 0.35;           // clean up after 0.35 seconds
    
    // For phase 3, we will select 5 sectors
    aSelected = c_Core.SelectAttackSectors(5);
    
    //VS.EventQueue.AddEvent( Phase3Warmup, FrameTime(), [this, aSelected] );
	Phase2Warmup(aSelected);
	VS.EventQueue.AddEvent( Phase3PerformAttack, fWarmupTime, [this, aSelected] );
	VS.EventQueue.AddEvent( Phase3Cooldown, fCooldownTime, [this, aSelected] );
}

function Phase3Warmup(sectors)
{
    // Play the charge sound
	DoEntFire("attack_chargeSound", "Volume", "10", 0, null, null);
	DoEntFire("attack_chargeSound", "PlaySound", "", 0, null, null);
    
    EntFire( "shield_controller_script", "RunScriptCode", "SetShieldSpeed(0.1);" );

	// Start warning the player.
	foreach(ind, sector in sectors)
	{
		sector.FireWarnRelay();
	}

}

function Phase3PerformAttack(sectors)
{
    AttackShared(sectors);
}

function Phase3Cooldown(sectors)
{
    foreach(ind, sector in sectors)
	{
		sector.FireCleanupRelay();
	}
	
	aSelected = null;
}

//==========================================================================

function OnPuzzleObjectLost()
{
    if (!IsAttackingPhase()) return
    local action = c_Core.m_eCurrentAction
    if (action != actionState_t.CURR_IDLE &&
        action != actionState_t.PHASE1_AFTER_PICKUP_IDLE &&
        action != actionState_t.PHASE2_AFTER_PICKUP_IDLE &&
        action != actionState_t.PHASE3_AFTER_PICKUP_IDLE) return

    c_Core.m_eCurrentAction = actionState_t.COOLDOWN
    VS.EventQueue.CancelEventsByInput(ChangeStateToAttack)
    if (c_Core.m_eCurrentPhase == bossPhase_t.PHASE2)
    {
        EntFire("relay-dbg-spawn_phsae2_objs", "CancelPending")
        EntFire("relay-dbg-kill_phsae2_objs", "Trigger")
    }
    else if (c_Core.m_eCurrentPhase == bossPhase_t.PHASE3)
    {
        EntFire("relay-dbg-spawn_phase3_objs", "CancelPending")
        EntFire("relay-dbg-kill_phase3_objs", "Trigger")
    }
    VS.EventQueue.AddEvent(ChangeStateToAttack, 2.0, [this])
}

function ChangeStateToAttack()
{
    c_Core.m_eCurrentAction = actionState_t.ATTACKING;
}

function ChangeStateToIdle()
{
    c_Core.m_eCurrentAction = actionState_t.IDLE;
}

function EndFightFailure()
{
    printl("Fight failed!");
    
    EntFire( "fail", "PlaySound", "" );
        
	// We don't have a dedicated fail state right now, so let's just enter the pre-fight phase.
    c_Core.m_eCurrentPhase = bossPhase_t.PREFIGHT;
	
    //VS.EventQueue.Clear();
    VS.EventQueue.Dump();
}

function StartAttackCycle()
{
    if (fightStep == 0) AdvanceFight();
}

function FinishPhaseTransition(step)
{
    if (fightStep == step) AdvanceFight();
}

function ResumeAttackCycle()
{
    if (fightStep == 1 || fightStep == 3 || fightStep == 5 || fightStep == 7 || fightStep == 8 || fightStep == 9)
        AdvanceFight();
}
