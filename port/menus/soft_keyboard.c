/* The game's on-screen keyboard (f_sk.c, in the online program): the pointer over a key puts the keyboard's cursor there. */
#include "common.h"
#include "capcom/types_4.h"
#include "keyboard_functions.h"
#include "port/menus/menus.h"

enum { COLUMNS = 21, ROWS = 4, KEY_WIDTH = 21, KEY_HEIGHT = 17, FIRST_WITH_EXTRA = 12, EXTRA_SIZE = 16 };

/* Only while the online program is loaded; before that the record holds something else. */
s32 soft_keyboard_is_open(void) {
    return online_program_is_loaded() && lpSKey != NULL && lpSKey->open != 0;
}

static s32 key_at(s32 column, s32 row) {
    return ((u8 *)lpSKey->layout->grid)[column * ROWS + row];
}

/* A wide key fills several columns. It is given once, up to where the next key of its row begins. */
static void give_key(s32 column, s32 row) {
    s32 key = key_at(column, row);
    KbdKeyPos *place = &lpSKey->layout->cursors[key];
    s32 next = column + 1;
    s32 width;

    while (next < COLUMNS && key_at(next, row) == key) {
        next++;
    }
    width = (next - column) * KEY_WIDTH;
    if (next < COLUMNS && lpSKey->layout->cursors[key_at(next, row)].x > place->x) {
        width = lpSKey->layout->cursors[key_at(next, row)].x - place->x;
    }
    point_place(column * ROWS + row, lpSKey->x + place->x, lpSKey->y + place->y, width, KEY_HEIGHT, POINT_ROW, PAD_CIRCLE, 1);
}

s32 find_soft_keyboard(void) {
    s32 column;
    s32 row;

    if (!soft_keyboard_is_open()) {
        return 0;
    }
    point_menu(SOFT_KEYBOARD, lpSKey->converting ? MENU_BUSY : MENU_READY, PAD_UP, PAD_DOWN, 0);
    for (row = 0; row < ROWS; row++) {
        for (column = 0; column < COLUMNS; column++) {
            if (column == 0 || key_at(column, row) != key_at(column - 1, row)) {
                give_key(column, row);
            }
        }
    }
    return 1;
}

/* As sk_get_key_code does when the cursor moves. */
void mark_soft_key(s32 item) {
    KbdLayout *layout = lpSKey->layout;

    if (lpSKey->col == item / ROWS && lpSKey->row == item % ROWS && lpSKey->offGrid == 0) {
        return;
    }
    lpSKey->col = item / ROWS;
    lpSKey->row = item % ROWS;
    lpSKey->offGrid = 0;
    lpSKey->keyIdx = key_at(lpSKey->col, lpSKey->row);
    lpSKey->keyPos = layout->cursors + lpSKey->keyIdx;
    lpSKey->key = layout->keys + lpSKey->keyIdx;
    lpSKey->keyInfo = layout->extra != NULL ? layout->extra + (lpSKey->keyIdx - FIRST_WITH_EXTRA) * EXTRA_SIZE : NULL;
    request_bank12_sound_by_event(0);
}
