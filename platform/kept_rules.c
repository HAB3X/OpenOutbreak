// In the settings each rule is its value, as the page shows it, so that the file can be read and changed by hand. A number that no row has counts as the
// game's own, and so does one that is missing.
#include "kept_rules.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include "settings.h"

typedef struct Kept { char name[RULE_SET_NAME]; RuleSet set; } Kept;
enum { NUMBERS_ROOM = RULES * 4 + 1 + CODE_WORD };      // behind the numbers a code: "100 50 1/ABCD"
// By the rows' values, in their order: what is not named keeps the game's own
typedef struct Changed { Rule rule; int16_t value; } Changed;
enum { MOST_CHANGED = 7 };
static const struct { const char *name, *help; Changed rows[MOST_CHANGED]; int32_t count; } ready[READY_RULE_SETS] = {
    {"Story", "Weaker enemies, a slow virus, more supplies", {{RULE_ENEMY_HEALTH, 50}, {RULE_ENEMY_DAMAGE, 50}, {RULE_AMMUNITION, 200}, {RULE_HEALING, 150}, {RULE_INFECTION, 50}, {RULE_TIME_LIMITS, 150}}, 6},
    {"Survival", "Little to find, and three pockets", {{RULE_AMMUNITION, 50}, {RULE_HEALING, 75}, {RULE_POCKETS, 3}, {RULE_WEAPON_WEAR, 150}}, 4},
    {"Nightmare+", "Strong enemies, a fast virus, and one life", {{RULE_ENEMY_DAMAGE, 150}, {RULE_ENEMY_SPEED, 150}, {RULE_ENEMY_SIGHT, 200}, {RULE_INFECTION, 150}, {RULE_ONE_LIFE, 1}, {RULE_BLEED_OUT, 200}}, 6},
    {"Horde", "Much ammunition, and weaker enemies", {{RULE_AMMUNITION, 300}, {RULE_ENEMY_HEALTH, 75}, {RULE_ENEMY_SIGHT, 300}}, 3},
};
static Kept kept[MOST_RULE_SETS];
static int32_t count;
static char read_from[sizeof settings.rule_sets];

static void set_to(RuleSet *set, Rule rule, long value) {
    for (int32_t k = 0; k < rule_choices(rule); k++)
        if (rule_rows[rule].values[k] == value)
            set->choice[rule] = (int8_t)k;
}

static RuleSet read_numbers(const char *text) {
    RuleSet set = rules_normal();
    for (int32_t i = 0; i < RULES; i++) {
        char *end;
        long number = strtol(text, &end, 10);
        if (end == text)
            break;
        text = end + (*end == '_');               // a script writes _ for a space
        set_to(&set, (Rule)i, number);
    }
    text += strcspn(text, "/;");
    if (*text == '/') {
        char word[CODE_WORD] = "";
        snprintf(word, sizeof word, "%.*s", (int)strcspn(text + 1, ";"), text + 1);
        code_from_word(word, &set.code);
    }
    return set;
}

static void write_numbers(const RuleSet *set, char to[NUMBERS_ROOM]) {
    size_t used = 0;
    for (int32_t i = 0; i < RULES; i++)
        used += (size_t)snprintf(to + used, NUMBERS_ROOM - used, "%s%d", i ? " " : "", rule_rows[i].values[set->choice[i]]);
    if (set->code) {
        char word[CODE_WORD];
        code_to_word(set->code, word);
        snprintf(to + used, NUMBERS_ROOM - used, "/%s", word);
    }
}

RuleSet kept_rules_last(void) { return read_numbers(settings.custom_rules); }

void kept_rules_used(const RuleSet *set) {
    char numbers[NUMBERS_ROOM];
    write_numbers(set, numbers);
    settings_keep("custom_rules", rules_are_normal(set) ? "none" : numbers);
}

static void read_all(void) {
    if (count && strcmp(read_from, settings.rule_sets) == 0)
        return;
    snprintf(read_from, sizeof read_from, "%s", settings.rule_sets);
    for (count = 0; count < READY_RULE_SETS; count++) {
        snprintf(kept[count].name, sizeof kept[count].name, "%s", ready[count].name);
        kept[count].set = rules_normal();
        for (int32_t i = 0; i < ready[count].count; i++)
            if (rule_is_offered(ready[count].rows[i].rule))
                set_to(&kept[count].set, ready[count].rows[i].rule, ready[count].rows[i].value);
    }
    for (const char *from = read_from; *from && count < MOST_RULE_SETS;) {
        size_t size = strcspn(from, ";"), name = strcspn(from, "=;");
        if (name && name < size && name < RULE_SET_NAME) {
            snprintf(kept[count].name, sizeof kept[count].name, "%.*s", (int)name, from);
            kept[count++].set = read_numbers(from + name + 1);
        }
        from += size + (from[size] == ';');
    }
}

static void write_all(void) {
    char all[sizeof settings.rule_sets] = "", numbers[NUMBERS_ROOM];
    size_t used = 0;
    _Static_assert(sizeof all > MOST_RULE_SETS * (RULE_SET_NAME + 1 + NUMBERS_ROOM), "all sets have room");
    for (int32_t i = READY_RULE_SETS; i < count; i++) {
        write_numbers(&kept[i].set, numbers);
        used += (size_t)snprintf(all + used, sizeof all - used, "%s%s=%s", i > READY_RULE_SETS ? ";" : "", kept[i].name, numbers);
    }
    settings_keep("rule_sets", count > READY_RULE_SETS ? all : "none");
    snprintf(read_from, sizeof read_from, "%s", settings.rule_sets);
}

int32_t kept_rules_count(void) {
    read_all();
    return count;
}
const char *kept_rules_name(int32_t i) { return kept[i].name; }
const char *kept_rules_help(int32_t i) { return i < READY_RULE_SETS ? ready[i].help : ""; }
RuleSet kept_rules_at(int32_t i) { return kept[i].set; }

int32_t kept_rules_find(const RuleSet *set) {
    for (int32_t i = 0; i < kept_rules_count(); i++)
        if (rules_are_same(&kept[i].set, set))
            return i;
    return -1;
}

bool kept_rules_keep(const char *name, const RuleSet *set) {
    name += strspn(name, " ");
    if (!*name || strlen(name) >= RULE_SET_NAME || strpbrk(name, "=;#"))
        return false;
    int32_t at = 0;
    while (at < kept_rules_count() && strcasecmp(kept[at].name, name) != 0)
        at++;
    if (at == MOST_RULE_SETS || at < READY_RULE_SETS)
        return false;
    snprintf(kept[at].name, sizeof kept[at].name, "%s", name);
    kept[at].set = *set;
    count += at == count;
    write_all();
    return true;
}

void kept_rules_remove(int32_t i) {
    memmove(&kept[i], &kept[i + 1], (size_t)(--count - i) * sizeof kept[0]);
    write_all();
}
