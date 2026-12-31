// Writes docs/KEYS.md: for each screen, which key, mouse button and controller button does what. Nothing here says what a key does: every
// one of them is pressed on every kind of screen, and what the game would then read is looked up in what the screen does with it, taken
// from the game's C. Ends with 1 when a key does two things on one screen, or when something on a screen has no key or no button.
#include "../input/controls.h"
#include "../input/input.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

// The sticks' ways, beside the PAD_ bits
enum : uint64_t { L_UP = 1 << 16, L_DOWN = 1 << 17, L_LEFT = 1 << 18, L_RIGHT = 1 << 19, R_UP = 1 << 20, R_DOWN = 1 << 21, R_LEFT = 1 << 22,
       R_RIGHT = 1 << 23, BACK = 1 << 24,
       // and what only keys have: a partner called with one of them, which on a controller takes two, another weapon, a pocket
       CALL_FIRST = 1 << 25, CALL_SECOND = 1 << 26, CALL_THIRD = 1 << 27, WEAPON_ON = 1 << 28, WEAPON_BACK = 1 << 29, POCKET = 1 << 30, TURN = 1ull << 31, WALK = 1ull << 32, CAMERA = 1ull << 33,
       ONLY_KEYS = CALL_FIRST | CALL_SECOND | CALL_THIRD | WEAPON_ON | WEAPON_BACK | POCKET | TURN | WALK | CAMERA };
enum { MOST_THINGS = 30 };

typedef struct Thing {
    const char *does;
    uint64_t buttons;            // any of them does it
    const char *mouse;           // what the pointer does on the screen itself (port/menus/)
} Thing;
typedef struct Screen {
    const char *name;
    InputMode mode;
    Thing things[MOST_THINGS];
} Screen;

#define UP_AND_DOWN {"up", PAD_UP, "point"}, {"down", PAD_DOWN, "point"}
#define SCROLL {"scroll up", PAD_UP, "wheel; drag the bar"}, {"scroll down", PAD_DOWN, "wheel; drag the bar"}
#define CHOOSE {"choose", PAD_CIRCLE, "click"}
#define GO_BACK_ONE {"back", BACK, NULL}
#define PAGE_TURNS {"page or tab before", PAD_L1, "click the tab"}, {"page or tab after", PAD_R1, "click the tab"}
#define YES_OR_NO {"Yes", PAD_LEFT, "point"}, {"No", PAD_RIGHT, "point"}, CHOOSE

static const Screen screens[] = {
    {"Title: PRESS START", MODE_TITLE, {{"start", PAD_START, "click"}}},
    {"Main menu; single play; partners; difficulty; exit; character log", MODE_MENU, {UP_AND_DOWN, CHOOSE, GO_BACK_ONE}},
    {"Memory card question", MODE_MENU, {YES_OR_NO, GO_BACK_ONE}},
    {"Scenarios", MODE_MENU, {{"scenario before", PAD_LEFT, "click it; wheel"}, {"scenario after", PAD_RIGHT, "click it; wheel"}, CHOOSE, GO_BACK_ONE,
                              {"list of things done", PAD_TRIANGLE, "click the words"}}},
    {"Characters", MODE_MENU, {{"character before", PAD_LEFT, "click it; wheel"}, {"character after", PAD_RIGHT, "click it; wheel"},
                               {"costume before", PAD_UP, "click the arrow"}, {"costume after", PAD_DOWN, "click the arrow"}, CHOOSE, GO_BACK_ONE,
                               {"list of things done", PAD_TRIANGLE, "click the words"}}},
    {"List of things done", MODE_MENU, {SCROLL, {"close it", PAD_TRIANGLE | BACK, "click the words"}}},
    {"Options", MODE_PAGES, {UP_AND_DOWN, {"less, before", PAD_LEFT, "click the arrow; drag; wheel"}, {"more, after", PAD_RIGHT, "click the value; drag; wheel"},
                             {"category before", PAD_L1, "click it"}, {"category after", PAD_R1, "click it"}, CHOOSE, {"reset the category", PAD_SELECT, "click the words"},
                             GO_BACK_ONE}},
    {"Controls; save and load", MODE_MENU, {{"up", PAD_UP, "point"}, {"down", PAD_DOWN, "point"}, {"left", PAD_LEFT, "point"}, {"right", PAD_RIGHT, "point"}, CHOOSE, GO_BACK_ONE}},
    {"Character log: its pages", MODE_PAGES, {SCROLL, PAGE_TURNS, GO_BACK_ONE}},
    {"Collection", MODE_PAGES, {{"left", PAD_LEFT, "point"}, {"right", PAD_RIGHT, "point"}, {"up", PAD_UP, "point; wheel"}, {"down", PAD_DOWN, "point; wheel"},
                                PAGE_TURNS, CHOOSE, GO_BACK_ONE}},
    {"Collection: a picture, movies, sounds, a question", MODE_MENU, {UP_AND_DOWN, {"page, track or answer before", PAD_LEFT, "click"},
                                {"page, track or answer after", PAD_RIGHT, "click"}, CHOOSE, GO_BACK_ONE}},
    {"A movie or a scene", MODE_SCENE, {{"skip", PAD_START, "click"}}},
    {"Play", MODE_PLAY, {{"walk forward", L_UP | PAD_UP, NULL}, {"walk back", L_DOWN | PAD_DOWN, NULL}, {"walk left", L_LEFT | PAD_LEFT, NULL}, {"walk right", L_RIGHT | PAD_RIGHT, NULL},
                         {"run", PAD_CROSS, NULL}, {"walk, with running switched on", WALK, NULL}, {"turn right round", TURN, NULL}, {"next camera", CAMERA, NULL},
                         {"act, pick up; attack or fire with the weapon ready", PAD_CIRCLE, NULL},
                         {"ready the weapon, aim", PAD_R1, NULL}, {"ready it straight ahead", PAD_R2, NULL}, {"reload", PAD_L1, NULL},
                         {"ad-lib", PAD_SQUARE, NULL}, {"appeal: go", R_UP, NULL}, {"appeal: this way", R_DOWN, NULL},
                         {"appeal: help me", R_LEFT, NULL}, {"appeal: thanks, sorry", R_RIGHT, NULL}, {"call a partner, with an appeal", PAD_L2, NULL},
                         {"call the first partner", CALL_FIRST, NULL}, {"call the second partner", CALL_SECOND, NULL}, {"call the third partner (online)", CALL_THIRD, NULL},
                         {"weapon before", WEAPON_BACK, NULL}, {"next weapon", WEAPON_ON, NULL}, {"use or equip what is in pocket 1 to 4", POCKET, NULL},
                         {"inventory", PAD_START, NULL}, {"map", PAD_TRIANGLE, NULL}, {"pause menu", PAD_SELECT, NULL}}},
    {"Inventory: items, special items, files", MODE_STATUS, {{"left", PAD_LEFT, NULL}, {"right", PAD_RIGHT, NULL}, {"up", PAD_UP, NULL}, {"down", PAD_DOWN, NULL}, {"choose", PAD_CIRCLE, NULL}, {"page before", PAD_L1, NULL}, {"page after", PAD_R1, NULL},
                         {"offer the item", PAD_SQUARE, NULL}, GO_BACK_ONE, {"close it", PAD_START, NULL}}},
    {"The pick-up question; what can be done with an item; an open file", MODE_ITEM, {{"left", PAD_LEFT, "point"}, {"right", PAD_RIGHT, "point"}, {"up", PAD_UP, "point"},
                         {"down", PAD_DOWN, "point"}, CHOOSE, GO_BACK_ONE, {"close it", PAD_START, NULL}}},
    {"Map", MODE_MAP, {{"map up", L_UP, "drag"}, {"map down", L_DOWN, "drag"}, {"map left", L_LEFT, "drag"}, {"map right", L_RIGHT, "drag"},
                       {"nearer", R_UP, NULL}, {"farther", R_DOWN, NULL}, {"next area", PAD_CIRCLE, "click the words"}, {"floor before", PAD_L1, NULL},
                       {"floor after", PAD_R1, "click the words"}, {"close it", PAD_CROSS | BACK, "click the words"}}},
    {"Play: a question, a lock, a puzzle", MODE_QUESTION, {{"up", PAD_UP, NULL}, {"down", PAD_DOWN, NULL}, {"left, Yes", PAD_LEFT, "point"}, {"right, No", PAD_RIGHT, "point"}, CHOOSE,
                                {"back; a question: No", BACK, NULL}}},
    {"Photo Mode", MODE_PHOTO, {{"forward", L_UP, NULL}, {"back", L_DOWN, NULL}, {"left", L_LEFT, NULL}, {"right", L_RIGHT, NULL}, {"up", PAD_R1, NULL}, {"down", PAD_L1, NULL},
                         {"faster", PAD_R2, NULL}, {"zoom in", PAD_UP, NULL}, {"zoom out", PAD_DOWN, NULL}, {"tilt left", PAD_LEFT, NULL}, {"tilt right", PAD_RIGHT, NULL},
                         {"take the picture", PAD_CIRCLE, NULL}, {"hide or show the keys", PAD_TRIANGLE, NULL}, {"back to where it began", PAD_SELECT, NULL}, GO_BACK_ONE}},
    {"Pause menu", MODE_PAUSE, {{"up", PAD_UP, "point"}, {"down", PAD_DOWN, "point"}, {"left: Yes", PAD_LEFT, "point"}, {"right: No", PAD_RIGHT, "point"}, CHOOSE,
                                {"back, close it", BACK | PAD_SELECT, NULL}}},
};

static uint32_t refreshes;
static uint16_t no_back(void) {
    return 0;
}

static InputStep step(InputMode mode) {
    static const PointerGame game = {.back = no_back};
    refreshes += 2;
    input_clock(refreshes);
    pointer_begin(&game, refreshes / 2);
    return input_take_step(mode, false);
}

static uint32_t ways(const uint8_t stick[2], uint32_t up) {
    enum { FAR = 100 };
    int across = stick[0] - 0x80, down = stick[1] - 0x80;
    return (down < -FAR ? up : 0) | (down > FAR ? up << 1 : 0) | (across < -FAR ? up << 2 : 0) | (across > FAR ? up << 3 : 0);
}

// What the game reads with this key alone held on this kind of screen, as bits
static uint64_t read_with(Source source, InputMode mode, int device) {
    input_window_left();
    step(mode);
    if (source >= PAD_AXES)
        input_axis(device, source, 1);
    else
        input_button(device, source, true);
    InputStep s = step(mode);
    uint64_t bits = s.pad.buttons | ways(s.pad.sticks, R_UP) | ways(s.pad.sticks + 2, L_UP);
    if (bits & PAD_L2 && bits & (R_LEFT | R_UP | R_RIGHT))
        bits = bits & R_LEFT ? CALL_FIRST : bits & R_UP ? CALL_SECOND : CALL_THIRD;
    bits |= s.weapon_turn > 0 ? WEAPON_ON : s.weapon_turn < 0 ? WEAPON_BACK : 0;
    bits |= s.pocket ? POCKET : 0;
    bits |= s.quick_turn ? TURN : 0;
    bits |= s.change_camera ? CAMERA : 0;
    for (int i = 0; i < ACTION_COUNT; i++)          // these show only together with something else
        for (int k = 0; k < SOURCES_EACH; k++)
            if (controls_of(i)[k] == source && controls_counts(i, source, mode, false))
                bits |= actions[i].special == GO_BACK ? BACK : actions[i].special == WITH_WEAPON ? PAD_CIRCLE : actions[i].special == WALKS ? WALK : 0;
    return bits;
}

static int faults;

static void add_name(char *list, size_t size, const char *name) {
    size_t length = strlen(list);
    snprintf(list + length, size - length, "%s%s", length ? ", " : "", name);
}

static void write_screen(const Screen *screen) {
    static int done_by[SOURCE_COUNT];               // the thing on this screen each key does, from 1
    char room[64], keys[512], buttons[512];
    memset(done_by, 0, sizeof done_by);
    printf("\n## %s\n\n| What | Keyboard and mouse buttons | Pointer | Controller |\n|---|---|---|---|\n", screen->name);
    for (int t = 0; t < MOST_THINGS && screen->things[t].does; t++) {
        const Thing *thing = &screen->things[t];
        *keys = *buttons = '\0';
        for (unsigned i = 1; i < SOURCE_COUNT; i++) {
            const char *name = source_name((Source)i, room, sizeof room);
            bool is_pad = i >= PAD_SOURCES;
            if (!name || (i >= WITH_ALT && i < MOUSE_LEFT) || !(read_with((Source)i, screen->mode, is_pad) & thing->buttons))
                continue;
            add_name(is_pad ? buttons : keys, sizeof keys, is_pad ? name + strlen("Pad ") : name);
            if (done_by[i]) {
                fprintf(stderr, "%s: %s does two things\n", screen->name, name);
                faults++;
            }
            done_by[i] = t + 1;
        }
        printf("| %s | %s | %s | %s |\n", thing->does, *keys ? keys : "**none**", thing->mouse ? thing->mouse : "", *buttons ? buttons : thing->buttons & ONLY_KEYS ? "" : "**none**");
        if (!*keys || (!*buttons && !(thing->buttons & ONLY_KEYS))) {
            fprintf(stderr, "%s: nothing does this: %s\n", screen->name, thing->does);
            faults++;
        }
    }
}

// The end of docs/CONTROLS.md, from the file as the program writes it: so nothing that the file can do is missing there.
static int write_lines_of_file(void) {
    char path[] = "/tmp/keys-table-XXXXXX", line[256], remark[256] = "";
    int number = mkstemp(path);
    if (number < 0 || !controls_write(path))
        return 1;
    close(number);
    FILE *file = fopen(path, "r");
    printf("| Line | For | At first |\n|---|---|---|\n");
    while (file && fgets(line, sizeof line, file)) {
        line[strcspn(line, "\n")] = '\0';
        char *equals = strstr(line, " =");
        if (*line == '#')
            snprintf(remark, sizeof remark, "%s", line + 2);
        if (*line == '#' || !equals)
            continue;
        *equals = '\0';
        int action = action_named(line);
        const char *value = equals[2] ? equals + 3 : "";
        const char *label = action >= 0 ? actions[action].label : strstr(line, ".switch") ? "one press starts it, the next ends it" : remark;
        printf("| `%s` | %s | %s |\n", line, label, value);
    }
    if (file)
        fclose(file);
    unlink(path);
    return 0;
}

int main(int count, char **words) {
    char room[64];
    controls_reset();
    if (count > 1 && strcmp(words[1], "controls") == 0)
        return write_lines_of_file();
    printf("# Every key on every screen\n\nWritten by `python3 -I tools/port.py keys` from the controls as they are at first. `tests/keys_table.c` presses each key on "
           "each\nscreen to find out. Everywhere: right click does nothing in menus, and a message that asks for any\nbutton takes any key.\n\n| Everywhere | Keys |\n|---|---|\n");
    for (int i = 0; i < ACTION_COUNT; i++)
        if (actions[i].special == FULL_SCREEN || actions[i].special == CLOSE_PROGRAM) {
            char keys[256] = "";
            for (int k = 0; k < SOURCES_EACH; k++)
                if (controls.sources[i][k])
                    add_name(keys, sizeof keys, source_name(controls.sources[i][k], room, sizeof room));
            printf("| %s | %s |\n", actions[i].label, keys);
        }
    for (unsigned i = 0; i < sizeof screens / sizeof *screens; i++)
        write_screen(&screens[i]);
    return faults != 0;
}
