#include "kept_login.h"

#include <stdio.h>
#include <string.h>

// Both are kept as one text, with an end of line between them: neither can have one, as Enter ends the line that is written.
enum { BOTH_ROOM = 2 * KEPT_ROOM };
#define SERVICE "OpenOutbreak"

static bool store(const char *server, const char *both);
static bool fetch(const char *server, char both[BOTH_ROOM]);

// What is filled with zeros and not read again may be left as it was by the compiler; not through this.
static void wipe(void *what, size_t size) {
    for (volatile char *at = what; size--; at++)
        *at = 0;
}

bool login_keep(const char *server, const char *id, const char *password) {
    char both[BOTH_ROOM];
    if (!id[0] || !password[0] || snprintf(both, sizeof both, "%s\n%s", id, password) >= (int)sizeof both)
        return false;
    bool kept = store(server, both);
    wipe(both, sizeof both);
    return kept;
}

bool login_read(const char *server, char id[KEPT_ROOM], char password[KEPT_ROOM]) {
    char both[BOTH_ROOM] = "";
    bool found = fetch(server, both);
    char *middle = found ? strchr(both, '\n') : NULL;
    found = middle && middle - both < KEPT_ROOM && strlen(middle + 1) < KEPT_ROOM;
    if (found) {
        *middle = '\0';
        snprintf(id, KEPT_ROOM, "%s", both);
        snprintf(password, KEPT_ROOM, "%s", middle + 1);
    }
    wipe(both, sizeof both);
    return found;
}

#if defined(__APPLE__)
#include <Security/Security.h>

static CFMutableDictionaryRef entry_of(const char *server) {
    CFMutableDictionaryRef entry = CFDictionaryCreateMutable(NULL, 0, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
    CFStringRef account = CFStringCreateWithCString(NULL, server, kCFStringEncodingUTF8);
    CFDictionarySetValue(entry, kSecClass, kSecClassGenericPassword);
    CFDictionarySetValue(entry, kSecAttrService, CFSTR(SERVICE));
    if (account) {
        CFDictionarySetValue(entry, kSecAttrAccount, account);
        CFRelease(account);
    }
    return entry;
}

// Without asking for the password itself the keychain has no question for the player.
bool login_is_kept(const char *server) {
    CFMutableDictionaryRef entry = entry_of(server);
    bool is_there = SecItemCopyMatching(entry, NULL) == errSecSuccess;
    CFRelease(entry);
    return is_there;
}

void login_forget(const char *server) {
    CFMutableDictionaryRef entry = entry_of(server);
    SecItemDelete(entry);
    CFRelease(entry);
}

static bool store(const char *server, const char *both) {
    login_forget(server);
    CFMutableDictionaryRef entry = entry_of(server);
    CFDataRef data = CFDataCreate(NULL, (const UInt8 *)both, (CFIndex)strlen(both));
    CFDictionarySetValue(entry, kSecValueData, data);
    bool good = SecItemAdd(entry, NULL) == errSecSuccess;
    CFRelease(data);
    CFRelease(entry);
    return good;
}

static bool fetch(const char *server, char both[BOTH_ROOM]) {
    CFMutableDictionaryRef entry = entry_of(server);
    CFTypeRef data = NULL;
    CFDictionarySetValue(entry, kSecReturnData, kCFBooleanTrue);
    bool good = SecItemCopyMatching(entry, &data) == errSecSuccess && data && CFDataGetLength(data) < BOTH_ROOM;
    if (good)
        CFDataGetBytes(data, CFRangeMake(0, CFDataGetLength(data)), (UInt8 *)both);
    if (data)
        CFRelease(data);
    CFRelease(entry);
    return good;
}

#elif defined(_WIN32)
#include <windows.h>
#include <wincred.h>

static void name_of(const char *server, char name[128]) { snprintf(name, 128, SERVICE ":%s", server); }

bool login_is_kept(const char *server) {
    char name[128];
    CREDENTIALA *found;
    name_of(server, name);
    if (!CredReadA(name, CRED_TYPE_GENERIC, 0, &found))
        return false;
    CredFree(found);
    return true;
}

void login_forget(const char *server) {
    char name[128];
    name_of(server, name);
    CredDeleteA(name, CRED_TYPE_GENERIC, 0);
}

static bool store(const char *server, const char *both) {
    char name[128], user[] = SERVICE;
    name_of(server, name);
    CREDENTIALA entry = {.Type = CRED_TYPE_GENERIC, .TargetName = name, .CredentialBlobSize = (DWORD)strlen(both), .CredentialBlob = (LPBYTE)(uintptr_t)both,
                         .Persist = CRED_PERSIST_LOCAL_MACHINE, .UserName = user};
    return CredWriteA(&entry, 0);
}

static bool fetch(const char *server, char both[BOTH_ROOM]) {
    char name[128];
    CREDENTIALA *found;
    name_of(server, name);
    if (!CredReadA(name, CRED_TYPE_GENERIC, 0, &found))
        return false;
    bool good = found->CredentialBlobSize < BOTH_ROOM;
    if (good)
        memcpy(both, found->CredentialBlob, found->CredentialBlobSize);
    CredFree(found);
    return good;
}

#else
#include <dlfcn.h>

// libsecret's own names and shapes (its secret-schema.h). It is looked for when it is needed, as not every Linux has it.
typedef struct Schema {
    const char *name;
    int flags;
    struct { const char *name; int type; } attributes[32];
    int reserved;
    void *more[7];
} Schema;
static const Schema schema = {.name = "org.openoutbreak.Login", .attributes = {{"server", 0}}};
static int (*store_sync)(const Schema *, const char *, const char *, const char *, void *, void **, ...);
static char *(*lookup_sync)(const Schema *, void *, void **, ...);
static int (*clear_sync)(const Schema *, void *, void **, ...);
static void (*password_free)(char *);

static bool has_keyring(void) {
    static bool was_looked_for, is_there;
    if (was_looked_for)
        return is_there;
    was_looked_for = true;
    void *library = dlopen("libsecret-1.so.0", RTLD_NOW);
    if (!library)
        return false;
    *(void **)&store_sync = dlsym(library, "secret_password_store_sync");
    *(void **)&lookup_sync = dlsym(library, "secret_password_lookup_sync");
    *(void **)&clear_sync = dlsym(library, "secret_password_clear_sync");
    *(void **)&password_free = dlsym(library, "secret_password_free");
    return is_there = store_sync && lookup_sync && clear_sync && password_free;
}

static bool fetch(const char *server, char both[BOTH_ROOM]) {
    char *found = has_keyring() ? lookup_sync(&schema, NULL, NULL, "server", server, NULL) : NULL;
    bool good = found && strlen(found) < BOTH_ROOM;
    if (good)
        strcpy(both, found);
    if (found)
        password_free(found);
    return good;
}

bool login_is_kept(const char *server) {
    char both[BOTH_ROOM];
    bool is_there = fetch(server, both);
    wipe(both, sizeof both);
    return is_there;
}

void login_forget(const char *server) {
    if (has_keyring())
        clear_sync(&schema, NULL, NULL, "server", server, NULL);
}

static bool store(const char *server, const char *both) {
    return has_keyring() && store_sync(&schema, NULL, SERVICE " login", both, NULL, NULL, "server", server, NULL);
}
#endif
