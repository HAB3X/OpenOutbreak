// What a system needs to be asked for, so that pictures come when they are due.
#pragma once

#include <stdint.h>

void keep_full_speed(void);             // not to save power at the cost of pictures that come late
int64_t thread_work(void);              // nanoseconds this thread has worked, without waiting and without what other programs do
void wait_for(int64_t nanoseconds);
