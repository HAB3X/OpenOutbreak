// The additions drawn on the game's own waiting room (src/online_room.h): a box in the room's big window in the lobby's own look, with the rules our lobby
// server added to the Rule screen, how many players are in, and the address a friend needs to join, which stays hidden until the pad's Select (the keyboard's O,
// rebindable in the Controls) asks for it and hides again by itself. Its lines are text on the room's big window: the game's solid boxes (src/hud.h) draw nothing
// on the lobby's screens, so the panel has none of its own.
#include "online_room.h"

#include "hud.h"
#include "lobbytrace.h"
#include "menus.h"
#include "network.h"
#include "online_control.h"
#include "rules.h"

#include "ps2/runtime.h"

#include <chrono>
#include <cstdio>
#include <cstring>
#include <vector>

namespace OnlineRoom
{
namespace
{
// The panel's place on the waiting room (the game's 640 x 448 picture): in the big window's lower right, above the hint the game writes at its lower left and
// below the chat's first lines
constexpr int PanelTop = 214, PanelRight = 482, TextLeft = 258, ValueLeft = 372, LineHeight = 16;
constexpr int FontSize = 0x12;
constexpr uint32_t White = Hud::Rgb(255, 255, 255), Label = Hud::Rgb(200, 208, 255), Value = Hud::Rgb(60, 240, 60), Hint = Hud::Rgb(255, 240, 80);
// The address shows for this long after it was asked for, then hides again
constexpr std::chrono::seconds RevealTime(8);
std::chrono::steady_clock::time_point g_revealedAt;
bool g_revealed = false;
bool g_asked = false;   // a click on the address row since the last frame
uint32_t g_padBefore = 0;

// Whether the pad's Select was pressed since the last frame
bool SelectPressed()
{
    const uint32_t held = static_cast<uint32_t>(ps2_read_pad());
    const bool pressed = (held & ~g_padBefore & 1u) != 0;
    g_padBefore = held;
    return pressed;
}

// The rules the lobby says this game plays by, when the host starts it: the original's, a rule set's four numbers, or the host's own custom settings
void ApplyPlayRules()
{
    OnlineControl::PlayRules rules;
    if (!OnlineControl::Take(rules))
    {
        return;
    }
    const char* what = "the original rules";
    if (rules.mode == 1 && Rules::SetRoomRules({rules.numbers[0], rules.numbers[1], rules.numbers[2], rules.numbers[3]}))
    {
        what = "the room's rule set";
    }
    else if (rules.mode == 2 && Rules::SetRoomSnapshot(rules.custom))
    {
        what = "the host's custom settings";
    }
    else
    {
        if (rules.mode != 0)
        {
            std::fprintf(stderr, "[online] the rules the lobby sent (mode %d) do not fit this game's rows: the original rules are played\n", rules.mode);
        }
        Rules::ClearRoomRules();
    }
    std::fprintf(stderr, "[online] this game plays by %s\n", what);
}

// The ready mark: the rebindable key of the Controls tab (online_ready) puts it on and takes it off, while the waiting room is up; the lobby tells everyone in the room
bool g_ready = false;
void PollReady()
{
    const int presses = ps2_take_control_presses("online_ready");
    if (!Menus::WaitingRoomUp())
    {
        if (g_ready)
        {
            g_ready = false;
            OnlineControl::SetReady(false);
        }
        return;
    }
    if (presses > 0)
    {
        g_ready = presses % 2 == 1 ? !g_ready : g_ready;
        OnlineControl::SetReady(g_ready);
    }
}

// The panel, drawn inside the lobby's 2D pass (a box asked for outside it is lost: src/hud.h)
void Draw(Ps2Cpu* c)
{
    if (!Menus::WaitingRoomUp())
    {
        g_revealed = false;
        return;
    }
    const Lines lines = Describe();
    if (lines.ruleSet.empty())
    {
        return;
    }
    if (SelectPressed() || g_asked)
    {
        g_asked = false;
        g_revealed = !g_revealed;
        g_revealedAt = std::chrono::steady_clock::now();
    }
    if (g_revealed && std::chrono::steady_clock::now() - g_revealedAt > RevealTime)
    {
        g_revealed = false;
    }
    // The room's look: a dark box in a light blue edge, in the big window's lower right
    constexpr uint32_t Fill = Hud::Rgb(0, 10, 36), Edge = Hud::Rgb(78, 108, 230);
    const int bottom = PanelTop + 6 + 6 * LineHeight + 4;
    Hud::Box(c, TextLeft - 6, PanelTop, PanelRight, bottom, Edge);
    Hud::Box(c, TextLeft - 4, PanelTop + 2, PanelRight - 2, bottom - 2, Fill);
    int y = PanelTop + 6;
    for (const std::string* line : {&lines.ruleSet, &lines.partners, &lines.difficulty, &lines.players})
    {
        const size_t split = line->find('|');
        Hud::Text(c, TextLeft, y, Label, line->substr(0, split), FontSize);
        Hud::Text(c, ValueLeft, y, Value, line->substr(split + 1), FontSize);
        y += LineHeight;
    }
    // The ready marks, when the lobby told of them: how many of the room are ready, and the key that marks this player
    const std::vector<OnlineControl::Mark> marks = OnlineControl::Marks();
    if (!marks.empty())
    {
        int ready = 0;
        for (const OnlineControl::Mark& mark : marks)
        {
            ready += mark.ready;
        }
        char key[24] = "";
        ps2_control_name("online_ready", ps2_prompt_style(), key, sizeof key);
        const std::string label = std::strlen(key) > 0 && std::strlen(key) <= 3 ? std::string("Ready (") + key + ")" : "Ready";
        Hud::Text(c, TextLeft, y, Label, label, FontSize);
        Hud::Text(c, ValueLeft, y, g_ready ? Value : White, std::to_string(ready) + " of " + std::to_string(marks.size()), FontSize);
        y += LineHeight;
    }
    Hud::Text(c, TextLeft, y, Label, "Address", FontSize);
    Hud::Text(c, ValueLeft, y, g_revealed ? White : Hint, g_revealed ? Network::LobbyAddressText() : "Select: show", FontSize);
}

}

bool AddressRow(int& x0, int& y0, int& x1, int& y1)
{
    if (!Menus::WaitingRoomUp() || Describe().ruleSet.empty())
    {
        return false;
    }
    x0 = TextLeft;
    y0 = PanelTop + 6 + (OnlineControl::Marks().empty() ? 4 : 5) * LineHeight;
    x1 = PanelRight - 6;
    y1 = y0 + LineHeight;
    return true;
}

void ToggleAddress() { g_asked = true; }

void Use()
{
    LobbyTrace::SetListener([](bool sent, const Lobby::Frame& frame) {
        Feed(sent, frame);
        OnlineControl::Feed(sent, frame);
    });
    Hud::Add([](Ps2Cpu*) {
        ApplyPlayRules();
        PollReady();
    });
    Hud::AddLobby(Draw);
}
}
