/* How much an enemy has left, as a thin bar over its head, and how much a hit took, as a number that rises from it. Both only read what the game keeps. */
#include "options.h"
#include "object.h"
#include "enemy.h"
#include "game.h"
#include "sprite2d.h"
#include "gamedecl.h"
#include "port/menus/menus.h"
#include "port/play/aim_view.h"
#include "port/play/comfort.h"
#include "port/play/play.h"

extern Enemy gEnemyPool[ENEMIES];
extern DrawObjFull gPlayers[];
s32 Sprite2D_DrawRectScreen(Rect2D *r);
void draw_text_at_cursor(u8 *text);
void set_active_font_draw_order(s32 order);
void set_active_font_palette_index(s32 index);
void set_active_font_cursor_xy(s32 x, s32 y);

enum { MOST_NUMBERS = 16, STEPS_SHOWN = 30, STEPS_FADING = 10, FULL = 0x80 };
static const f32 HEAD = 185.0f, CHEST = 120.0f;                 /* above the floor */

typedef struct {
    f32 place[3];
    s16 taken, steps;                                           /* steps left */
} Number;
static Number numbers[MOST_NUMBERS];
static struct { s16 hp; u8 who; } before[ENEMIES];     /* `who`: its row of the scenario's enemies, as another may have come into the same record */
static s32 room;

static void box(f32 left, f32 top, f32 width, f32 height, u32 colour) {
    Rect2D r;

    r.x0 = left;
    r.y0 = top;
    r.x1 = left + width;
    r.y1 = top + height;
    r.color = colour;
    Sprite2D_DrawRectScreen(&r);
}

static s32 is_here(const Enemy *enemy) { return enemy->active && enemy->visible && enemy->room == gPlayers[gGame.playerNo].room; }

/* In the colours of the health card: green, yellow, red. Nearer enemies have a longer one. */
static void draw_bar(const Enemy *enemy) {
    enum { NARROWEST = 24, WIDEST = 56, HEIGHT = 3 };
    f32 place[3], x, y, away, width, part;
    u32 colour;

    place[0] = enemy->pos[0];
    place[1] = enemy->pos[1] + HEAD;
    place[2] = enemy->pos[2];
    if (enemy->hp <= 0 || enemy->maxHp <= 0 || !in_picture(place, &x, &y, &away) || !can_be_hit(enemy)) {
        return;
    }
    width = 30000.0f / away;
    width = width < NARROWEST ? NARROWEST : width > WIDEST ? WIDEST : width;
    part = enemy->hp < enemy->maxHp ? (f32)enemy->hp / enemy->maxHp : 1.0f;
    colour = part > 0.5f ? 0xFF30C030 : part > 0.25f ? 0xFFC0C030 : 0xFFC03030;
    x -= width / 2.0f;
    box(x - 1.0f, y - 1.0f, width + 2.0f, HEIGHT + 2.0f, 0xA0080E20);
    box(x, y, width * part < 1.0f ? 1.0f : width * part, HEIGHT, colour);
}

static void add_number(const Enemy *enemy, s32 taken) {
    Number *oldest = &numbers[0];
    s32 i;

    for (i = 1; i < MOST_NUMBERS; i++) {
        if (numbers[i].steps < oldest->steps) {
            oldest = &numbers[i];
        }
    }
    oldest->place[0] = enemy->pos[0];
    oldest->place[1] = enemy->pos[1] + CHEST;
    oldest->place[2] = enemy->pos[2];
    oldest->taken = taken;
    oldest->steps = STEPS_SHOWN;
}

/* Every step, so that a hit is seen the moment the health falls */
static void compare(s32 counts) {
    s32 i;

    for (i = 0; i < ENEMIES; i++) {
        const Enemy *enemy = &gEnemyPool[i];
        s32 hp = enemy->hp > 0 ? enemy->hp : 0;

        if (counts && is_here(enemy) && before[i].who == enemy->set && hp < before[i].hp) {
            add_number(enemy, before[i].hp - hp);
        }
        before[i].hp = hp;
        before[i].who = enemy->set;
    }
}

static void draw_number(const Number *number) {
    enum { LETTER = 16, RISES = 24 };
    s32 alpha = number->steps < STEPS_FADING ? FULL * number->steps / STEPS_FADING : FULL;
    f32 x, y, away;
    char text[8];

    if (!in_picture(number->place, &x, &y, &away)) {
        return;
    }
    sprintf(text, "%d", number->taken);
    set_active_font_draw_order(-2);
    set_font_square_size(LETTER);
    set_active_font_palette_index(0);
    set_active_font_packed_rgba((u32)alpha << 24 | 0x40C0E0);
    set_active_font_cursor_xy(x - text_width(text, LETTER) / 2, y - RISES * (STEPS_SHOWN - number->steps) / STEPS_SHOWN);
    draw_text_at_cursor((u8 *)text);
}

static void show_numbers(void) {
    s32 now = gPlayers[gGame.playerNo].room;
    s32 i;

    compare(now == room);
    for (i = 0; i < MOST_NUMBERS; i++) {
        if (now != room) {
            numbers[i].steps = 0;
        } else if (numbers[i].steps > 0) {
            draw_number(&numbers[i]);
            numbers[i].steps--;
        }
    }
    room = now;
}

void show_enemy_health(void) {
    s32 i;

    if (!plays_now()) {
        room = -1;
        return;
    }
    for (i = 0; comfort_now(COMFORT_ENEMY_HEALTH) && i < ENEMIES; i++) {
        if (is_here(&gEnemyPool[i])) {
            draw_bar(&gEnemyPool[i]);
        }
    }
    if (comfort_now(COMFORT_DAMAGE)) {
        show_numbers();
    } else {
        room = -1;
    }
}
