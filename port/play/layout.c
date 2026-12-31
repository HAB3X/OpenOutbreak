/* The game's own controller settings, TYPE A to F, exchange square, cross and circle in play. A key is to do what the player gave it
   to do whatever the type is, so for keys the exchange is undone beforehand. The menus know no TYPE: controller_type.c. */
#include "options.h"
#include "input/pad.h"
#include "port/play/play.h"

extern u32 D_002168C0[6][3];                    /* for each type, what square, cross and circle then do, as control bits */

s32 port_buttons_for_layout(s32 wanted) {
    static const u16 buttons[3] = {PAD_SQUARE, PAD_CROSS, PAD_CIRCLE};
    s32 out = wanted & ~(PAD_SQUARE | PAD_CROSS | PAD_CIRCLE);
    s32 want;
    s32 pressed;

    if (gOptions.buttonType >= 6 || !play_runs()) {
        return wanted;
    }
    for (want = 0; want < 3; want++) {
        for (pressed = 0; pressed < 3; pressed++) {
            if (wanted & buttons[want] && D_002168C0[gOptions.buttonType][pressed] == D_002168C0[0][want]) {
                out |= buttons[pressed];
            }
        }
    }
    return out;
}
