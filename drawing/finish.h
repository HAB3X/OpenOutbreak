// The last work on a finished picture, menus and all: what seeing.h asks for.
#pragma once

#include "layers.h"

// The picture itself when nothing is asked for.
FinishedPicture finish_picture(const Graphics *graphics, FinishedPicture picture);
// On the round screen of an old television each place shows another one of the picture. From the place that the player sees to that one, both from 0 to 1.
void finish_place(float *across, float *down);
