#include "rule_set.h"

#include <ctype.h>
#include <string.h>

const RuleRow rule_rows[RULES] = {
    [RULE_ENEMY_HEALTH] = {RULES_OF_ENEMIES, "Health", "How much an enemy can take", {25, 50, 75, 100, 150, 200, 300, NO_VALUE}, 3, {0}},
    [RULE_ENEMY_DAMAGE] = {RULES_OF_ENEMIES, "Damage", "What their hits and bites do", {25, 50, 75, 100, 150, 200, 300, NO_VALUE}, 3, {0}},
    [RULE_ENEMIES] = {RULES_OF_ENEMIES, "Number", "How many zombies there are", {25, 50, 75, 100, 150, 200, NO_VALUE}, 3, {0}},
    [RULE_ENEMY_SPEED] = {RULES_OF_ENEMIES, "Speed", "How fast they move", {50, 75, 100, 125, 150, 200, NO_VALUE}, 2, {0}},
    [RULE_ENEMY_SIGHT] = {RULES_OF_ENEMIES, "Sight", "From how far they notice you", {25, 50, 75, 100, 150, 200, 300, NO_VALUE}, 3, {0}},
    [RULE_AMMUNITION] = {RULES_OF_SUPPLIES, "Ammunition", "How many rounds lie about", {25, 50, 75, 100, 150, 200, 300, NO_VALUE}, 3, {0}},
    [RULE_HEALING] = {RULES_OF_SUPPLIES, "Healing", "What herbs and medicine give back", {25, 50, 75, 100, 150, 200, 300, NO_VALUE}, 3, {0}},
    [RULE_INFECTION] = {RULES_OF_PLAYER, "Infection", "How fast the virus rises", {0, 25, 50, 75, 100, 150, 200, 300}, 4, {0}},
    [RULE_TIME_LIMITS] = {RULES_OF_SCENARIO, "Time Limits", "How long a countdown lasts", {50, 75, 100, 150, 200, NO_VALUE}, 2, {0}},
    [RULE_FRIENDLY_FIRE] = {RULES_OF_SCENARIO, "Friendly Fire", "Shots and blows hurt partners too", {0, 1, NO_VALUE}, 0, {"Off", "On"}},
    [RULE_POCKETS] = {RULES_OF_SUPPLIES, "Pockets", "How much everybody can carry", {2, 3, 4, NO_VALUE}, 2, {"2", "3", "4"}},
    [RULE_WEAPON_WEAR] = {RULES_OF_SUPPLIES, "Weapon Wear", "How soon pipes, bats and the like break", {100, 150, 200, NO_VALUE}, 0, {"Normal", "Faster", "Twice"}},
    [RULE_MAP] = {RULES_OF_SUPPLIES, "Map", "Off: nobody has one", {0, 1, NO_VALUE}, 1, {"Off", "On"}},
    [RULE_ONE_LIFE] = {RULES_OF_PLAYER, "One Life", "Who goes down does not get up again", {0, 1, NO_VALUE}, 0, {"Off", "On"}},
    [RULE_BLEED_OUT] = {RULES_OF_PLAYER, "Bleed Out", "Bleeding, and the time left on the floor", {100, 200, NO_VALUE}, 0, {"Normal", "Faster"}},
    [RULE_PARTNERS] = {RULES_OF_PLAYER, "Partners Share", "Whether they bring you things", {PARTNERS_KEEP_THEIR_OWN, PARTNERS_SHARE, NO_VALUE}, 1, {"Off", "On"}},
    [RULE_CHEATS] = {RULES_OF_SCENARIO, "Cheats", "A key opens them in play. No points and no unlocks then", {0, 1, NO_VALUE}, 0, {"Off", "On"}},
    [RULE_PARTNER_HEALTH] = {RULES_OF_PLAYER, "Partner Health", "How much your partners can take", {25, 50, 75, 100, 150, 200, 300, NO_VALUE}, 3, {0}},
    [RULE_ITEM_SHUFFLE] = {RULES_OF_CHANCE, "Item Shuffle", "Weapons, ammunition and medicine change places", {0, 1, NO_VALUE}, 0, {"Off", "On"}},
    [RULE_ENEMIES_RETURN] = {RULES_OF_ENEMIES, "Return", "How soon beaten ones are back", {0, 100, 50, 25, NO_VALUE}, 1, {"Never", "Normal", "Sooner", "Soon"}},
    [RULE_HUNTED] = {RULES_OF_ENEMIES, "Hunted", "One follows you from room to room", {0, 1, NO_VALUE}, 0, {"Off", "On"}},
    [RULE_ENEMY_SHUFFLE] = {RULES_OF_CHANCE, "Enemy Shuffle", "Who waits where", {0, 1, NO_VALUE}, 0, {"Off", "On"}},
};

bool rule_is_offered(Rule rule) {
    return rule != RULE_ENEMY_SPEED && rule != RULE_ENEMY_SIGHT && rule != RULE_WEAPON_WEAR && rule != RULE_BLEED_OUT && rule != RULE_PARTNERS;
}

bool rule_is_for_one(Rule rule) { return rule == RULE_CHEATS || rule == RULE_HUNTED; }

void rules_leave_out_for_one(RuleSet *set) {
    for (int32_t i = 0; i < RULES; i++)
        if (rule_is_for_one((Rule)i))
            set->choice[i] = rule_rows[i].normal;
}

int32_t rule_choices(Rule rule) {
    enum { MOST = sizeof rule_rows->values / sizeof *rule_rows->values };
    int32_t count = 0;
    while (count < MOST && rule_rows[rule].values[count] != NO_VALUE)
        count++;
    return count;
}

RuleSet rules_normal(void) {
    RuleSet set = {.code = 0};
    for (int32_t i = 0; i < RULES; i++)
        set.choice[i] = rule_rows[i].normal;
    return set;
}

bool rules_are_normal(const RuleSet *set) {
    for (int32_t i = 0; i < RULES; i++)
        if (set->choice[i] != rule_rows[i].normal)
            return false;
    return true;
}

bool rules_are_same(const RuleSet *a, const RuleSet *b) { return memcmp(a->choice, b->choice, sizeof a->choice) == 0 && a->code == b->code; }

bool rules_need_code(const RuleSet *set) { return set->choice[RULE_ITEM_SHUFFLE] || set->choice[RULE_ENEMY_SHUFFLE]; }

// ---- The code ------------------------------------------------------------------------------------------------------------------------------------------

static const char code_signs[] = " ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789";         // each is a digit, the first letter the lowest; none is 0
enum { CODE_SIGNS = sizeof code_signs - 1 };

bool code_from_word(const char *word, uint32_t *code) {
    size_t length = strlen(word);
    uint32_t number = 0;
    if (!length || length >= CODE_WORD)
        return false;
    while (length--) {
        const char *sign = strchr(code_signs + 1, toupper((unsigned char)word[length]));
        if (!sign)
            return false;
        number = number * CODE_SIGNS + (uint32_t)(sign - code_signs);
    }
    *code = number;
    return true;
}

uint32_t code_by_chance(uint32_t chance) {
    static const char clear[] = "ABCDEFGHJKLMNPQRSTUVWXYZ23456789";
    enum { CLEAR = sizeof clear - 1, SIGNS = 4 };
    char word[SIGNS + 1] = "";
    uint32_t code = 0;
    for (int32_t i = 0; i < SIGNS; i++, chance /= CLEAR)
        word[i] = clear[chance % CLEAR];
    code_from_word(word, &code);
    return code;
}

void code_to_word(uint32_t code, char word[CODE_WORD]) {
    int32_t length = 0;
    for (; code && length < CODE_WORD - 1; code /= CODE_SIGNS)
        word[length++] = code_signs[code % CODE_SIGNS];
    word[length] = '\0';
}

// Whether it is one that code_from_word gives
static bool code_is_sound(uint32_t code) {
    char word[CODE_WORD];
    uint32_t back;
    code_to_word(code, word);
    return !code || (code_from_word(word, &back) && back == code);
}

// ---- Kept and sent -------------------------------------------------------------------------------------------------------------------------------------

// One byte for the form, then for each row its value as a number of steps from the normal one, so that a row may get more values later at either end.
// The code has the last four bytes, the lowest first.
enum { FORM = 1, MIDDLE = 64, CODE_BYTES = 4, CODE_AT = RULES_PACKED - CODE_BYTES };
_Static_assert(1 + RULES <= CODE_AT, "every row has its byte");

void rules_pack(const RuleSet *set, uint8_t to[RULES_PACKED]) {
    memset(to, 0, RULES_PACKED);
    if (rules_are_normal(set))
        return;
    to[0] = FORM;
    for (int32_t i = 0; i < RULES; i++)
        to[1 + i] = (uint8_t)(MIDDLE + set->choice[i] - rule_rows[i].normal);
    for (int32_t i = 0; i < CODE_BYTES; i++)
        to[CODE_AT + i] = (uint8_t)(set->code >> 8 * i);
}

bool rules_unpack(const uint8_t from[RULES_PACKED], RuleSet *set) {
    static const uint8_t nothing[RULES_PACKED];
    *set = rules_normal();
    if (memcmp(from, nothing, RULES_PACKED) == 0)
        return true;
    RuleSet read = {.code = 0};
    bool good = from[0] == FORM && memcmp(from + 1 + RULES, nothing, CODE_AT - 1 - RULES) == 0;
    for (int32_t i = 0; good && i < RULES; i++) {
        int32_t choice = from[1 + i] - MIDDLE + rule_rows[i].normal;
        good = choice >= 0 && choice < rule_choices((Rule)i);
        read.choice[i] = (int8_t)choice;
    }
    for (int32_t i = 0; i < CODE_BYTES; i++)
        read.code |= (uint32_t)from[CODE_AT + i] << 8 * i;
    good = good && code_is_sound(read.code);
    if (good)
        *set = read;
    return good;
}

bool rules_are_sound(const uint8_t rules[RULES_PACKED]) {
    RuleSet unused;
    return rules_unpack(rules, &unused);
}
