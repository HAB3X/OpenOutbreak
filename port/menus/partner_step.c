/* The step after CHARACTER SELECT. Our page PARTNERS comes first. With "Game's Choice" the disc's own step follows as it is: File 1 asks whether two shall
   come, or takes them without a question; File 2 has two picked on the wheel. Otherwise the disc's step is passed over. */
#include "title_decls.h"
#include "boot_info.h"
#include "ver.h"
#include "port/company.h"
#include "port/menus/pointer.h"
#include "port/menus/select_work.h"

/* A row of the special characters' table */
typedef struct ExtraRow { u16 id; u8 character[10]; } ExtraRow;
#ifdef VERSION_F2
#define EXTRAS ((ExtraRow *)D_0035A080)
#include "menus_collection_types.h"
extern UnlockFile D_0035A080[];
#define disc_step run_partner_stepF2
#define game_disc_step game_run_partner_stepF2
void draw_character_wheel(void);
#else
#define EXTRAS ((ExtraRow *)gNpcIdRecords)
#define disc_step run_partner_step
#define game_disc_step game_run_partner_step
#endif
char *get_alternate_character_name(s32 n);
s32 our_pages_open(void);
void game_disc_step(TitleWork *w, SelectWork *s);

enum { STEP_CHARACTER = 9, STEP_PARTNERS, STEP_DIFFICULTY };          /* SelectWork.state */
static s32 disc_runs;                           /* the player left the choice to the game */

static void go_to_step(SelectWork *s, s32 step) {
    s->state = step;
    s->sel = 0;
    s->sub = 0;
}

static void open_page(SelectWork *s) {
    s32 i;

    candidates_begin(gBootInfo.playerCharacter[0], gBootInfo.playerModel[0]);
    for (i = 0; i < s->extraCount; i++) {
        ExtraRow *extra = &EXTRAS[s->extras[i]];

        if (extra->id + 1 != gBootInfo.playerModel[0]) {
            candidates_add(extra->character[0], extra->id + 1, get_alternate_character_name(s->extras[i]));
        }
    }
    partners_for(gBootInfo.scenario);
#ifdef VERSION_F2
    unregister_render_callback(draw_character_wheel);
    s->back2 = s->back3 = 0;
#endif
    s->back = 0;
    gBootInfo.partnerCount = 0;
    pages_open_partners();
}

/* The menus' record takes two at most. The game gets all of them later, from port/play/company.c. */
static void keep_choice(void) {
    s32 i;

    for (i = 0; i < PARTNERS_OF_THE_DISC; i++) {
        s32 comes = i < company_count();

        gBootInfo.partnerCharacter[i] = comes ? company_character(i) : 0;
        gBootInfo.partnerCostume[i] = 0;
        gBootInfo.partnerModel[i] = comes ? company_model(i) : 0;
    }
    gBootInfo.partnerCount = PARTNERS_OF_THE_DISC;      /* so the way back from DIFFICULTY leads here, as on the disc */
}

/* The training of File 2 goes its own way after the partners, straight into play. */
static s32 is_training(void) { return VER(0, gBootInfo.file == 0); }

void disc_step(TitleWork *w, SelectWork *s) {
    if (!our_pages_open() || is_training()) {
        game_disc_step(w, s);
        return;
    }
    if (!disc_runs && !pages_are_up()) {
        switch (pages_end()) {
        case PAGES_DONE:
            s->back = 1;
            go_to_step(s, STEP_CHARACTER);
            return;
        case PAGES_PARTNERS:
            if (company_count() != GAMES_CHOICE) {
                keep_choice();
                go_to_step(s, STEP_DIFFICULTY);
                return;
            }
#ifndef VERSION_F2
            gBootInfo.partnerCount = PARTNERS_OF_THE_DISC;
#endif
            disc_runs = 1;
            break;
        default:
            open_page(s);
        }
    }
    if (disc_runs) {
        game_disc_step(w, s);
        disc_runs = s->state == STEP_PARTNERS;
    } else {
        s->idle = 0;
        pages_draw();
    }
}
