// An encrypted line, by the system's own means (TLS 1.2 or later), with the other side's certificate checked. It is there for what must never go over a line in
// plain letters: a login. When it cannot be had, there is no line at all; nothing falls back to a plain one.
//
// The system vouches for a server, or the player does: many fan servers have a certificate that they made themselves. The player is shown the fingerprint of its key
// and can trust it. From then on only this key counts. Before that, nothing can be sent.
#pragma once

#include "certificate_key.h"
#include "lines.h"

// REFUSED: a line, but no safe one. UNKNOWN: safe, but nobody vouches for who is at the other end.
typedef enum { SECURE_OPENING, SECURE_OPEN, SECURE_ENDED, SECURE_REFUSED, SECURE_UNKNOWN, SECURE_BROKEN } SecureState;
typedef struct SecureLine SecureLine;

// `name` is whom the certificate has to be for; `trusted` is the key that the player trusts there, or NULL. NULL when it cannot even begin.
SecureLine *secure_open(Address to, const char *name, const KeyPrint *trusted);
SecureState secure_look(SecureLine *line);
KeyPrint secure_key(const SecureLine *line);                                    // when UNKNOWN: the key that it showed
bool secure_send(SecureLine *line, const void *bytes, int32_t size);            // all of it, or nothing
int32_t secure_receive(SecureLine *line, void *to, int32_t most);
void secure_close(SecureLine *line);
bool secure_is_possible(void);               // false when the system lacks what it takes

// For the tests: one more certificate that may vouch for a server, and only for one on this computer.
void secure_trust_here(const void *certificate, int32_t size);

// For the three files that do this, one for each system. Whether the player trusts this certificate's key; `shown` is written either way.
typedef struct Trust { bool given; KeyPrint key, shown; } Trust;
Trust trust_of(const KeyPrint *trusted);
SecureState trust_judge(Trust *trust, const uint8_t *certificate, int32_t size);        // OPEN, UNKNOWN, or REFUSED when it cannot be read
