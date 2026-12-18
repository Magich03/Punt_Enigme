#ifndef ITOUCHINPUT_H
#define ITOUCHINPUT_H

enum TouchInputType_t
{
    TOUCH_INPUT_DOWN,
    TOUCH_INPUT_UP,
    TOUCH_INPUT_MOTION,
};

struct TouchInputEvent_t
{
    TouchInputType_t type;
    int finger;
    float x, y, dx, dy;
};

#define TOUCH_INPUT_INTERFACE_VERSION "TouchInputSystem001"

class ITouchInputSystem
{
public:
    virtual bool PollTouchEvent( TouchInputEvent_t &event ) = 0;
    virtual void CancelTouches() = 0;
};

#endif
