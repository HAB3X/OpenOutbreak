/* One of the eight, or a special character, comes into a scenario that is under way. */
#ifndef PORT_PERSON_JOINS_H
#define PORT_PERSON_JOINS_H

#include "object.h"

/* `character`: 0 to 7, whose voice and skills; `model`: 0, or a special character's number and 1, as on the page PARTNERS. The new partner stands where the
   player is. NULL when this one is there already, when all eight places are taken, or when others play over a network: they know nothing of it. */
DrawObjFull *person_joins(s32 character, s32 model);

#endif
