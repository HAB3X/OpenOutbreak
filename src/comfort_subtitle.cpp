// A dark box behind the subtitles (item 37). The game draws a message's one or two centred lines at the bottom of the picture
// straight onto the scene; with this on, a translucent box under them makes them readable over a bright room. The lines' places
// are the game's own (draw_message_subtitle: 12 pixels a character, a line every 24 pixels from y 336).
#include "comfort.h"
#include "comfort_features.h"

#include "hud.h"
#include "mod_settings.h"

#include <cstring>

namespace Comfort
{
namespace
{
int g_row = -1;
const char* const Choices[] = {"Off", "Light", "Dark", nullptr};
constexpr uint32_t Active = 0x00, Timer = 0x08, Text = 0x28, TextSize = 0x40;
constexpr int FadeFrames = 0x15, LineTop = 0x150, LineHeight = 0x18, CharWidth = 0xC, Pad = 8;
constexpr int Alphas[] = {0, 0x30, 0x58};
}

void SubtitleAddSettings()
{
    g_row = ModSettings::Add({"Comfort", "Seeing things", "Dark box behind subtitles",
                              "A box under the subtitles so they read over a bright room. Off: as the game draws them", Choices, 0});
}

void SubtitleDraw(Ps2Cpu* c, Ps2Function original)
{
    const int choice = g_row >= 0 ? ModSettings::Choice(g_row) : 0;
    const uint32_t window = Game().subtitles;
    if (choice != 0 && window != 0 && rd32(window + Active) != 0 && static_cast<int32_t>(rd32(window + Timer)) > 0)
    {
        char text[TextSize];
        for (uint32_t i = 0; i < TextSize; i++)
        {
            text[i] = static_cast<char>(rd8(window + Text + i));
        }
        text[TextSize - 1] = 0;
        const char* newline = std::strchr(text, '\n');
        const int first = static_cast<int>(newline != nullptr ? newline - text : std::strlen(text));
        const int second = newline != nullptr ? static_cast<int>(std::strlen(newline + 1)) : 0;
        const int wide = (first > second ? first : second) * CharWidth;
        if (wide > 0)
        {
            const int timer = static_cast<int32_t>(rd32(window + Timer));
            const int alpha = timer >= FadeFrames ? Alphas[choice] : Alphas[choice] * timer / FadeFrames;
            const int left = (640 - wide) / 2 - Pad, right = (640 + wide) / 2 + Pad;
            const int top = LineTop - 4, bottom = LineTop + (second > 0 ? 2 : 1) * LineHeight + 2;
            Hud::Box(c, left, top, right, bottom, Hud::Rgb(0, 0, 0, alpha));
        }
    }
    original(c);
}
}
