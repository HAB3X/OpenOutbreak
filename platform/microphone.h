// The microphone, for VOICE CHAT alone: open only between microphone_open and microphone_close. A run without the sound device, as every test is, never opens one;
// a sound file can stand in for it there.
#pragma once

#include <stdbool.h>
#include <stdint.h>

void microphone_pretend(const char *file);   // samples of 16 bits, 16,000 a second, one channel, from the start again at the end; heard in real time
// The one that the player has chosen, or the system's own. Asked again and again, it follows the choice. False when there is none.
bool microphone_open(void);
void microphone_close(void);
int32_t microphone_take(int16_t *samples, int32_t most);     // what it has heard since; 0 when there is nothing
const char *const *microphone_names(void);   // null at the end. Asking for them opens none
