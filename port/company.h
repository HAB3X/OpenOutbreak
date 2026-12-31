/* The partners that the player chose on our page PARTNERS: platform/company.c */
#ifndef PORT_COMPANY_H
#define PORT_COMPANY_H

#include "common.h"

enum { GAMES_CHOICE = -1, PARTNERS_OF_THE_DISC = 2 };

void candidates_begin(s32 character, s32 model);
void candidates_add(s32 character, s32 model, char *name);
void partners_for(s32 scenario);
s32 company_count(void);
s32 company_character(s32 i);
s32 company_model(s32 i);

#endif
