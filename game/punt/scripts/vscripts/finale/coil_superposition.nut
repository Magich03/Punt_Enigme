// ==================================================
// Copyright LunchHouse Software, 2022
// Purpose: A coil that is in a superposition state.
// ==================================================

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

// Are we being held by the player right now?
bGrabbedFromCore <- false;
bHeldByPlayer <- false;
bInserted <- false;

socket_trigger <- null;

bCurrentlyPowered <- false;

nEnabledSkin <- 0;
nDisabledSkin <- 12;	// this skin will be different depending on the type of coil (mono or timed)

// -------- Output Connections --------
self.ConnectOutput( "OnFullyActivated", "CoilActivate" );
self.ConnectOutput( "OnFullyDischarged", "CoilDeactivate" );

function CacheSocketTrigger(name)   { socket_trigger = name; }

function ClearSocketTrigger()       { socket_trigger = null; }

function CoilActivate()
{
    Assert( (socket_trigger != null), "No corresponding socket trigger found! Make sure the coil is locked first!" );
    
    bCurrentlyPowered = true;
	
    EntFireByHandle( socket_trigger, "FireUser1", "", 0, null, null);
}

function CoilDeactivate()
{
    Assert( (socket_trigger != null), "No corresponding socket trigger found! Did the coil deactivate outside of a trigger?" );
    
    // If we are removed from the socket, and we are unpowered, don't do anything.
    if (bCurrentlyPowered == true)
    {
        EntFireByHandle( socket_trigger, "FireUser2", "", 0, null, null);
        bCurrentlyPowered = false;
    }
}

function SetEnabledSkin()
{
	EntFireByHandle( self, "Skin", "" + nEnabledSkin, 0, null, null); 
}

function SetDisabledSkin()
{
	EntFireByHandle( self, "Skin", "" + nDisabledSkin, 0, null, null);
}

function OnPostSpawn()
{
    EntFireByHandle( self, "Lock", "", 0, null, null );
}

// Output hook for when we are grabbed.
self.ConnectOutput( "OnPickedUp", "OnCoilGrabbed" );
function OnCoilGrabbed()
{
	if( c_Core.m_eCurrentPhase == bossPhase_t.PHASE1 )
	{
		if( c_Core.m_eCurrentAction == actionState_t.CURR_IDLE )
		{
			EntFire("core", "RunScriptCode", "VS.EventQueue.CancelEventsByInput(ChangeStateToAttack);");
			
			c_Core.m_eCurrentAction = actionState_t.PHASE1_AFTER_PICKUP_IDLE;
		}
	}
	
	if( c_Core.m_eCurrentPhase == bossPhase_t.PHASE2 )
	{
		if( c_Core.m_eCurrentAction == actionState_t.CURR_IDLE )
		{
			EntFire("core", "RunScriptCode", "VS.EventQueue.CancelEventsByInput(ChangeStateToAttack);");
		
			c_Core.m_eCurrentAction = actionState_t.PHASE2_AFTER_PICKUP_IDLE;
		}
	}
	
	if( c_Core.m_eCurrentPhase == bossPhase_t.PHASE3 )
	{
		if( c_Core.m_eCurrentAction == actionState_t.CURR_IDLE )
		{
			EntFire("core", "RunScriptCode", "VS.EventQueue.CancelEventsByInput(ChangeStateToAttack);");
		
			c_Core.m_eCurrentAction = actionState_t.PHASE3_AFTER_PICKUP_IDLE;
		}
	}
	
}

// TODO: visual effects
function DestroySelf()
{
    self.Destroy();
}

function DestroySelfPit()
{
    EntFire("core", "CallScriptFunction", "OnPuzzleObjectLost")
    if (c_Core.m_eCurrentPhase == bossPhase_t.PHASE1)
        self.Destroy()
}

// TODO: visual effects
function DestroySelfDissolve()
{	
	self.Destroy();
}