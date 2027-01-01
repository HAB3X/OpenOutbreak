// JOINING: the game's own loading picture over the scenario, until the room answers. When it does not, one plate says why.
#include <stdio.h>
#include <math.h>
#include <stddef.h>

#include "../input/pointer.h"
#include "../platform/port.h"
#include "online_parts.h"
#include "pages.h"
#include "question.h"
#include "rooms.h"
#include "written_line.h"

enum { MIDDLE_X = 320, NAME_Y = 128, SIGN_Y = 168, KEYS_Y = 420, LOST_AFTER = 90 };
static uint32_t since;
static bool gets_lost;                       // to look at the plate: lists of events open "lost"

static bool asked_for_password;

static void open(void) {
    since = game_step();
    gets_lost = asked_for_password = false;
}

static char key_letters[20];

static void password_written(const char *password) {
    since = game_step();
    rooms_enter_again(password);
}

static void enter_again(void) {
    if (rooms_wrong_password())
        written_line_ask(&(WrittenLine){"PASSWORD", "", 19, password_written, false, NULL});
    else
        rooms_enter_again(NULL);
}

static void answered(bool again) {
    if (again && !(rooms_are_real() && rooms_is_final())) {
        since = game_step();
        if (rooms_are_real())
            enter_again();
        return;
    }
    if (rooms_are_real())
        rooms_leave();
    page_back();
}

static void about_key(bool trust) {
    if (trust && rooms_server_key(key_letters) == KEY_NEW) {
        since = game_step();
        rooms_trust_server();
        return;
    }
    rooms_leave();
    page_back();
}

// A server that only vouches for itself. Until the player says yes, nothing of his login is sent.
static bool ask_about_key(void) {
    static char print[48];
    static const Question fresh = {"This server uses its own certificate.", print, "Trust", "Back", 0, false, about_key},
                          changed = {"This server's certificate has changed.", "To trust it, remove the server and add it again.", "OK", "Back", 0, false, about_key};
    ServerKey key = rooms_server_key(key_letters);
    if (key == KEY_FINE)
        return false;
    snprintf(print, sizeof print, "Fingerprint %s", key_letters);
    question_ask(key == KEY_NEW ? &fresh : &changed);
    return true;
}

static void step(void) {
    static Question lost = {"Connection Lost", NULL, "Try Again", "Back", 0, true, answered};
    if (rooms_are_real() && !gets_lost && !question_is_up() && !written_line_is_up()) {
        RoomAnswer answer = rooms_answer();
        if (answer == ANSWER_IN || answer == ANSWER_MATCH) {
            page_replace(PAGE_ROOM);
        } else if (answer == ANSWER_CONNECTED) {
            page_back();
        } else if (rooms_wrong_password() && !rooms_gave_password() && !asked_for_password) {
            asked_for_password = true;           // by its code nobody could know that the room has one
            enter_again();
        } else if (answer != ANSWER_WAIT && !ask_about_key()) {
            lost.line = rooms_why_not();
            lost.yes = rooms_is_final() ? "OK" : "Try Again";
            question_ask(&lost);
        }
        return;
    }
    if (gets_lost && !question_is_up() && game_step() - since > LOST_AFTER)
        question_ask(&lost);
}

static void press(uint16_t buttons) {
    if (question_is_up())
        question_press(buttons);
    else if (buttons & PAD_CROSS) {
        if (rooms_are_real())
            rooms_leave();
        page_back();
    }
}

static void draw(void) {
    static const KeyHint keys[] = {{"{cross} Cancel", PAD_CROSS}};
    static const DiscPiece sign = {"demo_com.tex", 8, 0, 0, 256, 128};
    static const float TURN = 6.2831853f;
    online_backdrop(room_chosen()->scenario);
    if (question_is_up()) {
        question_draw();
        return;
    }
    WordsLook large = HEADING_WORDS;
    large.size = 1.3f;
    draw_fitted(room_chosen()->name, MIDDLE_X, NAME_Y, 580, WORDS_CENTRE, &large, LIGHT);
    draw_piece(&sign, (Box){MIDDLE_X - 128, SIGN_Y, 256, 128}, WHITE, 0.75f + 0.25f * cosf((float)(game_step() - since) * TURN / 60), TURNED_NOT);
    part_keys(keys, COUNT(keys), MIDDLE_X, KEYS_Y, 560);
}

static void places(void) {
    if (question_is_up())
        question_places();
}

static void mark(int32_t item) {
    if (question_is_up())
        question_mark(item);
}

static void open_lost(void) {
    open();
    gets_lost = true;
}

const Page joining_page = {"joining", MODE_MENU, open, press, step, draw, places, mark, NULL};
const Page lost_page = {"lost", MODE_MENU, open_lost, press, step, draw, places, mark, NULL};
