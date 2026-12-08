// The Online screens without a server (the owner's "browse without connecting"): the program is started with --online-preview, or the option "Online:
// browse without connecting" is on. The screens then open on mock data (a server of their own on the loopback with rooms and players, and pages of
// made-up lobby data) and nothing is connected to; choosing a server shows what the game's own lobby would take over, and stops there.
#pragma once

#include "online_session.h"

#include <string>
#include <vector>

namespace Online
{
// Adds the option's row (before the game starts)
void AddPreviewSetting();
// On: the option, --online-preview, or $BH_ONLINE_PREVIEW
bool PreviewOn();
// For a test: turn it on or off whatever the others say
void ForcePreview(bool on);

// The preview's server: an in-process directory server on the loopback, started once, with a few rooms made by players who stay in them
// (and chat back when someone joins). Its list entry
ServerEntry PreviewServer(Game game);

// The lobby pages the game's own lobby has, made up: `kind` is the page's number
enum class LobbyPage
{
    Areas,
    Motd,
    Chat,
    Members,
    Partners,
    Messages,
    Friends,         // File 2
    FriendSearch,    // File 2
    QuickStart,      // File 2
    PersonalInfo,
    Records,
    Rankings,
    AfterGame,
    ActionLog,       // File 1's after-game overlay
    Notices,         // File 1: the server's patch and shutdown notices
    RoomKinds,
    Count,
};
const char* PageTitle(LobbyPage page, Game game);
bool PageExists(LobbyPage page, Game game);
// What a page says: lines; one that starts with "*" is a switch (the text after it; the screen shows [ ] or [x] before it)
std::vector<std::string> PageLines(LobbyPage page, Game game);
}
