// The game's own drawing helpers (native_ui.h)
#include "native_ui.h"

#include "ps2/runtime.h"

namespace NativeUi
{
namespace
{
Draw g_draw = {};
}

void Use(const Draw& draw) { g_draw = draw; }

// A guest function called as the game would, its registers put back after
void Call(Ps2Cpu* c, uint32_t function, uint32_t a0, uint32_t a1, uint32_t a2)
{
    const Ps2Cpu saved = *c;
    c->r[4].sd[0] = static_cast<int32_t>(a0);
    c->r[5].sd[0] = static_cast<int32_t>(a1);
    c->r[6].sd[0] = static_cast<int32_t>(a2);
    ps2_call(c, function);
    *c = saved;
}

// A solid rectangle (the picture is 640 x 448; alpha 0x80 is fully there), drawn as the game's fades are
void Box(Ps2Cpu* c, int x0, int y0, int x1, int y1, uint32_t rgba)
{
    // The solid box takes red and blue the other way round from the font: the colours are given as the font takes them
    rgba = (rgba & 0xFF00FF00u) | ((rgba & 0xFFu) << 16) | ((rgba >> 16) & 0xFFu);
    const Ps2Cpu saved = *c;
    const uint32_t sp = c->r[29].uw[0] - 0x100;
    wr16(sp + 0, static_cast<uint16_t>(x0));
    wr16(sp + 2, static_cast<uint16_t>(y0));
    wr16(sp + 4, static_cast<uint16_t>(x1));
    wr16(sp + 6, static_cast<uint16_t>(y1));
    wr32(sp + 8, rgba);
    c->r[29].sd[0] = static_cast<int32_t>(sp - 0x20);
    Call(c, g_draw.setRenderState, 0x5F, 5);
    Call(c, g_draw.setRenderState, 0x60, 0);
    Call(c, g_draw.setBlend, 4, 5);
    Call(c, g_draw.solidBox, sp);
    *c = saved;
}

// A line of text in the game's font: set up as its own screens set it, the cursor at (x, y), the colour (RGBA, 0x80 a channel's
// own value), then the string drawn
void Text(Ps2Cpu* c, int x, int y, uint32_t rgba, const std::string& shown, int size)
{
    // The game's font reads Shift-JIS: the multiplication sign becomes an x, any other sign outside ASCII a question mark
    std::string text;
    for (size_t i = 0; i < shown.size(); i++)
    {
        const unsigned char ch = static_cast<unsigned char>(shown[i]);
        if (ch < 0x80)
        {
            text += static_cast<char>(ch);
        }
        else if (ch == 0xC3 && i + 1 < shown.size() && static_cast<unsigned char>(shown[i + 1]) == 0x97)
        {
            text += 'x';
            i++;
        }
        else if (ch >= 0xC0)
        {
            text += '?';
            while (i + 1 < shown.size() && (static_cast<unsigned char>(shown[i + 1]) & 0xC0) == 0x80)
            {
                i++;
            }
        }
    }
    const Ps2Cpu saved = *c;
    const uint32_t sp = c->r[29].uw[0] - 0x200;
    for (size_t i = 0; i <= text.size(); i++)
    {
        wr8(sp + 0x100 + static_cast<uint32_t>(i), i < text.size() ? static_cast<uint8_t>(text[i]) : 0);
    }
    c->r[29].sd[0] = static_cast<int32_t>(sp - 0x20);
    Call(c, g_draw.fontOrder, static_cast<uint32_t>(-2));
    Call(c, g_draw.fontPalette, 0);
    Call(c, g_draw.fontColour, rgba);
    Call(c, g_draw.fontSize, static_cast<uint32_t>(size));
    Call(c, g_draw.fontShadow, 1);
    Call(c, g_draw.fontCursor, static_cast<uint32_t>(x), static_cast<uint32_t>(y));
    Call(c, g_draw.drawString, sp + 0x100);
    *c = saved;
}


}
