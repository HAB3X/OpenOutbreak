// The fingerprint of a server's key: SHA-256 over the public key in its certificate, so it is the same on every system, and stays when a certificate is renewed.
#pragma once

#include <stdbool.h>
#include <stdint.h>

typedef struct KeyPrint { uint8_t bytes[32]; } KeyPrint;
bool certificate_key(const uint8_t *certificate, int32_t size, KeyPrint *print);       // false when that is no certificate
void sha256(const uint8_t *bytes, int32_t size, uint8_t to[32]);

enum { PRINT_LETTERS = 64 };
void key_print_write(const KeyPrint *print, char to[PRINT_LETTERS + 1]);
bool key_print_read(const char *letters, int32_t count, KeyPrint *print);
