/* The engine's drawing settings (gfxstate.c, gsstate.c), told to the renderer in place of the PS2's registers. Render_ApplyState above
   them is the game's own. The PS2 has two sets of settings; everything the game draws uses the first, number 0, and 2 stands for both. */
#include "common.h"
#include "ps2mem.h"
#include "system.h"
#include "fltex.h"
#include "capcom/render_state.h"
#include "engine_drawing_decls.h"
#include "gfxstate_decls.h"
#include "port/drawing/renderer.h"

#define SECOND_SET 1
#define TEXTURE_HAS_PALETTE 4       /* FlTexture.desc */

/* The renderer's numbers for a depth test (drawing/graphics.h) */
enum { DEPTH_NEVER, DEPTH_ALWAYS, DEPTH_AT_LEAST, DEPTH_ABOVE };

u32 flPS2GetSystemBuffAdrs(s32 handle);

/* What the engine last asked for */
static struct {
    s32 any;
    s32 alpha_test, alpha_level, depth_test, depth_write;
} asked;

/* What decides whether a dot is drawn, as the engine last asked for it. The in-game menu's lists change that behind its back, so clearing the screen ends
   with sending it anew. */
void settings_test_again(void) {
    if (asked.any) {
        renderer_alpha_test(asked.alpha_test, asked.alpha_level);
        renderer_depth_test(asked.depth_test);
    }
}

/* The engine sends these anew for each picture. */
void settings_for_new_picture(void) {
    settings_test_again();
    if (asked.any) {
        renderer_depth_write(asked.depth_write);
    }
}

/* The rectangle stays in the engine's record, where other code reads it. */
s32 flPS2SendRenderState_SCISSOR(s32 x, s32 y, s32 width, s32 height, u32 set) {
    if (x < 0) {
        x = 0;
    }
    if (x + width > flWidth) {
        width = flWidth - x;
    }
    if (y < 0) {
        y = 0;
    }
    if (y + height > flHeight) {
        height = flHeight - y;
    }
    if (set != SECOND_SET) {
        flPs2State.scissor1Rect[0] = x;
        flPs2State.scissor1Rect[1] = y;
        flPs2State.scissor1Rect[2] = x + width - 1;
        flPs2State.scissor1Rect[3] = y + height - 1;
        renderer_scissor(x, y, width, height);
    }
    if (set != 0) {
        flPs2State.scissor2Rect[0] = x;
        flPs2State.scissor2Rect[1] = y;
        flPs2State.scissor2Rect[2] = x + width - 1;
        flPs2State.scissor2Rect[3] = y + height - 1;
    }
    return 1;
}

s32 flPS2SendRenderState_ZBUF(u32 state, u32 set) {
    if (set != SECOND_SET) {
        asked.depth_write = (state & RF_ZWRITE) != 0;
        renderer_depth_write(asked.depth_write);
    }
    return 1;
}

s32 flPS2SendRenderState_TEST(u32 state, u32 set) {
    s32 level = gAlphaReference;
    s32 depth;

    /* From 0 to 255 to the PS2's 0 to 128; only 0 becomes 0. */
    if (level == 0xFF) {
        level = 0x80;
    } else if (level > 1) {
        level >>= 1;
    }
    switch (state & RF_ZTEST_MASK) {
    case 0:
        depth = DEPTH_NEVER;
        break;
    case RF_ZTEST(1):
        depth = DEPTH_ABOVE;
        break;
    case RF_ZTEST(3):
        depth = DEPTH_AT_LEAST;
        break;
    default:
        depth = DEPTH_ALWAYS;
        break;
    }
    if (set != SECOND_SET) {
        asked.any = 1;
        asked.alpha_test = (state & RF_ATEST_MASK) / RF_ATEST(1);
        asked.alpha_level = level;
        asked.depth_test = depth;
        renderer_alpha_test(asked.alpha_test, level);
        renderer_depth_test(depth);
    }
    return 1;
}

s32 flPS2SendRenderState_ALPHA(u32 state, u32 set) {
    if (set != SECOND_SET) {
        renderer_blend(state);
    }
    return 1;
}

/* Fog comes with the models: nothing flat has any. The engine keeps the colour itself. */
s32 flPS2SendRenderState_FOGCOL(u32 colour) {
    return 1;
}

s32 Gs_QueueTexFilter(s32 flags, s32 set) {
    if (set == 0) {
        renderer_texture_sharp((flags & RF_TEX_NEAREST) != 0);
    }
    return 1;
}

/* `loaded`: only one that the engine has in the PS2's graphics memory */
static s32 choose_texture(u32 handle, s32 loaded) {
    TextureSource source;
    FlTexture *texture = &flTexture[(handle & 0xFFFF) - 1];
    FlTexture *palette = &gPalRecs[(handle >> 16) - 1];

    if ((handle & 0xFFFF) == 0 || texture->mem_handle == 0 || (loaded && texture->vram_on_flag == 0)) {
        return 0;
    }
    source.handle = handle & 0xFFFF;
    source.format = texture->format;
    source.width = texture->width;
    source.height = texture->height;
    source.dots = flPS2GetSystemBuffAdrs(texture->mem_handle);
    source.palette_format = 0;
    source.palette = 0;
    if (texture->desc & TEXTURE_HAS_PALETTE) {
        if ((handle >> 16) == 0 || palette->mem_handle == 0 || (loaded && palette->vram_on_flag == 0)) {
            return 0;
        }
        source.handle = handle;
        source.palette_format = palette->format;
        source.palette = flPS2GetSystemBuffAdrs(palette->mem_handle);
    }
    renderer_texture(&source, (flSystemRenderOperation & RF_TEX_CLAMP_MASK) != 0);
    renderer_texture_sharp((flSystemRenderOperation & RF_TEX_NEAREST) != 0);
    return 1;
}

/* Chooses the texture for what is drawn next. One that is not loaded changes nothing, as in the engine. */
s32 Gs_SendTexRegisters(u32 handle) { return choose_texture(handle, 1); }

/* For what the game does not know to be drawn: its textures may wait in the main memory, where the renderer reads them all */
s32 choose_waiting_texture(u32 handle) { return choose_texture(handle, 0); }
