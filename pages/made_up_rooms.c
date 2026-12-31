// Rooms that nobody is in, for looking at the online pages and for their tests. A player never sees them.
#include "rooms.h"

#include "../platform/port.h"

static const Room rooms[] = {
    {"Last Call at J's", OUTBREAK, NORMAL, 4, 4, false,
     {{"Marlowe", KEVIN, true, true, true, false, false}, {"tofu_4th", CINDY, true, true, false, false, false}, {"Reyes", MARK, true, false, false, false, false}}, {0}, 0, false},
    {"No Heating", BELOW_FREEZING_POINT, HARD, 4, 3, false, {{"Ingrid", YOKO, true, true, true, false, false}, {"Pell", DAVID, true, true, false, false, false}}, {0}, 0, false},
    {"Friends Only", HELLFIRE, NORMAL, 4, 4, true,
     {{"Okafor", GEORGE, true, true, true, false, false}, {"Lune", ALYSSA, true, true, false, false, false}, {"Bram", JIM, true, true, false, false, false}}, {0}, 0, false},
    {"Night Shift", THE_HIVE, VERY_HARD, 3, 2, false, {{"Sato", GEORGE, true, true, true, false, false}}, {0}, 0, false},
    {"University or Bust", DECISIONS_DECISIONS, NORMAL, 4, 3, false, {{"Wren", ALYSSA, true, true, true, false, false}, {"Dov", KEVIN, true, true, false, false, false}}, {0}, 0, false},
    {"First Time, Please Be Nice", OUTBREAK, EASY, 4, 1, false, {{"Pim", JIM, true, true, true, false, false}}, {0}, 0, false},
};
static const Room local[] = {{"Living Room", THE_HIVE, NORMAL, 4, 4, false, {{"Sam", DAVID, true, true, true, false, false}, {"Noa", YOKO, true, true, false, false, false}}, {0}, 0, false}};

static int32_t count(RoomList list) { return list == LIST_ROOMS ? (int32_t)COUNT(rooms) : (int32_t)COUNT(local); }
static const Room *at(RoomList list, int32_t i) { return list == LIST_ROOMS ? &rooms[i] : &local[i]; }
static const Server servers[] = {{"OBSRV", true, true, true}, {"Raccoon Night", true, false, false}};
static int32_t server_count(void) { return (int32_t)COUNT(servers); }
static const Server *server(int32_t i) { return &servers[i]; }
const RoomSource made_up_rooms = {count, at, server_count, server};
