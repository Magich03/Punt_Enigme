#include "inputsystem.h"
#include "touch_queue.h"
#include "SDL.h"
#include "tier0/icommandline.h"
#include <mutex>

class CTouchInputSystem : public ITouchInputSystem
{
public:
    bool PollTouchEvent( TouchInputEvent_t &event ) override
    {
        std::lock_guard<std::mutex> lock(m_Mutex);
        return m_Queue.Pop(event);
    }
    void CancelTouches() override
    {
        std::lock_guard<std::mutex> lock(m_Mutex);
        m_Queue.Cancel();
    }
    static int Watch( void *context, SDL_Event *event )
    {
        auto &self = *static_cast<CTouchInputSystem *>(context);
        std::lock_guard<std::mutex> lock(self.m_Mutex);
        if ( event->type == SDL_APP_WILLENTERBACKGROUND ||
             (event->type == SDL_WINDOWEVENT && event->window.event == SDL_WINDOWEVENT_FOCUS_LOST) )
        {
            self.m_Focused = false;
            self.m_Queue.Cancel();
        }
        else if ( event->type == SDL_APP_DIDENTERFOREGROUND ||
                  (event->type == SDL_WINDOWEVENT && event->window.event == SDL_WINDOWEVENT_FOCUS_GAINED) )
            self.m_Focused = true;
        else if ( self.m_Focused && (event->type == SDL_FINGERDOWN || event->type == SDL_FINGERUP || event->type == SDL_FINGERMOTION) )
        {
            const auto &f = event->tfinger;
            const auto type = event->type == SDL_FINGERDOWN ? TOUCH_INPUT_DOWN :
                event->type == SDL_FINGERUP ? TOUCH_INPUT_UP : TOUCH_INPUT_MOTION;
            self.m_Queue.Push(type, f.touchId, f.fingerId, f.x, f.y, f.dx, f.dy);
        }
        return 1;
    }
    void Start()
    {
        if (m_Started || CommandLine()->FindParm("-notouch")) return;
        m_Focused = true;
        SDL_AddEventWatch(Watch, this);
        m_Started = true;
    }
    void Stop()
    {
        if (m_Started) SDL_DelEventWatch(Watch, this);
        m_Started = false;
        CancelTouches();
    }
private:
    CTouchQueue m_Queue;
    std::mutex m_Mutex;
    bool m_Started = false, m_Focused = true;
};

static CTouchInputSystem s_TouchInput;
EXPOSE_SINGLE_INTERFACE_GLOBALVAR(CTouchInputSystem, ITouchInputSystem,
    TOUCH_INPUT_INTERFACE_VERSION, s_TouchInput);

void CInputSystem::InitializeTouch() { s_TouchInput.Start(); }
void CInputSystem::ShutdownTouch() { s_TouchInput.Stop(); }
