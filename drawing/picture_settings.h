// How the picture is drawn, beyond what the PS2 could do. Each of these can change at any time: the next picture has it.
#pragma once

#include <stdbool.h>
#include <stdint.h>

typedef enum { EDGES_OFF, EDGES_SMAA, EDGES_MSAA_2, EDGES_MSAA_4, EDGES_MSAA_8 } Edges;
typedef enum { SHADOWS_ORIGINAL, SHADOWS_SHARP, SHADOWS_SOFT } Shadows;
// SHAPE_OF_WINDOW: as wide as the window, as far as the camera has been proven for it. None has yet, so for now it is the TV's shape.
typedef enum { SHAPE_OF_TV, SHAPE_16_9, SHAPE_16_10, SHAPE_21_9, SHAPE_OF_WINDOW } PictureShape;

typedef struct PictureSize { int32_t across, down; } PictureSize;
enum { LEAST_ACROSS = 320, MOST_ACROSS = 7680, LEAST_DOWN = 200, MOST_DOWN = 4320 };        // of a size that can be set

// How many pictures a second, but never more than the screen shows. At 30 each step of the game is one picture, as on the PS2. RATE_OF_SCREEN: as often as
// the screen refreshes. RATE_FREE: the same, but as many as can be drawn when nobody knows how often that is.
typedef enum { RATE_30, RATE_60, RATE_120, RATE_OF_SCREEN, RATE_FREE } FrameRate;
// Whether a picture waits for the screen's refresh. VSYNC_ADAPTIVE: only one that is not late.
typedef enum { VSYNC_OFF, VSYNC_ON, VSYNC_ADAPTIVE } VSync;

// Flashes, explosions and flames light the room at each dot. HIGH: bodies throw shadows in that light.
typedef enum { DYNAMIC_LIGHTS_OFF, DYNAMIC_LIGHTS_LOW, DYNAMIC_LIGHTS_HIGH } DynamicLights;

typedef struct PictureSettings {
    PictureSize resolution;         // of the room and what is in it, in dots; 0 for the screen's own. Letters and menus always have the screen's
    bool sharp_textures;            // smoothed for the angle they are seen at, from smaller copies in the distance
    Edges edges;
    Shadows shadows;
    PictureShape shape;             // a wider picture shows more at the sides
    bool fill_films;                // in a wider picture a film with black above and below grows until one of the two is filled
    FrameRate frame_rate;
    VSync vsync;
    bool lighting;                  // each dot of a body lit by itself, by all lamps around: lamps.h
    DynamicLights dynamic_lights;
} PictureSettings;

// How wide a shape is for a height of 1; 0 for the window's.
float picture_shape_width(PictureShape shape);

// What the next picture is drawn with. In original mode everything is as the PS2 has it, whatever was chosen.
PictureSettings picture_settings(void);
void picture_settings_original_mode(bool on);
bool picture_settings_are_original(void);
// Whether somebody has said how the picture is drawn. A test has to, or it would compare the wrong look.
bool picture_settings_were_chosen(void);
// "edges", "msaa4". Also "look", "original" or "clean", which sets all. Without any the look is clean. False when there is no such name or value.
bool picture_setting(const char *name, const char *value);
// What a setting is now, as picture_setting takes it; null when there is none of this name, or for "look". It stays until the next call.
const char *picture_setting_now(const char *name);
// What a setting can be, for a remark; null when there is none of this name.
const char *picture_setting_values(const char *name);
