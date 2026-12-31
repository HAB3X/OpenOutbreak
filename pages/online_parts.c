#include "online_parts.h"

#include "../drawing/renderer.h"
#include "../network/the_game.h"
#include "../platform/port.h"

static const char SELECT[] = "select.tex";
// The discs have them in another order. File 2's are named by the numbers that port/pictures.tsv gives its own.
static int16_t picture_of(int32_t scenario) {
    static const int8_t numbers[][MOST_SCENARIOS] = {{2, 4, 0, 3, 1}, {2, 4, 3, 0, 1, 28, 29, 30, 31, 32, 33}};
    return numbers[the_game() - FILE_1][scenario];
}
enum { FIRST_PORTRAIT = 7 };

void scenario_card(int32_t scenario, Box where, uint32_t colour, float solid) {
    DiscPiece card = {SELECT, picture_of(scenario), 0, 0, 256, 192};
    draw_piece(&card, where, colour, solid, TURNED_NOT);
}

void server_card(bool online, Box w) {
    enum { FIRST_NOISE = 17, NOISES = 8, STEPS_EACH = 3, FRAME = 4 };
    static const DiscPiece ground = {"demo_com.tex", 3, 0, 0, 512, 350}, title = {"demo_com.tex", 3, 0, 352, 480, 152};
    if (!online) {
        DiscPiece noise = {SELECT, (int16_t)(FIRST_NOISE + game_step() / STEPS_EACH % NOISES), 14, 14, 228, 164};
        draw_piece(&noise, (Box){w.x + FRAME, w.y + FRAME, w.width - 2 * FRAME, w.height - 2 * FRAME}, WHITE, 1, TURNED_NOT);
        part_frame(w, false, 1);
        return;
    }
    Box inside = {w.x + FRAME, w.y + FRAME, w.width - 2 * FRAME, w.height - 2 * FRAME};
    draw_box(inside, 0x000008, 1);
    draw_piece(&ground, inside, WHITE, 1, TURNED_NOT);
    float wide = w.width - 32, high = wide * 152 / 480;
    draw_piece(&title, (Box){w.x + 16, w.y + (w.height - high) / 2, wide, high}, WHITE, 1, TURNED_NOT);
    part_frame(w, false, 1);
}

void scenario_view(int32_t scenario, Box w, uint32_t colour, float solid) {
    enum { LEFT = 16, TOP = 12, WIDTH = 224, HEIGHT = 108 };            // above the words, inside the frame
    float across = WIDTH, down = WIDTH * w.height / w.width;
    if (down > HEIGHT) {
        down = HEIGHT;
        across = HEIGHT * w.width / w.height;
    }
    DiscPiece view = {SELECT, picture_of(scenario), (int16_t)(LEFT + (WIDTH - across) / 2), (int16_t)(TOP + (HEIGHT - down) / 2), (int16_t)across, (int16_t)down};
    draw_piece(&view, w, colour, solid, TURNED_NOT);
}

static void backdrop_view(int32_t what, Box whole, float solid) {
    // A fire has less green and blue taken from it, or its yellow turns olive in the dark
    static const DiscPiece title = {"demo_com.tex", 6, 0, 40, 512, 246};
    if (what == THE_TITLE)
        draw_piece(&title, whole, WHITE, solid, TURNED_NOT);
    else
        scenario_view(what, whole, what == HELLFIRE && the_game() == FILE_1 ? 0x5C4858 : 0x485070, solid);
}

void online_backdrop(int32_t scenario) {
    enum { FADES_FOR = 20, WIDE = 1046, HIGH = 448, LINES = 2 };         // 21 by 9
    static int32_t now = -1, before = -1;
    static uint32_t since;
    if (scenario != now && scenario != SAME_SCENARIO) {
        before = now;
        now = scenario;
        since = game_step();
    }
    renderer_page_is_wide();
    const Box whole = {320 - WIDE / 2, -28, WIDE, WIDE * 108 / 224};
    draw_box((Box){-640, 0, 1920, HIGH}, 0x000008, 1);
    float part = (float)(game_step() - since) / FADES_FOR;
    part = part > 1 ? 1 : part;
    if (before >= 0 && part < 1)
        backdrop_view(before, whole, 1);
    backdrop_view(now, whole, before < 0 ? 1 : part);
    for (int y = 0; y < HIGH; y += 2 * LINES)
        draw_box((Box){-640, (float)y, 1920, LINES}, 0x000010, 0.35f);
    draw_box((Box){-640, 0, 1920, 72}, 0x000008, 0.4f);
    draw_box((Box){-640, 392, 1920, 56}, 0x000008, 0.4f);
}

void survivor_portrait(int32_t survivor, Box where, uint32_t colour, float solid) {
    DiscPiece portrait = {SELECT, (int16_t)(FIRST_PORTRAIT + survivor), 0, 0, 256, 255};
    draw_piece(&portrait, where, colour, solid, TURNED_NOT);
}

void survivor_face(int32_t survivor, Box w, bool lit, float solid) {
    static const int16_t left[SURVIVORS] = {58, 88, 44, 72, 82, 41, 52, 62};         // where the head is in each portrait
    enum { FACE = 128, LINE = 2 };
    Box inside = {w.x + LINE, w.y + LINE, w.width - 2 * LINE, w.height - 2 * LINE};
    if (survivor == NOBODY) {
        draw_box(inside, 0x040818, solid * 0.6f);
        part_frame(w, false, solid * 0.5f);
        return;
    }
    draw_blend(inside, 0x283C80, solid, 0x101838, solid);
    DiscPiece face = {SELECT, (int16_t)(FIRST_PORTRAIT + survivor), left[survivor], 2, FACE, FACE};
    draw_piece(&face, inside, WHITE, solid, TURNED_NOT);
    part_frame(w, lit, solid);
}

void connection_bars(int32_t bars, float left, float bottom, float solid) {
    enum { WIDTH = 3, APART = 5, LOWEST = 5, HIGHER = 4 };
    for (int32_t i = 0; i < BARS; i++) {
        float height = (float)(LOWEST + i * HIGHER);
        draw_box((Box){left + (float)(i * APART), bottom - height, WIDTH, height}, i < bars ? 0xA8C0FF : 0x303858, solid);
    }
}

// The game has no lock, so it is put together from its boxes: a bow and a body.
void lock_sign(float x, float y, float solid) {
    draw_box((Box){x - 4, y - 7, 8, 2}, 0xF0D060, solid);
    draw_box((Box){x - 4, y - 6, 2, 6}, 0xF0D060, solid);
    draw_box((Box){x + 2, y - 6, 2, 6}, 0xF0D060, solid);
    draw_box((Box){x - 6, y - 1, 12, 9}, 0xF0D060, solid);
}
