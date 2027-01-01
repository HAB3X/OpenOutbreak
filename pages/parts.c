#include "parts.h"

#include "../platform/port.h"
#include "../port/menus/pointer.h"
#include "pages.h"

static const uint32_t INSIDE_COLOUR = 0x040818;
static const float INSIDE_SOLID = 0.25f;             // as the disc's windows
static const char SELECT[] = "select.tex", TITLE[] = "demo_com.tex";
enum { SIGNS = 5, BOXES = 1, PLATE = 2, SHINE = 16, SMALL_SIGNS = 6 };     // which picture of the file

// ---- The window -----------------------------------------------------------------------------------------------------------------------------------------------

// Its corners stay as they are; what is between them is drawn out.
static void draw_nine(Box w, const DiscPiece *corners, const DiscPiece *flat, const DiscPiece *upright, float solid) {
    enum { CORNER = 32 };
    float right = w.x + w.width - CORNER, bottom = w.y + w.height - CORNER, inside = w.width - 2 * CORNER, high = w.height - 2 * CORNER;
    draw_piece(&corners[0], (Box){w.x, w.y, CORNER, CORNER}, WHITE, solid, TURNED_NOT);
    draw_piece(&corners[1], (Box){right, w.y, CORNER, CORNER}, WHITE, solid, TURNED_NOT);
    draw_piece(&corners[2], (Box){w.x, bottom, CORNER, CORNER}, WHITE, solid, TURNED_NOT);
    draw_piece(&corners[3], (Box){right, bottom, CORNER, CORNER}, WHITE, solid, TURNED_NOT);
    draw_piece(flat, (Box){w.x + CORNER, w.y, inside, CORNER}, WHITE, solid, TURNED_NOT);
    draw_piece(flat, (Box){w.x + CORNER, bottom, inside, CORNER}, WHITE, solid, TURNED_DOWN);
    // The lines of the sides are a pattern, so they are repeated and not drawn out.
    for (float done = 0; done < high; done += (float)upright[0].height) {
        float part = high - done < (float)upright[0].height ? high - done : (float)upright[0].height;
        for (int side = 0; side < 2; side++) {
            DiscPiece piece = upright[side];
            piece.height = (int16_t)part;
            draw_piece(&piece, (Box){side ? right : w.x, w.y + CORNER + done, CORNER, part}, WHITE, solid, TURNED_NOT);
        }
    }
}

void part_window(Box w) {
    static const DiscPiece inside[] = {{SELECT, SIGNS, 64, 192, 32, 32}, {SELECT, SIGNS, 96, 192, 32, 32}, {SELECT, SIGNS, 64, 256, 32, 32}, {SELECT, SIGNS, 96, 256, 32, 32}},
                       middle = {SELECT, SIGNS, 88, 192, 16, 32}, sides[] = {{SELECT, SIGNS, 64, 224, 32, 32}, {SELECT, SIGNS, 96, 224, 32, 32}},
                       whole = {SELECT, SIGNS, 88, 224, 16, 16};
    static const DiscPiece line[] = {{SELECT, SIGNS, 0, 192, 32, 32}, {SELECT, SIGNS, 32, 192, 32, 32}, {SELECT, SIGNS, 0, 256, 32, 32}, {SELECT, SIGNS, 32, 256, 32, 32}},
                       top = {SELECT, SIGNS, 24, 192, 16, 32}, upright[] = {{SELECT, SIGNS, 0, 224, 32, 32}, {SELECT, SIGNS, 32, 224, 32, 32}};
    draw_nine(w, inside, &middle, sides, 1);
    draw_piece(&whole, (Box){w.x + 32, w.y + 32, w.width - 64, w.height - 64}, WHITE, 1, TURNED_NOT);
    draw_nine(w, line, &top, upright, 1);
}

void part_heading(const char *words, float x, float y, float width) {
    enum { END = 72, HIGH = 32 };
    static const DiscPiece end = {SELECT, SIGNS, 128, 192, END, HIGH}, middle = {SELECT, SIGNS, 200, 192, 16, HIGH};
    float left = x - width / 2;
    draw_piece(&end, (Box){left - END / 2.0f, y - HIGH / 2.0f, END, HIGH}, WHITE, 1, TURNED_NOT);
    draw_piece(&middle, (Box){left + END / 2.0f, y - HIGH / 2.0f, width - END, HIGH}, WHITE, 1, TURNED_NOT);
    draw_piece(&end, (Box){left + width - END / 2.0f, y - HIGH / 2.0f, END, HIGH}, WHITE, 1, TURNED_ACROSS);
    draw_words(words, x, y, WORDS_CENTRE, &HEADING_WORDS, LIGHT, 1);
}

// ---- Boxes -----------------------------------------------------------------------------------------------------------------------------------------------------

// A box 256 dots wide whose ends stay as they are. The picture has 2 clear dots above and below.
static void draw_long(DiscPiece piece, Box w, uint32_t colour, float solid) {
    enum { END = 16, WIDE = 256 };
    DiscPiece part = piece;
    part.width = END;
    draw_piece(&part, (Box){w.x, w.y, END, w.height}, colour, solid, TURNED_NOT);
    part.left = piece.left + WIDE - END;
    draw_piece(&part, (Box){w.x + w.width - END, w.y, END, w.height}, colour, solid, TURNED_NOT);
    part.left = piece.left + END;
    part.width = WIDE - 2 * END;
    draw_piece(&part, (Box){w.x + END, w.y, w.width - 2 * END, w.height}, colour, solid, TURNED_NOT);
}

static Box around(Box w, float dots) { return (Box){w.x - dots, w.y - dots, w.width + 2 * dots, w.height + 2 * dots}; }

void part_box(Box w, float solid) {
    draw_box((Box){w.x + 3, w.y + 3, w.width - 6, w.height - 6}, INSIDE_COLOUR, solid * INSIDE_SOLID);
    draw_long((DiscPiece){SELECT, BOXES, 0, 192, 256, 32}, around(w, 2), WHITE, solid);
}

// The upper and the lower half of the box stay as they are, and the lines of its sides are repeated between them.
void part_frame(Box w, bool lit, float solid) {
    enum { HALF = 16, SIDES = 8 };
    if (w.height <= 2 * HALF - 4) {              // as low as the disc's own box, or lower
        draw_long((DiscPiece){SELECT, BOXES, 0, lit ? 224 : 192, 256, 32}, around(w, 2), WHITE, solid);
        return;
    }
    w = around(w, 2);
    int16_t top = lit ? 224 : 192;
    draw_long((DiscPiece){SELECT, BOXES, 0, top, 256, HALF}, (Box){w.x, w.y, w.width, HALF}, WHITE, solid);
    for (float done = HALF; done < w.height - HALF; done += SIDES) {
        float part = w.height - HALF - done < SIDES ? w.height - HALF - done : SIDES;
        draw_long((DiscPiece){SELECT, BOXES, 0, (int16_t)(top + HALF - SIDES / 2), 256, (int16_t)part}, (Box){w.x, w.y + done, w.width, part}, WHITE, solid);
    }
    draw_long((DiscPiece){SELECT, BOXES, 0, (int16_t)(top + HALF), 256, HALF}, (Box){w.x, w.y + w.height - HALF, w.width, HALF}, WHITE, solid);
}
void part_plate(Box w, uint32_t colour, float solid) { draw_long((DiscPiece){SELECT, PLATE, 0, 192, 256, 32}, around(w, 2), colour, solid); }

// It runs across once a second, as on the disc: the picture's 32 dots are drawn out over the whole box and move one a step.
void part_shine(Box w, float solid) {
    enum { WIDE = 32, ORANGE = 0x804000 };
    float gone = (float)(game_step() % WIDE), part = gone / WIDE;
    DiscPiece first = {SELECT, SHINE, (int16_t)(WIDE - gone), 0, (int16_t)gone, 32}, rest = {SELECT, SHINE, 0, 0, (int16_t)(WIDE - gone), 32};
    if (gone > 0)
        draw_piece(&first, (Box){w.x, w.y, w.width * part, w.height}, ORANGE, solid, ADDS_LIGHT);
    draw_piece(&rest, (Box){w.x + w.width * part, w.y, w.width * (1 - part), w.height}, ORANGE, solid, ADDS_LIGHT);
}

void part_lit_box(Box w, float solid) {
    part_shine((Box){w.x + 5, w.y + 3, w.width - 10, w.height - 6}, solid);
    draw_long((DiscPiece){SELECT, BOXES, 0, 224, 256, 32}, around(w, 2), WHITE, solid);
}

void part_pointed(Box w, float shine) {
    draw_box((Box){w.x + 3, w.y + 3, w.width - 6, w.height - 6}, 0x3858C0, 0.45f * shine);
    part_shine((Box){w.x + 5, w.y + 3, w.width - 10, w.height - 6}, 0.45f * shine);
    draw_long((DiscPiece){SELECT, BOXES, 0, 224, 256, 32}, around(w, 2), WHITE, 0.7f * shine);
}

void part_row(Box w, bool lit) {
    draw_box((Box){w.x + 3, w.y + 3, w.width - 6, w.height - 6}, 0x040818, 0.88f);
    if (lit)
        part_shine((Box){w.x + 5, w.y + 3, w.width - 10, w.height - 6}, 1);
    part_frame(w, lit, 1);
}

// ---- Plates across the top ---------------------------------------------------------------------------------------------------------------------------------------

Box part_tab_box(const char *const *names, int count, int tab) {
    enum { MIDDLE_X = 320, APART = 8, SIDES = 34 };
    float whole = -APART, before = 0, width = 0;
    for (int i = 0; i < count; i++) {
        float own = words_width(names[i], &HEADING_WORDS) + SIDES;
        if (i == tab) {
            before = whole + APART;
            width = own;
        }
        whole += own + APART;
    }
    return (Box){MIDDLE_X - whole / 2 + before, TABS_Y, width, TABS_HEIGHT};
}

void part_tabs(const char *const *names, int count, int lit) {
    for (int i = 0; i < count; i++) {
        Box box = part_tab_box(names, count, i);
        float shine = i != lit ? page_shine(box) : 0;
        part_row(box, i == lit);
        if (shine > 0)
            part_pointed(box, shine);
        draw_words(names[i], box.x + box.width / 2, box.y + box.height / 2, WORDS_CENTRE, &HEADING_WORDS, i == lit || shine > 0 ? LIGHT : DIM, 1);
    }
}

void part_tabs_places(const char *const *names, int count, int lit) {
    for (int i = 0; i < count; i++) {
        Box box = part_tab_box(names, count, i);
        if (i != lit)
            page_place(0, box.x, box.y, box.width, box.height, POINT_BUTTON, i < lit ? PAD_L1 : PAD_R1, i < lit ? lit - i : i - lit);
    }
}

void part_arrow(ArrowWay way, float x, float y, float solid) {
    DiscPiece piece = {TITLE, SMALL_SIGNS, way == ARROW_LEFT ? 16 : 32, 496, 16, 16};
    draw_piece(&piece, (Box){x - ARROW / 2.0f, y - ARROW / 2.0f, ARROW, ARROW}, WHITE, solid, TURNED_NOT);
}

void part_arrow_at(ArrowWay way, float x, float y, float shine) {
    enum { LARGER = 6 };
    if (shine <= 0) {
        part_arrow(way, x, y, 1);
        return;
    }
    DiscPiece piece = {TITLE, SMALL_SIGNS, way == ARROW_LEFT ? 16 : 32, 496, 16, 16};
    float size = ARROW + LARGER * shine;
    Box where = {x - size / 2, y - size / 2, size, size};
    draw_piece(&piece, where, WHITE, 1, TURNED_NOT);
    draw_piece(&piece, where, WHITE, 0.6f * shine, ADDS_LIGHT);
}

void part_slider(Box w, float share, bool has_middle, float solid) {
    static const DiscPiece line = {TITLE, SMALL_SIGNS, 0, 480, 128, 16}, mark = {TITLE, SMALL_SIGNS, 132, 472, 12, 24};
    enum { MARK_WIDTH = 9, MARK_HEIGHT = 18 };
    if (has_middle) {
        draw_piece(&line, w, WHITE, solid, TURNED_NOT);
    } else {
        DiscPiece half = line;
        half.width = 60;                         // up to the mark in the middle
        draw_piece(&half, (Box){w.x, w.y, w.width / 2, w.height}, WHITE, solid, TURNED_NOT);
        draw_piece(&half, (Box){w.x + w.width / 2, w.y, w.width / 2, w.height}, WHITE, solid, TURNED_ACROSS);
    }
    draw_piece(&mark, (Box){w.x + w.width * share - MARK_WIDTH / 2.0f, w.y + w.height / 2 - MARK_HEIGHT + 3, MARK_WIDTH, MARK_HEIGHT}, WHITE, solid, TURNED_NOT);
}

// ---- The keys --------------------------------------------------------------------------------------------------------------------------------------------------

static struct { Box box; int32_t button; } drawn_keys[8];
static int drawn_count;

void part_keys_places(void) {
    for (int i = 0; i < drawn_count; i++)
        if (drawn_keys[i].button)
            page_place(0, drawn_keys[i].box.x, drawn_keys[i].box.y, drawn_keys[i].box.width, drawn_keys[i].box.height, POINT_BUTTON, drawn_keys[i].button, 1);
}

float part_keys_width(const char *hint) { return words_width(hint, &KEY_WORDS); }

void part_keys(const KeyHint *hints, int count, float x, float y, float width) {
    enum { MOST_BETWEEN = 34, LEAST_BETWEEN = 14 };
    WordsLook look = KEY_WORDS;
    float whole, between;
    // As the rows of the disc: when the player's keys have long names, all take short ones, then small letters.
    for (int step = 0;; step++) {
        look.style.short_names = step > 0;
        look.style.small_prompts = step > 1;
        whole = 0;
        for (int i = 0; i < count; i++)
            whole += words_width(hints[i].text, &look);
        between = count > 1 ? (width - whole) / (float)(count - 1) : 0;
        if (count == 1 || between >= LEAST_BETWEEN || step == 2)
            break;
    }
    between = between > MOST_BETWEEN ? MOST_BETWEEN : between;
    float at = x - (whole + between * (float)(count - 1)) / 2;
    for (int i = 0; i < count; i++) {
        float wide = words_width(hints[i].text, &look);
        Box box = {at - 4, y - 14, wide + 8, 28};
        float shine = hints[i].button ? page_shine(box) : 0;
        if (shine > 0)
            part_pointed((Box){box.x - 4, box.y + 2, box.width + 8, box.height - 4}, shine);
        draw_words(hints[i].text, at, y, WORDS_LEFT, &look, shine > 0 ? LIGHT : PALE, 1);
        if (i < (int)COUNT(drawn_keys)) {
            drawn_keys[i].box = box;
            drawn_keys[i].button = hints[i].button;
            drawn_count = i + 1;
        }
        at += wide + between;
    }
}
