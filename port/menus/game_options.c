/* The settings that belong to the game itself, for our own page of OPTIONS (pages/option_rows.c). They go the same way as when they are changed
   on the disc's own pages, and are saved with the game. They also stand in our settings file, and what stands there goes before the save's. */
#include "common.h"
#include "options.h"

void apply_stereo_mono_option(s32 mono);
void apply_bgm_volume(s32 volume);
void apply_se_volume(s32 volume);
void start_pad0_vibration(s32 kind);
void Options_CopyToSave(void);

enum { OPTION_BRIGHTNESS, OPTION_MUSIC, OPTION_EFFECTS, OPTION_OUTPUT, OPTION_VIBRATION, OPTION_LAYOUT, GAME_OPTIONS };          /* platform/settings.h */
enum { NOT_SET = -1 };
extern s8 gSavedOptions[];
void game_start_session_options(void);
void game_apply_saved_options(void);
s32 kept_option(s32 which);                 /* platform/player.c */
void keep_option(s32 which, s32 value);

/* Where each lies in what the save keeps (Options_CopyToSave) */
static const u8 saved_places[GAME_OPTIONS] = {5, 1, 2, 0, 4, 3};

static void put_ours_first(s32 save_was_read) {
    s32 i;

    for (i = 0; i < GAME_OPTIONS; i++) {
        s32 ours = kept_option(i);

        if (ours != NOT_SET) {
            gSavedOptions[saved_places[i]] = ours;
        } else if (save_was_read) {
            keep_option(i, (u8)gSavedOptions[saved_places[i]]);         /* an older save's count once */
        }
    }
}

/* At the start of the program and of each scenario */
void start_session_options(void) {
    put_ours_first(0);
    game_start_session_options();
}

/* After a save has been read */
void apply_saved_options(void) {
    put_ours_first(1);
    game_apply_saved_options();
}

s32 port_option(s32 which) {
    switch (which) {
    case OPTION_BRIGHTNESS:
        return gOptions.brightness;
    case OPTION_MUSIC:
        return gOptions.bgmVol;
    case OPTION_EFFECTS:
        return gOptions.seVol;
    case OPTION_OUTPUT:
        return gOptions.sound;
    case OPTION_LAYOUT:
        return gOptions.buttonType;
    }
    return gOptions.vibration;
}

void port_set_option(s32 which, s32 value) {
    enum { SHORT_BUZZ = 2 };

    switch (which) {
    case OPTION_BRIGHTNESS:
        gOptions.brightness = value;
        break;
    case OPTION_MUSIC:
        gOptions.bgmVol = value;
        apply_bgm_volume(value);
        break;
    case OPTION_EFFECTS:
        gOptions.seVol = value;
        apply_se_volume(value);
        break;
    case OPTION_OUTPUT:
        gOptions.sound = value;
        apply_stereo_mono_option(value);
        break;
    case OPTION_LAYOUT:
        gOptions.buttonType = value;
        break;
    case OPTION_VIBRATION:
        gOptions.vibration = value;
        if (value) {
            start_pad0_vibration(SHORT_BUZZ);
        }
        break;
    }
    Options_CopyToSave();
    keep_option(which, value);
}
