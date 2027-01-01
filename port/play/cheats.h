/* CHEATS on the game's side: port/play/cheats.c. */
#ifndef PORT_CHEATS_H
#define PORT_CHEATS_H

#include "object.h"
#include "port/play/cheat_names.h"
#include "port/play/cheat_sides.h"

enum { CLOCK_IS_LIMIT = 300 };          /* steps: a clock of the script with less is no countdown but a short pause */
s32 cheat_on(s32 cheat);                /* platform/cheats.c */
void cheats_begin(void);                /* a game begins */
s32 cheat_protects(DrawObjFull *o);
s32 place_for_enemy(f32 *place);                       /* cheat_enemies.c */
s32 cheat_find_floor(f32 *place, f32 nearest);  /* a free place in front of the player, no nearer than that; 0: there is none */
s32 cheat_spawn(s32 kind, s32 count, Side side);        /* cheat_enemies.c */
s32 cheat_spawn_person(s32 model);                      /* cheat_people.c */

/* A place on the floor that one can walk to in a straight line `from` there, no nearer than that, beginning with the way of `heading`; 0: there is none */
typedef enum { FOR_AN_ITEM, FOR_AN_ENEMY } FloorUse;     /* what lies or stands there already is in its way */
s32 find_floor(const f32 *from, s32 heading, f32 nearest, FloorUse use, f32 *place);
s32 no_enemy_near(const f32 *place);            /* rules_more_enemies.c */
s32 is_from_cheat(const Thing *t);                       /* cheat_enemies.c: a cheat brought it, not the scenario */
s32 has_behaviour(const Thing *t);                      /* its kind has a program of its own; the others only stand there */
s32 make_enemy(s32 kind, const f32 *place, s32 heading, Side side);         /* cheat_enemies.c. 0: the room is full */

#endif
