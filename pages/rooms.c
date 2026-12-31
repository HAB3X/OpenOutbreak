#include "rooms.h"

#include "../network/the_game.h"

static const char *const names_of_file_1[SCENARIOS_OF_FILE_1] = {"Outbreak", "Below Freezing Point", "The Hive", "Hellfire", "Decisions, Decisions"};
static const char *const names_of_file_2[SCENARIOS_OF_FILE_2] = {"Wild Things", "Underbelly", "Flashback", "Desperate Times", "End of the Road", "Elimination 1", "Elimination 2", "Elimination 3",
                                                                "Showdown 1", "Showdown 2", "Showdown 3"};
const char *scenario_name(int32_t scenario) { return (the_game() == FILE_2 ? names_of_file_2 : names_of_file_1)[scenario]; }
bool room_is_for_us(const Room *room) { return !room->game || room->game == the_game(); }
const char *const survivor_names[SURVIVORS] = {"Kevin", "Mark", "Jim", "George", "David", "Alyssa", "Yoko", "Cindy"};
const char *const difficulty_names[DIFFICULTIES] = {"Easy", "Normal", "Hard", "Very Hard"};

const char *room_difficulty(const Room *room) {
    RuleSet set;
    return rules_unpack(room->rules, &set) && !rules_are_normal(&set) ? "Custom" : difficulty_names[room->difficulty];
}

static const Room *chosen;
static const RoomSource *source = &made_up_rooms;
void rooms_use(const RoomSource *which) { source = which; }
const RoomSource *rooms_source(void) { return source; }
bool rooms_are_real(void) { return source == &real_rooms; }
void room_choose(const Room *room) { chosen = room; }
const Room *room_chosen(void) { return chosen ? chosen : made_up_rooms.at(LIST_ROOMS, 0); }
