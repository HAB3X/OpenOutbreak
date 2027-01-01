/* The collection and the character log write words beside pictures of buttons, at places that leave room for one letter. The names of keys are longer. In English the
   signs and the words fit these places; the Japanese words are wider, so they move over here, and leave out the colon that stood between.
   english/file1/pictures.toml has the places of the signs. In original mode nothing moves. */
#include "common.h"
#include "port/text/drawn_text.h"
#include "port/text/lines.h"

extern char *gCollectionStrings[];
void create_text_message_unless_suppressed(s32 slot, s32 x, s32 y, s32 time, s32 size, const char *text);

typedef struct MovedWord {
    s32 word;           /* its number among the words of the collection */
    s32 x;
    s32 left_out;       /* bytes of the colon and the spaces in front */
} MovedWord;

static const MovedWord sMoved[] = {
    {7, 196, 3}, {11, 196, 4}, {8, 332, 2}, {12, 332, 2}, {9, 210, 0}, {18, 174, 0},      /* the windows of the movies and the sounds */
    {15, 160, 0}, {16, 356, 0}, {17, 468, 0},                   /* the bottom row */
};

void write_collection_words(s32 slot, s32 x, s32 y, s32 time, s32 size, const char *text) {
    u32 i;

    for (i = 0; i < sizeof sMoved / sizeof sMoved[0] && prompts_are_ours() && !english_shows(); i++) {
        if (text == gCollectionStrings[sMoved[i].word]) {
            x = sMoved[i].x;
            text += sMoved[i].left_out;
            break;
        }
    }
    create_text_message_unless_suppressed(slot, x, y, time, size, text);
}

/* The character log's bottom row: the words behind the two keys that turn the page. */
s32 records_word_x(s32 word, s32 x) {
    enum { TURN_THE_PAGE = 4, LEFT_BY = 30 };

    if (word != TURN_THE_PAGE || !prompts_are_ours() || english_shows()) {
        return x;
    }
    next_line_is_moved(-LEFT_BY);
    return x - LEFT_BY;
}

/* The pictures of COLLECTION are in the archive that holds while no scenario is chosen. The Japanese disc trusts that none is,
   and with one left over the whole page is empty but for its words. The US and European discs say first that there is none, as here. */
extern u16 gOptionsScenario[];
void game_load_prize_pictures(void);

void load_prize_pictures(void) {
    enum { NONE = 0xFFFF };

    gOptionsScenario[0] = NONE;
    game_load_prize_pictures();
}
