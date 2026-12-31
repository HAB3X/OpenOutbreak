#include "controller_keys.h"

#include "controls.h"
#include "input.h"

static bool is_pad(Source source) { return source >= PAD_SOURCES; }

// The action whose line in the file has the button: one of the controller's own, or this one itself.
static int holder_of(int action, uint16_t button) {
    const Action *a = &actions[action];
    bool plain = button ? a->stick == NO_STICK : a->stick != NO_STICK;
    int holder = plain && a->special != CHANGE_CAMERA ? input_controller_action(button, a->stick) : -1;
    return holder >= 0 ? holder : action;
}

static int place_of(int action) {
    int empty = SOURCES_EACH - 1;
    for (int k = 0; k < SOURCES_EACH; k++)
        if (is_pad(controls.sources[action][k]))
            return k;
    for (int k = 0; k < SOURCES_EACH; k++)
        if (controls.sources[action][k] == NO_SOURCE)
            empty = k;
    return empty;
}

Source controller_key_of(int action, uint16_t button) {
    int holder = holder_of(action, button);
    Source source = controls.sources[holder][place_of(holder)];
    return is_pad(source) ? source : NO_SOURCE;
}

int controller_key_set(int action, uint16_t button, Source source) {
    int holder = holder_of(action, button), place = place_of(holder), other = -1;
    Source old = controller_key_of(action, button);
    if (!is_pad(source) || source == old)
        return -1;
    for (int i = 0; i < ACTION_COUNT; i++)
        for (int k = 0; k < SOURCES_EACH; k++)
            if (i != holder && actions[i].modes & IN_PLAY && actions[i].special != CLOSES && controls.sources[i][k] == source) {
                controls_set(i, k, old);
                other = i;
            }
    controls_set(holder, place, source);
    return other;
}
