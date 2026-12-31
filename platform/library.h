// Libraries that are looked for while the program runs.
#pragma once

// The first of these files that opens, or null. The list ends with null.
void *library_open(const char *const *files);
// A function in it, or null.
void *library_find(void *library, const char *name);
