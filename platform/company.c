#include "company.h"

#include <ctype.h>
#include <stdio.h>
#include <string.h>

#include "../pages/rooms.h"
#include "port.h"

Company company = {.count = GAMES_CHOICE};
Companion candidates[MOST_CANDIDATES];
int32_t candidate_count;

// The disc writes the special ones in capitals, HUNK. Ours stand among the others, so each word keeps only its first.
static void add(int32_t character, int32_t model, const char *name) {
    Companion *to = &candidates[candidate_count++];
    *to = (Companion){.character = character, .model = model};
    bool begins = true;
    for (size_t i = 0; name[i] && i + 1 < sizeof to->name; i++) {
        to->name[i] = (char)(begins ? toupper((unsigned char)name[i]) : tolower((unsigned char)name[i]));
        begins = !isalpha((unsigned char)name[i]);
    }
}

// ---- For the game's side --------------------------------------------------------------------------------------------------------------------

// The player is this one himself, so the others are to be had.
void GAME_CALL g_candidates_begin(int32_t character, int32_t model) {
    candidate_count = 0;
    for (int32_t i = 0; i < SURVIVORS; i++)
        if (i != character || model)
            add(i, 0, survivor_names[i]);
}
void GAME_CALL g_candidates_add(int32_t character, int32_t model, uint32_t name) {
    if (candidate_count < MOST_CANDIDATES && name)
        add(character, model, game_pointer(name));
}
int32_t GAME_CALL g_company_count(void) { return company.count; }
int32_t GAME_CALL g_company_character(int32_t i) { return company.who[i].character; }
int32_t GAME_CALL g_company_model(int32_t i) { return company.who[i].model; }
