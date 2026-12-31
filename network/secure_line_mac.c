// The Mac's own encryption (Secure Transport). It works on a line of ours, so it never waits either.
#ifdef __APPLE__
#include "secure_line.h"

#include <Security/SecureTransport.h>
#include <Security/Security.h>
#include <stdlib.h>
#include <string.h>

// Apple would rather have its newer framework used, which works with threads of its own. This one does what is needed, up to TLS 1.2.
#pragma clang diagnostic ignored "-Wdeprecated-declarations"

struct SecureLine {
    Line *line;
    SSLContextRef context;
    SecureState state;
    CFStringRef name;
    bool here;                               // the other side is on this computer
    Trust trust;
};

static CFArrayRef trusted_here;

bool secure_is_possible(void) { return true; }

void secure_trust_here(const void *bytes, int32_t size) {
    CFDataRef data = CFDataCreate(NULL, bytes, size);
    SecCertificateRef certificate = data ? SecCertificateCreateWithData(NULL, data) : NULL;
    if (certificate)
        trusted_here = CFArrayCreate(NULL, (const void **)&certificate, 1, &kCFTypeArrayCallBacks);
    if (certificate)
        CFRelease(certificate);
    if (data)
        CFRelease(data);
}

static OSStatus read_line(SSLConnectionRef connection, void *to, size_t *size) {
    Line *line = (Line *)connection;
    size_t wanted = *size;
    int32_t got = line_receive(line, to, (int32_t)wanted);
    *size = (size_t)(got > 0 ? got : 0);
    if (*size == wanted)
        return noErr;
    LineReport report = line_look(line);
    return report.waiting || report.state == LINE_OPEN || report.state == LINE_OPENING ? errSSLWouldBlock : report.state == LINE_ENDED ? errSSLClosedGraceful : errSSLClosedAbort;
}

static OSStatus write_line(SSLConnectionRef connection, const void *bytes, size_t *size) {
    Line *line = (Line *)connection;
    if (line_send(line, bytes, (int32_t)*size))
        return noErr;
    *size = 0;
    LineState state = line_look(line).state;
    return state == LINE_OPEN || state == LINE_OPENING ? errSSLWouldBlock : errSSLClosedAbort;
}

void secure_close(SecureLine *s) {
    if (!s)
        return;
    if (s->context) {
        SSLClose(s->context);
        CFRelease(s->context);
    }
    if (s->name)
        CFRelease(s->name);
    line_close(s->line);
    free(s);
}

KeyPrint secure_key(const SecureLine *s) { return s->trust.shown; }

SecureLine *secure_open(Address to, const char *name, const KeyPrint *trusted) {
    SecureLine *s = calloc(1, sizeof *s);
    if (!s)
        return NULL;
    s->here = to.host >> 24 == THIS_COMPUTER >> 24;
    s->trust = trust_of(trusted);
    s->line = line_open(to);
    s->context = SSLCreateContext(NULL, kSSLClientSide, kSSLStreamType);
    s->name = CFStringCreateWithCString(NULL, name, kCFStringEncodingASCII);
    if (!s->line || !s->context || !s->name || SSLSetIOFuncs(s->context, read_line, write_line) != noErr || SSLSetConnection(s->context, s->line) != noErr ||
        SSLSetPeerDomainName(s->context, name, strlen(name)) != noErr || SSLSetProtocolVersionMin(s->context, kTLSProtocol12) != noErr ||
        SSLSetSessionOption(s->context, kSSLSessionOptionBreakOnServerAuth, true) != noErr) {
        secure_close(s);
        return NULL;
    }
    return s;
}

// The system's own judgement for this name. It may not ask the network for more, since that would make the game wait.
static bool is_who_it_says(SecureLine *s) {
    SecTrustRef trust = NULL;
    SecPolicyRef policy = SecPolicyCreateSSL(true, s->name);
    bool good = policy && SSLCopyPeerTrust(s->context, &trust) == noErr && trust && SecTrustSetPolicies(trust, policy) == errSecSuccess &&
                SecTrustSetNetworkFetchAllowed(trust, false) == errSecSuccess;
    if (good && s->here && trusted_here)
        good = SecTrustSetAnchorCertificates(trust, trusted_here) == errSecSuccess && SecTrustSetAnchorCertificatesOnly(trust, false) == errSecSuccess;
    good = good && SecTrustEvaluateWithError(trust, NULL);
    if (trust)
        CFRelease(trust);
    if (policy)
        CFRelease(policy);
    return good;
}

// The system does not vouch for it: does the player?
static SecureState ask_the_player(SecureLine *s) {
    SecTrustRef trust = NULL;
    CFArrayRef chain = SSLCopyPeerTrust(s->context, &trust) == noErr && trust ? SecTrustCopyCertificateChain(trust) : NULL;
    CFDataRef first = chain && CFArrayGetCount(chain) ? SecCertificateCopyData((SecCertificateRef)CFArrayGetValueAtIndex(chain, 0)) : NULL;
    SecureState how = first ? trust_judge(&s->trust, CFDataGetBytePtr(first), (int32_t)CFDataGetLength(first)) : SECURE_REFUSED;
    if (first)
        CFRelease(first);
    if (chain)
        CFRelease(chain);
    if (trust)
        CFRelease(trust);
    return how;
}

SecureState secure_look(SecureLine *s) {
    if (!s)
        return SECURE_BROKEN;
    if (s->state != SECURE_OPENING)
        return s->state;
    LineState line = line_look(s->line).state;
    if (line == LINE_OPENING)
        return s->state;
    if (line == LINE_BROKEN)
        return s->state = SECURE_BROKEN;
    OSStatus how = SSLHandshake(s->context);
    if (how == errSSLServerAuthCompleted) {
        SecureState who = is_who_it_says(s) ? SECURE_OPEN : ask_the_player(s);
        if (who != SECURE_OPEN)
            return s->state = who;
        how = SSLHandshake(s->context);
    }
    if (how == noErr)
        s->state = SECURE_OPEN;
    else if (how != errSSLWouldBlock)
        s->state = SECURE_REFUSED;
    return s->state;
}

bool secure_send(SecureLine *s, const void *bytes, int32_t size) {
    size_t done = 0;
    return secure_look(s) == SECURE_OPEN && line_look(s->line).room > 2 * size + 1024 && SSLWrite(s->context, bytes, (size_t)size, &done) == noErr && done == (size_t)size;
}

int32_t secure_receive(SecureLine *s, void *to, int32_t most) {
    size_t done = 0;
    if (secure_look(s) != SECURE_OPEN || most <= 0)
        return 0;
    line_look(s->line);
    OSStatus how = SSLRead(s->context, to, (size_t)most, &done);
    if (how == errSSLClosedGraceful || how == errSSLClosedNoNotify)
        s->state = SECURE_ENDED;
    else if (how != noErr && how != errSSLWouldBlock)
        s->state = SECURE_BROKEN;
    return (int32_t)done;
}
#else
typedef int not_for_this_system;
#endif
