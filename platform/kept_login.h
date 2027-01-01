// A player's login at a server, so that it is typed once. It is in the computer's own store for passwords, never in a file of ours: the Mac's keychain, Windows'
// Credential Manager, or the keyring of a Linux desktop. Where there is none, nothing is kept.
#pragma once

#include <stdbool.h>

enum { KEPT_ROOM = 64 };                     // of an ID and of a password, with the end

bool login_is_kept(const char *server);
bool login_keep(const char *server, const char *id, const char *password);
bool login_read(const char *server, char id[KEPT_ROOM], char password[KEPT_ROOM]);
void login_forget(const char *server);
