#include "fps_counter.h"

#include <math.h>
#include <stdio.h>

#include "../drawing/picture_rate.h"
#include "../platform/blocks.h"
#include "../platform/comfort.h"
#include "../platform/port.h"
#include "pages.h"
#include "parts.h"

enum { WIDTH = 72, GRAPH_WIDTH = 128, LINE_HIGH = 20, GRAPH_HIGH = 32, INSIDE = 6 };       // as large as at 100 percent

// One column for each picture, its height the time it took. The line is a sixtieth of a second.
static void draw_graph(Box where) {
    enum { MOST = 58 };
    static const float HIGHEST = 50, SIXTIETH = 1000 / 60.0f;       // thousandths of a second
    float times[MOST], column = where.width / MOST;
    int32_t count = picture_rate_times(times, MOST);
    for (int32_t i = 0; i < count; i++) {
        float high = fminf(times[i] / HIGHEST, 1) * where.height;
        draw_box((Box){where.x + (float)(MOST - count + i) * column, where.y + where.height - high, column, high}, times[i] > 2.2f * SIXTIETH ? 0xE05040 : GREEN, 0.8f);
    }
    draw_box((Box){where.x, where.y + where.height * (1 - SIXTIETH / HIGHEST), where.width, 0.75f}, PALE, 0.6f);
}

void fps_counter_draw(void) {
    int32_t kind = comfort_now(COMFORT_FPS);
    if (!kind)
        return;
    char text[16];
    bool graph = kind == FPS_GRAPH && (!pages_are_up() || page_on_top() == PAGE_OPTIONS || page_on_top() == PAGE_ARRANGE);         // other pages have tabs up there
    block_is_drawn(BLOCK_FPS, graph ? GRAPH_WIDTH : WIDTH, LINE_HIGH + (graph ? GRAPH_HIGH : 0));
    Box b = block_box(BLOCK_FPS);
    float scale = (float)block_size(BLOCK_FPS) / 100;
    WordsLook look = PLAIN_WORDS;
    look.size *= scale * 0.85f;
    draw_box(b, 0x080E20, 0.55f);
    snprintf(text, sizeof text, "%d FPS", (int)picture_rate());
    draw_words(text, b.x + b.width - INSIDE * scale, b.y + LINE_HIGH * scale / 2, WORDS_RIGHT, &look, WHITE, 1);
    if (graph)
        draw_graph((Box){b.x + INSIDE * scale, b.y + LINE_HIGH * scale, b.width - 2 * INSIDE * scale, (GRAPH_HIGH - INSIDE) * scale});
}
