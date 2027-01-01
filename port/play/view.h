/* The player's own camera (view.c), over the game's fixed ones. */
#ifndef PORT_PLAY_VIEW_H
#define PORT_PLAY_VIEW_H

#include "common.h"
#include "object.h"

/* As in platform/view_settings.h, which has the player's choices. */
enum ViewSetting { VIEW_KIND, VIEW_ANGLE, VIEW_DISTANCE, VIEW_HEIGHT, VIEW_SHOULDER, VIEW_CROSSHAIR };
enum ViewKind { VIEW_ORIGINAL, VIEW_THIRD_PERSON, VIEW_FIRST_PERSON };
s32 view_setting(s32 which);                    /* platform/view_settings.c */

s32 view_counts(void);                          /* the player's own camera has the picture now, not a scene, a door or a script */
s32 view_draws(void);                           /* the picture of this step is drawn with our camera */
s32 view_hides_prop(s32 part);                  /* one that the game shows now, but that only its fixed camera knows */
s32 view_shows_part(s32 part);                  /* a part of the room that some fixed camera shows, so that it belongs to the set */

void note_sound_place(const f32 *place);         /* sound_places.c */
void view_leans_to(const f32 *place, f32 share);        /* the camera turns by this share of the way to it */

/* view_aim.c */
void view_aim_step(DrawObjFull *player, const f32 *eye, const f32 *way);
s32 view_aims(void);                            /* the weapon is held ready, and points at the middle of the picture */
s32 view_shows_crosshair(void);
s32 view_aim_is_on_enemy(void);

#endif
