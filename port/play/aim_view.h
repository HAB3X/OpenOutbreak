/* What aiming at the pointer (pointer_aim.c) and its laser (laser.c) share. */
#ifndef PORT_PLAY_AIM_VIEW_H
#define PORT_PLAY_AIM_VIEW_H

#include "common.h"
#include "object.h"
#include "enemy.h"

enum { ENEMIES = 50 };

/* Where a place of the room is in the picture, 640 by 448, and how far before the camera; 0 behind it. */
s32 in_picture(const f32 *place, f32 *x, f32 *y, f32 *away);
/* The first wall, door or floor on a shot's way from one place to another; 0 when nothing stops it. */
s32 find_wall(f32 *from, f32 *to, f32 *hit);                    /* laser.c */
s32 gun_line(DrawObjFull *player, f32 *muzzle, f32 *way);        /* laser.c: the muzzle and the way of the barrel; 0 for no gun held ready */
/* How far a shot goes on its way, one long, until something stops it. */
f32 end_of_shot(DrawObjFull *player, f32 *from, const f32 *way, s32 *on_enemy);
s32 aim_at_place(const f32 *place, s32 on_enemy);               /* turns our character towards it; answers how high the weapon is to be held: 1, 0 or -1 */
s32 can_be_hit(const Enemy *enemy);                             /* pointer_aim.c: no wall between our character and it */
/* `height`: 1, 0 or -1, as the weapon is meant to be held now. */
void draw_laser(s32 height);
void draw_crosshair(s32 x, s32 y, s32 on_enemy, s32 is_dot);   /* pointer_aim.c */

#endif
