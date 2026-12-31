/* "Skip 2/4" online, while a scene waits for the others: how many of the players have asked to skip it. The players' games tell each other so in any case, and the
   scene ends when all have; this only shows what they count. */
#include "common.h"
#include "ver.h"
#include "game.h"
#include "gamedecl.h"
#include "message.h"
#include "input/mode.h"
#include "port/play/play.h"
#include "port/text/lines.h"

extern u8 gMsgPlayerAcks[];             /* a mark for each player who has asked, in a scene of a room (Msg_AllAskedToSkip) */
extern s8 gCharacterCount;              /* how many players */
s32 get_session_mode_byte(void);
void draw_text_at_cursor(u8 *text);
void set_font_square_size(s32 size);
void set_active_font_draw_order(s32 order);
void set_active_font_palette_index(s32 index);
void set_active_font_packed_rgba(u32 colour);
void set_active_font_cursor_xy(s32 x, s32 y);
s32 text_width(const char *text, s32 size);
int sprintf(char *to, const char *pattern, ...);

enum { PHASE_OPENING = 14, FILM_PLAYS = 4, OPENING_PLAYS = 8, ONLINE = 1 };             /* GameState.state and .step, as in GamePhase_ScenarioIntro */

/* What opens a scenario has marks of its own (GamePhase_ScenarioIntro): File 2's film, which only File 2 shows online, and the scenes. */
static s32 marks(void) {
#ifdef VERSION_F2
    if (gGame.state == PHASE_OPENING && gGame.step == FILM_PLAYS) {
        return gGame.unkCC[2];
    }
#endif
    if (gGame.state == PHASE_OPENING) {
        return gGame.step == OPENING_PLAYS ? VER(gGame.unkCB, gGame.unkCC[3]) : 0;
    }
    return gMsgPlayerAcks[0];
}

/* At the right, below the captions of a scene. Called with the game's captions (port/text/lingering.c), which come after the black bars: so this lies on the bars. */
void show_skip_count(void) {
    enum { RIGHT = 600, Y = 420, LETTER = 18 };
    char line[32];
    s32 i;
    s32 asked = 0;

    if (get_session_mode_byte() != ONLINE || !play_runs() || play_mode() != MODE_SCENE) {
        return;
    }
    for (i = 0; i < gCharacterCount; i++) {
        asked += marks() >> i & 1;
    }
    if (asked == 0) {
        return;
    }
    sprintf(line, english_shows() ? "Skip %d/%d" : "\x83\x58\x83\x4C\x83\x62\x83\x76 %d/%d", asked, gCharacterCount);          /* sukippu */
    set_active_font_draw_order(-2);
    set_font_square_size(LETTER);
    set_active_font_palette_index(0);
    set_active_font_packed_rgba(0x80808080);
    set_active_font_cursor_xy(RIGHT - text_width(line, LETTER), Y);
    draw_text_at_cursor((u8 *)line);
}
