// The names and values of comfort.h, for the game's side too.
#pragma once

typedef enum Comfort {
    COMFORT_DOORS,
    COMFORT_VIRUS, COMFORT_HEALTH, COMFORT_WEAPON, COMFORT_ALLIES,           // shown in play
    COMFORT_ENEMY_HEALTH, COMFORT_DAMAGE,
    COMFORT_SUBTITLE_SIZE, COMFORT_SUBTITLE_GROUND,
    COMFORT_FAST_FORWARD,
    COMFORT_AUTO_AIM,
    COMFORT_QUICK_SHOT,
    COMFORT_PARTNER_TALK,
    COMFORT_FPS,
    COMFORT_PARTNERS,
    COMFORTS,
} Comfort;
enum { BLOCK_YOU, BLOCK_ALLIES, BLOCK_FPS, BLOCKS };                     // blocks.h
enum { ALLIES_OFF, ALLIES_ALWAYS, ALLIES_WHEN_NEEDED, ALLIES_BY_NUMBER };      // by number: nobody chose, so when needed with more than three partners
enum { TALK_NORMAL, TALK_LESS, TALK_OFF };
enum { FPS_OFF, FPS_ON, FPS_GRAPH };
enum { DOORS_ORIGINAL, DOORS_FAST, DOORS_INSTANT };
