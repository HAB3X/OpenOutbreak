// The smaller copies of a texture that a graphics card reads when it is far away, and whether it has holes.
#pragma once

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// How many pictures there are down to one of 1 by 1, the first one counted.
int32_t copies_of(int32_t width, int32_t height);
// The texture and its copies one after the other, four bytes a dot; to be freed; null when there is no memory. A dot counts as much as it can be seen, and clear dots beside others take
// their colour: what a picture has in its clear parts, mostly black, would come out as a rim around every leaf.
uint8_t *with_smaller_copies(const uint8_t *colours, int32_t width, int32_t height, int32_t copies);
// Whether a part of it is clear and a part solid: a fence, leaves, hair.
bool has_holes(const uint8_t *colours, int32_t width, int32_t height);

#ifdef __cplusplus
}
#endif
