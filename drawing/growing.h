// Lists that grow as they are filled.
#pragma once

#include <stddef.h>
#include <stdint.h>

// The list with room for `needed` pieces of `size` bytes; `room` is how many it has room for. It may have moved.
void *with_room(void *list, uint32_t *room, uint32_t needed, size_t size);
