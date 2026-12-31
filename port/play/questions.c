/* The game's own questions in play, and the locks, lifts and puzzles that take the controller from our character for a while. */
#include "options.h"
#include "object.h"
#include "game.h"
#include "timer_draw_f1_decls.h"
#include "port/play/play.h"

extern DrawObjFull gPlayers[];
void draw_choice_cursor(void);
void play_bank_sound_default(s32 sound, s32 place);
extern Job gJobs[3][10];
void install_job(u8 slot, u8 kind, void (*fn)(Job *j), u8 player);
void Job_AskYesNoSetPlayerFlag(Job *j);

/* The two words of a yes/no question, where draw_choice_cursor puts its box: dots across and down. */
enum { YES_X = 0x188, NO_X = 0x1D0, WORDS_Y = 0x198, WORD_HEIGHT = 24, YES_WIDTH = 48, NO_WIDTH = 72, SOUND_MOVE = 0xB };

s32 script_holds_player(void) {
    return gPlayers[gGame.playerNo].unkBD0 != 0;
}

/* The question's job, or none. Its byte 0xC is the answer that is marked, 0 for Yes (Prompt_StepChoice). */
static u8 *question(void) {
    return gJobHooks[0].fn == (void (*)(Job *))draw_choice_cursor ? (u8 *)gJobHooks[0].j : NULL;
}

s32 question_is_up(void) {
    return question() != NULL;
}

s32 find_question(void) {
    if (question_is_up()) {
        point_menu(PLAY_QUESTION, MENU_READY, 0, 0, 0);
        point_question(1, *(s16 *)(question() + 0xC));
        point_place(0, YES_X - 4, WORDS_Y - 4, YES_WIDTH + 8, WORD_HEIGHT + 8, POINT_ROW, PAD_CIRCLE, 1);
        point_place(1, NO_X - 4, WORDS_Y - 4, NO_WIDTH + 8, WORD_HEIGHT + 8, POINT_ROW, PAD_CIRCLE, 1);
        return 1;
    }
    return 0;
}

void mark_question(s32 answer) {
    s16 *marked = (s16 *)(question() + 0xC);

    if (*marked != answer) {
        *marked = answer;
        play_bank_sound_default(SOUND_MOVE, 0);
    }
}

/* Going back answers No. The game's own cross only marks it. Everywhere else cross itself leaves. */
s32 back_from_question(void) {
    if (!question_is_up()) {
        return PAD_CROSS;
    }
    mark_question(1);
    return PAD_CIRCLE;
}

/* For the testers' lists: the game asks one of its yes/no questions here and now, whatever the room (Job_AskYesNoSetPlayerFlag). */
void port_ask_question(void) {
#ifdef VERSION_F2
    enum { MESSAGE_PLACE = 2 };
#else
    enum { MESSAGE_PLACE = 4 };
#endif
    enum { JOB = 9, KIND = 9, FLAG = 0x7F, MESSAGE = 1 };
    Job *job = &gJobs[gGame.playerNo][JOB];

    if (!play_runs()) {
        return;
    }
    memset(job, 0, sizeof *job);
    install_job(JOB, KIND, Job_AskYesNoSetPlayerFlag, gGame.playerNo);
    job->args[0] = FLAG;
    job->args[MESSAGE_PLACE] = MESSAGE;
}
