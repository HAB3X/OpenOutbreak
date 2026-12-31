/* The colours of FINE, CAUTION and DANGER while the player has a Color Filter: some that such eyes can tell apart, by their brightness as well. */
#ifndef HEALTH_COLORS_H
#define HEALTH_COLORS_H

/* 0xRRGGBB for a health step from 0, fine, to 3, danger; -1 when the game's own colours stay. */
s32 health_color(s32 step);
/* Around the drawing of the plates behind the players' names */
void begin_health_plates(void);
void end_health_plates(void);

#endif
