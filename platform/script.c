#include "script.h"

#include "script_pad.h"
#include "script_state.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "game_addresses.h"

enum { STILL_THE_SAME = 5, LONGEST_LINE = 256, HELD_STEPS = 3, NEAR = 30, LONGEST_WALK = 900, LONGEST_LED = 240, FILM_RATE = 120 };
static const uint32_t STEP_COUNTER = ADDRESS_D_0023BA98;       // the engine adds 1 for each picture it finishes

static ScriptHost host;
static FILE *file;
static unsigned line_number;
static char condition[LONGEST_LINE];                   // being waited for; empty for none
static char meeting[LONGEST_LINE];                     // where the others are being waited for; empty for nowhere
static char kept[LONGEST_LINE];                        // written again at each step
static uint32_t until;                                 // the step to go on at, while `counting`
static bool counting, walking, hides_movie, skips_scenes, struggles, follows;

static void wrong(const char *why, const char *what) {
    char text[2 * LONGEST_LINE];
    snprintf(text, sizeof text, "script, line %u: %s: %s", line_number, why, what);
    host.wrong(text);
}

void script_open(const char *path, const ScriptHost *with) {
    host = *with;
    file = fopen(path, "r");
    line_number = 0;
    if (!file)
        wrong("cannot be opened", path);
}

bool script_hides_movie(void) { return hides_movie; }

static uint16_t buttons_named(char *names) {
    // In the order of their bits
    static const char *const all[] = {"select", "l3", "r3", "start", "up", "right", "down", "left",
                                      "l2", "r2", "l1", "r1", "triangle", "circle", "cross", "square"};
    uint16_t found = 0;
    for (char *name = strtok(names, "+"); name; name = strtok(NULL, "+")) {
        unsigned i = 0;
        while (i < 16 && strcmp(all[i], name) != 0)
            i++;
        if (i == 16)
            wrong("there is no such button", name);
        found |= (uint16_t)(1u << i);
    }
    return found;
}

typedef struct Part {
    uint32_t address, bits, value;
} Part;

// Reads the next part of "90D1C0=30200,90D1C8&FFFF=14": 4 bytes at an address, in hexadecimal; with & only these bits of them.
static bool next_part(const char **text, Part *part) {
    if (!**text)
        return false;
    char *end;
    part->address = (uint32_t)strtoul(*text, &end, 16);
    part->bits = 0xFFFFFFFF;
    if (*end == '&')
        part->bits = (uint32_t)strtoul(end + 1, &end, 16);
    if (*end != '=')
        wrong("not an address and a value", *text);
    part->value = (uint32_t)strtoul(end + 1, &end, 16);
    if (*end && *end != ',')
        wrong("not an address and a value", *text);
    *text = *end ? end + 1 : end;
    return true;
}

static bool holds(const char *text) {
    Part part;
    while (next_part(&text, &part))
        if ((host.read(part.address) & part.bits) != part.value)
            return false;
    return true;
}

static void set(const char *text) {
    Part part;
    while (next_part(&text, &part))
        host.write(part.address, (host.read(part.address) & ~part.bits) | part.value);
}

static void count_steps(uint32_t steps) {
    until = host.read(STEP_COUNTER) + steps;
    counting = true;
}

static uint32_t number(const char *text) {
    char *end;
    unsigned long n = strtoul(text, &end, 10);
    if (!isdigit((unsigned char)*text) || *end)
        wrong("not a number", text);
    return (uint32_t)n;
}

static float decimal(const char *text) {
    char *end;
    float value = strtof(text, &end);
    if (end == text || *end)
        wrong("not a number", text);
    return value;
}

// The orders that move the controller. Answers whether `word` was one.
static bool obey_pad(const char *word, char *what, const char *second, const char *third) {
    if (strcmp(word, "press") == 0) {
        script_pad_press(buttons_named(what));
        count_steps(*second ? number(second) : HELD_STEPS);
    } else if (strcmp(word, "hold") == 0) {
        script_pad_hold(buttons_named(what));
    } else if (strcmp(word, "stick") == 0 && *second) {
        script_pad_stick(decimal(what), decimal(second));
        count_steps(*third ? number(third) : HELD_STEPS);
    } else if (strcmp(word, "walk") == 0 && *second) {
        script_pad_walk_to(decimal(what), decimal(second), *third ? decimal(third) : NEAR);
        walking = true;
        until = host.read(STEP_COUNTER) + (follows ? LONGEST_LED : LONGEST_WALK);         // who leads it by hand decides sooner
    } else if (strcmp(word, "push") == 0 && *second) {
        script_pad_walk_to(decimal(what), decimal(second), 0);
        count_steps(*third ? number(third) : HELD_STEPS);
    } else if (strcmp(word, "chance") == 0 && *second) {
        script_pad_by_chance(number(what));
        count_steps(number(second));
    } else {
        return false;
    }
    return true;
}

static void obey(const char *word, char *what, const char *second, const char *third) {
    if (strcmp(word, "wait") == 0 && *what) {
        strcpy(condition, what);
    } else if (strcmp(word, "set") == 0 && *what) {
        set(what);
    } else if (strcmp(word, "stall") == 0) {
        if (!host.stall)
            wrong("only the port can do this", word);
        host.stall();
    } else if (strcmp(word, "stray") == 0) {
        if (!host.stray)
            wrong("only the port can do this", word);
        host.stray();
    } else if (strcmp(word, "keep") == 0) {
        strcpy(kept, what);
    } else if (strcmp(word, "steps") == 0 && *what) {
        count_steps(number(what));
    } else if (strcmp(word, "release") == 0) {
        script_pad_hold(0);
    } else if (strcmp(word, "state") == 0 && *what) {
        script_write_state(&host, what);
    } else if (strcmp(word, "picture") == 0 && *what) {
        host.picture(what);
        count_steps(1);                  // one picture a step
    } else if (strcmp(word, "setting") == 0 && *what) {
        if (host.setting && !host.setting(what, second))
            wrong("there is no such setting", what);
    } else if (strcmp(word, "look") == 0 && *second) {
        if (host.look)
            host.look(strtof(what, NULL), strtof(second, NULL));
    } else if (strcmp(word, "film") == 0 && *what) {
        if (host.film)
            host.film(strcmp(what, "end") == 0 ? NULL : what, *second ? number(second) : FILM_RATE);
    } else if (strcmp(word, "memory") == 0 && *what) {
        host.memory(what);
    } else if (strcmp(word, "branch") == 0 && *what) {
        if (!host.branch)
            wrong("only the port can do this", word);
        host.branch(what);
    } else if (strcmp(word, "meet") == 0 && *what) {
        if (!host.meet)
            wrong("only the port can do this", word);
        strcpy(meeting, what);
    } else if (strcmp(word, "follow") == 0) {
        follows = true;
    } else if (strcmp(word, "struggle") == 0) {
        struggles = true;
    } else if (strcmp(word, "skip-scenes") == 0) {
        skips_scenes = true;
    } else if (strcmp(word, "hide-movie") == 0) {
        hides_movie = true;
    } else if (!*what || !obey_pad(word, what, second, third)) {
        wrong("not understood", word);
    }
}

static bool is_waiting(void) {
    if (walking && host.read(STEP_COUNTER) >= until && !script_pad_has_arrived()) {
        if (!follows)
            wrong("our character did not get there", "walk");
        host.say("our character did not get there");
        return false;
    }
    return (*condition && !holds(condition)) || (*meeting && !host.meet(meeting)) || (counting && host.read(STEP_COUNTER) < until) ||
           (walking && !script_pad_has_arrived());
}

// A scene plays, and has for a while: a question that the script answers takes less.
static bool is_in_a_scene(void) {
    enum { PHASE = ADDRESS_gGame, SCENE = 4, A_WHILE = 90 };
    static uint32_t since;
    uint32_t step = host.read(STEP_COUNTER);
    if ((host.read(PHASE) & 0xFF) != SCENE)
        since = step;
    return step - since > A_WHILE;
}

// The script waits while something else has the controller: what it counts goes on afterwards.
static void put_off(uint32_t step) {
    static uint32_t last;
    if (last && step - last < STILL_THE_SAME)
        until += step - last;
    last = step;
}

// START now and then, as somebody does who has seen the scene.
static ScriptPad skip_scene(uint32_t step) {
    enum { EVERY = 30, START = 1 << 3 };
    put_off(step);
    return script_pad_only(step % EVERY < HELD_STEPS ? START : 0, 0, 0);
}

// Something holds our character: the stick to and fro, as somebody does who wants to get loose.
static bool is_held(void) {
    enum { HELD = 0x20000, STATUS = 0xBA0 };
    return host.read(script_pad_character(&host) + STATUS) & HELD;
}

static ScriptPad struggle(uint32_t step) {
    enum { TO_AND_FRO = 6, CROSS = 1 << 14 };
    put_off(step);
    float side = step / (TO_AND_FRO / 2) % 2 ? 1 : -1;
    return script_pad_only(CROSS, side, side * 0.4f);
}

ScriptPad script_at_pad_read(void) {
    set(kept);
    if (skips_scenes && file && is_in_a_scene())
        return skip_scene(host.read(STEP_COUNTER));
    if (struggles && file && is_held())
        return struggle(host.read(STEP_COUNTER));
    char line[LONGEST_LINE], text[LONGEST_LINE];
    while (file && !is_waiting()) {
        script_pad_let_go();         // what "hold" holds stays down
        *condition = *meeting = '\0';
        counting = walking = false;
        if (!fgets(line, sizeof line, file)) {
            if (follows) {               // more may be written to it at any time
                clearerr(file);
                break;
            }
            fclose(file);
            file = NULL;
            host.finished();
            break;
        }
        line_number++;
        line[strcspn(line, "#\r\n")] = '\0';
        char word[LONGEST_LINE] = "", what[LONGEST_LINE] = "", second[LONGEST_LINE] = "", third[LONGEST_LINE] = "";
        if (sscanf(line, "%255s %255s %255s %255s", word, what, second, third) < 1)
            continue;
        snprintf(text, sizeof text, "script: %.200s", line);
        host.say(text);
        obey(word, what, second, third);
    }
    return script_pad_now(&host, host.read(STEP_COUNTER));
}
