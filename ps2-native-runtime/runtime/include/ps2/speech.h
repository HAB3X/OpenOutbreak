// Speech: the computer's own voice reading text aloud, for players who can't read the screen or would rather listen (a game's
// menus and lines). macOS has it (AVSpeechSynthesizer); elsewhere SpeechAvailable() is false and nothing is spoken. With --mute or
// --headless nothing is said, and each line is only logged ("speech: ...") so a run can show what would have been. Any thread
#pragma once

#include <string>

namespace Ps2
{
bool SpeechAvailable();
// UTF-8 text; interrupt cuts what is being said now (otherwise it waits its turn)
void Speak(const std::string& utf8, bool interrupt);
// Text as a game draws it, in the game's own encoding (Shift-JIS, which plain ASCII is a part of); control codes are dropped
void SpeakGameText(const char* bytes, bool interrupt);
void SpeechStop();
// The volume (0 to 1) and the rate (1 is the voice's normal pace; 0.5 to 2)
void SpeechSetVolume(float volume);
void SpeechSetRate(float rate);
}
