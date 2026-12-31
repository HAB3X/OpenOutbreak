/* English takes longer to read than the Japanese that the times on screen were made for. So a line that somebody says stays a little longer:
   when the game fades it or takes it away, it is drawn here until there has been time to read it and its voice has ended. The game knows nothing
   of it: its list of lines, its times and its random numbers are what they are in Japanese. The line gives way at once to a newer one, and goes
   with the scene, the room, a menu, the one who says it, and a voice that is cut short. Messages that wait for a button are not touched. */
#include "object.h"
#include "options.h"
#include "font_decls.h"
#include "game.h"
#include "port/text/lines.h"
#include "port/play/play.h"
#include "port/text/lingering.h"
#include "port/text/subtitles.h"
#include "speech_update_f1_decls.h"

enum {
    LETTERS_A_SECOND = 17,              /* how fast a player reads; half a second more to notice the line */
    STEPS_A_SECOND = 30,
    MOST_STEPS_MORE = 4 * STEPS_A_SECOND,       /* past the game's own time */
    FULL = 0x80, SPEECH_FADE = 0x10, CAPTION_FADE = 4,  /* the game's own: Speech_Update, advance_queued_text_lifetimes */
    CAPTION_SIZE = 0x18, SHOWN = 2, LAST_STEPS = 0x1F,          /* of a line in the game's list */
    VOICES = 2, DOING = 0, LOUDNESS = 1,                        /* the stream of the voices, and what query_stream_channel can tell of it */
    STOPPED = 0, ENDED = 5,
    ROOM = 160, MOST = 6
};

typedef struct {
    char text[ROOM];                    /* as it was drawn last */
    const u8 *id;                       /* the disc's line */
    s32 letters;
    DrawObjFull *speaker;               /* of a speech; a caption has none */
    s32 voice;                          /* which of all the voices so far is its own (last_voice.count); 0: none, or it has ended */
    s16 x;
    s16 y;
    s16 size;
    s16 steps;                          /* since it came */
    s16 enough;                         /* steps to read it */
    s16 more;                           /* steps past the game's own end */
    s16 alpha;
    s8 used;
    s8 drawn;                           /* by the game, in this step */
    s8 cut;                             /* its voice was cut short: it goes, even if the game still draws it */
} Lingering;

extern DrawObjFull gPlayers[];
extern s8 D_0048BF88[];                 /* a scene plays */

static Lingering lines[MOST];
static s32 room;
/* All voices share one stream, so a new one ends the last. */
static struct { DrawObjFull *speaker; s32 number; s32 count; } last_voice;
s32 query_stream_channel(s32 stream, s32 what);
static s32 game_draws;                  /* the game's list of lines is being drawn */

s32 game_request_actor_voice_stream(DrawObjFull *speaker, s32 unused, s32 number);
void game_draw_queued_messages(void);
void game_draw_tagged_text_runs(s32 x, s32 y, s32 size, u8 *text, u8 alpha);
void game_clear_message_queue(void);
void game_clear_timed_messages(void);
void game_start_message_queue(void);
void set_active_font_draw_order(s32 order);
char *strcpy(char *to, const char *from);
s32 strlen(const char *text);

/* Codes such as <c0> are no letters. */
s32 count_letters(const char *text) {
    s32 count = 0;

    for (; *text != 0; text++) {
        if (text[0] == '<' && text[1] != 0 && text[2] != 0 && text[3] == '>') {
            text += 3;
        } else {
            count++;
        }
    }
    return count;
}

static void forget_all(void) {
    s32 i;

    for (i = 0; i < MOST; i++) {
        lines[i].used = 0;
    }
}

/* A caption's lines are read one after another. */
static void share_reading_time(void) {
    s32 letters = 0;
    s32 i;

    for (i = 0; i < MOST; i++) {
        if (lines[i].used && lines[i].speaker == NULL) {
            letters += lines[i].letters;
        }
    }
    for (i = 0; i < MOST; i++) {
        if (lines[i].used && lines[i].speaker == NULL) {
            lines[i].enough = STEPS_A_SECOND / 2 + letters * STEPS_A_SECOND / LETTERS_A_SECOND;
        }
    }
}

static Lingering *find_line(s32 y, const u8 *id, DrawObjFull *speaker) {
    s32 i;

    for (i = 0; i < MOST; i++) {
        if (lines[i].used && lines[i].y == y && lines[i].speaker == speaker && lines[i].id == id) {
            return &lines[i];
        }
    }
    return NULL;
}

/* A new line: what it takes the place of goes. A new caption takes the place of all the old ones. */
static Lingering *new_line(s32 x, s32 y, s32 size, const u8 *id, s32 letters, DrawObjFull *speaker) {
    Lingering *line = NULL;
    s32 i;

    for (i = 0; i < MOST; i++) {
        s32 same_kind = (lines[i].speaker == NULL) == (speaker == NULL);
        if (lines[i].used && same_kind && (speaker == NULL ? lines[i].steps > 0 : lines[i].y == y)) {
            lines[i].used = 0;
        }
    }
    for (i = 0; i < MOST; i++) {
        if (!lines[i].used) {
            line = &lines[i];
        }
    }
    if (line == NULL) {
        return NULL;
    }
    line->id = id;
    line->letters = letters;
    line->voice = 0;
    line->cut = 0;
    line->speaker = speaker;
    line->x = x;
    line->y = y;
    line->size = size;
    line->steps = 0;
    line->more = 0;
    line->used = 1;
    line->enough = STEPS_A_SECOND / 2 + letters * STEPS_A_SECOND / LETTERS_A_SECOND;
    if (speaker == NULL) {
        share_reading_time();
    }
    return line;
}

s32 request_actor_voice_stream(DrawObjFull *speaker, s32 unused, s32 number) {
    s32 result = game_request_actor_voice_stream(speaker, unused, number);

    if (result == 0) {
        last_voice.speaker = speaker;
        last_voice.number = number;
        last_voice.count++;
    }
    return result;
}

/* A voice that ends lets its line go. When its speaker cries out or says something else, or the game stops all voices, nobody is to read what is
   no longer said: the line goes at once. When someone else needs the stream, the line keeps its time for reading. */
static void follow_voice(Lingering *line) {
    s32 doing;

    if (line->voice == 0) {
        return;
    }
    doing = query_stream_channel(VOICES, DOING);
    if (line->voice != last_voice.count) {
        line->cut = last_voice.speaker == line->speaker;
        line->voice = 0;
    } else if (doing == STOPPED) {
        line->cut = 1;
        line->voice = 0;
    } else if (doing == ENDED) {
        line->voice = 0;
    }
}

static s32 is_needed(const Lingering *line) {
    return !line->cut && (line->voice != 0 || line->steps < line->enough);
}

/* The game draws a line that somebody says: `text` is what shows of it by now, `letters` how many the whole of it has, `leaving` whether the
   game has begun to fade it. Answers how bright: a line that is still needed does not fade. */
static u8 lingering_line(s32 x, s32 y, s32 size, const char *text, const u8 *id, s32 letters, DrawObjFull *speaker, s32 leaving, u8 alpha) {
    Lingering *line;

    if (!game_draws || strlen(text) >= ROOM) {
        return alpha;
    }
    line = find_line(y, id, speaker);
    if (line == NULL || line->more > 0) {               /* new, or said once more */
        line = new_line(x, y, size, id, letters, speaker);
    }
    if (line == NULL) {
        return alpha;
    }
    if (line->cut) {
        alpha = line->alpha > SPEECH_FADE ? line->alpha - SPEECH_FADE : 0;
    } else if (leaving && is_needed(line)) {
        alpha = FULL;
    }
    strcpy(line->text, text);
    line->drawn = 1;
    line->alpha = alpha;
    return alpha;
}

u8 lingering_speech(s32 x, s32 y, s32 size, const char *text, const u8 *id, s32 letters, DrawObjFull *speaker, s32 leaving, s32 voice, u8 alpha) {
    Lingering *line;
    s32 is_new = find_line(y, id, speaker) == NULL;

    alpha = lingering_line(x, y, size, text, id, letters, speaker, leaving, alpha);
    line = find_line(y, id, speaker);
    /* A voice too far away to be heard is played without a sound: nobody waits for that. */
    if (is_new && line != NULL && last_voice.speaker == speaker && last_voice.number == voice && query_stream_channel(VOICES, LOUDNESS) > 0) {
        line->voice = last_voice.count;
    }
    return alpha;
}

/* The caption of a scene that the game keeps at `text`; null when it is another kind of line. */
static const TextLine *caption_at(const u8 *text) {
    const TextLine *line = gTextLines.line;
    s32 i;

    for (i = 0; i < 32; i++, line++) {
        if (line->text == text) {
            return line->x == 0 && line->size == CAPTION_SIZE && line->prio == 0 ? line : NULL;
        }
    }
    return NULL;
}

s32 is_caption(const u8 *text) { return game_draws && caption_at(text) != NULL; }

u8 lingering_caption(s32 x, s32 y, s32 size, const char *english, const u8 *text, u8 alpha) {
    const TextLine *caption = caption_at(text);

    if (caption == NULL) {
        return alpha;
    }
    return lingering_line(x, y, size, english, text, count_letters(english), NULL, caption->fade == SHOWN && caption->timer < LAST_STEPS, alpha);
}

static s32 is_covered(const Lingering *old) {
    TextLine *line = gTextLines.line;
    s32 i;

    for (i = 0; i < 32; i++, line++) {
        if (line->used != 0 && line->y < old->y + old->size && old->y < line->y + line->size) {
            return 1;
        }
    }
    return 0;
}

/* Whether the game would still let the one who said it speak. */
static s32 may_stay(const Lingering *line) {
    if (gGame.mapOpen != 0 || is_covered(line)) {
        return 0;
    }
    if (line->speaker == NULL) {
        return 1;
    }
    return D_0048BF88[0] == 0 && gGame.unkBD == 0 && !(gGame.unkB9 & 4) && line->speaker->active && line->speaker->hp > 0;
}

static void draw_what_stays(void) {
    s32 i;

    for (i = 0; i < MOST; i++) {
        Lingering *line = &lines[i];
        if (!line->used) {
            continue;
        }
        line->steps++;
        follow_voice(line);
        if (line->drawn) {
            line->drawn = 0;
            continue;
        }
        line->more++;
        if (!is_needed(line) || (line->voice == 0 && line->more >= MOST_STEPS_MORE - FULL / CAPTION_FADE)) {
            line->alpha -= line->speaker != NULL ? SPEECH_FADE : CAPTION_FADE;
        }
        if (line->alpha <= 0 || !may_stay(line)) {
            line->used = 0;
            continue;
        }
        if (keep_subtitle(line->y, line->size, line->text, line->text, line->alpha)) {
            continue;
        }
        set_active_font_draw_order(-2);
        game_draw_tagged_text_runs(line->x, line->y, line->size, (u8 *)line->text, line->alpha);
    }
}

static void draw_all_lines(void) {
    s32 now;

    game_draws = 1;
    game_draw_queued_messages();
    game_draws = 0;
    if (!english_shows() || gOptions.inGame == 0) {
        forget_all();
        return;
    }
    now = gPlayers[gGame.playerNo].room;
    if (now != room) {
        forget_all();
        room = now;
    }
    draw_what_stays();
}

void draw_queued_messages(void) {
    draw_all_lines();
    draw_subtitles();
    show_skip_count();
}

void clear_message_queue(void) {
    forget_all();
    game_clear_message_queue();
}

void clear_timed_messages(void) {
    forget_all();
    game_clear_timed_messages();
}

void start_message_queue(void) {
    forget_all();
    game_start_message_queue();
}
