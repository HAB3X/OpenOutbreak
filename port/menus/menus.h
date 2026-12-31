/* The game's menus as the mouse sees them. Each screen has a `find`: when it is up it names itself, gives its places and answers 1.
   Its `mark` puts the menu's own cursor on a place, as the game's own code does when a direction button is pressed. */
#ifndef PORT_MENUS_H
#define PORT_MENUS_H

#include "common.h"
#include "input/pad.h"
#include "port/menus/pointer.h"

#define DRAG_WHOLE 1000         /* a slider's far end */
#define SOUND_MOVE 2            /* request_bank_twelve_sound_by_event: the title's menus' cursor sound */

s32 save_screen_runs(void);                             /* save_question.c */
s32 save_screen_asks(void);                             /* it shows a question, not a message */
s32 find_save_question(void);
void mark_save_question(s32 item);
s32 back_from_save_question(void);
s32 find_intro(void);                                   /* title_rows.c */
s32 find_title_rows(void);
s32 shows_film(void);                                  /* a logo or a film that can be skipped */
void mark_title_row(s32 item);
s32 find_select_screen(void);                           /* select_screens.c */
void mark_select_row(s32 item);
s32 has_custom_row(void);                               /* custom_difficulty.c: one more row under the difficulties */
s32 custom_row_y(void);
s32 daily_is_offered(void);                             /* daily_step.c: SCENARIO SELECT takes its key now */
void drag_select_list(s32 part);
void scroll_select_list(s32 lines);
s32 back_from_select_screen(void);
s32 portrait_is_solid(s32 x, s32 y);
s32 find_options(void);                                 /* options_screens.c */
void mark_option(s32 item);
s32 find_records(void);                                 /* records_screens_f1.c, records_screens_f2.c */
void mark_record_kind(s32 item);
void drag_records(s32 part);
void scroll_records(s32 lines);
s32 find_collection(void);                              /* collection_screens.c */
s32 collection_saves(void);                             /* File 2: the card's screen on its way out */
s32 find_convert(void);                                 /* data_convert_f2.c: File 2 alone */
void mark_convert(s32 item);
s32 convert_uses_save(void);
void mark_collection(s32 item);
void drag_collection(s32 item, s32 part);
void scroll_collection(s32 lines);

void show_back_label(s32 menu);                         /* back_label.c */
void draw_waiting_hint(void);                           /* the same, when all else of the picture is drawn */
void find_viewer_keys(void *collection);              /* viewer_keys_f1.c */

s32 soft_keyboard_is_open(void);                        /* soft_keyboard.c */
s32 find_soft_keyboard(void);
void mark_soft_key(s32 item);

/* `first`, the first line shown, moved by some lines, or to a part of its way; `last` is the most it can be. */
s32 scrolled(s32 first, s32 lines, s32 last);            /* menus.c */
s32 dragged(s32 part, s32 last);

/* How wide the game writes a text with letters of this size: Japanese letters are square, others half as wide. Colour marks, "<C2>",
   take no room. */
s32 text_width(const char *text, s32 size);             /* words.c */

#endif
