#include "script_pad.h"

#include <math.h>
#include <string.h>

#include "game_addresses.h"

static const uint32_t CAMERA = ADDRESS_gCameraPos, CAMERA_TARGET = ADDRESS_gCameraTarget, PLAYER_NUMBER = ADDRESS_gGamePlayerNo, PLAYERS = ADDRESS_gPlayers,
                      PLAYER_SIZE = SIZE_Character, PLACE = OFFSET_Character__pos;
enum { MIDDLE = 0x80 };

static enum { PRESSING, WALKING, BY_CHANCE } way;
static uint16_t held, buttons;
static float across, down;
static float goal_x, goal_z, near_enough;
static bool arrived;
static uint32_t chance, next_change;

void script_pad_hold(uint16_t these) { held = these; }
void script_pad_press(uint16_t these) { buttons = these; }

void script_pad_stick(float to_the_right, float downwards) {
    way = PRESSING;
    across = to_the_right;
    down = downwards;
}

void script_pad_walk_to(float x, float z, float near) {
    way = WALKING;
    goal_x = x;
    goal_z = z;
    near_enough = near;
    arrived = false;
}

bool script_pad_has_arrived(void) { return arrived; }

void script_pad_by_chance(uint32_t seed) {
    way = BY_CHANCE;
    chance = seed;
    next_change = 0;
}

void script_pad_let_go(void) {
    way = PRESSING;
    buttons = 0;
    across = down = 0;
}

static float decimal(const ScriptHost *host, uint32_t address) {
    uint32_t bits = host->read(address);
    float value;
    memcpy(&value, &bits, sizeof value);
    return value;
}

uint32_t script_pad_character(const ScriptHost *host) { return PLAYERS + (host->read(PLAYER_NUMBER) & 0xFF) * PLAYER_SIZE; }

// The game adds the stick's angle to the way the camera looks, so up on the stick is away from the camera.
static void steer(const ScriptHost *host) {
    uint32_t place = script_pad_character(host) + PLACE;
    float x = goal_x - decimal(host, place), z = goal_z - decimal(host, place + 8);
    across = down = 0;
    arrived = hypotf(x, z) <= near_enough;
    if (arrived)
        return;
    float camera = atan2f(decimal(host, CAMERA_TARGET) - decimal(host, CAMERA), decimal(host, CAMERA_TARGET + 8) - decimal(host, CAMERA + 8));
    float turn = atan2f(x, z) - camera;
    across = -sinf(turn);
    down = -cosf(turn);
}

static uint32_t next_number(uint32_t below) {
    chance = chance * 1664525u + 1013904223u;
    return (chance >> 16) % below;
}

// A new handful every few steps: most of the time the stick, often a button, now and then a menu. Never SELECT: the pause menu it opens can end
// the game, and the rest of the time would go by on the title screen.
static void make_up(uint32_t step) {
    static const uint16_t often[] = {1 << 13, 1 << 13, 1 << 14, 1 << 11, 1 << 11 | 1 << 13, 1 << 15, 1 << 12},
                          seldom[] = {1 << 3, 1 << 4, 1 << 5, 1 << 6, 1 << 7, 1 << 8, 1 << 9, 1 << 10};
    if (step < next_change)
        return;
    next_change = step + 2 + next_number(40);
    float turn = (float)next_number(628) / 100;
    bool still = next_number(4) == 0;
    across = still ? 0 : sinf(turn);
    down = still ? 0 : cosf(turn);
    uint32_t kind = next_number(8);
    buttons = kind < 4 ? often[next_number(sizeof often / sizeof *often)] : kind == 4 ? seldom[next_number(sizeof seldom / sizeof *seldom)] : 0;
}

static uint8_t as_sent(float part) { return (uint8_t)lroundf((float)MIDDLE + part * (part < 0 ? 128 : 127)); }

ScriptPad script_pad_now(const ScriptHost *host, uint32_t step) {
    if (way == WALKING)
        steer(host);
    else if (way == BY_CHANCE)
        make_up(step);
    return (ScriptPad){held | buttons, {MIDDLE, MIDDLE, as_sent(across), as_sent(down)}};
}

ScriptPad script_pad_only(uint16_t these, float to_the_right, float downwards) {
    return (ScriptPad){these, {MIDDLE, MIDDLE, as_sent(to_the_right), as_sent(downwards)}};
}
