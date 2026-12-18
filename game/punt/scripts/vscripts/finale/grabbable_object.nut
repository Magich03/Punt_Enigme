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

self.ConnectOutput( "OnPhysGunPickup", "OnObjectGrabbed" );
function OnObjectGrabbed()
{	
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
}

// TODO: visual effects
function DestroySelfDissolve()
{	
	self.Destroy();
}