// Surround: how loud a sound is on each loudspeaker round the listener, and what of a two-sided recording belongs behind.
// The channels lie as SDL and WAV files have them: left, right, middle, bass, then 5.1 back left and right; 7.1 back left and right, side left and right.
#pragma once

#include <stdbool.h>

enum { PLAIN_STEREO = 2, SURROUND_5_1 = 6, SURROUND_7_1 = 8, MOST_CHANNELS = 8 };

// Where a sound comes from, as the camera sees it: 0 ahead, 90 at the right, 180 behind, up to 360. Not placed: it belongs to no place in the room.
typedef struct Direction {
    bool placed;
    float angle;
} Direction;

// A sound between two loudspeakers is shared by them and stays equally loud all the way round: as loud as one in the middle of plain stereo.
void around_gains(int channels, float angle, float gains[MOST_CHANNELS]);

// Two-sided sound, such as music, plays in front as it is. What differs between its sides is heard behind too, a hundredth of a second late and without its
// highest tones: so a receiver for the PS2's Dolby Surround takes it apart. The late start keeps the ear on the front.
enum { BEHIND_DELAY = 480 };
typedef struct Behind {
    float late[BEHIND_DELAY], dulled;
    int at;
} Behind;
void around_behind(Behind *behind, int channels, const float *two_sided, float *out, int count);
// The room's echo from behind, half as loud as in front.
void around_echo(int channels, const float *echo, float *out, int count);
