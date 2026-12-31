#include "quick_turn.h"

#include <string.h>

#include "character.h"

enum { HALF_A_SECOND = 15, TWO_STEPS = 2 };

static int waits, turning;             // steps left
static bool goes_on;                   // the character walks the new way, with the same keys held as before the turn
static uint8_t held[2];                // the left stick then
static bool ran;                       // the game had the run button down in the last step

void quick_turn_forget(void) {
    waits = turning = 0;
    goes_on = ran = false;
}

void quick_turn_step(PadInput *pad, bool pressed, int32_t character, uint16_t run) {
    if (pressed)
        waits = HALF_A_SECOND;         // a press during a shot or on the way out of another move counts as soon as it can
    if (waits && character & CHARACTER_CAN_TURN) {
        waits = 0;
        turning = TWO_STEPS;
        memcpy(held, &pad->sticks[2], sizeof held);
        goes_on = held[0] != 0x80 || held[1] != 0x80;
    }
    waits -= waits > 0;
    goes_on &= memcmp(held, &pad->sticks[2], sizeof held) == 0 && !(pad->buttons & (PAD_R1 | PAD_R2));        // up aims high then
    if (turning) {
        // The game takes a press only where the button was up the step before, so one who runs lets go of it first
        turning--;
        *pad = (PadInput){(uint16_t)(PAD_DOWN | (ran ? 0 : run)), {pad->sticks[0], pad->sticks[1], 0x80, 0x80}};
    } else if (goes_on) {
        // The keys are the camera's ways and would turn the character back at once. The direction button up is its own way
        pad->buttons |= PAD_UP;
        pad->sticks[2] = pad->sticks[3] = 0x80;
    }
    ran = pad->buttons & run;
}
