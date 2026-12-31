#include "sources.h"

#include <stdio.h>
#include <string.h>
#include <strings.h>

// Letters and signs have the name they carry on an American keyboard, whatever is printed on the player's: the file then says the same
// on every keyboard. A settings screen shows the player's own names (window_key_name).
static const char *const names[SOURCE_COUNT] = {
    [4] = "A", [5] = "B", [6] = "C", [7] = "D", [8] = "E", [9] = "F", [10] = "G", [11] = "H", [12] = "I", [13] = "J",
    [14] = "K", [15] = "L", [16] = "M", [17] = "N", [18] = "O", [19] = "P", [20] = "Q", [21] = "R", [22] = "S", [23] = "T",
    [24] = "U", [25] = "V", [26] = "W", [27] = "X", [28] = "Y", [29] = "Z", [30] = "1", [31] = "2", [32] = "3", [33] = "4",
    [34] = "5", [35] = "6", [36] = "7", [37] = "8", [38] = "9", [39] = "0", [40] = "Enter", [41] = "Escape",
    [42] = "Backspace", [43] = "Tab", [44] = "Space", [45] = "Minus", [46] = "Equals", [47] = "Left Bracket",
    [48] = "Right Bracket", [49] = "Backslash", [50] = "Non-US Hash", [51] = "Semicolon", [52] = "Apostrophe", [53] = "Grave",
    [54] = "Comma", [55] = "Period", [56] = "Slash", [57] = "Caps Lock", [58] = "F1", [59] = "F2", [60] = "F3", [61] = "F4",
    [62] = "F5", [63] = "F6", [64] = "F7", [65] = "F8", [66] = "F9", [67] = "F10", [68] = "F11", [69] = "F12",
    [70] = "Print Screen", [71] = "Scroll Lock", [72] = "Pause", [73] = "Insert", [74] = "Home", [75] = "Page Up",
    [76] = "Delete", [77] = "End", [78] = "Page Down", [79] = "Right", [80] = "Left", [81] = "Down", [82] = "Up",
    [83] = "Num Lock", [84] = "Keypad Slash", [85] = "Keypad Star", [86] = "Keypad Minus", [87] = "Keypad Plus",
    [88] = "Keypad Enter", [89] = "Keypad 1", [90] = "Keypad 2", [91] = "Keypad 3", [92] = "Keypad 4", [93] = "Keypad 5",
    [94] = "Keypad 6", [95] = "Keypad 7", [96] = "Keypad 8", [97] = "Keypad 9", [98] = "Keypad 0", [99] = "Keypad Period",
    [100] = "Non-US Backslash", [101] = "Menu", [103] = "Keypad Equals", [104] = "F13", [105] = "F14", [106] = "F15",
    [107] = "F16", [108] = "F17", [109] = "F18", [110] = "F19", [111] = "F20", [112] = "F21", [113] = "F22", [114] = "F23",
    [115] = "F24", [135] = "Ro", [136] = "Katakana Hiragana", [137] = "Yen", [138] = "Convert", [139] = "No Convert",
    [144] = "Hangul", [145] = "Hanja", [224] = "Left Ctrl", [225] = "Left Shift", [226] = "Left Alt", [227] = "Left Command",
    [228] = "Right Ctrl", [229] = "Right Shift", [230] = "Right Alt", [231] = "Right Command",
    [MOUSE_LEFT + 0] = "Mouse Left", [MOUSE_LEFT + 1] = "Mouse Right", [MOUSE_LEFT + 2] = "Mouse Middle",
    [MOUSE_LEFT + 3] = "Mouse Back", [MOUSE_LEFT + 4] = "Mouse Forward", [MOUSE_LEFT + 5] = "Wheel Up",
    [MOUSE_LEFT + 6] = "Wheel Down",
    [PAD_SOURCES + 0] = "Pad A", [PAD_SOURCES + 1] = "Pad B", [PAD_SOURCES + 2] = "Pad X", [PAD_SOURCES + 3] = "Pad Y",
    [PAD_SOURCES + 4] = "Pad Back", [PAD_SOURCES + 5] = "Pad Guide", [PAD_SOURCES + 6] = "Pad Start",
    [PAD_SOURCES + 7] = "Pad Left Stick", [PAD_SOURCES + 8] = "Pad Right Stick", [PAD_SOURCES + 9] = "Pad Left Shoulder",
    [PAD_SOURCES + 10] = "Pad Right Shoulder", [PAD_SOURCES + 11] = "Pad Up", [PAD_SOURCES + 12] = "Pad Down",
    [PAD_SOURCES + 13] = "Pad Left", [PAD_SOURCES + 14] = "Pad Right", [PAD_SOURCES + 15] = "Pad Extra",
    [PAD_SOURCES + 16] = "Pad Right Paddle 1", [PAD_SOURCES + 17] = "Pad Left Paddle 1",
    [PAD_SOURCES + 18] = "Pad Right Paddle 2", [PAD_SOURCES + 19] = "Pad Left Paddle 2", [PAD_SOURCES + 20] = "Pad Touchpad",
    [PAD_AXES + 0] = "Pad Left Stick Left", [PAD_AXES + 1] = "Pad Left Stick Right", [PAD_AXES + 2] = "Pad Left Stick Up",
    [PAD_AXES + 3] = "Pad Left Stick Down", [PAD_AXES + 4] = "Pad Right Stick Left", [PAD_AXES + 5] = "Pad Right Stick Right",
    [PAD_AXES + 6] = "Pad Right Stick Up", [PAD_AXES + 7] = "Pad Right Stick Down", [PAD_AXES + 9] = "Pad Left Trigger",
    [PAD_AXES + 11] = "Pad Right Trigger",
};
static const struct { const char *name; Source added; } together[] = {{"Alt+", WITH_ALT}, {"Command+", WITH_COMMAND}};

const char *source_name(Source source, char *room, unsigned size) {
    for (unsigned i = 0; i < sizeof together / sizeof *together; i++) {
        Source key = (Source)(source - together[i].added);
        if (source < together[i].added || key >= KEY_COUNT)
            continue;
        if (!names[key])
            return NULL;
        snprintf(room, size, "%s%s", together[i].name, names[key]);
        return room;
    }
    return source < SOURCE_COUNT ? names[source] : NULL;
}

Source source_named(const char *name) {
    Source added = 0;
    for (unsigned i = 0; i < sizeof together / sizeof *together; i++)
        if (strncasecmp(name, together[i].name, strlen(together[i].name)) == 0) {
            added = together[i].added;
            name += strlen(together[i].name);
        }
    if (strcasecmp(name, "Return") == 0)
        name = names[40];                       // as it says on a Mac
    for (unsigned i = 1; i < (added ? KEY_COUNT : SOURCE_COUNT); i++)
        if (names[i] && strcasecmp(names[i], name) == 0)
            return (Source)(i + added);
    return NO_SOURCE;
}
