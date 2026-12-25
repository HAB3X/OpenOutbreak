// A dark box behind the subtitles (item 37), and the subtitles larger or in high contrast (Interface size and High contrast text, src/hud.h).
// The game draws a message's one or two centred lines at the bottom of the picture straight onto the scene; with the box on, a
// translucent box under them makes them readable over a bright room (the lines' places are the game's own: draw_message_subtitle,
// 12 pixels a character, a line every 24 pixels from y 336). With Interface size above 100% or High contrast on, the game's own
// lines are left undrawn (its message is emptied while its function runs, which still counts the message's time down and ends it) and
// the same words are drawn at the end of the frame, larger, broken into lines that fit, on a box.
#include "comfort.h"
#include "comfort_features.h"

#include "hud.h"
#include "hud_layout.h"
#include "mod_settings.h"

#include <algorithm>
#include <cstring>
#include <string>
#include <vector>

namespace Comfort
{
namespace
{
int g_row = -1;
const char* const Choices[] = {"Off", "Light", "Dark", nullptr};
constexpr uint32_t Active = 0x00, Timer = 0x08, Text = 0x28, TextSize = 0x40;
constexpr int FadeFrames = 0x15, LineTop = 0x150, LineHeight = 0x18, CharWidth = 0xC, Pad = 8;
constexpr int Alphas[] = {0, 0x30, 0x58};
constexpr int FullAlpha = 0x80, FontSize = 0x18, MostLines = 4, SafeWidth = 600;

// The words to draw larger this frame, left by SubtitleDraw for the frame's end
struct Larger
{
    bool pending = false;
    std::string words;
    int percent = 100;
    int fade = FullAlpha; // 0 to 0x80: the words' own fade over their last frames
    int boxAlpha = 0;
    bool contrast = false;
};
Larger g_larger;

void DrawLarger(Ps2Cpu* c)
{
    if (!g_larger.pending)
    {
        return;
    }
    g_larger.pending = false;
    // The font moves on half its size for each letter, so a size of 0x18 is the game's 12 pixels and the larger ones whole pixels too
    const int size = FontSize * g_larger.percent / 100, pitch = size / 2, lineHeight = size;
    const std::vector<std::string> lines = HudLayout::WrapLines(g_larger.words, SafeWidth / pitch, MostLines);
    if (lines.empty())
    {
        return;
    }
    int widest = 0;
    for (const std::string& line : lines)
    {
        widest = std::max(widest, static_cast<int>(line.size()) * pitch);
    }
    // The block ends where the game's two lines end, so it grows upwards
    const int bottom = LineTop + 2 * LineHeight + 2, top = bottom - static_cast<int>(lines.size()) * lineHeight;
    const int margin = Pad * g_larger.percent / 100;
    if (g_larger.boxAlpha > 0)
    {
        Hud::Box(c, (640 - widest) / 2 - margin, top - margin, (640 + widest) / 2 + margin, bottom + margin,
                 Hud::Rgb(0, 0, 0, g_larger.boxAlpha));
    }
    const int ink = g_larger.contrast ? 255 : 245;
    for (size_t i = 0; i < lines.size(); i++)
    {
        const int x = (640 - static_cast<int>(lines[i].size()) * pitch) / 2, y = top + static_cast<int>(i) * lineHeight;
        if (g_larger.boxAlpha == 0)
        {
            // No box: a black edge keeps the words readable over a bright room
            const int edge = std::max(1, g_larger.percent / 100);
            for (const int step : {-edge, edge})
            {
                Hud::Text(c, x + step, y, Hud::Rgb(0, 0, 0, g_larger.fade), lines[i], size);
                Hud::Text(c, x, y + step, Hud::Rgb(0, 0, 0, g_larger.fade), lines[i], size);
            }
        }
        Hud::Text(c, x, y, Hud::Rgb(ink, ink, ink, g_larger.fade), lines[i], size);
    }
}
}

void SubtitleAddSettings()
{
    g_row = ModSettings::Add({"Comfort", "Seeing things", "Dark box behind subtitles",
                              "A box under the subtitles", Choices, 0});
    Hud::Add(DrawLarger);
}

void SubtitleDraw(Ps2Cpu* c, Ps2Function original)
{
    const int choice = g_row >= 0 ? ModSettings::Choice(g_row) : 0;
    const uint32_t window = Game().subtitles;
    const bool up = window != 0 && rd32(window + Active) != 0 && static_cast<int32_t>(rd32(window + Timer)) > 0;
    const int percent = Hud::Scale();
    const bool contrast = Hud::HighContrast();
    char text[TextSize] = {};
    if (up)
    {
        for (uint32_t i = 0; i < TextSize; i++)
        {
            text[i] = static_cast<char>(rd8(window + Text + i));
        }
        text[TextSize - 1] = 0;
    }
    if (up && (percent != 100 || contrast))
    {
        const int timer = static_cast<int32_t>(rd32(window + Timer));
        std::string words = text;
        std::replace(words.begin(), words.end(), '\n', ' ');
        const int fade = timer >= FadeFrames ? FullAlpha : FullAlpha * timer / FadeFrames;
        // High contrast is a solid box whatever the box setting says; with the box off, the words get a black edge instead
        const int box = contrast ? fade : Alphas[choice] * fade / FullAlpha;
        g_larger = {true, words, percent, fade, box, contrast};
        // The game's own message is emptied while it runs, so it counts down and ends as it does, drawing nothing; put back unless
        // the function started another message in its place
        wr8(window + Text, 0);
        original(c);
        if (rd8(window + Text) == 0)
        {
            for (uint32_t i = 0; i < TextSize; i++)
            {
                wr8(window + Text + i, static_cast<uint8_t>(text[i]));
            }
        }
        return;
    }
    if (choice != 0 && up)
    {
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
