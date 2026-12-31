/* The words under a scene and what the characters say, as large as the player wants and on a dark ground. The game draws them one by one, each at its place. Here
   they are kept until all of a step are known. Then they are laid from the lowest one upwards: a line that has become too long for the picture goes on in a row
   below, and what stands above it moves up. */
#include "common.h"
#include "sprite2d.h"
#include "capcom/render_state.h"
#include "port/play/comfort.h"
#include "port/text/subtitles.h"

enum { MOST = 8, ROOM = 160, MOST_ROWS = 6, MARK = 4, PICTURE_WIDTH = 640, WIDEST = 584, PAD = 10, EDGE = 3, FULL = 0x80 };
#define DARK 0xA0

typedef struct {
    char text[ROOM], whole[ROOM];
    s16 y, size, alpha;
} Subtitle;

typedef struct {
    s32 from, to, width;            /* in bytes of the line; in dots */
} Row;

typedef struct {
    s32 left, top, right, bottom, alpha;
} Ground;

static Subtitle kept[MOST];
static s32 lines_kept;

void game_draw_tagged_text_runs(s32 x, s32 y, s32 size, u8 *text, u8 alpha);
void set_active_font_draw_order(s32 order);
s32 Sprite2D_DrawRectScreen(Rect2D *r);
void set_blend_mode(s32 a, s32 b);

s32 keep_subtitle(s32 y, s32 size, const char *text, const char *whole, u8 alpha) {
    static const s32 quarters[] = {4, 5, 6};
    s32 larger = comfort_now(COMFORT_SUBTITLE_SIZE), i;
    Subtitle *line = &kept[lines_kept];

    if ((larger == 0 && !comfort_now(COMFORT_SUBTITLE_GROUND)) || lines_kept == MOST || strlen(text) >= ROOM || strlen(whole) >= ROOM) {
        return 0;
    }
    strcpy(line->text, text);
    strcpy(line->whole, whole);
    line->y = y + size;                             /* where it ends below, which stays */
    line->size = size * quarters[larger] / 4;
    line->alpha = alpha;
    /* The lowest first */
    for (i = lines_kept++; i > 0 && kept[i - 1].y < kept[i].y; i--) {
        Subtitle other = kept[i];
        kept[i] = kept[i - 1];
        kept[i - 1] = other;
    }
    return 1;
}

/* "<c3>", a colour, or "<p1>", in the middle */
static s32 is_mark(const char *at) { return at[0] == '<' && at[1] != 0 && at[2] != 0 && at[3] == '>'; }

static s32 bytes_of_letter(const char *at) {
    u8 first = at[0];

    return at[1] != 0 && ((first >= 0x81 && first <= 0x9F) || first >= 0xE0) ? 2 : 1;
}

/* Cuts a line into rows that fit the picture: at a space, or between two Japanese letters. */
static s32 cut(const char *line, s32 size, Row *rows) {
    s32 at = 0, from = 0, width = 0, space = -1, width_there = 0, n = 0;

    while (line[at] != 0 && line[at] != '\r' && n < MOST_ROWS - 1) {
        s32 bytes = bytes_of_letter(&line[at]);

        if (is_mark(&line[at])) {
            at += MARK;
            continue;
        }
        if (line[at] == ' ') {
            space = at;
            width_there = width;
        }
        if (line[at] == '\n' || width + bytes * size / 2 > WIDEST) {
            s32 here = line[at] == '\n' || space < 0 || bytes == 2;

            rows[n].from = from;
            rows[n].to = here ? at : space;
            rows[n++].width = here ? width : width_there;
            at = from = here ? at + (line[at] == '\n') : space + 1;
            width = 0;
            space = -1;
            continue;
        }
        width += bytes * size / 2;
        at += bytes;
    }
    rows[n].from = from;
    rows[n].to = at;
    rows[n++].width = width;
    return n;
}

/* As much of a row as is said by now. It begins with the colour that counts there; its place is ours, so marks for the middle go. */
static void draw_row(const Subtitle *line, const Row *row, s32 y) {
    char part[ROOM + MARK], *to = part;
    char colour = 0;
    s32 at;

    for (at = 0; at < row->to && line->text[at] != 0;) {
        if (is_mark(&line->text[at])) {
            if (line->text[at + 1] == 'c') {
                colour = line->text[at + 2];
                if (at >= row->from) {
                    to += sprintf(to, "<c%c>", colour);
                }
            }
            at += MARK;
            continue;
        }
        if (at >= row->from) {
            if (to == part && colour != 0) {
                to += sprintf(to, "<c%c>", colour);
            }
            *to++ = line->text[at];
        }
        at++;
    }
    *to = 0;
    game_draw_tagged_text_runs((PICTURE_WIDTH - row->width) / 2, y, line->size, (u8 *)part, line->alpha);
}

static void draw_ground(const Ground *ground) {
    Rect2D r;

    if (!comfort_now(COMFORT_SUBTITLE_GROUND) || ground->right <= ground->left) {
        return;
    }
    r.x0 = ground->left - PAD;
    r.y0 = ground->top - EDGE;
    r.x1 = ground->right + PAD;
    r.y1 = ground->bottom + EDGE;
    r.color = (u32)(DARK * ground->alpha / FULL) << 24;
    set_blend_mode(4, 5);
    flSetRenderState(RS_ZWRITE, 0);
    Sprite2D_DrawRectScreen(&r);
    flSetRenderState(RS_ZWRITE, 1);
}

/* Lines that touch share one dark ground. */
void draw_subtitles(void) {
    Ground ground = {PICTURE_WIDTH, 0, 0, 0, 0};
    s32 i, k;

    if (lines_kept == 0) {
        return;
    }
    set_active_font_draw_order(-2);
    for (i = 0; i < lines_kept; i++) {
        const Subtitle *line = &kept[i];
        Row rows[MOST_ROWS];
        s32 n = cut(line->whole, line->size, rows);
        s32 bottom = i > 0 && ground.top < line->y ? ground.top : line->y;
        s32 top = bottom - n * line->size;

        if (i > 0 && bottom < ground.top - 2 * EDGE) {
            draw_ground(&ground);
            ground.right = 0;
        }
        if (ground.right == 0) {
            ground.left = PICTURE_WIDTH;
            ground.bottom = bottom;
            ground.alpha = 0;
        }
        for (k = 0; k < n; k++) {
            s32 left = (PICTURE_WIDTH - rows[k].width) / 2;

            ground.left = left < ground.left ? left : ground.left;
            ground.right = left + rows[k].width > ground.right ? left + rows[k].width : ground.right;
            draw_row(line, &rows[k], top + k * line->size);
        }
        ground.top = top;
        ground.alpha = line->alpha > ground.alpha ? line->alpha : ground.alpha;
    }
    draw_ground(&ground);
    lines_kept = 0;
}
