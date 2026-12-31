#ifdef _WIN32
#define _CRT_RAND_S
#endif
#include "chance.h"

#include <stdlib.h>
#ifdef __linux__
#include <sys/random.h>
#endif

uint32_t chance_number(void) {
    uint32_t number = 0;
#ifdef _WIN32
    unsigned made;
    if (rand_s(&made) != 0)
        abort();
    number = made;
#elif defined(__linux__)
    if (getrandom(&number, sizeof number, 0) != sizeof number)
        abort();
#else
    number = arc4random();
#endif
    return number;
}
