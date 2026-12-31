#include "strangers.h"

#include "sockets.h"

static bool counts(const Strangers *all, int32_t i) { return all->list[i].wrong && !network_is_past(all->list[i].last, OUT_FOR); }

bool stranger_is_out(const Strangers *all, uint32_t host) {
    for (int32_t i = 0; i < MOST_STRANGERS; i++)
        if (all->list[i].host == host && counts(all, i))
            return all->list[i].wrong >= MOST_WRONG;
    return false;
}

void stranger_was_wrong(Strangers *all, uint32_t host) {
    int32_t place = 0;                       // his own, else a free one, else the one that was quiet the longest
    for (int32_t i = 0; i < MOST_STRANGERS; i++) {
        if (all->list[i].host == host && counts(all, i)) {
            place = i;
            break;
        }
        if (counts(all, place) && (!counts(all, i) || all->list[i].last < all->list[place].last))
            place = i;
    }
    if (all->list[place].host != host || !counts(all, place))
        all->list[place].wrong = 0;
    all->list[place].host = host;
    all->list[place].wrong++;
    all->list[place].last = network_milliseconds();
}
