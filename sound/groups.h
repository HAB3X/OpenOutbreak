// The kinds of sound a player may want louder or quieter. The game itself has two settings, music and everything else; its banks and
// streams divide further (docs/SOUND.md).
#pragma once

typedef enum SoundGroup {
    GROUP_MUSIC, GROUP_SCENES, GROUP_SPEECH, GROUP_MENUS, GROUP_EFFECTS, GROUP_VOICES, GROUP_WEAPONS, GROUP_ENEMIES,
    GROUP_MOVIES,                   // the sound tracks of movies and scenes
    GROUPS
} SoundGroup;

enum { SOUND_RATE = 48000 };         // samples a second of everything we make, as on the PS2
