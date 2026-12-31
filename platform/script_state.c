#include "script_state.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "game_addresses.h"   // where the game keeps its records, and the places in them; written by tools/places.py

enum {
    GAME = ADDRESS_gGame, GAME_PLAYED = OFFSET_GameState__playFrames, GAME_DIFFICULTY = OFFSET_GameState__difficulty,
    RANDOM = ADDRESS_gRandomSeed, RANDOM_2 = ADDRESS_gRandomSeed2, RANDOM_BYTE = ADDRESS_gRandomByte,
    CAMERA = ADDRESS_gCameraPos,
    CHARACTERS = ADDRESS_gPlayers, CHARACTER_SIZE = SIZE_Character, MOST_CHARACTERS = 8,
    ENEMIES = ADDRESS_gEnemyPool, ENEMY_SIZE = SIZE_Enemy, MOST_ENEMIES = 50,
    ITEMS = ADDRESS_gRoomItems, ITEM_SIZE = SIZE_ItemSlot, MOST_ITEMS = 0x100,
};
enum {      // an enemy's record begins as a character's does
    ACTIVE = OFFSET_Character__active, KIND = OFFSET_Character__kind, ACTION = OFFSET_Character__act, PLACE = OFFSET_Character__pos,
    HEADING = OFFSET_Character__rot + 2, ROOM = OFFSET_Character__room, MOTION = OFFSET_Character__motion, HEALTH = OFFSET_Character__hp,
    CONDITION = OFFSET_Character__condition, STATUS = OFFSET_Character__status, VIRUS = OFFSET_Character__virus, IN_HAND = OFFSET_Character__handItem,
    CARRIED = OFFSET_Character__items, BUTTONS = OFFSET_Character__ctrl__cur, STICK_FORCE = OFFSET_Character__ctrl__lmag, STICK_ANGLE = OFFSET_Character__ctrl__langle,
};
enum {
    ITEM_ROOM = OFFSET_ItemSlot__room, ITEM_ID = OFFSET_ItemSlot__itemId, ITEM_PLACE = OFFSET_ItemSlot__pos, ITEM_COUNT = OFFSET_ItemSlot__count,
    ITEM_OWNER = OFFSET_ItemSlot__owner,
};

static const ScriptHost *host;
static const char *moment;

static uint32_t word(uint32_t address) { return host->read(address); }
static uint32_t byte(uint32_t address) { return word(address) & 0xFF; }
static uint32_t half(uint32_t address) { return word(address) & 0xFFFF; }

static float decimal(uint32_t address) {
    uint32_t bits = word(address);
    float value;
    memcpy(&value, &bits, sizeof value);
    return value;
}

static void write_line(const char *format, ...) __attribute__((format(printf, 1, 2)));
static void write_line(const char *format, ...) {
    char text[400];
    int used = snprintf(text, sizeof text, "state %s ", moment);
    va_list values;
    va_start(values, format);
    vsnprintf(text + used, sizeof text - (size_t)used, format, values);
    va_end(values);
    host->say(text);
}

// Nine digits tell any two 4-byte decimals apart.
static void write_actor(const char *what, unsigned number, uint32_t a) {
    write_line("%s %u: kind %X, room %X, place %.9g %.9g %.9g, heading %04X, action %08X, motion %X, health %d", what, number, byte(a + KIND),
               half(a + ROOM), (double)decimal(a + PLACE), (double)decimal(a + PLACE + 4), (double)decimal(a + PLACE + 8), half(a + HEADING),
               word(a + ACTION), half(a + MOTION), (int16_t)half(a + HEALTH));
}

void script_write_state(const ScriptHost *with, const char *name) {
    host = with;
    moment = name;
    write_line("game: phase %08X, steps played %u, difficulty %u, random %08X %08X %02X, camera %.9g %.9g %.9g", word(GAME),
               word(GAME + GAME_PLAYED), byte(GAME + GAME_DIFFICULTY), word(RANDOM), word(RANDOM_2), byte(RANDOM_BYTE), (double)decimal(CAMERA),
               (double)decimal(CAMERA + 4), (double)decimal(CAMERA + 8));
    for (unsigned i = 0; i < MOST_CHARACTERS; i++) {
        uint32_t a = CHARACTERS + i * CHARACTER_SIZE;
        if (!byte(a + ACTIVE))
            continue;
        write_actor("character", i, a);
        write_line("character %u: condition %u, status %X, virus %d, in hand %02X, carries %08X, buttons %X, stick %d at %04X", i, byte(a + CONDITION), word(a + STATUS),
                   (int)word(a + VIRUS), byte(a + IN_HAND), word(a + CARRIED),
                   word(a + BUTTONS), (int16_t)half(a + STICK_FORCE), half(a + STICK_ANGLE));
    }
    for (unsigned i = 0; i < MOST_ENEMIES; i++)
        if (byte(ENEMIES + i * ENEMY_SIZE + ACTIVE))
            write_actor("enemy", i, ENEMIES + i * ENEMY_SIZE);
    for (unsigned i = 0; i < MOST_ITEMS; i++) {
        uint32_t a = ITEMS + i * ITEM_SIZE;
        if (byte(a + ACTIVE))
            write_line("item %02X: %X in room %X, place %.9g %.9g %.9g, count %d, owner %X", i, half(a + ITEM_ID), byte(a + ITEM_ROOM),
                       (double)decimal(a + ITEM_PLACE), (double)decimal(a + ITEM_PLACE + 4), (double)decimal(a + ITEM_PLACE + 8),
                       (int16_t)half(a + ITEM_COUNT), half(a + ITEM_OWNER));
    }
}
