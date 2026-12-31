#include "voice_settings.h"

#include <stdio.h>
#include <string.h>
#include <strings.h>

#include "player.h"
#include "port.h"

enum { CHAT, VOLUME, RANGE, SETTINGS_WITH_WORDS, MICROPHONE = SETTINGS_WITH_WORDS, VOICE_SETTINGS };
enum { LOUDEST = 7, LONGEST_NAME = 128 };
static const struct { const char *name, *values, *words[LOUDEST + 2]; } known[VOICE_SETTINGS] = {
    [CHAT] = {"voice_chat", "off or push_to_talk", {"off", "push_to_talk"}},
    [VOLUME] = {"voice_chat_volume", "0 to 7", {"0", "1", "2", "3", "4", "5", "6", "7"}},
    [RANGE] = {"voice_chat_range", "near or everyone", {"near", "everyone"}},
    [MICROPHONE] = {"microphone", "default or a device's name", {NULL}},
};
static int32_t now[SETTINGS_WITH_WORDS] = {[VOLUME] = LOUDEST};
static const char OF_SYSTEM[] = "default";
static char microphone[LONGEST_NAME];

bool voice_chat_wanted(void) { return now[CHAT] && !player_settings.original; }
bool voice_chat_by_distance(void) { return now[RANGE] == 0; }
float voice_chat_volume(void) { return (float)now[VOLUME] / LOUDEST; }
const char *microphone_wanted(void) { return microphone; }

static int32_t named(const char *name) {
    int32_t i = 0;
    while (i < VOICE_SETTINGS && strcasecmp(known[i].name, name) != 0)
        i++;
    return i;
}

const char *voice_setting_values(const char *name) {
    int32_t i = named(name);
    return i < VOICE_SETTINGS ? known[i].values : NULL;
}

const char *voice_setting_now(const char *name) {
    int32_t i = named(name);
    return i == VOICE_SETTINGS ? NULL : i == MICROPHONE ? (microphone[0] ? microphone : OF_SYSTEM) : known[i].words[now[i]];
}

bool voice_setting(const char *name, const char *value) {
    int32_t i = named(name);
    if (i == MICROPHONE) {
        if (!*value || strlen(value) >= sizeof microphone)
            return false;
        snprintf(microphone, sizeof microphone, "%s", strcasecmp(value, OF_SYSTEM) == 0 ? "" : value);
        return true;
    }
    for (int32_t word = 0; i < VOICE_SETTINGS && known[i].words[word]; word++)
        if (strcasecmp(known[i].words[word], value) == 0) {
            now[i] = word;
            return true;
        }
    return false;
}
