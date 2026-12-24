// The one check the small test programs share: a failed condition is printed with its line and counted. Header only.
#pragma once

#include <cstdio>

static int g_failures = 0;
#define CHECK(condition)                                                          \
    do                                                                            \
    {                                                                             \
        if (!(condition))                                                         \
        {                                                                         \
            std::fprintf(stderr, "FAILED line %d: %s\n", __LINE__, #condition);   \
            g_failures++;                                                         \
        }                                                                         \
    } while (0)

// The program's last line and its exit code
static int Finish(const char* name)
{
    std::printf("%s: %s\n", name, g_failures == 0 ? "passed" : "FAILED");
    return g_failures == 0 ? 0 : 1;
}
