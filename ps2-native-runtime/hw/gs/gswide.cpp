// Widescreen, anamorphic (gs.h's SetWidescreen): which primitives are the game's 2D, and their squeeze into the middle 4:3 of
// the 16:9 picture (ps2-native-runtime's addition)

#include "drawstate.h"

#include <algorithm>

namespace Gs
{
namespace
{
s32 FloorDivide(s32 a, s32 b) { return a >= 0 ? a / b : -((-a + b - 1) / b); }

// A value put first in a list of the newest (the oldest dropped), or taken out of it
template <size_t N>
void PutFirst(std::array<u32, N>& list, u32 value)
{
    auto at = std::find(list.begin(), list.end(), value);
    if (at == list.begin())
    {
        return;
    }
    std::rotate(list.begin(), at == list.end() ? list.end() - 1 : at, at == list.end() ? list.end() : at + 1);
    list[0] = value;
}

// A primitive's texture is a picture drawn at about its own size: not repeated past its width, nor stretched to four times it
// and more (a gradient or a band made from a few texels). For a primitive spanning the picture's whole width, a picture (a
// movie's frame, a menu's background) keeps its shape in the middle; a pattern stays as wide as the 16:9 picture
bool PictureTexture(const Gs::DrawState& state, const Vertex* vertexes, u32 count)
{
    const RegTex0& tex0 = state.context->tex0;
    const float textureWidth = static_cast<float>(1u << tex0.tw);
    float u0 = 1e30f, u1 = -1e30f;
    s32 x0 = 0x7FFFFFFF, x1 = -0x7FFFFFFF;
    for (u32 i = 0; i < count; i++)
    {
        float u = 0.0f;
        if (state.uv)
        {
            u = static_cast<float>(vertexes[i].u) / 16.0f;
        }
        else if (vertexes[i].q != 0.0f)
        {
            u = vertexes[i].s / vertexes[i].q * textureWidth;
        }
        else
        {
            return false;
        }
        u0 = std::min(u0, u);
        u1 = std::max(u1, u);
        x0 = std::min(x0, static_cast<s32>(vertexes[i].x));
        x1 = std::max(x1, static_cast<s32>(vertexes[i].x));
    }
    const float texels = u1 - u0;
    const float pixels = static_cast<float>(x1 - x0) / 16.0f;
    return texels <= textureWidth + 1.0f && texels * 4.0f >= pixels;
}
}

void Gs::NoteWidescreenTarget(u32 bp, bool target)
{
    if (target)
    {
        PutFirst(targets_, bp);
        return;
    }
    std::replace(targets_.begin(), targets_.end(), bp, ~0u);
}

bool Gs::SqueezeForWidescreen(DrawState& state, const Vertex* vertexes, u32 count, Vertex* squeezed)
{
    // The circuit shown (the second's buffer when both are: the first is blended over it at the same place)
    const int circuit = pmode.en2 != 0 ? 1 : pmode.en1 != 0 ? 0 : -1;
    if (circuit < 0)
    {
        return false;
    }
    const RegDispfb& shown = dispfb[circuit];
    PutFirst(shownBuffers_, static_cast<u32>(shown.fbp) * 32);
    const bool texturedFromTarget = state.textured &&
        std::find(targets_.begin(), targets_.end(), static_cast<u32>(state.context->tex0.tbp0)) != targets_.end();
    if (state.frameWritten)
    {
        NoteWidescreenTarget(state.fbp, true);
    }
    // The 2D: the EE's packets drawn into a buffer the PCRTC shows (double buffered: the one drawn isn't shown yet)
    if (sourcePath == 0 || host3d || !state.frameWritten || state.fbw != shown.fbw ||
        std::find(shownBuffers_.begin(), shownBuffers_.end(), state.fbp) == shownBuffers_.end())
    {
        return false;
    }

    // The picture's middle in the buffer, in pixels and in the primitive's coordinates (12.4, before XYOFFSET)
    const RegDisplay& area = display[circuit];
    const s32 width = static_cast<s32>((area.dw + 1) / (area.magh + 1));
    const s32 middle = static_cast<s32>(shown.dbx) + width / 2;
    const s32 middleAt = state.offsetX + middle * 16;
    const s32 height = static_cast<s32>((area.dh + 1) / (area.magv + 1));
    const s32 topAt = state.offsetY + static_cast<s32>(shown.dby) * 16;
    s32 x0 = 0x7FFFFFFF, x1 = -0x7FFFFFFF, y0 = 0x7FFFFFFF, y1 = -0x7FFFFFFF;
    for (u32 i = 0; i < count; i++)
    {
        x0 = std::min(x0, static_cast<s32>(vertexes[i].x));
        x1 = std::max(x1, static_cast<s32>(vertexes[i].x));
        y0 = std::min(y0, static_cast<s32>(vertexes[i].y));
        y1 = std::max(y1, static_cast<s32>(vertexes[i].y));
    }
    // Spanning the picture's width (to a pixel): a clear, a fade or a bar, a pattern or a copy of the frame stay as wide as the
    // 16:9 picture; a picture keeps its shape. Untextured and spanning its height: a border at an edge (Biohazard Outbreak's
    // overscan borders), kept at the 16:9 picture's edge
    const bool wholeWidth = x0 <= middleAt - width * 8 + 16 && x1 >= middleAt + width * 8 - 16;
    const bool wholeHeight = y0 <= topAt + 16 && y1 >= topAt + height * 16 - 16;
    if ((wholeWidth && (!state.textured || texturedFromTarget || !PictureTexture(state, vertexes, count))) ||
        (wholeHeight && !state.textured))
    {
        return false;
    }

    // Where the squeeze holds still: the picture's middle, or with the HUD at the edges the edge of the half it is in. A primitive
    // is in the left half when its middle is left of 0.22 of the picture's width, in the right half past 0.78; one that touches the
    // one drawn before it (the next letter of a line, the next piece of a gauge) goes where that one went, so a line of text or a
    // gauge is never torn between two places
    s32 anchor = middle, anchorAt = middleAt;
    if (hudAtEdges_ && hudZone_)
    {
        enum Place
        {
            Left,
            Middle,
            Right
        };
        const s32 centre = (x0 + x1) / 2;
        // Small things (letters, icons) next to one another, and anything inside the box drawn just before it, go together
        const s32 gap = 12 * 16, small = 40 * 16;
        const bool isSmall = x1 - x0 <= small && y1 - y0 <= small;
        const bool across = hudLast_.valid && x0 <= hudLast_.x1 + gap && x1 >= hudLast_.x0 - gap &&
                            std::min(y1, hudLast_.y1) - std::max(y0, hudLast_.y0) > std::min(y1 - y0, hudLast_.y1 - hudLast_.y0) / 2;
        const bool inside = hudLast_.valid && x0 >= hudLast_.x0 && x1 <= hudLast_.x1 && y0 >= hudLast_.y0 && y1 <= hudLast_.y1;
        const bool touches = inside || (across && isSmall && hudLast_.small);
        // A small piece inside a panel placed earlier in this picture (not only the one drawn just before it) goes with that panel
        const HudPanel* holder = nullptr;
        for (u32 i = 0; isSmall && i < std::min(hudPanelCount_, HudPanels); i++)
        {
            const HudPanel& panel = hudPanels_[i];
            if (x0 >= panel.x0 && x1 <= panel.x1 && y0 >= panel.y0 && y1 <= panel.y1)
            {
                holder = &panel;
            }
        }
        s32 place = Middle;
        if (holder != nullptr)
        {
            place = holder->place;
        }
        else if (touches)
        {
            place = hudLast_.place;
        }
        else if (centre < middleAt - width * 9 / 2)
        {
            place = Left;
        }
        else if (centre > middleAt + width * 9 / 2)
        {
            place = Right;
        }
        hudLast_ = {true, x0, x1, y0, y1, place, isSmall};
        if (!isSmall)
        {
            hudPanels_[hudPanelCount_ % HudPanels] = {x0, x1, y0, y1, place};
            hudPanelCount_++;
        }
        if (place == Left)
        {
            anchor = middle - width / 2;
        }
        else if (place == Right)
        {
            anchor = middle + width / 2;
        }
        anchorAt = state.offsetX + anchor * 16;
    }
    const s32 numerator = squeezeNumerator_, denominator = squeezeDenominator_;
    for (u32 i = 0; i < count; i++)
    {
        squeezed[i] = vertexes[i];
        const s32 x = static_cast<s32>(vertexes[i].x);
        squeezed[i].x = static_cast<u32>(anchorAt + FloorDivide((x - anchorAt) * numerator, denominator));
    }
    // The scissor too (inclusive pixels): what it cut off at the picture's edges is cut off at the squeezed picture's
    state.scissorLeft = anchor + FloorDivide((state.scissorLeft - anchor) * numerator + denominator - 1, denominator);
    state.scissorRight = anchor + FloorDivide((state.scissorRight + 1 - anchor) * numerator, denominator) - 1;
    return true;
}
}
