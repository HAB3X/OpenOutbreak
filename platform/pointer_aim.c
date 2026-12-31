#include "pointer_aim.h"

#include <math.h>

#include "../drawing/renderer.h"
#include "../input/controls.h"
#include "port.h"
#include "window.h"

int32_t GAME_CALL g_port_pointer_start(void);
int32_t GAME_CALL g_port_aim_at(int32_t x, int32_t y);
void GAME_CALL g_port_draw_aim(int32_t x, int32_t y, int32_t marks);

static const float MARK = 11;                   // half of it, with its edge: it stays whole

Aim pointer_aim(bool held, bool still, float across, float down) {
    static bool aimed;
    static float x, y;                          // in the picture, 640 by 448
    if (!held || (!aimed && !still)) {
        aimed = false;
        return (Aim){0, 0};
    }
    if (!aimed) {
        int32_t start = g_port_pointer_start();
        x = (float)(start >> 16);
        y = (float)(start & 0xFFFF);
        aimed = true;
    }
    // A wide picture goes on beside the TV's
    int32_t width, height;
    float left, top, right, bottom;
    window_size(&width, &height);
    renderer_place_in_picture(width, height, 0, 0, &left, &top);
    renderer_place_in_picture(width, height, (float)width, (float)height, &right, &bottom);
    float speed = (float)controls.mouse_speed / 100 * aim_gain(across, down), dots = width > 0 ? (right - left) / (float)width : 1;
    x = fminf(fmaxf(x + across * speed * dots, left + MARK), right - MARK);
    y = fminf(fmaxf(y + down * speed * dots, fmaxf(top, 0) + MARK), fminf(bottom, 448) - MARK);
    int32_t high = still ? g_port_aim_at((int32_t)x, (int32_t)y) : 0;
    g_port_draw_aim((int32_t)x, (int32_t)y, controls.aim_mark);
    return (Aim){0, high};
}
