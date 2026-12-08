// Speech on macOS (ps2/speech.h): AVSpeechSynthesizer. Text with letters beyond ASCII is read in Japanese (the games are Japanese
// discs; the English patch's text is ASCII), the rest in the system's own language
#include "../include/ps2/speech.h"
#include "runtime.h"

#import <AVFoundation/AVFoundation.h>

#include <algorithm>
#include <atomic>
#include <mutex>

namespace Ps2
{
namespace
{
std::mutex g_lock;
AVSpeechSynthesizer* g_synth = nil;
std::atomic<float> g_volume{1.0f};
std::atomic<float> g_rate{1.0f};

// The line without the game's control codes (below a space, and the codes' second bytes can't be told apart in Shift-JIS, so only
// single bytes below a space go)
NSString* FromGame(const char* bytes)
{
    std::string kept;
    for (const char* p = bytes; *p != 0; p++)
    {
        if (static_cast<unsigned char>(*p) >= 0x20)
        {
            kept.push_back(*p);
        }
        else if (!kept.empty() && kept.back() != ' ')
        {
            kept.push_back(' ');
        }
    }
    CFStringRef text = CFStringCreateWithCString(kCFAllocatorDefault, kept.c_str(), kCFStringEncodingShiftJIS);
    return text != nullptr ? (__bridge_transfer NSString*)text : nil;
}

bool OnlyAscii(NSString* text)
{
    for (NSUInteger i = 0; i < text.length; i++)
    {
        if ([text characterAtIndex:i] > 0x7F)
        {
            return false;
        }
    }
    return true;
}
}

bool SpeechAvailable() { return true; }

void Speak(const std::string& utf8, bool interrupt)
{
    if (utf8.empty())
    {
        return;
    }
    Log("speech: %s%s", interrupt ? "" : "(queued) ", utf8.c_str());
    if (g_options.mute || g_options.headless)
    {
        return;
    }
    @autoreleasepool
    {
        NSString* text = [NSString stringWithUTF8String:utf8.c_str()];
        if (text == nil)
        {
            return;
        }
        std::lock_guard<std::mutex> lock(g_lock);
        if (g_synth == nil)
        {
            g_synth = [[AVSpeechSynthesizer alloc] init];
        }
        if (interrupt)
        {
            [g_synth stopSpeakingAtBoundary:AVSpeechBoundaryImmediate];
        }
        AVSpeechUtterance* utterance = [AVSpeechUtterance speechUtteranceWithString:text];
        utterance.volume = g_volume;
        // AVSpeechUtteranceDefaultSpeechRate is the normal pace; the range is 0 (slowest) to 1 (fastest)
        float rate = g_rate;
        utterance.rate = rate >= 1.0f ? AVSpeechUtteranceDefaultSpeechRate + (rate - 1.0f) * (AVSpeechUtteranceMaximumSpeechRate - AVSpeechUtteranceDefaultSpeechRate)
                                      : AVSpeechUtteranceMinimumSpeechRate + (rate - 0.5f) / 0.5f * (AVSpeechUtteranceDefaultSpeechRate - AVSpeechUtteranceMinimumSpeechRate);
        if (!OnlyAscii(text))
        {
            utterance.voice = [AVSpeechSynthesisVoice voiceWithLanguage:@"ja-JP"];
        }
        [g_synth speakUtterance:utterance];
    }
}

void SpeakGameText(const char* bytes, bool interrupt)
{
    @autoreleasepool
    {
        NSString* text = FromGame(bytes);
        if (text != nil)
        {
            Speak([text UTF8String], interrupt);
        }
    }
}

void SpeechStop()
{
    std::lock_guard<std::mutex> lock(g_lock);
    if (g_synth != nil)
    {
        [g_synth stopSpeakingAtBoundary:AVSpeechBoundaryImmediate];
    }
}

void SpeechSetVolume(float volume) { g_volume = std::clamp(volume, 0.0f, 1.0f); }
void SpeechSetRate(float rate) { g_rate = std::clamp(rate, 0.5f, 2.0f); }
}
