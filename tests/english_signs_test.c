// Every English sign fits its room, in every look of the prompts, with the longest names that keys and buttons can have.
//     english_signs_test DISC.iso        with --widths after it it also prints how wide each sign is with the first keys
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../drawing/english_pictures.h"
#include "../drawing/textures.h"
#include "../input/controls.h"
#include "../input/input.h"
#include "../platform/english.h"
#include "../platform/player.h"
#include "../platform/port.h"
#include "../platform/prompt.h"
#include "../platform/settings.h"
#include "../platform/window.h"

// ---- In place of the parts of the program that this test leaves out --------------------------------------------------------------------------

void log_line(const char *format, ...) { (void)format; }

_Noreturn void stop_program(const char *format, ...) {
    va_list values;
    va_start(values, format);
    vfprintf(stderr, format, values);
    va_end(values);
    exit(1);
}

const char *player_source_name(uint16_t source) {
    static char room[64];
    const char *name = source_name(source, room, sizeof room);
    return name ? name : "";
}

const int game_scenarios[] = {1, 2, 28, 35, 41};
const uint32_t game_scenario_count = 5;
const char *const other_boot_file = "SLPM_656.92";
const char *const game_letters_file = "s20le04.bin";
const PicturePlace picture_places[] = {{"none", 0, 0}};
const uint32_t picture_place_count = 0;
const char *const window_mode_names[WINDOW_MODES] = {"windowed", "borderless", "fullscreen"};
WindowMode window_mode(void) { return WINDOW_WINDOWED; }
void window_set_mode(WindowMode mode) { (void)mode; }

void texture_free_later(GraphicsTexture *texture) { (void)texture; }

// ---- The test --------------------------------------------------------------------------------------------------------------------------------------------------

static int32_t failed, tried;

static void try_signs_of(const char *with, bool print) {
    for (int32_t i = 0; i < english_picture_count; i++)
        for (int32_t k = 0; k < english_picture_list[i].sign_count; k++) {
            const PictureSign *sign = &english_picture_list[i].signs[k];
            if (!english_sign_can_show(sign))
                continue;
            SignLayout layout = english_sign_layout(&english_picture_list[i], sign);
            tried++;
            if (!layout.fits)
                failed++;
            if (!layout.fits || print)
                printf("%s%s, %s: %010llx part %d, %d at %d: %s: %d wide at %.0f\n", !layout.fits ? "TOO WIDE: " : "", with,
                       prompt_look_names[settings.prompts], (unsigned long long)english_picture_list[i].key, sign->box.left, sign->box.top, sign->at,
                       sign->words.text ? sign->words.text : "pieces", layout.width, (double)layout.x);
        }
}

// In English, and as the Japanese signs are: the keys and then the disc's own words
static void try_signs(const char *with, bool print) {
    for (int language = 0; language < 2; language++) {
        english_is_on = language == 0;
        row_has = ROW_FLOORS | ROW_LEVELS | ROW_PAGES;      // the rows at their longest
        try_signs_of(with, print);
    }
}

// Gives every action that is not a direction this key or button alone.
static void bind_all(Source source, bool controller) {
    controls_reset();
    for (int i = 0; i < ACTION_COUNT; i++) {
        bool direction = actions[i].stick || (actions[i].buttons & (PAD_UP | PAD_DOWN | PAD_LEFT | PAD_RIGHT));
        for (int k = 0; k < SOURCES_EACH && !direction && action_is_controller(i) == controller; k++)
            controls_set(i, k, k ? NO_SOURCE : source);
    }
}

int main(int count, char **arguments) {
    if (count < 2)
        return 2;
    disc_open(arguments[1]);
    controls_reset();
    for (int look = 0; look < PROMPT_LOOKS; look++) {
        settings.prompts = (PromptLook)look;
        input_button(KEYBOARD_AND_MOUSE, 40, true);
        controls_reset();
        try_signs("the first keys", count > 2);
        for (Source source = 1; source < PAD_SOURCES; source++) {
            char room[64];
            const char *name = source_name(source, room, sizeof room);
            if (!name)
                continue;
            bind_all(source, false);
            try_signs(name, false);
        }
        input_button(FIRST_CONTROLLER, PAD_SOURCES, true);
        for (Source source = PAD_SOURCES; source < SOURCE_COUNT; source++) {
            char room[64];
            const char *name = source_name(source, room, sizeof room);
            if (!name)
                continue;
            bind_all(source, true);
            try_signs(name, false);
        }
    }
    printf("english signs: %d widths tried, %d too wide\n", tried, failed);
    return failed != 0;
}
