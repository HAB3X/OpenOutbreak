// Who comes along when the player plays alone. The menus' own record has room for two partners, so what the player chose on our page PARTNERS is kept
// here and given to the game once it has set its characters up (port/play/company.c).
#pragma once

#include <stdint.h>

enum { MOST_PARTNERS = 7, GAMES_CHOICE = -1 };

typedef struct Companion {
    int32_t character;                       // 0 to 7, Kevin to Cindy: whose voice and skills
    int32_t model;                           // 0: as himself; else one of the special characters, its number and 1
    char name[24];
} Companion;

typedef struct Company {
    int32_t count;                           // GAMES_CHOICE: the disc's own way
    Companion who[MOST_PARTNERS];
} Company;
extern Company company;

// Everybody the player can ask, in the order of the disc's wheel and then the special ones the save has.
enum { MOST_CANDIDATES = 8 + 128 };
extern Companion candidates[MOST_CANDIDATES];
extern int32_t candidate_count;
