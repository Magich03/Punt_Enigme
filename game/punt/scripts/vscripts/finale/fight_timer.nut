// ==================================================
// Copyright LunchHouse Software, 2022
// Purpose: Finale fight timer class
// ==================================================

enum currPhase_t
{
	PHASE1,
	PHASE2,
	PHASE3,
	PHASE4,
	TOTAL_PHASES
}

class CFightTimer
{
    m_nCurrentPhase = currPhase_t.PHASE1;
    m_bRunning = false;
    m_nLastWarning = 301;
    m_Events = null;

    constructor()
    {
        m_Events = [];
    }

    function Announce(phase, seconds, target)
    {
        if (!m_bRunning || phase != m_nCurrentPhase || seconds >= m_nLastWarning)
            return;

        m_nLastWarning = seconds;
        DoEntFire(target, "PlaySound", "", 0.0, null, null);
    }

    function Expire(phase)
    {
        if (!m_bRunning || phase != m_nCurrentPhase)
            return;

        StopTimer();
        DoEntFire("core", "CallScriptFunction", "CorePostBossTimerEnd", 0.0, null, null);
    }

    function StartTimer()
    {
        if (m_bRunning || m_nCurrentPhase >= currPhase_t.TOTAL_PHASES)
            return;

        m_bRunning = true;
        local phase = m_nCurrentPhase;
        local duration = [300, 240, 180, 120][phase];

        // Phase limits reset, but the spoken countdown spans the whole fight.
        foreach (seconds in [300, 240, 180, 120, 60, 30])
        {
            if (seconds > duration || seconds >= m_nLastWarning)
                continue;

            local target = seconds == 30 ? "30_warn" : (seconds / 60) + "_warn";
            if (seconds == duration)
                Announce(phase, seconds, target);
            else
                m_Events.append(VS.EventQueue.AddEvent(Announce, duration - seconds, [this, phase, seconds, target]));
        }
        m_Events.append(VS.EventQueue.AddEvent(Expire, duration, [this, phase]));
    }

    function ClearAllEvents()
    {
        m_bRunning = false;
        foreach (event in m_Events)
            if (event != null) VS.EventQueue.RemoveEvent(event);
        m_Events.clear();
    }

    function InterruptTimer()
    {
        if (!m_bRunning)
            return;

        ClearAllEvents();
        ++m_nCurrentPhase;
    }

    function StopTimer()
    {
        ClearAllEvents();
        m_nCurrentPhase = currPhase_t.TOTAL_PHASES;
    }

    function DebugSpewEventQueue() { VS.EventQueue.Dump(); }
}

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