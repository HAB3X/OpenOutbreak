#include "controls.h"

#include <string.h>

Controls controls;
const char *const aim_mark_names[AIM_MARKS] = {"none", "crosshair", "laser", "both"};

void controls_reset_action(int action) {
    char copy[128];
    int count = 0;
    memset(controls.sources[action], 0, sizeof controls.sources[action]);
    controls.switched[action] = false;
    if (actions[action].special == CLOSES)
        return;
    strncpy(copy, actions[action].sources, sizeof copy - 1);
    copy[sizeof copy - 1] = '\0';
    for (char *part = strtok(copy, ","); part && count < SOURCES_EACH; part = strtok(NULL, ","))
        controls.sources[action][count++] = source_named(part + strspn(part, " "));
}

void controls_reset(void) {
    for (int i = 0; i < ACTION_COUNT; i++)
        controls_reset_action(i);
    controls.mouse_speed = controls.mouse_speed_up_down = 100;
    controls.mouse_upside_down = controls.right_button_chooses = false;
    controls.start_pauses = controls.pause_when_left = true;
    controls.stick_speed = 100;
    controls.stick_rest = 15;
    controls.light_bar = true;
    controls.mouse_raw = true;
    controls.mouse_acceleration = controls.aims_at_pointer = false;
    controls.aim_mark = MARK_CROSSHAIR;
}

void controls_set(int action, int place, Source source) { controls.sources[action][place] = source; }

const Source *controls_of(int action) {
    static int8_t opener[ACTION_COUNT];             // plus 1; 0 while it is not known
    if (actions[action].special != CLOSES)
        return controls.sources[action];
    if (!opener[action])
        opener[action] = (int8_t)(action_named(actions[action].sources) + 1);
    return controls.sources[opener[action] - 1];
}

const Source *controls_in(int action, InputMode mode) {
    static Source first[ACTION_COUNT][SOURCES_EACH];
    if (mode == MODE_PLAY || !action_is_controller(action) || !(actions[action].modes & IN_PLAY) || actions[action].special == CLOSES)
        return controls_of(action);
    if (first[action][0] == NO_SOURCE)
        first[action][0] = source_named(actions[action].sources);
    return first[action];
}

// What a controller does not do as it did on the PS2
static bool is_of_today(int action) {
    return actions[action].special == NEW_WAY || (actions[action].special == CLOSES && action_is_controller(action));
}

static bool camera_zooms;
void controls_zoom(bool zooms) { camera_zooms = zooms; }
static bool is_zoom(int action) { return actions[action].special == CAMERA_NEARER || actions[action].special == CAMERA_FARTHER; }

static bool uses(int action, Source source, InputMode mode, bool original) {
    const Source *sources = controls_in(action, mode);
    if (source == NO_SOURCE || !(actions[action].modes & 1 << mode) || (original && is_of_today(action)) || (is_zoom(action) && !camera_zooms))
        return false;
    for (int i = 0; i < SOURCES_EACH; i++)
        if (sources[i] == source)
            return true;
    return false;
}

static int rank(int action) {
    switch (actions[action].special) {
    case GO_BACK: return 4;
    case CLOSES: return 3;
    case NEW_WAY: return 2;
    case TURN_PAGE: case CAMERA_NEARER: case CAMERA_FARTHER: return 1;
    default: return 0;
    }
}

bool controls_counts(int action, Source source, InputMode mode, bool original) {
    if (!uses(action, source, mode, original))
        return false;
    for (int i = 0; i < ACTION_COUNT; i++)
        if (rank(i) > rank(action) && uses(i, source, mode, original))
            return false;
    return true;
}

int controls_other_action(int action, Source source) {
    for (int mode = 0; mode < MODE_COUNT; mode++)
        for (int i = 0; i < ACTION_COUNT; i++)
            if (i != action && controls_counts(i, source, (InputMode)mode, false) && controls_counts(action, source, (InputMode)mode, false))
                return i;
    return -1;
}
