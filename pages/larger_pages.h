// Larger Interface for our own pages. Those that have room for it are drawn larger, and the mouse finds everything where it is drawn. The others, such as
// CONTROLS and the pages of NETWORK PLAY, fill the screen already.
#pragma once

#include "draw.h"

// Around the drawing of a page and the telling of its places: what lies between is enlarged.
void larger_begin(void);
void larger_end(void);
// Where a box really goes.
Box larger_box(Box box);
