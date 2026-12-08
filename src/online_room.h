// OpenOutbreak's additions drawn on the game's own waiting room (the room screen of the lobby, src/menus_lobby.cpp finds it): what the lobby told the game about the
// room's rules (the rule set and AI partners rows our lobby server adds to the Rule screen, src/lobby_server.cpp), and the address a friend needs to join, hidden
// until the player asks. Nothing is drawn in a room of a PS2 server (it has no such rows) or anywhere but the waiting room.
#pragma once

#include "lobby_wire.h"

#include "ps2/recomp.h"

#include <string>

namespace OnlineRoom
{
// Starts listening to the lobby's messages (src/lobbytrace.h) and registers the drawing (src/hud.h; src/online_room_panel.cpp); once, when the game is made
void Use();

// What the panel says, one line each (the tests measure them against the box): empty while the room has none of our rows
struct Lines
{
    std::string ruleSet, partners, difficulty, players;   // each "LABEL|VALUE"
};
// What the panel's columns hold at the game's font size 0x12 (9 pixels a letter): a label is at most 11 letters, a value 11
constexpr int MostLabelLetters = 11, MostValueLetters = 11;
Lines Describe();

// Takes one message of the lobby (the listener's; the tests call it with made-up ones)
void Feed(bool sent, const Lobby::Frame& frame);

// Forgets the room (the game left it)
void Reset();
}
