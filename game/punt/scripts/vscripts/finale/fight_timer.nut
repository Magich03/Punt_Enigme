// ==================================================
// Copyright LunchHouse Software, 2022
// Purpose: Finale fight timer class
// ==================================================

// TODO: comment out for final finale implementation, this is already defined somewhere in another script
//DoIncludeScript("vs_library", this);

// Enum for easy phase handling
enum currPhase_t
{
	PHASE1,
	PHASE2,
	PHASE3,
	PHASE4,
	TOTAL_PHASES
}

//==========================================
// ████████╗██╗███╗   ███╗███████╗██████╗ 
// ╚══██╔══╝██║████╗ ████║██╔════╝██╔══██╗
//    ██║   ██║██╔████╔██║█████╗  ██████╔╝
//    ██║   ██║██║╚██╔╝██║██╔══╝  ██╔══██╗
//    ██║   ██║██║ ╚═╝ ██║███████╗██║  ██║
//    ╚═╝   ╚═╝╚═╝     ╚═╝╚══════╝╚═╝  ╚═╝                                       
//==========================================
class CFightTimer
{			
	m_nCurrentPhase = currPhase_t.PHASE1;
	
	// Nested Timer Event Table
	//
	// This table stores references to the associated Events on the Event Queue
	// This is done so we can easily cancel the specified events without having to clear the entire queue with VS.EventQueue.Clear(), which
	// may potentially break other parts of the boss fight.
	m_aEventTable = 
	{
		// 5 minutes
		m_aPhase1Events =
		{	
			m_refGlobalPhase1_Timer 	= null,
			
			// Dialouge / Effects
			m_refPhase1_4MinutesVO 		= null,
			m_refPhase1_3MinutesVO 		= null,
			m_refPhase1_2MinutesVO 		= null,
			m_refPhase1_1MinutesVO 		= null,
			m_refPhase1_30SecondsVO 	= null
		},
		
		// 4 minutes
		m_aPhase2Events =
		{
			m_refGlobalPhase2_Timer 	= null,
			
			// Dialouge / Effects
			m_refPhase2_3MinutesVO 		= null,
			m_refPhase2_2MinutesVO 		= null,
			m_refPhase2_1MinutesVO 		= null,
			m_refPhase2_30SecondsVO 	= null
		},
		
		// 3 minutes
		m_aPhase3Events =
		{
			m_refGlobalPhase3_Timer 	= null,
			
			// Dialouge / Effects
			m_refPhase3_2MinutesVO 		= null,
			m_refPhase3_1MinutesVO 		= null,
			m_refPhase3_30SecondsVO 	= null
		},
		
		// 2 minutes
		m_aPhase4Events = 
		{
			m_refGlobalPhase4_Timer		= null,
			
			// Dialouge / Effects
			m_refPhase4_1MinutesVO 		= null,
			m_refPhase4_30SecondsVO 	= null
		}
	}
}

//=======================================================
// ███████╗██╗   ██╗███████╗███╗   ██╗████████╗███████╗
// ██╔════╝██║   ██║██╔════╝████╗  ██║╚══██╔══╝██╔════╝
// █████╗  ██║   ██║█████╗  ██╔██╗ ██║   ██║   ███████╗
// ██╔══╝  ╚██╗ ██╔╝██╔══╝  ██║╚██╗██║   ██║   ╚════██║
// ███████╗ ╚████╔╝ ███████╗██║ ╚████║   ██║   ███████║
// ╚══════╝  ╚═══╝  ╚══════╝╚═╝  ╚═══╝   ╚═╝   ╚══════╝                                             
//=======================================================

// === PHASE 1 ===

function CFightTimer::GlobalPhase1_TimerFunc()
{
    DoEntFire("core", "CallScriptFunction", "CorePostBossTimerEnd", 0.0, null, null)
}

function CFightTimer::Phase1_4MinutesVOFunc()
{
	//TODO: Implement
	printl("!!! 4 MINUTES !!!");
	EntFire("4_warn", "PlaySound");
}

function CFightTimer::Phase1_3MinutesVOFunc()
{
	//TODO: Implement
	printl("!!! 3 MINUTES !!!");
	EntFire("3_warn", "PlaySound");
}

function CFightTimer::Phase1_2MinutesVOFunc()
{
	//TODO: Implement
	printl("!!! 2 MINUTES !!!");
	EntFire("2_warn", "PlaySound");
}

function CFightTimer::Phase1_1MinutesVOFunc()
{
	//TODO: Implement
	printl("!!! 1 MINUTE !!!");
	EntFire("1_warn", "PlaySound");
}

function CFightTimer::Phase1_30SecondsVOFunc()
{
	//TODO: Implement
	printl("!!! 30 SECONDS !!!");
	EntFire("30_warn", "PlaySound");
}

// === PHASE 2 ===

function CFightTimer::GlobalPhase2_TimerFunc()
{
	//TODO: Implement
	GlobalPhase1_TimerFunc();
	
}

function CFightTimer::Phase2_3MinutesVOFunc()
{
	//TODO: Implement
	Phase1_3MinutesVOFunc();
}

function CFightTimer::Phase2_2MinutesVOFunc()
{
	//TODO: Implement
	Phase1_2MinutesVOFunc();
}

function CFightTimer::Phase2_1MinutesVOFunc()
{
	//TODO: Implement
	Phase1_1MinutesVOFunc();
}

function CFightTimer::Phase2_30SecondsVOFunc()
{
	//TODO: Implement
	Phase1_30SecondsVOFunc();
}

// === PHASE 3 ===

function CFightTimer::GlobalPhase3_TimerFunc()
{
	//TODO: Implement
	GlobalPhase1_TimerFunc();
}

function CFightTimer::Phase3_2MinutesVOFunc()
{
	//TODO: Implement
	Phase1_2MinutesVOFunc();
}

function CFightTimer::Phase3_1MinutesVOFunc()
{
	//TODO: Implement
	Phase1_1MinutesVOFunc();
}

function CFightTimer::Phase3_30SecondsVOFunc()
{
	//TODO: Implement
	Phase1_30SecondsVOFunc();
}

// === PHASE 4 ===

function CFightTimer::GlobalPhase4_TimerFunc()
{
	//TODO: Implement
	GlobalPhase1_TimerFunc();
}

function CFightTimer::Phase4_1MinutesVOFunc()
{
	//TODO: Implement
	Phase1_1MinutesVOFunc();
}

function CFightTimer::Phase4_30SecondsVOFunc()
{
	//TODO: Implement
	Phase1_30SecondsVOFunc();
}

// === END EVENTS ===

// ==================================================
// Purpose: Create the events for phase 1.
// ==================================================
function CFightTimer::CreatePhase1Events()
{
	printl("TIMER: Creating phase 1 events");
	EntFire("5_warn", "PlaySound");

	m_aEventTable.m_aPhase1Events.m_refGlobalPhase1_Timer 	= VS.EventQueue.AddEvent( GlobalPhase1_TimerFunc, 300, [this] );
	
	m_aEventTable.m_aPhase1Events.m_refPhase1_4MinutesVO 	= VS.EventQueue.AddEvent( Phase1_4MinutesVOFunc, 60, [this] );
	m_aEventTable.m_aPhase1Events.m_refPhase1_3MinutesVO 	= VS.EventQueue.AddEvent( Phase1_3MinutesVOFunc, 120, [this] );
	m_aEventTable.m_aPhase1Events.m_refPhase1_2MinutesVO 	= VS.EventQueue.AddEvent( Phase1_2MinutesVOFunc, 180, [this] );
	m_aEventTable.m_aPhase1Events.m_refPhase1_1MinutesVO 	= VS.EventQueue.AddEvent( Phase1_1MinutesVOFunc, 240, [this] );
	m_aEventTable.m_aPhase1Events.m_refPhase1_30SecondsVO 	= VS.EventQueue.AddEvent( Phase1_30SecondsVOFunc, 270, [this] );
}

// ==================================================
// Purpose: Create the events for phase 2.
// ==================================================
function CFightTimer::CreatePhase2Events()
{
	printl("TIMER: Creating phase 2 events");
	EntFire("4_warn", "PlaySound");
	
	m_aEventTable.m_aPhase2Events.m_refGlobalPhase2_Timer 	= VS.EventQueue.AddEvent( GlobalPhase2_TimerFunc, 240, [this] );
	
	m_aEventTable.m_aPhase2Events.m_refPhase2_3MinutesVO 	= VS.EventQueue.AddEvent( Phase2_3MinutesVOFunc, 60, [this] );
	m_aEventTable.m_aPhase2Events.m_refPhase2_2MinutesVO 	= VS.EventQueue.AddEvent( Phase2_2MinutesVOFunc, 120, [this] );
	m_aEventTable.m_aPhase2Events.m_refPhase2_1MinutesVO 	= VS.EventQueue.AddEvent( Phase2_1MinutesVOFunc, 180, [this] );
	m_aEventTable.m_aPhase2Events.m_refPhase2_30SecondsVO 	= VS.EventQueue.AddEvent( Phase2_30SecondsVOFunc, 210, [this] );
}

// ==================================================
// Purpose: Create the events for phase 3.
// ==================================================
function CFightTimer::CreatePhase3Events()
{
	printl("TIMER: Creating phase 3 events");
	EntFire("3_warn", "PlaySound");
	
	m_aEventTable.m_aPhase3Events.m_refGlobalPhase3_Timer 	= VS.EventQueue.AddEvent( GlobalPhase3_TimerFunc, 180, [this] );
	
	m_aEventTable.m_aPhase3Events.m_refPhase3_2MinutesVO 	= VS.EventQueue.AddEvent( Phase3_2MinutesVOFunc, 60, [this] );
	m_aEventTable.m_aPhase3Events.m_refPhase3_1MinutesVO 	= VS.EventQueue.AddEvent( Phase3_1MinutesVOFunc, 120, [this] );
	m_aEventTable.m_aPhase3Events.m_refPhase3_30SecondsVO 	= VS.EventQueue.AddEvent( Phase3_30SecondsVOFunc, 150, [this] );
}

function CFightTimer::CreatePhase4Events()
{
	printl("TIMER: Creating phase 4 events");
	EntFire("2_warn", "PlaySound");
	
	m_aEventTable.m_aPhase4Events.m_refGlobalPhase4_Timer	= VS.EventQueue.AddEvent( GlobalPhase4_TimerFunc, 120, [this] );
	
	m_aEventTable.m_aPhase4Events.m_refPhase4_1MinutesVO	= VS.EventQueue.AddEvent( Phase4_1MinutesVOFunc, 60, [this] );
	m_aEventTable.m_aPhase4Events.m_refPhase4_30SecondsVO	= VS.EventQueue.AddEvent( Phase4_30SecondsVOFunc, 90, [this] )
}

// TODO: is this needed?
/*
// ==================================================
// Purpose: Create the events for the fail state
//			(Timer runs out)
// ==================================================
function CFightTimer::CreateFailEvents()
{
	printl("TIMER: Creating fail events");
}
*/

// ==================================================
// Purpose: Cancel the events in a given array.
//
// Inputs:	event_list, the subtable of m_aEventTable
//			that we should clear (e.g. m_aPhase1Events)
// ==================================================
function CFightTimer::ClearEventsFromSubtable(event_SubTable)
{
	foreach(event_Name, event_Reference in event_SubTable)
	{	
		if(event_Reference != null)	//if the event has already been executed, don't do anything
			VS.EventQueue.RemoveEvent( event_Reference );
	}
}

// ==================================================
// Purpose: Cancel the events within the current
//			phase.
// ==================================================
function CFightTimer::ClearEventsFromCurrentPhase()
{
	switch(m_nCurrentPhase)
	{
		case currPhase_t.PHASE1:
			ClearEventsFromSubtable(m_aEventTable.m_aPhase1Events);
			break;
			
		case currPhase_t.PHASE2:
			ClearEventsFromSubtable(m_aEventTable.m_aPhase2Events);
			break;
			
		case currPhase_t.PHASE3:
			ClearEventsFromSubtable(m_aEventTable.m_aPhase3Events);
			break;
			
		case currPhase_t.PHASE4:
			ClearEventsFromSubtable(m_aEventTable.m_aPhase4Events);
			break;
	}
}

// ==================================================
// Purpose: Clear and cancel all of the events.
//			Used for the finale at the very end.
// ==================================================
function CFightTimer::ClearAllEvents()
{
	foreach(subtable in m_aEventTable)
	{
		ClearEventsFromSubtable(subtable);
	}
	
	//m_aEventTable = null;	// no longer needed, so let's clean this massive table up to save some space
	delete m_aEventTable;
}

// ==================================================
// Purpose: Start the timer. What events are created
//			are determined by the current phase.
// ==================================================
function CFightTimer::StartTimer()
{
	switch(m_nCurrentPhase)
	{
		case currPhase_t.PHASE1:
			CreatePhase1Events();
			break;
			
		case currPhase_t.PHASE2:
			CreatePhase2Events();
			break;
			
		case currPhase_t.PHASE3:
			CreatePhase3Events();
			break;
			
		case currPhase_t.PHASE4:
			CreatePhase4Events();
			break;
	}
}

// ==================================================
// Purpose: Pause the timer and cancel any other
//			we may already have queued up.
// ==================================================
function CFightTimer::InterruptTimer()
{	
	ClearEventsFromCurrentPhase();
	
	m_nCurrentPhase += 1;	// increment to the next timer phase
}

// ==================================================
// Purpose: Dump the current event queue.
// ==================================================
function CFightTimer::DebugSpewEventQueue() { VS.EventQueue.Dump(); }

// Global instance of timer class.
::g_FightTimer <- CFightTimer();

// ==================================================
// Purpose: I/O functions for debugging.
// ==================================================
function Start()
{
	g_FightTimer.StartTimer();
}

function Pause()
{
	g_FightTimer.InterruptTimer();
}

function Spew()
{
	g_FightTimer.DebugSpewEventQueue();
}