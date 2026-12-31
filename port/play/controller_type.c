/* The controller settings, TYPE A to F, exchange square, cross and circle. On the disc they do so in play and in some of the menus over play,
   while other menus read the buttons as they are: with TYPE D nothing leads out of the results. Here a TYPE counts in play only, and every
   menu, question and page has the buttons of TYPE A, whether they come from a key, the mouse or a controller. In original mode it is as on
   the disc. These are the game's three functions that know the TYPE (ctrl.c, files_and_map.c), with that one difference. */
#include "options.h"
#include "ctrl.h"
#include "ctrl_bits.h"
#include "object.h"
#include "game_setup.h"
#include "gamedecl.h"
#include "inventory_ui_screen.h"
#include "input/pad.h"
#include "port/play/play.h"

typedef struct PadWord {
    u32 v;
    u8 pad[0x2C];
} PadWord;
typedef struct PadHalf {
    s16 v;
    u8 pad[0x2E];
} PadHalf;

extern u32 D_002168C0[6][3];                    /* for each TYPE, what square, cross and circle then do, as control bits */
#ifndef VERSION_F2
extern s32 D_006FFC90[8][2];                    /* and which two of them the menus over play exchange */
#endif
extern Ctrl gCtrl[4], gMenuPad;
extern u32 D_0048C020[];                        /* what was pressed, for the menus */
extern s8 gCharacterPads[];
extern PadWord D_00306418[];                    /* each controller: its buttons, then the two sticks */
extern PadHalf D_00306430[], D_00306432[], D_00306434[], D_00306436[], D_00306438[], D_0030643A[], D_0030643C[], D_0030643E[];
void repeat_menu_directions(Ctrl *c);

enum { CTRL_SQUARE = 0x100, EXCHANGED = CTRL_SQUARE | CTRL_RUN | CTRL_CONFIRM, DIRECTIONS_OF_STICK = 0xF0000 };

static s32 counted_type(s32 in_play) {
    return type_counts(in_play) ? gOptions.buttonType : 0;
}

static u32 exchanged(u32 pressed, s32 type) {
    u32 out = pressed & ~EXCHANGED;

    if (pressed & CTRL_SQUARE) {
        out |= D_002168C0[type][0];
    }
    if (pressed & CTRL_RUN) {
        out |= D_002168C0[type][1];
    }
    if (pressed & CTRL_CONFIRM) {
        out |= D_002168C0[type][2];
    }
    return out;
}

/* A character's controls for this step, from its controller. */
void copy_mapped_input_to_actor(DrawObjFull *p) {
    Ctrl *c = &p->ctrl;
    s8 pad = 0;

    if (get_session_mode_byte() == 1) {
        if (p->kind != gGamePlayerNo[0]) {
            return;
        }
    } else if (is_session_offline() == 0) {
        pad = gCharacterPads[p->kind];
    } else if (p->isNpc) {
        return;
    }
    if (pad == -1) {
        return;
    }
    c->prev[2] = c->prev[1];
    c->prev[1] = c->prev[0];
    c->prev[0] = c->cur;
    c->cur = exchanged(D_00306418[pad].v, counted_type(1));
    c->pressed = c->cur & ~c->prev[0];
    c->released = c->prev[0] & ~c->cur;
    c->lx = D_00306434[pad].v;
    c->ly = D_00306436[pad].v;
    c->rx = D_0030643C[pad].v;
    c->ry = D_0030643E[pad].v;
    c->lmag = D_00306430[pad].v;
    c->rmag = D_00306438[pad].v;
    c->langle = D_00306432[pad].v;
    c->rangle = D_0030643A[pad].v;
}

/* The menus' controls. A stick's directions count as the direction buttons. */
void build_menu_input_snapshot(void) {
    gMenuPad.prev[2] = gMenuPad.prev[1];
    gMenuPad.prev[1] = gMenuPad.prev[0];
    gMenuPad.prev[0] = gMenuPad.cur;
    gMenuPad.cur = gCtrl[0].cur;
    gMenuPad.lx = gCtrl[0].lx;
    gMenuPad.ly = gCtrl[0].ly;
    gMenuPad.pressed = gMenuPad.cur & ~gMenuPad.prev[0];
    gMenuPad.released = gMenuPad.prev[0] & ~gMenuPad.cur;
    gMenuPad.rx = gCtrl[0].rx;
    gMenuPad.ry = gCtrl[0].ry;
    gMenuPad.lmag = gCtrl[0].lmag;
    gMenuPad.rmag = gCtrl[0].rmag;
    gMenuPad.langle = gCtrl[0].langle;
    gMenuPad.rangle = gCtrl[0].rangle;
    repeat_menu_directions(&gMenuPad);
    gMenuPad.pressed |= (gMenuPad.pressed & DIRECTIONS_OF_STICK) >> 16;
    gMenuPad.cur |= (gMenuPad.cur & DIRECTIONS_OF_STICK) >> 16;
    gMenuPad.repeat |= (gMenuPad.repeat & DIRECTIONS_OF_STICK) >> 16;
    D_0048C020[0] = exchanged(gMenuPad.pressed, counted_type(0));
}

#ifndef VERSION_F2      /* File 2 copies them from the character's controls, which come from above, and exchanges nothing itself */
/* The same for the menus over play, which keep their own record. */
void copy_controller_to_menu_input(void) {
    s32 *two = D_006FFC90[counted_type(0)];
    u32 held = gMenuPad.cur;

    if (two[0] != 0 || two[1] != 0) {
        held &= ~(two[0] | two[1]);
        if (gMenuPad.cur & two[0]) {
            held |= two[1];
        }
        if (gMenuPad.cur & two[1]) {
            held |= two[0];
        }
    }
    gMenu.pressed = D_0048C020[0];
    gMenu.held = held;
    gMenu.repeat = gMenuPad.repeat;
    gMenu.lx = gMenuPad.lx;
    gMenu.ly = gMenuPad.ly;
    gMenu.lmag = gMenuPad.lmag;
    gMenu.rx = gMenuPad.rx;
    gMenu.ry = gMenuPad.ry;
    gMenu.rmag = gMenuPad.rmag;
}
#endif
