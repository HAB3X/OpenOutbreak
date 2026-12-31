// Windows' own encryption (Schannel). It takes and gives pieces of memory, and our own line carries them: so nothing waits.
#ifdef _WIN32
#define SECURITY_WIN32
#include "secure_line.h"

#include <winsock2.h>
#include <windows.h>
#include <wincrypt.h>
#include <security.h>
#include <schannel.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>

enum { STORE = 48 * 1024, MOST_NAME = 128 };
enum { WISHES = ISC_REQ_SEQUENCE_DETECT | ISC_REQ_REPLAY_DETECT | ISC_REQ_CONFIDENTIALITY | ISC_REQ_ALLOCATE_MEMORY | ISC_REQ_STREAM | ISC_REQ_MANUAL_CRED_VALIDATION };

struct SecureLine {
    Line *line;
    SecureState state;
    Trust trust;
    bool here, has_rights, has_talk;
    CredHandle rights;
    CtxtHandle talk;
    SecPkgContext_StreamSizes sizes;
    char name[MOST_NAME];
    uint8_t came[STORE], plain[STORE];       // over the line, still encrypted; and read, still to be taken
    int32_t came_size, plain_size;
};

static uint8_t test_certificate[8192];
static int32_t test_size;

bool secure_is_possible(void) { return true; }

void secure_trust_here(const void *certificate, int32_t size) {
    test_size = size > 0 && size <= (int32_t)sizeof test_certificate ? size : 0;
    memcpy(test_certificate, certificate, (size_t)test_size);
}

KeyPrint secure_key(const SecureLine *s) { return s->trust.shown; }

void secure_close(SecureLine *s) {
    if (!s)
        return;
    if (s->has_talk)
        DeleteSecurityContext(&s->talk);
    if (s->has_rights)
        FreeCredentialsHandle(&s->rights);
    line_close(s->line);
    SecureZeroMemory(s, sizeof *s);
    free(s);
}

// One step of the greeting: gives Windows what came, and sends what it says to that. Answers Windows' own number.
static SECURITY_STATUS greet(SecureLine *s) {
    SecBuffer in[2] = {{(ULONG)s->came_size, SECBUFFER_TOKEN, s->came}, {0, SECBUFFER_EMPTY, NULL}}, out = {0, SECBUFFER_TOKEN, NULL};
    SecBufferDesc comes = {SECBUFFER_VERSION, 2, in}, goes = {SECBUFFER_VERSION, 1, &out};
    ULONG marks = 0;
    bool first = !s->has_talk;
    SECURITY_STATUS how = InitializeSecurityContextA(&s->rights, first ? NULL : &s->talk, s->name, WISHES, 0, 0, first ? NULL : &comes, 0, first ? &s->talk : NULL, &goes, &marks, NULL);
    if (how == SEC_E_INCOMPLETE_MESSAGE)
        return how;                          // the rest is still on its way, and what came stays
    s->has_talk |= first && (how == SEC_E_OK || how == SEC_I_CONTINUE_NEEDED);
    if (out.pvBuffer) {
        if (out.cbBuffer && (how == SEC_E_OK || how == SEC_I_CONTINUE_NEEDED) && !line_send(s->line, out.pvBuffer, (int32_t)out.cbBuffer))
            how = SEC_E_INTERNAL_ERROR;
        FreeContextBuffer(out.pvBuffer);
    }
    if (!first) {
        int32_t rest = in[1].BufferType == SECBUFFER_EXTRA ? (int32_t)in[1].cbBuffer : 0;
        memmove(s->came, s->came + s->came_size - rest, (size_t)rest);
        s->came_size = rest;
    }
    return how;
}

SecureLine *secure_open(Address to, const char *name, const KeyPrint *trusted) {
    SecureLine *s = strlen(name) < MOST_NAME ? calloc(1, sizeof *s) : NULL;
    if (!s)
        return NULL;
    strcpy(s->name, name);
    s->trust = trust_of(trusted);
    s->here = to.host >> 24 == THIS_COMPUTER >> 24;
    s->line = line_open(to);
    SCHANNEL_CRED wishes = {.dwVersion = SCHANNEL_CRED_VERSION, .grbitEnabledProtocols = SP_PROT_TLS1_2_CLIENT,
                            .dwFlags = SCH_CRED_NO_DEFAULT_CREDS | SCH_CRED_MANUAL_CRED_VALIDATION | SCH_USE_STRONG_CRYPTO};
    s->has_rights = s->line && AcquireCredentialsHandleA(NULL, (char *)(uintptr_t)UNISP_NAME_A, SECPKG_CRED_OUTBOUND, NULL, &wishes, NULL, NULL, &s->rights, NULL) == SEC_E_OK;
    if (!s->has_rights) {
        secure_close(s);
        return NULL;
    }
    return s;
}

static void take_what_came(SecureLine *s) { s->came_size += line_receive(s->line, s->came + s->came_size, STORE - s->came_size); }

// The system's own judgement: the chain, the time and the name. It is not to ask the network for more, since that would make the game wait.
static bool is_vouched_for(const SecureLine *s, PCCERT_CONTEXT certificate) {
    HCERTSTORE ours = NULL;
    HCERTCHAINENGINE engine = NULL;
    PCCERT_CHAIN_CONTEXT chain = NULL;
    wchar_t name[MOST_NAME];
    CERT_CHAIN_PARA para = {.cbSize = sizeof para};
    if (s->here && test_size) {
        ours = CertOpenStore(CERT_STORE_PROV_MEMORY, 0, 0, 0, NULL);
        CERT_CHAIN_ENGINE_CONFIG config = {.cbSize = offsetof(CERT_CHAIN_ENGINE_CONFIG, dwExclusiveFlags), .hExclusiveRoot = ours};         // the size it had in Windows 7
        if (!ours || !CertAddEncodedCertificateToStore(ours, X509_ASN_ENCODING, test_certificate, (DWORD)test_size, CERT_STORE_ADD_ALWAYS, NULL) ||
            !CertCreateCertificateChainEngine(&config, &engine))
            engine = NULL;
    }
    bool good = MultiByteToWideChar(CP_ACP, 0, s->name, -1, name, MOST_NAME) > 0 &&
                CertGetCertificateChain(engine, certificate, NULL, certificate->hCertStore, &para, CERT_CHAIN_CACHE_ONLY_URL_RETRIEVAL, NULL, &chain);
    // Both the chain's own state and the rules for servers have to be without a fault: some versions pass a chain here that leads to nobody
    if (good && chain->TrustStatus.dwErrorStatus != CERT_TRUST_NO_ERROR)
        good = false;
    if (good) {
        SSL_EXTRA_CERT_CHAIN_POLICY_PARA of_server = {.cbSize = sizeof of_server, .dwAuthType = AUTHTYPE_SERVER, .pwszServerName = name};
        CERT_CHAIN_POLICY_PARA policy = {.cbSize = sizeof policy, .pvExtraPolicyPara = &of_server};
        CERT_CHAIN_POLICY_STATUS status = {.cbSize = sizeof status};
        good = CertVerifyCertificateChainPolicy(CERT_CHAIN_POLICY_SSL, chain, &policy, &status) && status.dwError == 0;
    }
    if (chain)
        CertFreeCertificateChain(chain);
    if (engine)
        CertFreeCertificateChainEngine(engine);
    if (ours)
        CertCloseStore(ours, 0);
    return good;
}

static SecureState who_is_there(SecureLine *s) {
    PCCERT_CONTEXT certificate = NULL;
    if (QueryContextAttributesA(&s->talk, SECPKG_ATTR_STREAM_SIZES, &s->sizes) != SEC_E_OK ||
        QueryContextAttributesA(&s->talk, SECPKG_ATTR_REMOTE_CERT_CONTEXT, &certificate) != SEC_E_OK || !certificate)
        return SECURE_REFUSED;
    SecureState how = is_vouched_for(s, certificate) ? SECURE_OPEN : trust_judge(&s->trust, certificate->pbCertEncoded, (int32_t)certificate->cbCertEncoded);
    CertFreeCertificateContext(certificate);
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
    take_what_came(s);
    while (!s->has_talk || s->came_size) {
        SECURITY_STATUS how = greet(s);
        if (how == SEC_E_OK)
            return s->state = who_is_there(s);
        if (how == SEC_E_INCOMPLETE_MESSAGE)
            break;
        if (how != SEC_I_CONTINUE_NEEDED)
            return s->state = SECURE_REFUSED;
    }
    if (s->came_size == STORE)
        return s->state = SECURE_REFUSED;
    if (line.state == LINE_ENDED && !line.waiting)
        s->state = SECURE_BROKEN;
    return s->state;
}

bool secure_send(SecureLine *s, const void *bytes, int32_t size) {
    if (secure_look(s) != SECURE_OPEN || line_look(s->line).room <= 2 * size + 1024 || size > (int32_t)s->sizes.cbMaximumMessage)
        return false;
    size_t room = s->sizes.cbHeader + (size_t)size + s->sizes.cbTrailer;
    uint8_t *whole = malloc(room);
    if (!whole)
        return false;
    memcpy(whole + s->sizes.cbHeader, bytes, (size_t)size);
    SecBuffer parts[4] = {{s->sizes.cbHeader, SECBUFFER_STREAM_HEADER, whole}, {(ULONG)size, SECBUFFER_DATA, whole + s->sizes.cbHeader},
                          {s->sizes.cbTrailer, SECBUFFER_STREAM_TRAILER, whole + s->sizes.cbHeader + size}, {0, SECBUFFER_EMPTY, NULL}};
    SecBufferDesc all = {SECBUFFER_VERSION, 4, parts};
    bool good = EncryptMessage(&s->talk, 0, &all, 0) == SEC_E_OK && line_send(s->line, whole, (int32_t)(parts[0].cbBuffer + parts[1].cbBuffer + parts[2].cbBuffer));
    SecureZeroMemory(whole, room);
    free(whole);
    return good;
}

// Reads one piece of what came. False when there is no whole one.
static bool read_piece(SecureLine *s) {
    SecBuffer parts[4] = {{(ULONG)s->came_size, SECBUFFER_DATA, s->came}, {0, SECBUFFER_EMPTY, NULL}, {0, SECBUFFER_EMPTY, NULL}, {0, SECBUFFER_EMPTY, NULL}};
    SecBufferDesc all = {SECBUFFER_VERSION, 4, parts};
    if (!s->came_size)
        return false;
    SECURITY_STATUS how = DecryptMessage(&s->talk, &all, 0, NULL);
    if (how == SEC_E_INCOMPLETE_MESSAGE)
        return false;
    if (how == SEC_I_CONTEXT_EXPIRED) {
        s->state = SECURE_ENDED;
        return false;
    }
    int32_t rest = 0;
    for (int i = 1; i < 4 && how == SEC_E_OK; i++) {
        if (parts[i].BufferType == SECBUFFER_DATA && s->plain_size + (int32_t)parts[i].cbBuffer <= STORE) {
            memcpy(s->plain + s->plain_size, parts[i].pvBuffer, parts[i].cbBuffer);
            s->plain_size += (int32_t)parts[i].cbBuffer;
        } else if (parts[i].BufferType == SECBUFFER_EXTRA) {
            rest = (int32_t)parts[i].cbBuffer;
        }
    }
    if (how != SEC_E_OK) {                   // broken, or it wants to greet anew, which no server of ours does
        s->state = SECURE_BROKEN;
        return false;
    }
    memmove(s->came, s->came + s->came_size - rest, (size_t)rest);
    s->came_size = rest;
    return true;
}

int32_t secure_receive(SecureLine *s, void *to, int32_t most) {
    enum { A_PIECE = 17 * 1024 };
    if (secure_look(s) != SECURE_OPEN || most <= 0)
        return 0;
    take_what_came(s);
    while (s->plain_size + A_PIECE <= STORE && read_piece(s))
        ;
    LineReport line = line_look(s->line);
    if (s->state == SECURE_OPEN && !s->plain_size && line.state != LINE_OPEN && !line.waiting)
        s->state = line.state == LINE_ENDED ? SECURE_ENDED : SECURE_BROKEN;
    int32_t size = s->plain_size < most ? s->plain_size : most;
    memcpy(to, s->plain, (size_t)size);
    memmove(s->plain, s->plain + size, (size_t)(s->plain_size - size));
    s->plain_size -= size;
    return size;
}
#else
typedef int not_for_this_system;
#endif
