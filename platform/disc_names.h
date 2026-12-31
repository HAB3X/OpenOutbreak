// The rooms' names in English that the game's makers left on the disc: the game shows them while a door loads.
#pragma once

#include <stddef.h>
#include <stdint.h>

// The English name of a room; NULL when the disc has none. `scenario` is the number of its archive of rooms.
const char *disc_room_name(int32_t scenario, int32_t room);
// Gives each room's name, in Japanese and in English.
void disc_names_read(void (*take)(const char *japanese, size_t length, const char *english));
