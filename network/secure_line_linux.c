// Linux's encryption: OpenSSL, which every Linux has. It is looked for when it is needed, so that the program also starts where it is missing. Its functions read
// and write memory here, and our own line carries the bytes: so nothing waits.
#ifdef __linux__
#include "secure_line.h"

#include <dlfcn.h>
#include <stdlib.h>
#include <string.h>

// OpenSSL's own names and numbers, of its versions 1.1 and 3 (its ssl.h, bio.h and x509.h)
enum { SET_LEAST_VERSION = 123, TLS_1_2 = 0x0303, SET_NAME = 55, HOST_NAME = 0, VERIFIED = 0, WANT_READ = 2, WANT_WRITE = 3, HAS_ENDED = 6, HOW_MUCH_WAITS = 10 };
typedef void *Thing;
static struct {
    Thing (*TLS_client_method)(void), (*SSL_CTX_new)(Thing), (*SSL_CTX_get_cert_store)(Thing), (*SSL_new)(Thing), (*SSL_get1_peer_certificate)(Thing), (*BIO_new)(Thing), (*BIO_s_mem)(void);
    Thing (*d2i_X509)(Thing *, const unsigned char **, long);
    long (*SSL_CTX_ctrl)(Thing, int, long, void *), (*SSL_ctrl)(Thing, int, long, void *), (*BIO_ctrl)(Thing, int, long, void *), (*SSL_get_verify_result)(Thing);
    int (*SSL_CTX_set_default_verify_paths)(Thing), (*SSL_set1_host)(Thing, const char *), (*SSL_do_handshake)(Thing), (*SSL_write)(Thing, const void *, int), (*SSL_read)(Thing, void *, int);
    int (*SSL_get_error)(Thing, int), (*BIO_read)(Thing, void *, int), (*BIO_write)(Thing, const void *, int), (*X509_STORE_add_cert)(Thing, Thing), (*i2d_X509)(Thing, unsigned char **);
    void (*SSL_set_bio)(Thing, Thing, Thing), (*SSL_set_connect_state)(Thing), (*SSL_free)(Thing), (*SSL_CTX_free)(Thing), (*X509_free)(Thing), (*ERR_clear_error)(void);
} ssl;

struct SecureLine {
    Line *line;
    Thing context, ssl, comes, goes;         // the last two: what came over the line and is not read yet, and what is to go out
    SecureState state;
    Trust trust;
};

static uint8_t test_certificate[8192];
static int32_t test_size;

static bool find(void *library, const char *name, const char *older, void *to) {
    void *found = dlsym(library, name);
    if (!found && older)
        found = dlsym(library, older);
    memcpy(to, &found, sizeof found);
    return found != NULL;
}

bool secure_is_possible(void) {
    static enum { NOT_LOOKED, HERE, MISSING } is;
    if (is != NOT_LOOKED)
        return is == HERE;
    void *library = dlopen("libssl.so.3", RTLD_NOW);
    if (!library)
        library = dlopen("libssl.so.1.1", RTLD_NOW);
    bool all = library != NULL;              // what is in its second library, libcrypto, is found through the first
#define FIND(name) all = all && find(library, #name, NULL, &ssl.name)
    FIND(TLS_client_method), FIND(SSL_CTX_new), FIND(SSL_CTX_get_cert_store), FIND(SSL_new), FIND(BIO_new), FIND(BIO_s_mem), FIND(d2i_X509), FIND(SSL_CTX_ctrl), FIND(SSL_ctrl);
    FIND(BIO_ctrl), FIND(SSL_get_verify_result), FIND(SSL_CTX_set_default_verify_paths), FIND(SSL_set1_host), FIND(SSL_do_handshake), FIND(SSL_write), FIND(SSL_read);
    FIND(SSL_get_error), FIND(BIO_read), FIND(BIO_write), FIND(X509_STORE_add_cert), FIND(i2d_X509), FIND(SSL_set_bio), FIND(SSL_set_connect_state), FIND(SSL_free);
    FIND(SSL_CTX_free), FIND(X509_free), FIND(ERR_clear_error);
#undef FIND
    all = all && find(library, "SSL_get1_peer_certificate", "SSL_get_peer_certificate", &ssl.SSL_get1_peer_certificate);
    is = all ? HERE : MISSING;
    return all;
}

void secure_trust_here(const void *certificate, int32_t size) {
    test_size = size > 0 && size <= (int32_t)sizeof test_certificate ? size : 0;
    memcpy(test_certificate, certificate, (size_t)test_size);
}

void secure_close(SecureLine *s) {
    if (!s)
        return;
    if (s->ssl)
        ssl.SSL_free(s->ssl);                // and the two stores with it
    if (s->context)
        ssl.SSL_CTX_free(s->context);
    line_close(s->line);
    free(s);
}

KeyPrint secure_key(const SecureLine *s) { return s->trust.shown; }

SecureLine *secure_open(Address to, const char *name, const KeyPrint *trusted) {
    SecureLine *s = secure_is_possible() ? calloc(1, sizeof *s) : NULL;
    if (!s)
        return NULL;
    s->trust = trust_of(trusted);
    s->line = line_open(to);
    s->context = ssl.SSL_CTX_new(ssl.TLS_client_method());
    bool good = s->line && s->context && ssl.SSL_CTX_ctrl(s->context, SET_LEAST_VERSION, TLS_1_2, NULL) == 1;
    if (good)
        ssl.SSL_CTX_set_default_verify_paths(s->context);
    if (good && test_size && to.host >> 24 == THIS_COMPUTER >> 24) {
        const unsigned char *from = test_certificate;
        Thing one = ssl.d2i_X509(NULL, &from, test_size);
        if (one) {
            ssl.X509_STORE_add_cert(ssl.SSL_CTX_get_cert_store(s->context), one);
            ssl.X509_free(one);
        }
    }
    s->ssl = good ? ssl.SSL_new(s->context) : NULL;
    if (!s->ssl || ssl.SSL_set1_host(s->ssl, name) != 1 || ssl.SSL_ctrl(s->ssl, SET_NAME, HOST_NAME, (void *)(uintptr_t)name) != 1) {
        secure_close(s);
        return NULL;
    }
    s->comes = ssl.BIO_new(ssl.BIO_s_mem());
    s->goes = ssl.BIO_new(ssl.BIO_s_mem());
    if (!s->comes || !s->goes)
        abort();                             // no memory
    ssl.SSL_set_bio(s->ssl, s->comes, s->goes);
    ssl.SSL_set_connect_state(s->ssl);
    return s;
}

// Carries bytes between the line and OpenSSL, both ways.
static void carry(SecureLine *s) {
    uint8_t part[4096];
    enum { MOST_WAITING = 65536 };
    for (int32_t size; ssl.BIO_ctrl(s->comes, HOW_MUCH_WAITS, 0, NULL) < MOST_WAITING && (size = line_receive(s->line, part, sizeof part)) > 0;)
        ssl.BIO_write(s->comes, part, size);
    while (ssl.BIO_ctrl(s->goes, HOW_MUCH_WAITS, 0, NULL) > 0 && line_look(s->line).room >= (int32_t)sizeof part) {
        int size = ssl.BIO_read(s->goes, part, sizeof part);
        if (size <= 0 || !line_send(s->line, part, size))
            return;
    }
}

static SecureState who_is_there(SecureLine *s) {
    if (ssl.SSL_get_verify_result(s->ssl) == VERIFIED)                       // the chain, the time and the name
        return SECURE_OPEN;
    Thing certificate = ssl.SSL_get1_peer_certificate(s->ssl);
    int size = certificate ? ssl.i2d_X509(certificate, NULL) : 0;
    uint8_t *bytes = size > 0 ? malloc((size_t)size) : NULL, *to = bytes;
    SecureState how = SECURE_REFUSED;
    if (bytes && ssl.i2d_X509(certificate, &to) == size)
        how = trust_judge(&s->trust, bytes, size);
    free(bytes);
    if (certificate)
        ssl.X509_free(certificate);
    return how;
}

SecureState secure_look(SecureLine *s) {
    if (!s)
        return SECURE_BROKEN;
    if (s->state != SECURE_OPENING)
        return s->state;
    LineReport line = line_look(s->line);
    if (line.state == LINE_OPENING)
        return s->state;
    if (line.state == LINE_BROKEN)
        return s->state = SECURE_BROKEN;
    carry(s);
    ssl.ERR_clear_error();
    int how = ssl.SSL_do_handshake(s->ssl), why = how == 1 ? 0 : ssl.SSL_get_error(s->ssl, how);
    carry(s);
    if (how == 1)
        s->state = who_is_there(s);
    else if (why != WANT_READ && why != WANT_WRITE)
        s->state = SECURE_REFUSED;
    else if (line.state == LINE_ENDED && !line.waiting)
        s->state = SECURE_BROKEN;
    return s->state;
}

bool secure_send(SecureLine *s, const void *bytes, int32_t size) {
    if (secure_look(s) != SECURE_OPEN || line_look(s->line).room <= 2 * size + 1024)
        return false;
    ssl.ERR_clear_error();
    bool good = ssl.SSL_write(s->ssl, bytes, size) == size;
    carry(s);
    return good;
}

int32_t secure_receive(SecureLine *s, void *to, int32_t most) {
    if (secure_look(s) != SECURE_OPEN || most <= 0)
        return 0;
    carry(s);
    ssl.ERR_clear_error();
    int size = ssl.SSL_read(s->ssl, to, most);
    if (size > 0)
        return size;
    int why = ssl.SSL_get_error(s->ssl, size);
    LineReport line = line_look(s->line);
    if (why == HAS_ENDED || (why == WANT_READ && line.state == LINE_ENDED && !line.waiting))
        s->state = SECURE_ENDED;
    else if (why != WANT_READ && why != WANT_WRITE)
        s->state = SECURE_BROKEN;
    else if (line.state == LINE_BROKEN)
        s->state = SECURE_BROKEN;
    return 0;
}
#else
typedef int not_for_this_system;
#endif
