/* More than four people play: what the changed places in the game's C (port/more_players.tsv) and our own C ask. Every changed file of the game gets these
   lines in front of it, after its headers are settled. So plain C types only here, and nothing but declarations. */
#ifndef PORT_MORE_PLAYERS_H
#define PORT_MORE_PLAYERS_H

int places_in_use(int least);
int npc_owner(void);
void *world_player(int player);
unsigned int *flags_of_player(int player);
int speech_slot(int player);
unsigned int speech_entries(int slot);
unsigned int speech_text(int player);
int voice_archive(int player);
unsigned char *voice_bank(int player);
int voice_sounds(int player);
int weapon_sounds(int player);
unsigned char *menu_player_icons(void);
unsigned char *menu_player_health(void);
unsigned char *menu_player_hidden(void);
unsigned char *doors_tried(int player, unsigned char *first, int doors);
unsigned char *message_room(void *place);
void *suspended_person(void *first, int i);
int page_is_crowded(void);
void place_chosen_cell(short *x, short *y, short *width, short *height);
void clear_more_players(void);

#endif
