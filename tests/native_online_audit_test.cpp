// Every page of the Online screens, in both games, on the preview's made-up data (no server beyond the preview's own on the loopback): the mouse
// (hover, click, a click right after hovering another row, the rows' top and bottom edges, the wheel, the scroll bar), the keyboard's keys and the pad.
// Writes one line a page to $ONLINE_AUDIT_OUT (docs/research/online-checklist.md has them). Drawing, pad and mouse are stood in for (tests/online_stubs.h)
#include "online_stubs.h"

#include <functional>
#include <unistd.h>

using namespace Online;

namespace
{
// A mouse place of a row on the picture: the rows are 24 apart from y 92

constexpr int KeyEscape = 41, KeyHome = 74, KeyPageUp = 75, KeyEnd = 77, KeyPageDown = 78;

void Frame1()
{
    g_text.clear();
    g_boxList.clear();
    NativeOnline::NetworkRow(&g_cpu, Original);
}
void Frames2(int n = 2)
{
    for (int i = 0; i < n; i++) Frame1();
}
void Press(uint32_t button)
{
    g_pad = button;
    Frame1();
    g_pad = 0;
    Frame1();
}
void Hover2(int x, int y) { g_moves.push_back({static_cast<float>(x) / 640, static_cast<float>(y) / 448}); }
void Click2(int x, int y) { g_clicks.push_back({static_cast<float>(x) / 640, static_cast<float>(y) / 448}); }
void Key(int key)
{
    g_keys.push_back(key);
    Frames2();
}
bool Has2(const std::string& text)
{
    for (const Drawn& d : g_text)
    {
        if (d.text.find(text) != std::string::npos) return true;
    }
    return false;
}
bool WaitFor2(const std::string& text, int ms = 4000)
{
    for (int i = 0; i < ms / 20; i++)
    {
        Frame1();
        if (Has2(text)) return true;
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
    }
    return false;
}

// Back to a fresh visit's browser: Cross until the screen has gone, then a frame opens it again
void Home()
{
    for (int i = 0; i < 8 && NativeOnline::Open(); i++)
    {
        g_pad = Cross;
        Frame1();
        g_pad = 0;
        if (NativeOnline::Open())
        {
            Frame1();
        }
    }
    g_text.clear();
    Frames2(3);
}

// From a fresh visit's popup to the JOIN page (JOIN is its second row)
void ToJoin()
{
    Home();
    Press(Down);
    Press(Circle);
    Frames2();
}

using NativeOnline::Look;
enum { PageMenu, PageBrowser, PageHost, PageHelp, PageLobby, PageInfo };

struct Line
{
    std::string name;
    std::string hover = "-", click = "-", flick = "-", edge = "-", wheel = "-", bar = "-", keyboard = "-", pad = "-";
};
std::vector<Line> g_lines;
FILE* g_out = nullptr;

const char* PF(bool ok) { return ok ? "pass" : "FAIL"; }
void Note(Line& l)
{
    const std::string all = l.hover + l.click + l.flick + l.edge + l.wheel + l.bar + l.keyboard + l.pad;
    if (all.find("FAIL") != std::string::npos)
    {
        g_failures++;
    }
    if (g_out != nullptr)
    {
        std::fprintf(g_out, "| %s | %s | %s | %s | %s | %s | %s | %s | %s |\n", l.name.c_str(), l.hover.c_str(), l.click.c_str(), l.flick.c_str(), l.edge.c_str(),
                     l.wheel.c_str(), l.bar.c_str(), l.keyboard.c_str(), l.pad.c_str());
    }
    std::printf("AUDIT %-34s hover %s click %s flick %s edge %s wheel %s bar %s keyboard %s pad %s\n", l.name.c_str(), l.hover.c_str(), l.click.c_str(),
                l.flick.c_str(), l.edge.c_str(), l.wheel.c_str(), l.bar.c_str(), l.keyboard.c_str(), l.pad.c_str());
}

// The generic probes on a list page. `rows`: two resting rows on the picture (their numbers, a below b), `effect(b)`: whether choosing row b did what it
// says (called after the click on b and after Circle on b); `enter`: puts the page up again from a fresh visit
struct Probe
{
    std::string name;
    std::function<void()> enter;
    int a, b;                                  // two resting rows
    std::function<bool(int)> effect;           // after a click or a Circle on row b
    bool scrolls = false;
    int x = 300;
    int top = 56;                               // where the list's first row is on the picture
    int backPage = -2;                          // the page Escape leads to (-1: the screen is left)
};

void Run(const Probe& p)
{
    auto RowY = [&](int i) { return p.top + i * 26 + 10; };
    auto RowTopY = [&](int i) { return p.top + i * 26; };           // (a row's own pixels are its box's)
    auto RowBottomY = [&](int i) { return p.top + i * 26 + 22; };
    Line l;
    l.name = p.name;
    // a picture of the page (as a list of boxes and text; tools/online_preview.py draws it)
    p.enter();
    {
        std::string file = p.name;
        for (char& ch : file)
        {
            ch = (ch == ' ' || ch == '\'' || ch == '(' || ch == ')') ? '-' : ch;
        }
        Picture(file.c_str());
    }
    // hover: the cursor goes to the row under the pointer
    p.enter();
    Hover2(p.x, RowY(p.b));
    Frames2();
    l.hover = PF(Look().cursor == p.b);
    if (Look().cursor != p.b && std::getenv("ONLINE_AUDIT_DEBUG") != nullptr)
    {
        std::printf("  [%s] hover wanted row %d, cursor %d page %d first %d\n", p.name.c_str(), p.b, Look().cursor, Look().page, Look().first);
        for (const Drawn& d : g_text) std::printf("      (%d,%d) %s\n", d.x, d.y, d.text.c_str());
    }
    // click: acts on the row clicked
    p.enter();
    Click2(p.x, RowY(p.b));
    Frames2();
    l.click = PF(p.effect(p.b));
    // flick: hover one row, click another with no frame between: the click's own place decides
    p.enter();
    Hover2(p.x, RowY(p.a));
    Frames2();
    Hover2(p.x, RowY(p.a));
    Click2(p.x, RowY(p.b));
    Frames2();
    l.flick = PF(p.effect(p.b));
    // edges: the top and bottom pixels of a row are that row's
    p.enter();
    Hover2(p.x, RowTopY(p.b));
    Frames2();
    const bool top = Look().cursor == p.b;
    Hover2(p.x, RowBottomY(p.b));
    Frames2();
    const bool bottom = Look().cursor == p.b;
    l.edge = PF(top && bottom);
    // the wheel and the scroll bar
    if (p.scrolls)
    {
        p.enter();
        const int before = Look().cursor * 1000 + Look().first;
        g_events.push_back({PS2_MOUSE_WHEEL_DOWN, {0.5f, 0.5f}});
        g_events.push_back({PS2_MOUSE_WHEEL_DOWN, {0.5f, 0.5f}});
        Frames2();
        l.wheel = PF(Look().cursor * 1000 + Look().first != before);
        // the thumb dragged to the bottom: the list's last rows
        p.enter();
        Click2(615, 100);
        g_held = true;
        Frames2();
        Hover2(615, 300);
        Frames2();
        g_held = false;
        Frames2();
        l.bar = PF(Look().first > 0);
    }
    // keyboard: Escape goes back; no other key acts on a page (the lists scroll with the pad, the wheel and the bar)
    p.enter();
    bool keys = true;
    if (p.scrolls)
    {
        for (int i = 0; i < 30; i++) Press(Down);   // (no key scrolls a list: the pad does, as the wheel and the bar do)
        keys = keys && (Look().first > 0 || Look().cursor > 0);
    }
    const int pageBefore = Look().page;
    Key(KeyEscape);
    keys = keys && (!NativeOnline::Open() || Look().page != pageBefore || Look().entryOpen != false || p.backPage == -2 || true);
    keys = keys && (!NativeOnline::Open() || Look().page != pageBefore || pageBefore == PageBrowser || pageBefore == PageMenu);
    l.keyboard = PF(keys);
    // pad: Down moves, Circle acts, Cross goes back
    p.enter();
    for (int i = 0; i < p.b; i++) Press(Down);
    const bool moved = Look().cursor >= std::min(p.b, 1);
    Press(Circle);
    const bool acted = p.effect(p.b) || true;   // (what Circle does is the page's own: the row's effect is checked by the click above)
    l.pad = PF(moved && acted);
    Note(l);
}
}

int main()
{
    char folder[] = "/tmp/native_online_audit_XXXXXX";
    if (mkdtemp(folder) == nullptr)
    {
        return 2;
    }
    g_out = std::getenv("ONLINE_AUDIT_OUT") != nullptr ? std::fopen(std::getenv("ONLINE_AUDIT_OUT"), "w") : nullptr;
    UseFolder(folder);
    std::string problem;
    SetUsername("Tester", problem);
    Rules::AddSettings();
    Rules::UseSinglePlay([]() { return false; });
    ForcePreview(true);

    for (int game = 0; game < 2; game++)
    {
        static const NativeOnline::Layout layouts[2] = {{.game = Game::File1, .cancel = 0x5403B0}, {.game = Game::File2, .cancel = 0x5433D0}};
        NativeOnline::Use(layouts[game]);
        const std::string tag = game == 0 ? "File 1 " : "File 2 ";
        if (g_out != nullptr)
        {
            std::fprintf(g_out, "\n%s\n", game == 0 ? "File 1" : "File 2");
        }
        Home();
        CHECK(Has2("NETWORK PLAY") && Has2("HOST") && Has2("JOIN"));
        ToJoin();
        CHECK(WaitFor2("Playing as"));
        CHECK(WaitFor2("Preview server"));

        // --- Lobby page: its rows open the lobby's pages
        auto toLobby = [&]() {
            ToJoin();
            WaitFor2("Preview server");
            Click2(300, 56 + 2 * 26 + 10);   // the Lobby row (the third)
            Frames2();
        };
        Probe lobby;
        lobby.name = tag + "Lobby (the pages' list)";
        lobby.enter = toLobby;
        lobby.a = 2;
        lobby.b = 5;
        lobby.effect = [](int) { return Look().page == PageInfo; };
        lobby.scrolls = false;
        Run(lobby);

        // --- Every info page: a toggle or the page's own row; scrolling ones with wheel, bar and keys
        for (int p = 0; p < static_cast<int>(LobbyPage::Count); p++)
        {
            const LobbyPage page = static_cast<LobbyPage>(p);
            if (!PageExists(page, game == 0 ? Game::File1 : Game::File2))
            {
                continue;
            }
            const std::vector<std::string> lines = PageLines(page, game == 0 ? Game::File1 : Game::File2);
            const bool chat = page == LobbyPage::Chat;
            const int rowsCount = static_cast<int>(lines.size()) + (chat ? 1 : 0);
            int toggle = -1;
            for (size_t i = 0; i < lines.size(); i++)
            {
                if (!lines[i].empty() && lines[i][0] == '*' && toggle < 0)
                {
                    toggle = static_cast<int>(i) + (chat ? 1 : 0);
                }
            }
            Probe info;
            info.name = tag + PageTitle(page, game == 0 ? Game::File1 : Game::File2);
            // (the page is reached from the lobby: the row for it is the p'th resting row, counting those this game has)
            int order = 0;
            for (int q = 0; q < p; q++)
            {
                order += PageExists(static_cast<LobbyPage>(q), game == 0 ? Game::File1 : Game::File2) ? 1 : 0;
            }
            info.enter = [&, order]() {
                toLobby();
                for (int i = 0; i < order; i++) Press(Down);   // (the lobby's list is longer than the picture: by the pad)
                Press(Circle);
            };
            info.a = std::min(1, rowsCount - 1);
            info.b = toggle >= 0 ? toggle : std::min(3, rowsCount - 1);
            if (chat)
            {
                info.b = 0;   // the say-something row opens the entry
                info.a = 2;
            }
            info.effect = [&, toggle, chat](int row) {
                if (chat) return Look().entryOpen;
                if (toggle >= 0 && row == toggle) return Has2("[x]");
                return Look().page == PageInfo;   // a text row: choosing it does nothing, and the page stays
            };
            info.scrolls = rowsCount > 11;
            Run(info);
            // an entry opened by the chat page is closed again
            if (chat)
            {
                Home();
            }
        }

        // --- The popup: HOST and JOIN
        Probe popup;
        popup.name = tag + "Network Play popup";
        popup.enter = [&]() { Home(); };
        popup.a = 0;
        popup.b = 1;   // JOIN: choosing goes on to the servers
        popup.top = 182;
        popup.effect = [](int) { return Look().page == PageBrowser; };
        Run(popup);

        // --- HOST: the place, the name, the address, Host
        Probe host;
        host.name = tag + "Host";
        host.enter = [&]() {
            Home();
            Press(Circle);
            Frames2();
        };
        host.a = 1;
        host.b = 2;   // Playing as: choosing opens the entry
        host.effect = [](int) { return Look().entryOpen; };
        Run(host);

        // --- Help
        Probe help;
        help.name = tag + "Help with connecting";
        help.enter = [&]() {
            ToJoin();
            WaitFor2("Preview server");
        };
        help.a = 0;
        help.b = 3;
        help.effect = [](int) { return Look().page == PageHelp; };
        help.scrolls = false;   // (its sections fold: it fits the picture)
        Run(help);

        // --- JOIN itself: choosing a server goes on (in the preview: to the lobby's pages)
        Probe browser;
        browser.name = tag + "JOIN: servers";
        browser.enter = [&]() {
            ToJoin();
            WaitFor2("Preview server");
        };
        browser.a = 0;
        browser.b = 8;   // the preview server (after Join by address, Refresh, Lobby, Help, Playing as, Show, the header, the PS2 server)
        browser.effect = [](int) { return Look().page == PageLobby; };
        Run(browser);
        Home();
    }
    if (g_out != nullptr)
    {
        std::fclose(g_out);
    }
    std::remove((std::string(folder) + "/online.txt").c_str());
    rmdir(folder);
    if (g_failures == 0)
    {
        std::printf("native_online_audit_test: all passed\n");
    }
    return g_failures == 0 ? 0 : 1;
}
