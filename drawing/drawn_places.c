#include "drawn_places.h"

#include <string.h>

#include "../platform/port.h"

enum { MOST = 4096, MOST_AT_A_PLACE = 32 };         // things drawn in one step; any more are left out
typedef struct Drawn { DrawnPlace on_disc, here; } Drawn;
static Drawn lists[2][MOST];
static int32_t counts[2];
static int now;                                     // the list of the step that is being drawn

static int32_t area(DrawnPlace p) { return p.right > p.left && p.bottom > p.top ? (p.right - p.left) * (p.bottom - p.top) : 0; }

static DrawnPlace common(DrawnPlace a, DrawnPlace b) {
    return (DrawnPlace){a.left > b.left ? a.left : b.left, a.top > b.top ? a.top : b.top,
                        a.right < b.right ? a.right : b.right, a.bottom < b.bottom ? a.bottom : b.bottom};
}

static DrawnPlace around(DrawnPlace a, DrawnPlace b) {
    return (DrawnPlace){a.left < b.left ? a.left : b.left, a.top < b.top ? a.top : b.top,
                        a.right > b.right ? a.right : b.right, a.bottom > b.bottom ? a.bottom : b.bottom};
}

void place_drawn(DrawnPlace on_disc, DrawnPlace here) {
    static bool said;
    if (counts[now] < MOST) {
        lists[now][counts[now]++] = (Drawn){on_disc, here};
    } else if (!said) {
        said = true;
        log_line("more than %d things are drawn in a step: the places of the others are not kept", MOST);
    }
}

enum { MOST_TEXTS = 64 };
static DrawnPlace texts[MOST_TEXTS];
static int32_t text_count;

int32_t texts_take(DrawnPlace *to, int32_t most) {
    int32_t count = text_count < most ? text_count : most;
    if (count)
        memcpy(to, texts, (size_t)count * sizeof *to);
    text_count = 0;
    return count;
}

void places_new_step(void) {
    now ^= 1;
    counts[now] = 0;
}

// Most of it lies in the place, and it is not much larger than that.
static bool lies_in(DrawnPlace thing, DrawnPlace place) { return area(thing) > 0 && 2 * area(common(thing, place)) > area(thing); }

// More than half of the smaller one is behind the other.
static bool covers(DrawnPlace a, DrawnPlace b) {
    int32_t smaller = area(a) < area(b) ? area(a) : area(b);
    return 2 * area(common(a, b)) > smaller;
}

bool place_find(DrawnPlace on_disc, DrawnPlace *here) {
    const Drawn *list = lists[now ^ 1], *found[MOST_AT_A_PLACE];
    int32_t count = 0;
    for (int32_t i = 0; i < counts[now ^ 1]; i++) {
        if (!lies_in(list[i].on_disc, on_disc))
            continue;
        int32_t kept = 0;
        for (int32_t k = 0; k < count; k++)
            if (!covers(list[i].on_disc, found[k]->on_disc))
                found[kept++] = found[k];
        count = kept;
        if (count < MOST_AT_A_PLACE)
            found[count++] = &list[i];
    }
    for (int32_t k = 0; k < count; k++)
        *here = k ? around(*here, found[k]->here) : found[k]->here;
    return count > 0;
}

// ---- What the game's side calls -------------------------------------------------------------------------------------------------------------

int32_t GAME_CALL g_drawn_place(int32_t x, int32_t y, int32_t width, int32_t height, uint32_t where) {
    DrawnPlace here;
    if (!place_find((DrawnPlace){(int16_t)x, (int16_t)y, (int16_t)(x + width), (int16_t)(y + height)}, &here))
        return 0;
    int16_t *to = game_pointer(where);
    to[0] = here.left;
    to[1] = here.top;
    to[2] = (int16_t)(here.right - here.left);
    to[3] = (int16_t)(here.bottom - here.top);
    return 1;
}

// Text that is put together from parts notes each of them. The whole takes their place: what was noted since `from`.
int32_t GAME_CALL g_text_begins(void) { return counts[now]; }

void GAME_CALL g_text_ends(int32_t from, uint32_t on_disc, uint32_t here) {
    DrawnPlace disc, whole = {0};
    memcpy(&disc, game_pointer(on_disc), sizeof disc);
    if (here) {
        memcpy(&whole, game_pointer(here), sizeof whole);
    } else {
        for (int32_t i = from; i < counts[now]; i++)
            whole = i > from ? around(whole, lists[now][i].here) : lists[now][i].here;
    }
    if (counts[now] > from)
        counts[now] = from;
    if (area(whole)) {
        place_drawn(disc, whole);
        if (text_count < MOST_TEXTS)
            texts[text_count++] = whole;
    }
}
