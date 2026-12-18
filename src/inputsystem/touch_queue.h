#ifndef TOUCH_QUEUE_H
#define TOUCH_QUEUE_H

#include "inputsystem/itouchinput.h"
#include <array>
#include <cstdint>
#include <cmath>

class CTouchQueue
{
public:
    void Push( TouchInputType_t type, int64_t device, int64_t finger, float x, float y, float dx, float dy )
    {
        if ( !std::isfinite(x) || !std::isfinite(y) || !std::isfinite(dx) || !std::isfinite(dy) )
            return;
        if ( m_Count == m_Events.size() )
            Cancel();
        int slot = -1;
        for ( int i = 0; i < (int)m_Fingers.size(); ++i )
            if ( m_Fingers[i].active && m_Fingers[i].device == device && m_Fingers[i].id == finger )
                slot = i;
        if ( type == TOUCH_INPUT_DOWN )
        {
            if ( slot >= 0 ) return;
            for ( int i = 0; i < (int)m_Fingers.size(); ++i )
                if ( !m_Fingers[i].active ) { slot = i; break; }
            if ( slot < 0 ) return;
            m_Fingers[slot] = { true, device, finger, x, y };
            dx = dy = 0;
        }
        if ( slot < 0 ) return;
        auto &state = m_Fingers[slot];
        state.x = x; state.y = y;
        Append( { type, slot, x, y, dx, dy } );
        if ( type == TOUCH_INPUT_UP ) state.active = false;
    }

    bool Pop( TouchInputEvent_t &event )
    {
        if ( !m_Count ) return false;
        event = m_Events[m_Read];
        m_Read = (m_Read + 1) % m_Events.size();
        --m_Count;
        return true;
    }

    void Cancel()
    {
        m_Read = m_Count = 0;
        // Release every slot: an unconsumed up event may have been discarded.
        for ( int i = 0; i < (int)m_Fingers.size(); ++i )
        {
            auto &state = m_Fingers[i];
            Append( { TOUCH_INPUT_UP, i, state.x, state.y, 0, 0 } );
            state.active = false;
        }
    }

private:
    struct Finger { bool active = false; int64_t device = 0, id = 0; float x = 0, y = 0; };
    void Append( const TouchInputEvent_t &event )
    {
        m_Events[(m_Read + m_Count) % m_Events.size()] = event;
        ++m_Count;
    }
    std::array<Finger, 10> m_Fingers{};
    std::array<TouchInputEvent_t, 256> m_Events{};
    size_t m_Read = 0, m_Count = 0;
};
#endif
