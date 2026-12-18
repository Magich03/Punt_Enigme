function AttackThink()
{
	// Don't do anything before the battle begins for now, or if we've just beat it.
	if(c_Core.m_eCurrentPhase == bossPhase_t.PREFIGHT || c_Core.m_eCurrentPhase == bossPhase_t.POSTFIGHT)
	{
		return ATTACK_RETURNTIME;
	}
	else
	{
		if( c_Core.m_eCurrentPhase == bossPhase_t.PHASE1 )
		{
			DoEntFire("core_coil", "Unlock", "", 0, null, null);
			return ATTACK_RETURNTIME;
		}
		if (c_Core.m_eCurrentPhase == bossPhase_t.PHASE_TRANSITION)
		{
			// Don't do anything during a phase transition.
			return ATTACK_RETURNTIME;
		}
		
		// Phase 2
		if( c_Core.m_eCurrentPhase == bossPhase_t.PHASE2 )
		{	
			// This action is only used when we move from the transition to the actual phase.
			if( c_Core.m_eCurrentAction == actionState_t.IDLE )
			{
				// Wait for a bit before we move to the attack phase after we just transitioned.
				if(bIdleExecuteOnce)
				{	
					// Move to the first attack phase after 2 or so seconds.
					printl("Waiting 2 seconds for idle to finish...");
					VS.EventQueue.AddEvent( function() { c_Core.m_eCurrentAction = actionState_t.ATTACKING }, 2.0, this );
					bIdleExecuteOnce = false;
				}
				
				return ATTACK_RETURNTIME;
			}
            
            // TODO: Organize all this with a switch statement?

			if( c_Core.m_eCurrentAction == actionState_t.ATTACKING )
			{
				bEnteredGhost = true;
                bIdleExecuteOnce = true;
                bEnteredCharging = true;
				
				if(bFromGhostToAttack2)
				{
					EntFire("coil_spawner_manager", "RunScriptCode", "DestroyCoils();");
					bFromGhostToAttack2 = false;
				}
				
				printl("Starting Phase 2 attack!");
				
				// NOTE:
				// We will do three attacks.
				// Every attack has a period of build up, discharge, and cooldown.
				// We pass in the total amount of time we want the attack to occur for, i.e. 4 seconds.
				// This is because the CNXCore class can't keep track of time.
				// Each one will have a certain warning time, defined above as a constant.
				
				VS.EventQueue.AddEvent( Phase2Attack, 0.0, [this, ATTACK_PHASE2_TIME] );
				VS.EventQueue.AddEvent( Phase2Attack, ATTACK_PHASE2_DURATION, [this, ATTACK_PHASE2_TIME] );
				VS.EventQueue.AddEvent( Phase2Attack, ATTACK_PHASE2_DURATIONFINAL, [this, ATTACK_PHASE2_TIME] );
				
				VS.EventQueue.AddEvent( function() { c_Core.m_eCurrentAction = actionState_t.GHOST}, (ATTACK_PHASE2_DURATION * 3), this );  
				
				c_Core.m_eCurrentAction = actionState_t.CURR_ATTACKING;
				
				return ATTACK_RETURNTIME;
			}
			
			// Currently Attacking
			if( c_Core.m_eCurrentAction == actionState_t.CURR_ATTACKING )
			{
				return ATTACK_RETURNTIME;
			}
			
			if( c_Core.m_eCurrentAction == actionState_t.GHOST )
			{
				// a more or less idle state.
				if(bEnteredGhost)
				{
					// Wait a bit before we move back to the ATTACKING action.
					printl("Entering ghost phase...");
                    //EntFire( MANAGER_NAME, "RunScriptCode", "SpawnGrabWarpCoils();");
                    EntFire("coil_spawner_manager", "RunScriptCode", "SpawnCoils();");
					
					VS.EventQueue.AddEvent( ChangeStateToAttackPhase2, GHOST_PHASE2_DURATION, this );
					
					bEnteredGhost = false;	// this will get set back to true when we start to attack again.
				}
				
				bFromGhostToAttack2 = true;
				
				return ATTACK_RETURNTIME;
			}
			
			// we enter this state if the player grabs a superposition coil.
			if( c_Core.m_eCurrentAction == actionState_t.CHARGING )
			{
            
				// wait until the player inserts a core or moves onto the next phase.
				if(bEnteredCharging)
				{
                    // Cancel the event that returns us to the attack phase.
                    VS.EventQueue.CancelEventsByInput( ChangeStateToAttackPhase2 );
                    
                    // Spawn the objects that will circle around the core.
                
					// Do whatever.
					printl("Entering cooldown...");
                    
					bEnteredCharging = false;
				}
                
                
				
				return ATTACK_RETURNTIME;
			}
			
			
		}
		
		// Phase 3
        if( c_Core.m_eCurrentPhase == bossPhase_t.PHASE3 )
        {

			if( c_Core.m_eCurrentAction == actionState_t.IDLE )
			{
				// Wait for a bit before we move to the attack phase after we just transitioned.
				if(bIdleExecuteOnce)
				{	
					// Move to the first attack phase after 2 or so seconds.
					printl("Waiting 2 seconds for idle to finish...");
					VS.EventQueue.AddEvent( function() { c_Core.m_eCurrentAction = actionState_t.ATTACKING }, 2.0, this );
					bIdleExecuteOnce = false;
				}
				
				return ATTACK_RETURNTIME;
			}
            
            if( c_Core.m_eCurrentAction == actionState_t.ATTACKING )
			{   
            
                if(bEnteredP3Attack)
                {
                    printl("Starting Phase 3 attack!");
                    
                    // NOTE:
                    // We will do non-stop attacks.
                    // Queue up one attack.
                    // After that attack is finished, we will set bEnteredP3Attack back to true.
                    VS.EventQueue.AddEvent( Phase3Attack, 0, [this, ATTACK_PHASE3_TIME] );
                    VS.EventQueue.AddEvent( SetPhase3AttackState, ATTACK_PHASE3_DURATION, this );
                    
                    bEnteredP3Attack = false;
                    
                }
                
                return ATTACK_RETURNTIME;
 
				
			}
            
            
        }
		
		// Phase 4
	}
	
	return ATTACK_RETURNTIME;
	
}