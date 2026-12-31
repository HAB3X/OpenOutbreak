#include "finish.h"

#include <stddef.h>

#include "seeing.h"

static const float ROUND_ACROSS = 0.022f, ROUND_DOWN = 0.03f;      // how much the screen's edges draw back in their middle

FinishedPicture finish_picture(const Graphics *graphics, FinishedPicture picture) {
    static FinishedPicture made;
    float strength = (float)seeing(SEEING_FILTER_STRENGTH) / 100;
    int32_t filter = strength > 0 ? seeing(SEEING_COLOUR_FILTER) : FILTER_OFF, contrast = seeing(SEEING_CONTRAST), saturation = seeing(SEEING_SATURATION),
            gamma = seeing(SEEING_GAMMA), sharpening = seeing(SEEING_SHARPENING), television = seeing(SEEING_TELEVISION);
    if (filter == FILTER_OFF && contrast == 100 && saturation == 100 && gamma == 100 && !sharpening && television == TELEVISION_OFF)
        return picture;
    if (made.texture && (made.width != picture.width || made.height != picture.height)) {
        graphics->free_texture(made.texture);
        made.texture = NULL;
    }
    if (!made.texture)
        made = (FinishedPicture){graphics->make_target(picture.width, picture.height, 0), picture.width, picture.height};
    bool curved = television == TELEVISION_CURVED;
    // In the order of shaders/filter_finish.frag
    const float numbers[FILTER_NUMBERS] = {1 / (float)picture.width, 1 / (float)picture.height, (float)picture.width, (float)picture.height,
                                           (float)contrast / 100, (float)saturation / 100, 100 / (float)gamma, (float)sharpening / 100,
                                           (float)filter, strength, 0, 0,
                                           television != TELEVISION_OFF, curved ? ROUND_ACROSS : 0, curved ? ROUND_DOWN : 0, 0};
    graphics->filter(FILTER_FINISH, made.texture, (GraphicsTexture *const[FILTER_SOURCES]){picture.texture}, numbers);
    return made;
}

void finish_place(float *across, float *down) {
    if (seeing(SEEING_TELEVISION) != TELEVISION_CURVED)
        return;
    float x = *across * 2 - 1, y = *down * 2 - 1;       // as `on_the_screen` in shaders/filter_finish.frag
    *across = (x * (1 + ROUND_ACROSS * y * y) + 1) / 2;
    *down = (y * (1 + ROUND_DOWN * x * x) + 1) / 2;
}
