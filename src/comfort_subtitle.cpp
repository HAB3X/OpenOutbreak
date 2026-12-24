// A dark box behind the subtitles (item 37). The game draws a message's one or two centred lines at the bottom of the picture
// straight onto the scene; with this on, a translucent box under them makes them readable over a bright room. The lines' places
// are the game's own (draw_message_subtitle: 12 pixels a character, a line every 24 pixels from y 336).
//
// Why the box is not drawn where the lines are: the first version drew it inside the game's subtitle function, and in play the
// lines showed with no box. The game's solid boxes are lost when asked for at the wrong moment of its frame (src/hud.h says the
// same of the lobby), while its text is queued and drawn later whenever it is asked for. So the subtitle function only notes
// what it showed, and the box is drawn with everything else this port adds: at the frame's end (the HUD's frame), where boxes
// are known to appear and to lie under the font's text.
#include "comfort.h"
#include "comfort_features.h"

#include "hud.h"
#include "mod_settings.h"
#include "photo.h"

#include <cstring>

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
}

void SubtitleDraw(Ps2Cpu* c, Ps2Function original)
{
    // Photo mode with its text hidden: the lines are left out of the picture. The game's function is not run, so the message's
    // time does not count down either and it is still there when the text comes back
    if (Photo::HidesText())
    {
        return;
    }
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
