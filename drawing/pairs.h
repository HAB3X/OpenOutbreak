// Finds the things of one step again among those of the step before.
#pragma once

#include <stddef.h>
#include <stdint.h>

// One number from all that tells a thing from others.
uint64_t key_of(const void *parts, size_t size);
// For each thing of `now`, which one of `before` it was, or -1. Things with equal keys are told apart by their order, but only while there are as
// many of them as before: with one more or fewer nobody could say which is which.
void pair_up(const uint64_t *before, uint32_t before_count, const uint64_t *now, uint32_t now_count, int32_t *partners);
