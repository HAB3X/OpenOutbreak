// The rows of SOUND. Music, effects and the output are the game's own settings; the others are platform/sound_settings.h's.
#include <stddef.h>
#include <stdio.h>
#include <string.h>

#include "../platform/port.h"
#include "../platform/settings.h"
#include "../platform/sound_output.h"
#include "../platform/sound_settings.h"
#include "option_rows.h"
#include "pages.h"

int32_t GAME_CALL g_port_option(int32_t which);              // port/menus/game_options.c
void GAME_CALL g_port_set_option(int32_t which, int32_t value);

static int32_t get_music(void) { return g_port_option(OPTION_MUSIC); }
static void set_music(int32_t value) { g_port_set_option(OPTION_MUSIC, value); }
static int32_t get_effects(void) { return g_port_option(OPTION_EFFECTS); }
static void set_effects(int32_t value) { g_port_set_option(OPTION_EFFECTS, value); }

static void keep_level(const char *name, int32_t value) {
    char number[12];
    snprintf(number, sizeof number, "%d", (int)value);
    settings_keep(name, number);
}
static int32_t get_voices(void) { return sound_level(LEVEL_VOICES); }
static void set_voices(int32_t value) { keep_level("voices_volume", value); }
static int32_t get_movies(void) { return sound_level(LEVEL_MOVIES); }
static void set_movies(int32_t value) { keep_level("movies_volume", value); }
static int32_t get_menus(void) { return sound_level(LEVEL_MENUS); }
static void set_menus(int32_t value) { keep_level("menus_volume", value); }

// The game's own two, and surround when the device has the loudspeakers for it. The game goes on making stereo then, and we place the sounds.
enum { OUTPUT_STEREO, OUTPUT_MONO, OUTPUT_5_1, OUTPUT_7_1 };
static const char *const *output_words(void) {
    static const char *words[] = {"Stereo", "Mono", "5.1", "7.1", NULL};
    words[OUTPUT_5_1] = sound_most_channels() >= SURROUND_5_1 ? "5.1" : NULL;
    words[OUTPUT_7_1] = sound_most_channels() >= SURROUND_7_1 ? "7.1" : NULL;
    return words;
}
static int32_t get_output(void) {
    int wanted = sound_surround_wanted(), most = sound_most_channels(), now = wanted < most ? wanted : most;
    return now == SURROUND_7_1 ? OUTPUT_7_1 : now == SURROUND_5_1 ? OUTPUT_5_1 : g_port_option(OPTION_OUTPUT);
}
static void set_output(int32_t value) {
    settings_keep("surround", value == OUTPUT_7_1 ? "7.1" : value == OUTPUT_5_1 ? "5.1" : "off");
    g_port_set_option(OPTION_OUTPUT, value == OUTPUT_MONO ? OUTPUT_MONO : OUTPUT_STEREO);
}

// The device by its name. One that was chosen and is not there now is kept in the file; Default stands here, because that is what plays.
static const char *const *device_words(void) {
    enum { MOST = 20 };
    static const char *words[MOST + 2] = {"Default"};
    const char *const *names = sound_device_names();
    int i = 0;
    for (; i < MOST && names[i]; i++)
        words[1 + i] = names[i];
    words[1 + i] = NULL;
    return words;
}
static int32_t get_device(void) {
    const char *const *words = device_words();
    for (int32_t i = 1; words[i]; i++)
        if (strcmp(words[i], sound_device_wanted()) == 0)
            return i;
    return 0;
}
static void set_device(int32_t value) {
    char name[128];                          // a copy: the list is made anew while the setting takes hold
    snprintf(name, sizeof name, "%s", value ? device_words()[value] : "default");
    settings_keep("sound_device", name);
}

// In play the room's own music goes on.
static bool is_at_the_title(void) { return !pages_are_over_play(); }

const OptionRow sound_rows[] = {
    {.name = "Music", .steps = LOUDEST_LEVEL, .first = LOUDEST_LEVEL, .get = get_music, .set = set_music},
    {.name = "Effects", .steps = LOUDEST_LEVEL, .first = LOUDEST_LEVEL, .get = get_effects, .set = set_effects},
    {.name = "Voices", .steps = LOUDEST_LEVEL, .first = LOUDEST_LEVEL, .get = get_voices, .set = set_voices},
    {.name = "Movies", .steps = LOUDEST_LEVEL, .first = LOUDEST_LEVEL, .get = get_movies, .set = set_movies},
    {.name = "Menus", .steps = LOUDEST_LEVEL, .first = LOUDEST_LEVEL, .get = get_menus, .set = set_menus},
    {.name = "Output", .list = output_words, .get = get_output, .set = set_output},
    {.name = "Output Device", .list = device_words, .is_wide = true, .get = get_device, .set = set_device},
    {.name = "Voice Chat...", .opens = PAGE_VOICE_CHAT},
    {.name = "Jukebox...", .opens = PAGE_JUKEBOX, .is_there = is_at_the_title},
};
_Static_assert(COUNT(sound_rows) == SOUND_ROWS, "option_rows.h says how many there are");
