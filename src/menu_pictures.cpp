#include "menu_pictures.h"

#include "controls.h"
#include "original.h"

namespace MenuPictures
{
namespace
{
const Layout* g_layout = nullptr;
bool g_sent = false;  // this step's picture has been sent already: the frame's end is not to send it again
bool g_ahead = false; // the picture on the screen is the last one made, and the hidden buffer holds an older one

// Back to the PS2's order: there is no newer picture to swap in, so the one on the screen stays for this step. The wait is the game's
// own (its wait for the swap: the sound's work, then blanks until the picture has had its time), without asking for the swap
void HoldPicture(Ps2Cpu* c)
{
    const Layout& l = *g_layout;
    c->r[4].ud[0] = 1;
    l.soundStep(c);
    do
    {
        c->r[4].ud[0] = 0;
        (rd32(l.movieOn) != 0 ? l.waitBlankInMovie : l.waitBlank)(c);
    } while (rd32(l.vblanksSinceFrame) <= rd32(l.flipInterval));
    wr32(l.flipInterval, rd32(l.flipInterval + 4)); // (as the swap leaves it)
}
}

void Use(const Layout& layout) { g_layout = &layout; }

void WaitFlip(Ps2Cpu* c, Ps2Function original)
{
    if (BiohazardControls::InMenu() && !BiohazardControls::GameTaskUp() && !Mods::Original())
    {
        g_layout->send(c);
        g_sent = g_ahead = true;
        original(c);
    }
    else if (g_ahead)
    {
        g_ahead = false;
        HoldPicture(c);
    }
    else
    {
        original(c);
    }
}

void Send(Ps2Cpu* c, Ps2Function original)
{
    if (g_sent)
    {
        g_sent = false;
        return;
    }
    original(c);
}
}
