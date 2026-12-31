// Where the game's words and pictures were drawn, for the mouse. In English they are often wider than on the disc, or stand elsewhere.
// A caller asks with the place that something has on the disc's screen and gets the place where it, or what stands for it, really was.
// All places are in the dots that menus count in: 640 across, 448 down.
#pragma once

#include <stdbool.h>
#include <stdint.h>

typedef struct DrawnPlace { int16_t left, top, right, bottom; } DrawnPlace;     // the right column and the bottom row are outside

void place_drawn(DrawnPlace on_disc, DrawnPlace here);
// A new step of the game: what was drawn up to now is what can be asked for.
void places_new_step(void);

// What lay in this part of the disc's screen in the last finished step. Things beside each other, a key's sign and its word, are one: the answer
// goes round them all. Where one was drawn over another, the last one counts. False when nothing was drawn there, or only things
// that cannot be seen. What fades in or out still counts as long as it can be seen at all: whether a menu takes clicks then is for the
// caller to know. What is much larger than the place, such as a background, never counts.
bool place_find(DrawnPlace on_disc, DrawnPlace *here);
// The words drawn since this was asked last, and the clock. Answers how many.
int32_t texts_take(DrawnPlace *to, int32_t most);
