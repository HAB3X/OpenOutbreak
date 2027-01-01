// What our pages are put together from: the game's own window, box, light, plate and arrows (SCENARIO SELECT, CHARACTER SELECT, DIFFICULTY).
#pragma once

#include "draw.h"

enum { ROW_HEIGHT = 28 };                    // of a line in a list
static const uint32_t PALE = 0xC8D0E0, DIM = 0x8088A0, GREEN = 0x30E040, LIGHT = 0xFFFFFF;

// The window with cut corners. Inside it is as see-through as the disc's own pause window: the same colour, a quarter solid.
void part_window(Box where);
// The heading of a page, with the light that runs out at both sides.
void part_heading(const char *words, float middle_x, float middle_y, float width);
// The box of DIFFICULTY, dark inside, and the white one with the orange shine that shows what is lit.
void part_box(Box where, float solid);
void part_lit_box(Box where, float solid);
// The line of either alone, round something of any height.
void part_frame(Box where, bool lit, float solid);
// A line of a list as a plate of its own: so dark that nothing behind it disturbs the letters.
void part_row(Box where, bool lit);
// Plates across the top, each as wide as its word needs; the lit one is the page's title.
enum { TABS_Y = 24, TABS_HEIGHT = 28 };
Box part_tab_box(const char *const *names, int count, int tab);
void part_tabs(const char *const *names, int count, int lit);
void part_tabs_places(const char *const *names, int count, int lit);        // a click turns as often as it takes
// How much the place that page_place was given for this box shines because of the mouse, 0 to 1 (pages.c).
float page_shine(Box box);
// What a button shows while the mouse is over it: a weaker shine inside its box.
void part_pointed(Box where, float shine);
// The shine alone.
void part_shine(Box where, float solid);
// A plate of one colour, as behind the word DIFFICULTY.
void part_plate(Box where, uint32_t colour, float solid);
typedef enum { ARROW_LEFT, ARROW_RIGHT } ArrowWay;
enum { ARROW = 16 };
void part_arrow(ArrowWay way, float middle_x, float middle_y, float solid);
void part_arrow_at(ArrowWay way, float middle_x, float middle_y, float shine);        // larger and brighter, the more it shines
// A line with a mark on it at `share` of its way, 0 to 1. `has_middle`: its middle is marked, because that is where the value is normal.
void part_slider(Box where, float share, bool has_middle, float solid);

// The row of keys along the bottom. `button` is the PAD_ bit that a click on it presses, 0 for none.
typedef struct KeyHint { const char *text; int32_t button; } KeyHint;
void part_keys(const KeyHint *hints, int count, float middle_x, float middle_y, float width);
float part_keys_width(const char *hint);
void part_keys_places(void);                 // of the row drawn last, for the mouse
