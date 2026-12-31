// The rows of OPTIONS: what each is called, what it can be, and how it reaches the thing it changes. How they look is options.c's.
#pragma once

#include <stdbool.h>
#include <stdint.h>

typedef struct OptionRow {
    const char *name;
    // A choice: the words for its values, null at the end. A slider has none.
    const char *const *values;
    const char *const *(*list)(void);        // or this, when its values change with others
    int32_t last_opens;                      // PageName: Enter on its last value leads there
    int32_t steps;                           // of a slider: it goes from 0 to this
    // What it changes. Either a setting of settings.txt with the names its values have there, and then the row is there only when the settings know it;
    const char *setting;
    const char *const *names;
    // or whatever these two reach.
    int32_t (*get)(void);
    void (*set)(int32_t value);
    bool (*is_there)(void);                  // or null: always
    bool is_wide;                            // its values are names that need more room than a word
    bool asks_to_keep;                       // a change could leave a black screen, so it goes back by itself unless the player says otherwise
    int32_t first;                           // the value it starts with, and gets again by Reset
    int32_t leaves;                          // PagesEnd of pages.h: the game goes on with a page of its own
    int32_t opens;                           // PageName of pages.h: the row leads to a page and has no value
} OptionRow;

typedef struct OptionCategory {
    const char *name;                        // on its button in OPTIONS, or the heading of a page of its own
    const char *reset;                       // the question before all of it is put back
    const OptionRow *rows;
    int32_t count;
} OptionCategory;

enum { CATEGORIES = 7 };
extern const OptionCategory option_categories[CATEGORIES], lighting_options, on_screen_options, aiming_options, picture_options, mouse_options, controller_options, voice_options;

extern const OptionRow accessibility_rows[];              // seeing_rows.c
enum { ACCESSIBILITY_ROWS = 7 };
extern const OptionRow sound_rows[];                      // sound_rows.c
enum { SOUND_ROWS = 9 };

// Of the disc itself; its row is on the page behind Picture...
enum { BRIGHTNESS_STEPS = 20 };
int32_t get_brightness(void);
void set_brightness(int32_t value);

bool option_leads_away(const OptionRow *row);        // it has no value
bool option_is_there(const OptionRow *row);
int32_t option_value(const OptionRow *row);
void option_set(const OptionRow *row, int32_t value);
void options_reset(const OptionCategory *category);
const char *const *option_words(const OptionRow *row);        // null for a slider
int32_t option_last(const OptionRow *row);           // the highest value it can have
