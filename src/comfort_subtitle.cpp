// A dark box behind the subtitles (item 37), and the subtitles larger or in high contrast (Interface size and High contrast text,
// src/hud.h). The game draws a message's one or two centred lines at the bottom of the picture
// straight onto the scene; with this on, a translucent box under them makes them readable over a bright room. The lines' places
// are the game's own (draw_message_subtitle: 12 pixels a character, a line every 24 pixels from y 336).
//
// Why the box is not drawn where the lines are: the first version drew it inside the game's subtitle function, and in play the
// lines showed with no box. The game's solid boxes are lost when asked for at the wrong moment of its frame (src/hud.h says the
// same of the lobby), while its text is queued and drawn later whenever it is asked for. So the subtitle function only notes
// what it showed, and the box is drawn with everything else this port adds: at the frame's end (the HUD's frame), where boxes
// are known to appear and to lie under the font's text.
//
// With Interface size above 100% or High contrast on, the game's own lines are left undrawn (its message is emptied while its
// function runs, which still counts the message's time down and ends it) and the same words are drawn at the frame's end, larger,
// broken into lines that fit, on a box.
#include "comfort.h"
#include "comfort_features.h"

#include "hud.h"
#include "hud_layout.h"
#include "mod_settings.h"
#include "photo.h"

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
// The subtitle window's fields (the decompilation's TextWindowState): whether a message is up, the frames it still shows, and
// its lines as one text with a line feed between them
constexpr uint32_t Active = 0x00, Timer = 0x08, Text = 0x28, TextSize = 0x40;
// The game's own layout of the lines (draw_message_subtitle), in the picture's 640 x 448
constexpr int FadeFrames = 0x15, LineTop = 0x150, LineHeight = 0x18, CharWidth = 0xC, Pad = 8;
constexpr int PictureWidth = 640;
// The box's darkness for Off, Light and Dark (0x80 would be solid black)
constexpr int Alphas[] = {0, 0x30, 0x58};
// How many of the HUD's frames a noted message stays good for. The subtitle function runs once a game frame; the HUD's frame may
// run twice for it (60 fps draws a picture between two game frames), so the note must last two
constexpr int NoteFrames = 2;

// What the subtitle function showed last: the box for it, and the HUD frames the note is still good for
SubtitleBox g_box;
int g_noteFrames = 0;

constexpr int FullAlpha = 0x80, FontSize = 0x18, MostLines = 4, SafeWidth = 600;

// The words to draw larger this frame, left by SubtitleDraw for the frame's end
struct Larger
{
    int frames = 0; // the HUD frames the words are still good for (NoteFrames after each game frame that showed them)
    std::string words;
    int percent = 100;
    int fade = FullAlpha; // 0 to 0x80: the words' own fade over their last frames
    int boxAlpha = 0;
    bool contrast = false;
};
Larger g_larger;

void DrawLarger(Ps2Cpu* c)
{
    if (g_larger.frames <= 0)
    {
        return;
    }
    g_larger.frames--;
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

void DrawBox(Ps2Cpu* c)
{
    if (g_noteFrames <= 0)
    {
        return;
    }
    g_noteFrames--;
    const int choice = g_row >= 0 ? ModSettings::Choice(g_row) : 0;
    const int alpha = Alphas[choice] * g_box.fade / FadeFrames;
    if (alpha > 0 && g_box.right > g_box.left)
    {
        Hud::Box(c, g_box.left, g_box.top, g_box.right, g_box.bottom, Hud::Rgb(0, 0, 0, alpha));
    }
}
}

SubtitleBox SubtitleBoxFor(const char* text, int timer)
{
    // The longer of the one or two lines decides the width; the game centres each line by its bytes, 12 pixels each (a
    // full-width letter is two bytes and two cells wide)
    const char* newline = std::strchr(text, '\n');
    const int first = static_cast<int>(newline != nullptr ? newline - text : std::strlen(text));
    const int second = newline != nullptr ? static_cast<int>(std::strlen(newline + 1)) : 0;
    const int wide = (first > second ? first : second) * CharWidth;
    SubtitleBox box = {};
    if (wide <= 0 || timer <= 0)
    {
        return box; // nothing on screen: an empty box, which is not drawn
    }
    box.left = (PictureWidth - wide) / 2 - Pad;
    box.right = (PictureWidth + wide) / 2 + Pad;
    box.top = LineTop - 4;
    box.bottom = LineTop + (second > 0 ? 2 : 1) * LineHeight + 2;
    // The lines fade out over their last frames, and the box with them
    box.fade = timer >= FadeFrames ? FadeFrames : timer;
    return box;
}

void SubtitleAddSettings()
{
    g_row = ModSettings::Add({"Comfort", "Seeing things", "Dark box behind subtitles",
                              "A box under the subtitles", Choices, 0});
    Hud::Add(DrawBox);
    Hud::Add(DrawLarger, Hud::Place::Screen);
}

void SubtitleDraw(Ps2Cpu* c, Ps2Function original)
{
    // Photo mode with its text hidden: the lines are left out of the picture. The game's function is not run, so the message's
    // time does not count down either and it is still there when the text comes back
    if (Photo::HidesText())
    {
        return;
    }
    const uint32_t window = Game().subtitles;
    const int percent = Hud::Scale();
    const bool contrast = Hud::HighContrast();
    if (window != 0 && rd32(window + Active) != 0 && (percent != 100 || contrast))
    {
        char words[TextSize];
        for (uint32_t i = 0; i < TextSize; i++)
        {
            words[i] = static_cast<char>(rd8(window + Text + i));
        }
        words[TextSize - 1] = 0;
        const int timer = static_cast<int32_t>(rd32(window + Timer));
        if (words[0] != 0 && timer > 0)
        {
            std::string flat = words;
            std::replace(flat.begin(), flat.end(), '\n', ' ');
            const int fade = timer >= FadeFrames ? FullAlpha : FullAlpha * timer / FadeFrames;
            const int choice = g_row >= 0 ? ModSettings::Choice(g_row) : 0;
            // High contrast is a solid box whatever the box setting says; with the box off, the words get a black edge instead
            const int box = contrast ? fade : Alphas[choice] * fade / FullAlpha;
            g_larger = {NoteFrames, flat, percent, fade, box, contrast};
            g_noteFrames = 0;
            // The game's own message is emptied while it runs, so it counts down and ends as it does, drawing nothing; put back
            // unless the function started another message in its place
            wr8(window + Text, 0);
            original(c);
            if (rd8(window + Text) == 0)
            {
                for (uint32_t i = 0; i < TextSize; i++)
                {
                    wr8(window + Text + i, static_cast<uint8_t>(words[i]));
                }
            }
            return;
        }
    }
    g_larger.frames = 0;
    original(c);
    // The game's function has run: it showed the lines this frame if a message is still up with time left (it returns without
    // drawing once the time is out or the message was closed, and leaves the time at 0 then)
    const uint32_t window = Game().subtitles;
    if (window == 0 || rd32(window + Active) == 0)
    {
        return;
    }
    const int timer = static_cast<int32_t>(rd32(window + Timer));
    char text[TextSize];
    for (uint32_t i = 0; i < TextSize; i++)
    {
        text[i] = static_cast<char>(rd8(window + Text + i));
    }
    text[TextSize - 1] = 0;
    g_box = SubtitleBoxFor(text, timer);
    g_noteFrames = NoteFrames;
}
}
