// The Online screens in the game's own look (the main menu's NETWORK PLAY): the server browser with the OpenOutbreak servers' rooms and the PS2
// Outbreak servers, Host a game, Join, a room's own screen, and the name entry. Boxes and font are the game's (src/hud.h); keys, mouse and
// pad all work. The screens come up in place of the game's own network setup; choosing a server hands over to the game's own network code, pointed at
// that server, as it always was (the original steps are src/network.cpp's).
#pragma once

#include "online_protocol.h"

#include "ps2/recomp.h"

#include <string>

namespace NativeOnline
{
// Where the title keeps what the screen needs
struct Layout
{
    Online::Game game;
    uint32_t cancel;  // the title's own "back to the menu" function (File 1 0x5403B0, File 2 0x5433D0), called with the title's work
};
void Use(const Layout& layout);

// The title's NETWORK PLAY row's step (File 1 0x5423B0, File 2 0x551060, called each frame while it is chosen; its argument the title's work area):
// ours while the screen is up, then the row's own step once a server is chosen
void NetworkRow(Ps2Cpu* c, Ps2Function original);

// How wide the game's font draws a line at a size (0x12, 0x14, 0x18 or 0x20), each letter counted at its full width: what the one-line tests measure with
int TextWidth(const std::string& text, int size = 0x14);

// A box of the lobby's rows (a light blue edge round a dark blue fill), for what other modules draw on the game's own lobby screens
void DrawRowBox(Ps2Cpu* c, int x0, int y0, int x1, int y1);

// Whether the screen is up (the game's own pointer help stands aside while it is)
bool Open();

// For the tests: where the cursor is (the page's number in the order Browser, Host, Room, Help, Lobby, Info; the row, the button in it, the first row shown)
struct TestState
{
    int page, cursor, sub, first;
    bool entryOpen;
    int infoPage;
};
TestState Look();
}
