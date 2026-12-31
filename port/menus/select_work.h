/* The record of the screens before a scenario. File 1 keeps it at the start of a piece of memory that other screens use too; File 2 behind the list
   of special items in it, and notes where. */
#ifndef PORT_SELECT_WORK_H
#define PORT_SELECT_WORK_H

#include "menus_title_screen_types.h"

#ifdef VERSION_F2
extern SelectWork *gSelectWork;
#else
extern SelectWork *D_003065FC[];
#define gSelectWork D_003065FC[0]
#endif

#endif
