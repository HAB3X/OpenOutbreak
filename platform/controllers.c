// Controllers. The game always sees a DualShock 2 in port 1, because start-up waits for one; what is pressed on it
// comes from the window's keyboard and controller, or from a script.
#include "port.h"
#include "player.h"
#include "window.h"

#include <string.h>

enum { STEADY = 1, READ_SIZE = 18 };
enum { BOTH_MOTORS = 3, STICK_MIDDLE = 0x80 };

int32_t GAME_CALL g_sceDbcInit(void) { return 1; }

int32_t GAME_CALL g_scePad2Init(int32_t mode) {
    (void)mode;
    return 1;
}

// The game opens port 1 only, so one number is enough.
int32_t GAME_CALL g_scePad2CreateSocket(uint32_t settings, uint32_t buffer) {
    (void)settings, (void)buffer;
    return 0;
}

int32_t GAME_CALL g_scePad2GetState(int32_t socket) {
    (void)socket;
    return STEADY;
}

// One bit for each value a controller can send: 16 buttons, 4 stick directions, 12 pressures. A DualShock 2 has all.
int32_t GAME_CALL g_scePad2GetButtonProfile(int32_t socket, uint32_t profile) {
    (void)socket;
    memset(game_pointer(profile), 0xFF, 4);
    return 4;
}

// Two buttons, four sticks, then how hard each of twelve buttons is pressed. A PC has only all or nothing for these.
int32_t GAME_CALL g_scePad2Read(int32_t socket, uint32_t data) {
    static const uint16_t with_pressure[] = {PAD_RIGHT, PAD_LEFT, PAD_UP, PAD_DOWN, PAD_TRIANGLE, PAD_CIRCLE,
                                             PAD_CROSS, PAD_SQUARE, PAD_L1, PAD_R1, PAD_L2, PAD_R2};
    (void)socket;
    PadInput input = player_input();
    if (scripted_is_open()) {
        ScriptPad script = scripted_at_pad_read();
        input.buttons |= script.buttons;
        for (unsigned i = 0; i < sizeof input.sticks; i++)
            if (script.sticks[i] != STICK_MIDDLE)
                input.sticks[i] = script.sticks[i];
    }
    uint8_t *out = game_pointer(data);
    out[0] = (uint8_t)~input.buttons;           // a button that is up is a 1
    out[1] = (uint8_t)(~input.buttons >> 8);
    memcpy(out + 2, input.sticks, 4);
    for (unsigned i = 0; i < COUNT(with_pressure); i++)
        out[6 + i] = input.buttons & with_pressure[i] ? 0xFF : 0;
    return READ_SIZE;
}

int32_t GAME_CALL g_sceVibGetProfile(int32_t socket, uint32_t profile) {
    (void)socket;
    *(uint8_t *)game_pointer(profile) = BOTH_MOTORS;
    return 1;
}

// The bits for the motors the profile names come one after another: 1 for the small one (on or off), 8 for the big one (how fast).
int32_t GAME_CALL g_sceVibSetActParam(int32_t socket, int32_t profile_size, uint32_t profile, int32_t size, uint32_t data) {
    enum { SMALL_MOTOR = 1, BIG_MOTOR = 2 };
    (void)socket, (void)profile_size;
    const uint8_t *bytes = game_pointer(data);
    uint8_t motors = *(uint8_t *)game_pointer(profile);
    unsigned bits = size > 1 ? bytes[0] | (unsigned)bytes[1] << 8 : bytes[0];
    float small = 0, big = 0;
    if (motors & SMALL_MOTOR) {
        small = (float)(bits & 1);
        bits >>= 1;
    }
    if (motors & BIG_MOTOR)
        big = (float)(bits & 0xFF) / 255;
    window_shake(small, big);
    return 1;
}
