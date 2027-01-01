// A Japanese server's login: a web page takes the player's ID and password and gives a number for the visit; a second one tells where the lobby is.
#pragma once

#include "certificate_key.h"
#include "lobby.h"

typedef enum { PORTAL_NONE, PORTAL_ASKING, PORTAL_DONE, PORTAL_NO } PortalState;

// The name by which the consoles look up the login page. It is the only name of a server in the programs of File 1 and of File 2; the lobby and the match are
// told by the login page and by the lobby, as numbers.
extern const char LOGIN_NAME[];

// Only over an encrypted line, with the server's certificate checked, or its key trusted by the player (secure_line.h); there is no other way in here. The password
// is forgotten as soon as it is sent.
void portal_open(Address at, const char *id, const char *password, const KeyPrint *trusted);
void portal_close(void);
void portal_step(void);
PortalState portal_state(void);
bool portal_wrong_password(void);            // that is why NO
bool portal_unknown_key(KeyPrint *key);      // that is why NO: nobody vouches for the server, and the player does not trust this key. Nothing was sent
bool portal_not_secure(void);                // that is why NO: no safe line could be had. When neither, the connection
Address portal_lobby(void);                  // when DONE
const char *portal_session(void);            // the eight digits
const char *portal_story(void);              // when NO: where it stopped, for the log. Nothing of the player's is in it
