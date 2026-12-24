#include "shadow_quality.h"

#include "mod_settings.h"

#include "ps2/runtime.h"

namespace ShadowQuality
{
namespace
{
const char* const Choices[] = {"Original", "Sharp", nullptr};
int g_row = -1;
}

void AddSettings()
{
    g_row = ModSettings::Add({"Display", "Quality", "Shadow quality", "Sharp: shadows line up exactly at high resolution", Choices, 0});
}

void Frame() { ps2_set_sharp_shadows(ModSettings::Choice(g_row) == 1 ? 1 : 0); }
}
