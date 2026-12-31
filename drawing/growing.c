#include "growing.h"

#include <stdlib.h>

#include "../platform/port.h"

void *with_room(void *list, uint32_t *room, uint32_t needed, size_t size) {
    if (needed <= *room)
        return list;
    while (*room < needed)
        *room = *room ? *room * 2 : 256;
    list = realloc(list, *room * size);
    if (!list)
        stop_program("no memory for a list of %u pieces of a picture", needed);
    return list;
}
