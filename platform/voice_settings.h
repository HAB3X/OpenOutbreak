// VOICE CHAT as the player has set it, for OPTIONS and settings.txt. It begins switched off, and in original mode it always is.
#pragma once

#include <stdbool.h>
#include <stdint.h>

bool voice_chat_wanted(void);
bool voice_chat_by_distance(void);           // in play a voice comes from where the character stands; else everybody is heard alike
float voice_chat_volume(void);               // 0 to 1
const char *microphone_wanted(void);         // its name; empty for the system's own choice

// For platform/settings.c, as comfort.h has them. Null, or false, when the name is not one of these.
const char *voice_setting_values(const char *name);
const char *voice_setting_now(const char *name);
bool voice_setting(const char *name, const char *value);
