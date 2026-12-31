// How fast the game's time passes on the PC's clock. Its steps stay the same, one after another, with everything in them: only the waiting between them changes.
#pragma once

// How many refreshes of the TV pass in the time of one: 1 as ever, 0 without any waiting and without a picture.
int speed_now(void);
