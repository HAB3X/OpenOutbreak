// What the online pages show of the game: its scenarios' pictures and its characters' faces.
#pragma once

#include "parts.h"
#include "rooms.h"

// The card of SCENARIO SELECT, with its frame and its name written on it; 256 by 192 in its own dots.
void scenario_card(int32_t scenario, Box where, uint32_t colour, float solid);
// The card of a server: the game's own title when it answers, the blue noise of a closed scenario when it does not.
void server_card(bool online, Box where);
// The upper part of the picture, without the frame and the words. As much of it as has the shape of `where`; nothing is stretched.
void scenario_view(int32_t scenario, Box where, uint32_t colour, float solid);
enum { SAME_SCENARIO = -1, THE_TITLE = MOST_SCENARIOS };         // as the page below had it; what lies behind the game's title
// The whole picture behind a page: that view, dark, with the menus' lines over it. It goes from the scenario before to a new one by itself.
void online_backdrop(int32_t scenario);
// A character's face in a small frame; an empty place for NOBODY.
void survivor_face(int32_t survivor, Box where, bool lit, float solid);
// The character from the waist up, 256 by 256 in its own dots.
void survivor_portrait(int32_t survivor, Box where, uint32_t colour, float solid);
void connection_bars(int32_t bars, float left, float bottom, float solid);
void lock_sign(float middle_x, float middle_y, float solid);
