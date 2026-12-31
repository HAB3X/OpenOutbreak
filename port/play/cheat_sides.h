/* Whose side an enemy from a cheat is on: cheat_sides.c. */
#ifndef PORT_CHEAT_SIDES_H
#define PORT_CHEAT_SIDES_H

#include "thing.h"

typedef enum Side { SIDE_ENEMY, SIDE_FRIEND, SIDE_ALONE } Side;

void enemy_takes_side(Thing *t, Side side);             /* once, when it has been made */
Side side_of_enemy(const Thing *t);
void sides_step_aside(void);                            /* around the step of all enemies (cheats.c) */
void sides_step(void);
void friends_follow_step(void);                         /* friends_follow.c */
s32 foe_stands_in(void);                                /* the player's place is a foe's just now */

#endif
