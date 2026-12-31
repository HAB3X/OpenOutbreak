/* The beginning and end of a picture, and textures on their way to the graphics card (frame.c, gs_setup.c,
   texture.c, dma_packets.c). */
#include "common.h"
#include "ps2mem.h"
#include "system.h"
#include "fltex.h"
#include "engine_starting_up_decls.h"
#include "port/drawing/renderer.h"
#include "port/menus/menus.h"

#define TEXTURES 256

void settings_for_new_picture(void);        /* settings.c */

/* The engine calls this between two pictures. The PS2 shows the one before while it draws; the PC has it drawn at once. */
void flPS2DrawPreparation(void) {
    /* The PS2's display circuit moves the picture on its way to the TV (Gs_ShowFrame): a line is 2560 of its steps wide, and one of the
       setting's is magH of them. */
    renderer_screen_place(flPs2State.dispAdjX * flPs2State.magH / 4, flPs2State.dispAdjY);
    renderer_next_picture(flWidth, flHeight, flPs2State.clearColor);
    settings_for_new_picture();
}

/* On the PS2 this turns the TV to the other of two pictures. Here platform/tv.c shows the newest at each refresh. */
void Gs_ShowFrame(s32 picture, s32 at_start) {
}

/* How many refreshes of the TV this step still lasts, asked when all of it is drawn: flmwFlip waits for them. At least one. */
s32 port_refreshes_left(void) {
    s32 left = flPs2State.swapWait + 1 - flPs2State.vcount;

    draw_waiting_hint();
    return left > 0 ? left : 1;
}

/* Copies a texture or a palette to the PS2's graphics memory. */
void flPS2VramTrans(FlTexture *t) {
    if (t >= flTexture && t < flTexture + TEXTURES) {
        renderer_texture_sent(t - flTexture + 1);
    } else {
        renderer_palette_sent(t - gPalRecs + 1);
    }
}

/* The PS2 is told that new textures are there. Nothing waits for that here, so what is left is the empty end of a list, marked so that
   the engine's queue counts it as sent. */
void flPS2VIF1MakeEndLoadImage(u32 *list, s32 marked) {
    list[0] = 0x70000000 | (marked == 1 ? 0x80000000 : 0);
    list[1] = 0;
    list[2] = 0;
    list[3] = 0;
}
