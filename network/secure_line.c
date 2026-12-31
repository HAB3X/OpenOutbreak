#include "secure_line.h"

#include <string.h>

Trust trust_of(const KeyPrint *trusted) { return trusted ? (Trust){.given = true, .key = *trusted} : (Trust){0}; }

SecureState trust_judge(Trust *trust, const uint8_t *certificate, int32_t size) {
    if (!certificate_key(certificate, size, &trust->shown))
        return SECURE_REFUSED;
    return trust->given && memcmp(&trust->key, &trust->shown, sizeof trust->key) == 0 ? SECURE_OPEN : SECURE_UNKNOWN;
}
