/* What is shown over the room in play, as the player wants it. */
#include "options.h"
#include "object.h"
#include "game.h"
#include "inventory_ui_screen.h"
#include "system.h"
#include "fade_decls.h"
#include "gamedecl.h"
#include "capcom/render_state.h"
#include "input/mode.h"
#include "port/play/comfort.h"
#include "port/play/play.h"
#include "port/text/drawn_text.h"

enum { PHASE_PLAYING = 2, ZTEST_AT = 12 };          /* GameState.state */
extern s8 D_0048BF88[];                             /* a scene plays */
extern u32 flSystemRenderOperation;                 /* the drawing settings, the RF_ parts of it */

s32 plays_now(void) {
    static const f32 DARK = 0.5f;                   /* the cover between two rooms */

    return play_runs() && gGame.state == PHASE_PLAYING && gMenu.open == 0 && gGame.mapOpen == 0 && D_0048BF88[0] == 0 && gLevelFade.level < DARK && play_mode() == MODE_PLAY;
}

s32 text_begins(void);                  /* drawing/drawn_places.c */
void text_ends(s32 from, const DrawnBox *on_disc, const DrawnBox *here);

/* The clock of an escape is made of pictures. They are noted together, as words are, so that nothing of ours lies over it. */
#ifdef VERSION_F2
void game_Timer_Draw(void);
void Timer_Draw(void) {
    DrawnBox nowhere = {0, 0, 0, 0};
    s32 from = text_begins();

    game_Timer_Draw();
#else
void game_Timer_Draw(void *unused);
void Timer_Draw(void *unused) {
    DrawnBox nowhere = {0, 0, 0, 0};
    s32 from = text_begins();

    game_Timer_Draw(unused);
#endif
    text_ends(from, &nowhere, NULL);
}

void show_comforts(void) {
    s32 which, before = flSystemRenderOperation;

    for (which = COMFORT_VIRUS; which <= COMFORT_DAMAGE && !comfort_now(which); which++) {
    }
    if (which > COMFORT_DAMAGE && !partner_orders_are_up()) {
        return;
    }
    flSetRenderState(RS_BLEND_OP, RF_BLEND_OP_ADD);
    flSetRenderState(RS_BLEND, RS_BLEND_ALPHA);
    flSetRenderState(RS_ZWRITE, 0);
    flSetRenderState(RS_ZTEST, RS_CMP_ALWAYS);
    blocks_look_for_words();
    show_enemy_health();
    show_readout();
    blocks_forget_words();
    show_partner_orders();
    /* What is drawn next goes by these */
    flSetRenderState(RS_BLEND_OP, before & RF_BLEND_OP_MASK);
    flSetRenderState(RS_BLEND, before & RF_BLEND_MASK);
    flSetRenderState(RS_ZTEST, (before & RF_ZTEST_MASK) >> ZTEST_AT);
    flSetRenderState(RS_ZWRITE, (before & RF_ZWRITE) != 0);
}
