// The computer's own store for passwords: what is kept comes back, is replaced, and is gone when it is forgotten. The name of the server is one that cannot be.
#include "../platform/kept_login.h"

#include <stdio.h>
#include <string.h>

#define SERVER "test.invalid"

static bool is_kept_as(const char *id, const char *password) {
    char kept_id[KEPT_ROOM], kept_password[KEPT_ROOM];
    return login_is_kept(SERVER) && login_read(SERVER, kept_id, kept_password) && strcmp(kept_id, id) == 0 && strcmp(kept_password, password) == 0;
}

int main(void) {
    login_forget(SERVER);
    bool is_clean = !login_is_kept(SERVER), can_keep = login_keep(SERVER, "player one", "first \"word\" %");
    bool good = is_clean && (!can_keep || (is_kept_as("player one", "first \"word\" %") && login_keep(SERVER, "player two", "second") && is_kept_as("player two", "second")));
    good = good && !login_keep(SERVER, "", "word") && !login_keep(SERVER, "player", "");
    login_forget(SERVER);
    good = good && !login_is_kept(SERVER);
    puts(!can_keep ? "no store for passwords here" : good ? "kept, replaced and forgotten" : "WRONG");
    return good ? 0 : 1;
}
