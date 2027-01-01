/* Enemies that the running scenario does not have: foreign_enemies.c. */
#ifndef PORT_FOREIGN_ENEMIES_H
#define PORT_FOREIGN_ENEMIES_H

#include "enemy.h"
#include "thing.h"

s32 foreign_enemy_exists(s32 kind);
s32 foreign_enemy_pattern(EnemySet *e, s32 kind);       /* a row for it, as the game makes one from a scenario's list; 0: no scenario has the kind */
s32 enemy_files_ready(s32 kind, s32 variant);           /* its model, pictures and movements can be had now; 0: no room for them */
void enemy_files_are_for_cheat(s32 yes);                /* around the loading of one that a cheat makes */
void enemy_take_moves(Thing *t);                        /* once its files are loaded */
void enemy_sounds_for_room(void);                       /* the sounds of all kinds that are in the room now */

void files_begin(void);                                 /* around everything here that reads files */
void files_end(void);

#endif
