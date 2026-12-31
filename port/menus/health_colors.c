/* The game takes the colours of the health display from three small tables. While it draws the item page with a Color Filter on, other colours stand in them,
   and right after it the disc's again. */
#include "common.h"
#include "port/menus/health_colors.h"
#include "port/menus/menus.h"

enum { STEPS = 4, FIRST_STATE_WORD = 70 };         /* the pictures FINE, CAUTION and so on, one for each step */

typedef struct UiPiece { s16 id; s8 kind; } UiPiece;        /* the beginning of a UiSprite */

extern u32 D_006FF840[STEPS];       /* the band behind the heartbeat: 0xAABBGGRR */
extern u32 D_006FF850[STEPS];       /* the heartbeat's line: the same */
extern u32 D_006FEB40[];            /* the plate behind a player's name: 0xAARRGGBB */

s32 color_filter(void);             /* drawing/seeing.c: ColourFilter of seeing.h */
void game_Menu_DrawItemPagePanels(s32 only_spark);
void game_draw_ui_sprites(void *pieces, s32 count, u32 color);

s32 health_color(s32 step) {
    static const s32 red_green[STEPS] = {0x2060FF, 0xFFE000, 0xFFE000, 0xFFFFFF};        /* blue, yellow, white */
    static const s32 blue_yellow[STEPS] = {0x00C060, 0xFFFFFF, 0xFFFFFF, 0xFF2020};      /* green, white, red */
    s32 filter = color_filter();

    if (filter == 0 || step < 0 || step >= STEPS) {
        return -1;
    }
    return filter == 3 ? blue_yellow[step] : red_green[step];
}

static u32 turned_round(u32 color) { return (color & 0xFF00) | (color >> 16 & 0xFF) | (color & 0xFF) << 16; }

/* Each part of the colour, so many 256ths of it */
static u32 darker(u32 color, u32 part) {
    return ((color >> 16 & 0xFF) * part >> 8) << 16 | ((color >> 8 & 0xFF) * part >> 8) << 8 | (color & 0xFF) * part >> 8;
}

static void swap(u32 *a, u32 *b) {
    s32 i;

    for (i = 0; i < STEPS; i++) {
        u32 kept = a[i];
        a[i] = b[i];
        b[i] = kept;
    }
}

void Menu_DrawItemPagePanels(s32 only_spark) {
    enum { BAND = 0x50, LINE = 0x90 };              /* as bright as the disc's */
    u32 bands[STEPS], lines[STEPS];
    s32 i;

    if (color_filter() == 0) {
        game_Menu_DrawItemPagePanels(only_spark);
        return;
    }
    for (i = 0; i < STEPS; i++) {
        bands[i] = 0x19000000 | turned_round(darker(health_color(i), BAND));
        lines[i] = 0x19000000 | turned_round(darker(health_color(i), LINE));
    }
    swap(D_006FF840, bands);
    swap(D_006FF850, lines);
    game_Menu_DrawItemPagePanels(only_spark);
    swap(D_006FF840, bands);
    swap(D_006FF850, lines);
}

static u32 sPlates[STEPS];
static s32 sPlatesAreOurs;

void begin_health_plates(void) {
    enum { PLATE = 0xC0 };
    s32 i;

    sPlatesAreOurs = color_filter() != 0;
    if (sPlatesAreOurs) {
        for (i = 0; i < STEPS; i++) {
            sPlates[i] = 0x30000000 | darker(health_color(i), PLATE);
        }
        swap(D_006FEB40, sPlates);
    }
}

void end_health_plates(void) {
    if (sPlatesAreOurs) {
        swap(D_006FEB40, sPlates);
    }
}

/* The menu draws all its pictures with this, the words for the health too. */
void draw_ui_sprites(void *pieces, s32 count, u32 color) {
    const UiPiece *first = pieces;

    if (first->kind == 0 && first->id >= FIRST_STATE_WORD && first->id < FIRST_STATE_WORD + STEPS && color_filter() != 0) {
        color = 0xFF000000 | health_color(first->id - FIRST_STATE_WORD);
    }
    game_draw_ui_sprites(pieces, count, color);
}
