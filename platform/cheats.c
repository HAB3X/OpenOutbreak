#include "cheats.h"
#include "enemy_lists.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "custom_rules.h"
#include "disc_names.h"
#include "player.h"
#include "port.h"

int32_t GAME_CALL g_port_cheat(int32_t what, int32_t which, int32_t count);
int32_t GAME_CALL g_port_cheat_item(int32_t row);
uint32_t GAME_CALL g_port_cheat_item_name(void);
int32_t GAME_CALL g_port_cheat_person(int32_t i);
int32_t GAME_CALL g_port_cheat_enemy(int32_t kind);
int32_t GAME_CALL g_port_cheat_stranger(int32_t i);
uint32_t GAME_CALL g_port_cheat_stranger_name(int32_t i);
int32_t GAME_CALL g_port_cheat_room(int32_t i);
int32_t GAME_CALL g_get_session_mode_byte(void);

static bool is_on[CHEATS];
static bool leaves;
static char said[96], offered[CHEAT_NAME_ROOM + 12];

bool cheats_allowed(void) { return custom_rule_now(RULE_CHEATS) && !player_settings.original && g_get_session_mode_byte() == 0; }
bool cheat_is_on(Cheat cheat) { return is_on[cheat] && cheats_allowed(); }
void cheats_all_off(void) { memset(is_on, 0, sizeof is_on); }
const char *cheat_said(void) { return said; }
bool cheat_leaves(void) { return leaves; }
const char *cheat_offered(void) { return offered; }
int32_t GAME_CALL g_cheat_on(int32_t cheat) { return cheat_is_on((Cheat)cheat); }

// ---- Words ----------------------------------------------------------------------------------------------------------------------------------------------------------

// Small letters and digits alone: what is written may have capitals, spaces and dots as it likes
static void plain(char *to, const char *from, size_t room) {
    size_t length = 0;
    for (; *from && length + 1 < room; from++)
        if (isalnum((unsigned char)*from))
            to[length++] = (char)tolower((unsigned char)*from);
    to[length] = '\0';
}

// How many letters have to be put in, taken out or changed
static int32_t distance(const char *a, const char *b) {
    enum { MOST = 64 };
    int32_t row[MOST + 1], width = (int32_t)strlen(b);
    if (width > MOST)
        return MOST;
    for (int32_t i = 0; i <= width; i++)
        row[i] = i;
    for (int32_t i = 1; *a; a++, i++) {
        int32_t corner = row[0];
        row[0] = i;
        for (int32_t k = 1; k <= width; k++) {
            int32_t above = row[k], best = corner + (*a != b[k - 1]);
            best = above + 1 < best ? above + 1 : best;
            best = row[k - 1] + 1 < best ? row[k - 1] + 1 : best;
            row[k] = best;
            corner = above;
        }
    }
    return row[width];
}

// ---- What a cheat can be chosen for ---------------------------------------------------------------------------------------------------------------------------------------

static const char *const people[] = {"Kevin", "Mark", "Jim", "George", "David", "Alyssa", "Yoko", "Cindy"};

// By the game's number of the kind; docs/VALUES.md of the decompilation. What only stands about, such as rods and typewriters, is not here.
// Nor is what cannot be without its own room: Neptune (26) without water, and 44 of File 2, which sends out parts that only its scenario has.
static const struct { uint8_t kind; const char *name; } enemies[] = {
    {43, "Thanatos"}, {1, "Zombie"}, {0, "Licker"}, {20, "Regis Licker"}, {2, "Dog"}, {4, "Rat"}, {5, "Crow"}, {22, "Hunter"}, {23, "Gamma Hunter"}, {27, "Leechman"}, {19, "Queen Leech"}, {29, "G Mutant"},
    {6, "Giant Bee"}, {7, "Giant Spider"}, {9, "Giant Moth"}, {10, "Caterpillar"}, {36, "Scissortail"}, {32, "Elephant"}, {33, "Lion"}, {41, "Tyrant"}, {45, "Axeman"},
    {48, "Flying Bug"}, {49, "Hornbill"}, {65, "Hyena"},
    {16, "Alligator"}, {18, "Giant Flea"}, {64, "Gigantic Flea"}, {34, "Great Vine"}, {35, "Vine"},
    {28, "Giant Arm"}, {40, "Pale Giant"}, {31, "Stitched Man"}, {25, "Giant Shark"}, {8, "Pale Spider"}, {24, "Centipede"}, {3, "Cockroach"},   // in no scenario
};

// The next choice after `at`, which begins at -1; false after the last.
// A room that has a name
static bool next_room(int32_t *at, int32_t first, int32_t *which, char name[CHEAT_NAME_ROOM]) {
    for (*at = *at < first ? first : *at;; ++*at) {
        int32_t found = g_port_cheat_room(*at - first);
        const char *english = found < 0 ? NULL : disc_room_name(found >> 24, found & 0xFF);
        if (found < 0)
            return false;
        if (!english)
            continue;
        *which = CHEAT_ROOMS | (found & 0xFFFFFF);
        snprintf(name, CHEAT_NAME_ROOM, "%s", english);
        return true;
    }
}

static bool next_enemy(int32_t *at, int32_t *which, char name[CHEAT_NAME_ROOM]) {
    while (++*at < (int32_t)COUNT(enemies) && !g_port_cheat_enemy(enemies[*at].kind))
        ;
    if (*at >= (int32_t)COUNT(enemies))
        return false;
    *which = enemies[*at].kind;
    snprintf(name, CHEAT_NAME_ROOM, "%s", enemies[*at].name);
    return true;
}

// Its looks: 0 is the one that most scenarios have. `which` holds the kind, and above that the look, from 1; 0 there for the first
static int32_t look_of(const CheatMatch *match) {
    int32_t turn = 0, look = (match->which >> 8) - 1;
    while (look >= 0 && enemy_other_look(match->which & 0xFF, ++turn) != look)
        ;
    return turn;
}

int32_t cheat_looks(const CheatMatch *match, int32_t *now) {
    int32_t count = 1;
    if (cheat_rows[match->cheat].kind != NEEDS_ENEMY || match->which < 0)
        return 0;
    while (enemy_other_look(match->which & 0xFF, count) >= 0)
        count++;
    *now = look_of(match);
    return count;
}

void cheat_turn_look(CheatMatch *match, int32_t by) {
    int32_t now, count = cheat_looks(match, &now), kind = match->which & 0xFF;
    if (count > 1) {
        now = (now + by + count) % count;
        match->which = now ? kind | (enemy_other_look(kind, now) + 1) << 8 : kind;
    }
}

static bool next_choice(CheatKind kind, int32_t *at, int32_t *which, char name[CHEAT_NAME_ROOM]) {
    if (kind == NEEDS_ENEMY)
        return next_enemy(at, which, name);
    if (kind == NEEDS_STRANGER) {
        *which = g_port_cheat_stranger(++*at);
        if (*which >= 0)
            snprintf(name, CHEAT_NAME_ROOM, "%s", game_text(g_port_cheat_stranger_name(*at)));
        return *which >= 0;
    }
    enum { FIRST_ROOM = 100 };               // the partners come before
    if (kind == NEEDS_PLACE) {
        int32_t found = ++*at < FIRST_ROOM ? g_port_cheat_person(*at) : -1;
        if (found < 0)
            return next_room(at, FIRST_ROOM, which, name);
        *which = found >> 8;
        snprintf(name, CHEAT_NAME_ROOM, "%s", people[found & 7]);
        return true;
    }
    static const char *const all[] = {"Everything", "All Healing", "All Weapons", "All Ammo"};         // before the single ones
    enum { FIRST_ITEM = COUNT(all) };
    if (++*at < FIRST_ITEM) {
        *which = ALL_ITEMS + *at;
        snprintf(name, CHEAT_NAME_ROOM, "%s", all[*at]);
        return true;
    }
    int32_t found = g_port_cheat_item(*at - FIRST_ITEM);
    *at = found < 0 ? -1 : found + FIRST_ITEM;
    *which = found;
    if (*at >= 0)
        snprintf(name, CHEAT_NAME_ROOM, "%s", game_text(g_port_cheat_item_name()));
    return *at >= 0;
}

bool cheat_has_choices(CheatKind kind) { return kind == NEEDS_ITEM || kind == NEEDS_PLACE || kind == NEEDS_ENEMY || kind == NEEDS_STRANGER; }

// "shotgun shells 20": the number, and the text without it. 0 when there is none, or nothing else.
static int32_t take_number(char *text) {
    char *last = strrchr(text, ' ');
    if (!last || !last[1] || last[1 + strspn(last + 1, "0123456789")])
        return 0;
    *last = '\0';
    return atoi(last + 1);
}

// ---- Finding what is meant ---------------------------------------------------------------------------------------------------------------------------------------------------

static void match_code(char to[CHEAT_NAME_ROOM + 12], const char *code, const char *choice) {
    snprintf(to, CHEAT_NAME_ROOM + 12, "%s%s%.38s", code, choice && choice[0] ? " " : "", choice ? choice : "");
    for (; *to; to++)
        *to = (char)tolower((unsigned char)*to);
}

static CheatMatch match_of(Cheat cheat, int32_t which, const char *choice) {
    CheatMatch match = {.cheat = cheat, .which = which};
    snprintf(match.name, sizeof match.name, "%s", choice ? choice : cheat_rows[cheat].name);
    match_code(match.code, cheat_rows[cheat].code, choice);
    return match;
}

int32_t cheat_matches(const char *typed, CheatMatch to[MOST_CHEAT_MATCHES]) {
    char text[96], all[96], wanted[96], name[CHEAT_NAME_ROOM], word[CHEAT_NAME_ROOM];
    int32_t count = 0;
    snprintf(text, sizeof text, "%s", typed);
    plain(all, text, sizeof all);
    take_number(text);
    plain(wanted, text, sizeof wanted);
    // A cheat's whole code, and then a part of a choice's name; first the names that begin so, then those that have it anywhere
    for (int32_t c = 0; c < CHEATS; c++) {
        char code[32];
        plain(code, cheat_rows[c].code, sizeof code);
        size_t length = strlen(code);
        if (!cheat_has_choices(cheat_rows[c].kind) || strncmp(wanted, code, length) != 0 || (wanted[length] == '\0' && !strchr(typed, ' ')))
            continue;
        for (int32_t inside = 0; inside < 2; inside++)
            for (int32_t at = -1, which; count < MOST_CHEAT_MATCHES && next_choice(cheat_rows[c].kind, &at, &which, name);) {
                plain(word, name, sizeof word);
                const char *found = strstr(word, wanted + length);
                if (found && (found != word) == inside)
                    to[count++] = match_of((Cheat)c, which, name);
            }
    }
    // Or the beginning of a cheat's code or name
    for (int32_t inside = 0; !count && inside < 2; inside++)
        for (int32_t c = 0; c < CHEATS; c++) {
            char code[32], title[CHEAT_NAME_ROOM];
            plain(code, cheat_rows[c].code, sizeof code);
            plain(title, cheat_rows[c].name, sizeof title);
            bool begins = strncmp(code, all, strlen(all)) == 0 || (cheat_rows[c].kind == TAKES_NUMBER && strcmp(code, wanted) == 0);
            if (inside ? !begins && strstr(title, wanted) != NULL : begins)
                to[count++] = match_of((Cheat)c, -1, NULL);
        }
    return count;
}

// ---- Doing it ------------------------------------------------------------------------------------------------------------------------------------------------------------------------

void cheat_do(const CheatMatch *match, int32_t count) {
    static const char *const answers[CHEAT_ANSWERS] = {[CHEAT_ON_THE_FLOOR] = "On the floor in front of you", [CHEAT_NO_PLACE] = "Too many items. Clear Items makes room", [CHEAT_NOBODY] = "Nobody here", [CHEAT_NOT_NOW] = "Not now", [CHEAT_ONLY_SOME] = "No room for more", [CHEAT_TOO_MANY] = "No room for another one here", [CHEAT_REST_LEFT] = "No room for the rest. Take some first",
                                                       [CHEAT_NO_CLOCK] = "No countdown runs now"};
    const CheatRow *row = &cheat_rows[match->cheat];
    leaves = false;
    if (!cheats_allowed())
        return;
    if (row->kind == IS_SWITCH) {
        is_on[match->cheat] = !is_on[match->cheat];
        snprintf(said, sizeof said, "%s: %s", row->name, is_on[match->cheat] ? "On" : "Off");
        return;
    }
    if (row->kind == TAKES_NUMBER && count <= 0)
        count = row->number;
    int32_t answer = g_port_cheat(match->cheat, match->which, count);
    leaves = answer == CHEAT_LEAVES;
    log_line("cheat: %s, answer %d", match->code, (int)answer);
    if (answer > CHEAT_WAS_DONE && answer < CHEAT_LEAVES)
        snprintf(said, sizeof said, "%s", answers[answer]);
    else
        snprintf(said, sizeof said, "%s: Done", match->name);
}

// The nearest right one: of the choices when the code was right, else of the codes
static void offer_nearest(const char *typed) {
    char wanted[96], word[CHEAT_NAME_ROOM], name[CHEAT_NAME_ROOM], best[CHEAT_NAME_ROOM] = "", text[96];
    int32_t least = 1000;
    snprintf(text, sizeof text, "%s", typed);
    take_number(text);
    plain(wanted, text, sizeof wanted);
    for (int32_t c = 0; c < CHEATS; c++) {
        char code[32];
        plain(code, cheat_rows[c].code, sizeof code);
        size_t length = strlen(code);
        if (cheat_has_choices(cheat_rows[c].kind) && strncmp(wanted, code, length) == 0) {
            const char *rest = strchr(text, ' ');
            for (int32_t at = -1, which; next_choice(cheat_rows[c].kind, &at, &which, name);) {
                plain(word, name, sizeof word);
                int32_t far = distance(wanted + length, word);
                if (far < least)
                    least = far, snprintf(best, sizeof best, "%s", name);
            }
            match_code(offered, cheat_rows[c].code, best);
            if (best[0])
                snprintf(said, sizeof said, "%s called %.24s. %s?", cheat_rows[c].kind == NEEDS_ITEM ? "No item" : cheat_rows[c].kind == NEEDS_ENEMY ? "No enemy" : cheat_rows[c].kind == NEEDS_STRANGER ? "Nobody" : "No room or partner here", rest ? rest + 1 : text, best);
            else
                snprintf(said, sizeof said, "Nobody here");
            return;
        }
    }
    for (int32_t c = 0; c < CHEATS; c++) {
        plain(word, cheat_rows[c].code, sizeof word);
        int32_t far = distance(wanted, word);
        if (far < least)
            least = far, snprintf(best, sizeof best, "%s", cheat_rows[c].code);
    }
    snprintf(offered, sizeof offered, "%s", best);
    snprintf(said, sizeof said, "No code %.24s. %s?", typed, best);
}

bool cheat_do_typed(const char *typed, const CheatMatch *lit) {
    static CheatMatch matches[MOST_CHEAT_MATCHES];
    char text[96], wanted[96], code[CHEAT_NAME_ROOM + 12];
    int32_t count = cheat_matches(typed, matches), meant = count == 1 ? 0 : -1;
    snprintf(text, sizeof text, "%s", typed);
    int32_t number = take_number(text);
    plain(wanted, text, sizeof wanted);
    for (int32_t i = 0; i < count && meant < 0; i++) {
        plain(code, matches[i].code, sizeof code);
        if (strcmp(code, wanted) == 0)
            meant = i;
    }
    offered[0] = '\0';
    if (meant < 0 && count == 0) {
        offer_nearest(typed);
        return false;
    }
    if (meant < 0) {
        snprintf(offered, sizeof offered, "%s", matches[0].code);
        snprintf(said, sizeof said, "%s or %s?", matches[0].name, matches[1].name);
        return false;
    }
    if (cheat_has_choices(cheat_rows[matches[meant].cheat].kind) && matches[meant].which < 0) {
        snprintf(said, sizeof said, "%s: which one?", matches[meant].name);
        return false;
    }
    bool is_lit = lit && lit->cheat == matches[meant].cheat && strcmp(lit->code, matches[meant].code) == 0;
    cheat_do(is_lit ? lit : &matches[meant], number);
    return true;
}
