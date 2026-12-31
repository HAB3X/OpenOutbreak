// The key Screenshot: the picture as it is shown goes to Pictures/OpenOutbreak in the player's own folder, and a word on the screen says so.
#pragma once

// Another folder, for tests.
void screenshots_go_to(const char *folder);
void screenshot_take(void);
// Once a step, when the game has drawn everything of it.
void screenshot_draw(void);
