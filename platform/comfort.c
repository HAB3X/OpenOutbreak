#include "comfort.h"

#include <stddef.h>
#include <strings.h>

#include "player.h"
#include "port.h"

static const char *const DOORS[] = {"original", "fast", "instant", NULL}, *const OFF_ON[] = {"off", "on", NULL}, *const SIZES[] = {"normal", "large", "extra_large", NULL},
                  *const TALKS[] = {"normal", "less", "off", NULL}, *const COUNTERS[] = {"off", "on", "graph", NULL}, *const TIMES[] = {"off", "2x", "4x", NULL}, *const PARTNERS[] = {"original", "smart", NULL},
                  *const ALLIES[] = {"off", "on", "when_needed", "by_number", NULL};
static struct { const char *name, *values; const char *const *words; int32_t now; } all[COMFORTS] = {
    [COMFORT_DOORS] = {"door_speed", "original, fast or instant", DOORS, 0},
    [COMFORT_VIRUS] = {"show_virus", "off or on", OFF_ON, 0},
    [COMFORT_HEALTH] = {"show_health", "off or on", OFF_ON, 0},
    [COMFORT_WEAPON] = {"show_weapon", "off or on", OFF_ON, 0},
    [COMFORT_ALLIES] = {"show_allies", "off, on, when_needed or by_number", ALLIES, ALLIES_BY_NUMBER},
    [COMFORT_ENEMY_HEALTH] = {"enemy_health", "off or on", OFF_ON, 0},
    [COMFORT_DAMAGE] = {"damage_numbers", "off or on", OFF_ON, 0},
    [COMFORT_SUBTITLE_SIZE] = {"subtitle_size", "normal, large or extra_large", SIZES, 0},
    [COMFORT_SUBTITLE_GROUND] = {"subtitle_background", "off or on", OFF_ON, 0},
    [COMFORT_FAST_FORWARD] = {"fast_forward", "off, 2x or 4x", TIMES, 0},
    [COMFORT_AUTO_AIM] = {"auto_aim", "off or on", OFF_ON, 0},
    [COMFORT_QUICK_SHOT] = {"quick_shot", "off or on", OFF_ON, 0},
    [COMFORT_PARTNER_TALK] = {"partner_talk", "normal, less or off", TALKS, 0},
    [COMFORT_FPS] = {"fps_counter", "off, on or graph", COUNTERS, 0},
    [COMFORT_PARTNERS] = {"partner_ai", "original or smart", PARTNERS, 0},
};

static int named(const char *name) {
    int i = 0;
    while (i < COMFORTS && strcasecmp(all[i].name, name) != 0)
        i++;
    return i;
}

// What tells more than a PS2 shows, or does the player's part
static bool gives_an_edge(Comfort which) {
    return which == COMFORT_AUTO_AIM || which == COMFORT_QUICK_SHOT || which == COMFORT_ENEMY_HEALTH || which == COMFORT_DAMAGE || which == COMFORT_DOORS ||
           which == COMFORT_FAST_FORWARD || which == COMFORT_PARTNERS;
}

int32_t comfort_now(Comfort which) { return player_settings.original || (gives_an_edge(which) && player_is_at_ps2_server()) ? 0 : all[which].now; }
int32_t GAME_CALL g_comfort_now(int32_t which) { return comfort_now((Comfort)which); }

const char *comfort_setting_values(const char *name) {
    int which = named(name);
    return which < COMFORTS ? all[which].values : NULL;
}

const char *comfort_setting_now(const char *name) {
    int which = named(name);
    return which < COMFORTS ? all[which].words[all[which].now] : NULL;
}

bool comfort_setting(const char *name, const char *value) {
    int which = named(name);
    for (int32_t i = 0; which < COMFORTS && all[which].words[i]; i++)
        if (strcasecmp(all[which].words[i], value) == 0) {
            all[which].now = i;
            return true;
        }
    return false;
}
