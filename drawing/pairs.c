#include "pairs.h"

#include <stdlib.h>
#include <string.h>

#include "growing.h"

typedef struct Entry {
    uint64_t key;
    uint32_t number;
} Entry;

uint64_t key_of(const void *parts, size_t size) {
    const uint8_t *bytes = parts;
    uint64_t key = 1;
    for (size_t i = 0; i < size; i += 4) {
        uint32_t four = 0;
        memcpy(&four, bytes + i, size - i < 4 ? size - i : 4);
        key = (key ^ four) * 0x9E3779B97F4A7C15ull;
        key ^= key >> 32;
    }
    return key;
}

static int by_key(const void *a, const void *b) {
    const Entry *x = a, *y = b;
    if (x->key != y->key)
        return x->key < y->key ? -1 : 1;
    return x->number < y->number ? -1 : x->number > y->number;
}

static void sort(Entry **entries, uint32_t *room, const uint64_t *keys, uint32_t count) {
    *entries = with_room(*entries, room, count, sizeof **entries);
    for (uint32_t i = 0; i < count; i++)
        (*entries)[i] = (Entry){keys[i], i};
    if (count)
        qsort(*entries, count, sizeof **entries, by_key);
}

static uint32_t equal_from(const Entry *entries, uint32_t from, uint32_t count) {
    uint32_t end = from;
    while (end < count && entries[end].key == entries[from].key)
        end++;
    return end - from;
}

void pair_up(const uint64_t *before, uint32_t before_count, const uint64_t *now, uint32_t now_count, int32_t *partners) {
    static Entry *old, *new;
    static uint32_t old_room, new_room;
    sort(&old, &old_room, before, before_count);
    sort(&new, &new_room, now, now_count);
    for (uint32_t i = 0, k = 0; i < now_count;) {
        while (k < before_count && old[k].key < new[i].key)
            k++;
        uint32_t here = equal_from(new, i, now_count);
        uint32_t there = k < before_count && old[k].key == new[i].key ? equal_from(old, k, before_count) : 0;
        for (uint32_t n = 0; n < here; n++)
            partners[new[i + n].number] = here == there ? (int32_t)old[k + n].number : -1;
        i += here;
    }
}
