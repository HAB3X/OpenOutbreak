// The gamepad's own features (controller.h)
#include "controller.h"

#include "cheats.h"
#include "mod_settings.h"

namespace Controller
{
namespace
{
const char* const LightLabels[] = {"The controller's own", "By health", nullptr};
int g_light = -1;
}

void AddSettings()
{
    g_light = ModSettings::Add({"Controls", "Controller", "Light bar colour",
                                "A DualSense's or DualShock 4's light shows your health: green, yellow, then red", LightLabels, 0});
}

void Frame()
{
    static bool lit = false;
    if (g_light < 0 || ModSettings::Choice(g_light) == 0)
    {
        if (lit)
        {
            ps2_set_gamepad_light(-1, 0, 0); // given back to the controller
            lit = false;
        }
        return;
    }
    float health;
    if (!Cheats::PlayerHealth(health))
    {
        if (lit)
        {
            ps2_set_gamepad_light(-1, 0, 0); // no scenario: the controller's own again
            lit = false;
        }
        return;
    }
    lit = true;
    if (health > 0.66f)
    {
        ps2_set_gamepad_light(0, 220, 40);   // fine
    }
    else if (health > 0.33f)
    {
        ps2_set_gamepad_light(255, 190, 0);  // caution
    }
    else
    {
        ps2_set_gamepad_light(255, 20, 0);   // danger
    }
}
}
