// Speech where the system has no voice the runtime can use (ps2/speech.h): nothing is said
#include "../include/ps2/speech.h"

namespace Ps2
{
bool SpeechAvailable() { return false; }
void Speak(const std::string&, bool) {}
void SpeakGameText(const char*, bool) {}
void SpeechStop() {}
void SpeechSetVolume(float) {}
void SpeechSetRate(float) {}
}
