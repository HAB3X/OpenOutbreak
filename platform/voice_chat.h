// VOICE CHAT in a room of our own and its match: what the microphone hears goes to the others while the key is held, and what they say is played. Nothing of it at the
// consoles' servers, where nobody could hear it, nor in original mode.
#pragma once

#include <stdbool.h>
#include <stdint.h>

void voice_chat_step(bool talks);            // once a step; `talks`: the key is held
void voice_chat_end(void);
bool voice_chat_speaks(int32_t seat);        // he is heard now, or, for the player himself, he talks
