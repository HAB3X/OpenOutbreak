// This program ends and another one, or itself anew, goes on in its place. Who started this one sees no end in between.
#pragma once

// `arguments` ends with NULL. It comes back only when the other program could not be started.
void become_program(const char *path, char **arguments);
