// What helps a player to see, and how the finished picture is shown: colours, contrast, an old television. Apart from picture_settings.h, because no look sets
// any of it. With all of it as it starts, nothing is done to the picture.
#pragma once

#include <stdbool.h>
#include <stdint.h>

// COLOUR_FILTER: the eyes that it helps. RED_GREEN_1 sees red weakly or not at all, RED_GREEN_2 green, BLUE_YELLOW blue.
typedef enum { FILTER_OFF, RED_GREEN_1, RED_GREEN_2, BLUE_YELLOW } ColourFilter;

// Behind letters: nothing, a black edge, or a dark box for each line
typedef enum { CONTRAST_OFF, CONTRAST_EDGE, CONTRAST_BOX } HighContrast;

// Dark lines between those of the picture, and a screen that is a little round
typedef enum { TELEVISION_OFF, TELEVISION_LINES, TELEVISION_CURVED } Television;

typedef enum SeeingSetting { SEEING_COLOUR_FILTER, SEEING_FILTER_STRENGTH, SEEING_LESS_FLASHING, SEEING_INTERFACE_SIZE, SEEING_HIGH_CONTRAST, SEEING_CONTRAST, SEEING_SATURATION, SEEING_GAMMA, SEEING_SHARPENING,
                            SEEING_TELEVISION, SEEING_SETTINGS } SeeingSetting;

// What the next picture has. In original mode each is as it starts, whatever was chosen.
int32_t seeing(SeeingSetting which);

// By the names of settings.txt, as picture_setting and its two companions.
bool seeing_setting(const char *name, const char *value);
const char *seeing_setting_now(const char *name);
const char *seeing_setting_values(const char *name);
