#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace portal2_android
{
enum TouchButton : uint32_t
{
    PortalBlue = 1, PortalOrange = 2, Jump = 4, Use = 8, Duck = 16, Menu = 32
};
struct TouchButtonRegion { float x, y; uint32_t button; };
constexpr TouchButtonRegion TouchButtons[] = {
    {0.72f, 0.42f, PortalBlue}, {0.9f, 0.42f, PortalOrange},
    {0.9f, 0.76f, Jump}, {0.74f, 0.76f, Use}, {0.58f, 0.76f, Duck}, {0.94f, 0.1f, Menu}
};
struct TouchState
{
    float side = 0, forward = 0;
    float lookX = 0, lookY = 0;
    uint32_t buttons = 0;
};

class TouchControls
{
    enum Role { Empty, Joystick, Look, Button };
    struct Finger
    {
        int id = -1;
        Role role = Empty;
        float x = 0, y = 0, originX = 0, originY = 0;
        uint32_t button = 0;
    };
    std::array<Finger, 10> fingers{};
    TouchState state;

public:
    void Reset() { fingers = {}; state = {}; }
    const TouchState &State() const { return state; }
    void ConsumeLook() { state.lookX = state.lookY = 0; }

    void Down(int id, float x, float y)
    {
        for (auto &finger : fingers) if (finger.id == id) return;
        for (auto &finger : fingers)
        {
            if (finger.role != Empty) continue;
            finger.id = id;
            finger.x = finger.originX = x;
            finger.y = finger.originY = y;
            for (const auto &region : TouchButtons)
            {
                if (std::abs(x - region.x) < 0.055f && std::abs(y - region.y) < 0.09f)
                {
                    finger.role = Button;
                    finger.button = region.button;
                    UpdateButtons();
                    return;
                }
            }
            const Role role = x < 0.42f && y > 0.35f ? Joystick : Look;
            for (const auto &other : fingers)
                if (other.role == role) { finger = {}; return; }
            finger.role = role;
            return;
        }
    }

    void Move(int id, float x, float y)
    {
        for (auto &finger : fingers)
        {
            if (finger.id != id || finger.role == Empty) continue;
            if (finger.role == Joystick)
            {
                float sx = (x - finger.originX) / 0.09f;
                float sy = (finger.originY - y) / 0.16f;
                const float length = std::sqrt(sx * sx + sy * sy);
                if (length > 1) { sx /= length; sy /= length; }
                state.side = sx;
                state.forward = sy;
            }
            else if (finger.role == Look)
            {
                state.lookX += x - finger.x;
                state.lookY += y - finger.y;
            }
            finger.x = x; finger.y = y;
            return;
        }
    }

    void Up(int id)
    {
        for (auto &finger : fingers)
        {
            if (finger.id != id) continue;
            if (finger.role == Joystick) state.side = state.forward = 0;
            finger = {};
        }
        UpdateButtons();
    }

private:
    void UpdateButtons()
    {
        state.buttons = 0;
        for (const auto &finger : fingers) if (finger.role == Button) state.buttons |= finger.button;
    }
};
}
