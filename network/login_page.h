// What a server's login pages say, read as the console's own little browser reads them: where a page sends its reader, and which form takes the ID and the password.
#pragma once

#include <stdbool.h>
#include <stddef.h>

enum { PAGE_PATH = 200, FORM_ROOM = 900, COOKIES_ROOM = 600 };

// `now` is the path of the page itself, for addresses that begin there. An address leads only to a path on the same server: a name of a computer in it is not followed.
bool page_path(const char *now, const char *address, char to[PAGE_PATH]);
bool page_goes_on(const char *page, const char *now, char to[PAGE_PATH]);                   // it has no form, and sends its reader somewhere else
bool page_sent_away(const char *answer, const char *now, char to[PAGE_PATH]);               // the answer itself, by its status and its Location
void page_cookies(const char *answer, char jar[COOKIES_ROOM]);                              // what the server wants said with every question: "NAME=VALUE; NAME=VALUE"
bool page_asks_password(const char *page);
// Behind the login some servers only say who is signed in, with a button to go on with: what pressing it sends
bool page_press(const char *page, const char *now, char to[PAGE_PATH], char form[FORM_ROOM]);
bool page_login(const char *page, const char *now, const char *id, const char *password, char to[PAGE_PATH], char form[FORM_ROOM]);
bool page_add(char form[FORM_ROOM], const char *name, const char *value);                   // another field; false when there is no room for it
