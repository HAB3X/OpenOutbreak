// --joy's test joystick: one of SDL's virtual joysticks with no gamepad mapping of its own (so the generic one in padmap.h is
// what a headless run plays through), pressed at the times the script gives. For runs with no gamepad and no window in front.
#include "runtime.h"

#include <SDL3/SDL.h>

#include <cstdlib>
#include <cstring>

namespace Ps2
{
namespace
{
constexpr int Buttons = 12, Axes = 4;
SDL_JoystickID g_id = 0;
SDL_Joystick* g_joystick = nullptr;
}

void TestPadUpdate(double t, bool pumpEvents)
{
    if (g_options.joy.empty())
    {
        return;
    }
    if (g_joystick == nullptr)
    {
        if (!SDL_InitSubSystem(SDL_INIT_GAMEPAD))
        {
            Log("--joy: no gamepads: %s", SDL_GetError());
            g_options.joy.clear();
            return;
        }
        SDL_VirtualJoystickDesc desc;
        SDL_INIT_INTERFACE(&desc);
        desc.type = SDL_JOYSTICK_TYPE_UNKNOWN;
        desc.vendor_id = 0x7e57;
        desc.product_id = 0x0001;
        desc.naxes = Axes;
        desc.nbuttons = Buttons;
        desc.nhats = 1;
        desc.name = "OpenOutbreak test pad";
        g_id = SDL_AttachVirtualJoystick(&desc);
        g_joystick = g_id != 0 ? SDL_OpenJoystick(g_id) : nullptr;
        if (g_joystick == nullptr)
        {
            Log("--joy: no test joystick: %s", SDL_GetError());
            g_options.joy.clear();
            return;
        }
    }
    bool buttons[Buttons] = {};
    int axes[Axes] = {};
    int hat = 0;
    for (const Options::JoyPress& p : g_options.joy)
    {
        if (t < p.at || t >= p.at + p.hold)
        {
            continue;
        }
        for (const std::string& control : p.controls)
        {
            const int n = atoi(control.c_str() + 1);
            if (control[0] == 'b' && n >= 0 && n < Buttons)
            {
                buttons[n] = true;
            }
            else if (control[0] == 'h')
            {
                hat |= n;
            }
            else if (control[0] == 'a' && n >= 0 && n < Axes && control.find('=') != std::string::npos)
            {
                axes[n] = atoi(control.c_str() + control.find('=') + 1);
            }
            else
            {
                Log("--joy: no control \"%s\"", control.c_str());
            }
        }
    }
    for (int b = 0; b < Buttons; b++)
    {
        SDL_SetJoystickVirtualButton(g_joystick, b, buttons[b]);
    }
    for (int a = 0; a < Axes; a++)
    {
        SDL_SetJoystickVirtualAxis(g_joystick, a, static_cast<Sint16>(axes[a]));
    }
    SDL_SetJoystickVirtualHat(g_joystick, 0, static_cast<Uint8>(hat));
    // With no window the run has no event loop: the gamepad's own events are taken here
    if (pumpEvents)
    {
        SDL_Event e;
        SDL_PumpEvents();
        while (SDL_PollEvent(&e))
        {
            InputEvent(e);
        }
    }
}
}
