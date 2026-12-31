// The rows of VOICE CHAT, behind its row in SOUND: platform/voice_settings.h has what they change.
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../platform/microphone.h"
#include "../platform/port.h"
#include "../platform/settings.h"
#include "../platform/voice_settings.h"
#include "option_rows.h"

static const char *const CHAT_WORDS[] = {"Off", "Push to Talk", NULL}, *const CHAT_NAMES[] = {"off", "push_to_talk", NULL};
static const char *const RANGE_WORDS[] = {"Near", "Everyone", NULL}, *const RANGE_NAMES[] = {"near", "everyone", NULL};
enum { LOUDEST = 7 };

static int32_t get_volume(void) { return atoi(voice_setting_now("voice_chat_volume")); }
static void set_volume(int32_t value) {
    char number[12];
    snprintf(number, sizeof number, "%d", (int)value);
    settings_keep("voice_chat_volume", number);
}

// One that was chosen and is not there now is kept in the file; Default stands here, because that is what hears.
static const char *const *microphone_words(void) {
    enum { MOST = 20 };
    static const char *words[MOST + 2] = {"Default"};
    const char *const *names = microphone_names();
    int32_t i = 0;
    for (; i < MOST && names[i]; i++)
        words[1 + i] = names[i];
    words[1 + i] = NULL;
    return words;
}
static int32_t get_microphone(void) {
    const char *const *words = microphone_words();
    for (int32_t i = 1; words[i]; i++)
        if (strcmp(words[i], microphone_wanted()) == 0)
            return i;
    return 0;
}
static void set_microphone(int32_t value) { settings_keep("microphone", value ? microphone_words()[value] : "default"); }

static const OptionRow rows[] = {
    {.name = "Voice Chat", .values = CHAT_WORDS, .is_wide = true, .setting = "voice_chat", .names = CHAT_NAMES},
    {.name = "Microphone", .list = microphone_words, .is_wide = true, .get = get_microphone, .set = set_microphone},
    {.name = "Volume", .steps = LOUDEST, .first = LOUDEST, .get = get_volume, .set = set_volume},
    {.name = "Heard in Play", .values = RANGE_WORDS, .setting = "voice_chat_range", .names = RANGE_NAMES},
};
const OptionCategory voice_options = {"VOICE CHAT", "Reset Voice Chat?", rows, COUNT(rows)};
