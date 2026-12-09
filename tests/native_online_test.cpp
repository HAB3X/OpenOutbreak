// The Online screens (src/native_online.cpp) driven frame by frame with pad, keys and mouse, against a directory server on the loopback: the popup (HOST or
// JOIN), the JOIN page's servers, the HOST page, the hand-over to the game's own network code, and the one-line rule on the longest data. No game, no disc
// (the game's side is tests/online_stubs.h)
#include "online_stubs.h"

#include <unistd.h>

using namespace Online;

// The popup's rows (the window's two rows, from y 182) and the pages' lists (56, 26 apart)
static int PopupRowY(int index) { return 150 + 32 + index * 26 + 10; }
// JOIN's rows: 0 Join by address, 1 Refresh, 2 Help, 3 Playing as, 4 Show, 5 the header, 6 the PS2 server, 7 the test server
constexpr int JoinAddress = 0, JoinRefresh = 1, JoinHelp = 2, JoinName = 3, JoinShow = 4, JoinPs2 = 6, JoinTest = 7;
// HOST's rows: 0 the header, 1 Host on, 2 Playing as, 3 Address (this computer), 4 Custom settings (folded), 5 Host
constexpr int HostPlace = 1, HostName = 2, HostAddress = 3, HostCustom = 4, HostGo = 5;
constexpr int XRow = 300;

// The cursor's page (the order of NativeOnline::TestState: Menu, Browser, Host, Help, Lobby, Info) and its row
static NativeOnline::TestState Where() { return NativeOnline::Look(); }
enum { PageMenu, PageJoin, PageHost, PageHelp };

// A row of a list by the pad from the first: Down that many times
static void DownTo(int rows)
{
    for (int i = 0; i < rows; i++) Tap(Down);
}

int main()
{
    char folder[] = "/tmp/native_online_test_XXXXXX";
    if (mkdtemp(folder) == nullptr)
    {
        return 2;
    }
    UseFolder(folder);
    Rules::AddSettings();
    Rules::UseSinglePlay([]() { return false; });   // (network play)
    static const NativeOnline::Layout layout = {.game = Game::File2, .cancel = 0x5433D0};
    NativeOnline::Use(layout);

    Server server;
    ServerOptions options;
    options.name = "Test server";
    options.motd = "Welcome to the test";
    CHECK(server.Start(0, true, options));
    // The test server is on the player's list (as the settings file would have it)
    ServerEntry local;
    std::string problem;
    CHECK(AddServer("127.0.0.1:" + std::to_string(server.Port()), local, problem));

    // --- a player with no name is asked for one first; backing out leaves the popup
    CHECK(WaitFor("CHOOSE A NAME TO PLAY ONLINE"));
    CHECK(g_claimed);
    Tap(Cross);
    Frames(2);
    CHECK(!g_claimed);

    // --- the popup: HOST and JOIN in a window over the title, the pad ours
    CHECK(Has("NETWORK PLAY") && Has("HOST") && Has("JOIN"));
    CHECK(g_padCaptured && Where().page == PageMenu && Where().cursor == 0);
    Picture("p01-popup");

    // --- HOST with no name set: the name is asked for first (the keyboard's cursor starts on OK), then on to the HOST page
    Tap(Circle);
    Frames(2);
    CHECK(Has("CHOOSE A NAME TO PLAY ONLINE"));
    Tap(Up);       // the punctuation row
    Tap(Up);       // the digits' row: column 3 is "3"
    Tap(Circle);
    Frames(2);
    CHECK(Has("3"));
    Tap(Down);
    Tap(Down);     // the action row, column 3: OK
    Tap(Circle);
    Frames(2);
    CHECK(Username() == "3" && !g_claimed);
    CHECK(Where().page == PageHost && Has("HOST") && Has("Host on") && Has("This computer") && Has("Playing as: 3") == false);
    CHECK(Has("Playing as") && Has("Address") && Has("**********"));
    Picture("p02-host-page");
    // The address is hidden until chosen, and shows its own network address then; Copy puts it on the clipboard without showing it
    DownTo(HostAddress - HostPlace);   // (the header is skipped: the cursor starts on Host on)
    CHECK(!Has("Address: " + OwnAddress()) || OwnAddress().empty());
    Tap(Circle);
    Frames(2);
    CHECK(Has("Address: "));
    CHECK(!Has("Address: **********"));
    Tap(Right);
    Tap(Circle);
    Frames(2);
    CHECK(Has("Address copied") && g_clipboard == OwnAddress());
    Tap(Circle);   // the notice goes
    Frames(2);
    // The custom settings are folded; unfolded, they are the rules' rows, each changed with left and right (the room plays by them when its rule set is custom)
    CHECK(Has("Custom settings") && !Has("Enemy health"));
    Tap(Down);
    Tap(Circle);
    Frames(2);
    CHECK(Has("Virus gauge rise over time") && Has("Enemy health"));   // (the rest are below: the list scrolls)
    Tap(Down);
    CHECK(Has("x1"));
    Tap(Right);
    Frames(2);
    CHECK(Has("x1.5") && Rules::Snapshot()[0] == 3);
    Tap(Circle);   // choosing moves it on as well
    Frames(2);
    CHECK(Rules::Snapshot()[0] == 4);
    // Every row at every choice, on the one-line rule (each frame is measured as it is drawn)
    for (int row = 0; row < Rules::CustomRowCount(); row++)
    {
        for (int step = 0; step < 8; step++)
        {
            Tap(Right);
        }
        Tap(Down);
    }
    for (int row = 0; row < Rules::CustomRowCount(); row++)
    {
        Tap(Up);
    }
    Rules::Reset();
    Tap(Up);
    Tap(Circle);   // folded again
    Frames(2);
    CHECK(!Has("Enemy health"));
    Tap(Up);       // (back on the address row)
    // Left and right on "Host on" choose where: this computer, then the servers on the list
    Tap(Up);
    Tap(Up);
    CHECK(Where().cursor == HostPlace);
    Tap(Right);
    Frames(2);
    CHECK(Has("127.0.0.1") && !Has("Address: "));
    Tap(Right);
    Frames(2);
    CHECK(Has("This computer"));
    Tap(Cross);    // back to the popup
    Frames(2);
    CHECK(Where().page == PageMenu);

    // --- JOIN: the name can be changed, with the same checks
    Tap(Down);
    Tap(Circle);
    Frames(2);
    CHECK(Where().page == PageJoin && Has("JOIN") && Has("Join by address") && Has("Refresh") && Has("Help") && Has("Playing as") && !Has("Host a game") && !Has("Quick join"));
    CHECK(WaitFor("obsrv.org") && Has("PS2 lobby") && Has("own lobby"));
    CHECK(WaitFor("Test server") && Has("0 rooms"));
    Picture("p03-join-page");
    DownTo(JoinName);
    Tap(Circle);
    Frames(2);
    CHECK(Has("YOUR NAME") && g_claimed);
    Type("\b\r");   // (the entry starts with the name there is)
    Frames(2);
    CHECK(Has("A name is needed"));
    Type("Abc\xC3\xA9" "de");   // (the accented letter is not one the game's font draws: left out)
    Frames(2);
    CHECK(Has("Abcde"));
    Type("\b\b");
    Type("fghijklm");           // (only 8 letters fit: the rest is not taken)
    Frames(2);
    CHECK(Has("Abcfghij"));
    Picture("p04-name-typed");
    Tap(Cross);                 // back out: nothing set
    Frames(2);
    CHECK(!g_claimed && Username() == "3");
    Tap(Circle);
    Frames(2);
    Type("\bKevin\r");
    Frames(2);
    CHECK(Username() == "Kevin" && Has("Playing as") && Has("Kevin"));

    // --- Join by address: a bad address is refused in words; a good one joins the list
    Tap(Up);
    Tap(Up);
    Tap(Up);
    CHECK(Where().cursor == JoinAddress);
    Tap(Circle);
    Frames(2);
    CHECK(Has("SERVER ADDRESS"));
    Type("bad address\r");
    Frames(2);
    CHECK(Has("That is not an address"));
    Type("\b\b\b\b\b\b\b\b\b\b\b");
    Type("localhost:" + std::to_string(server.Port()) + "\r");
    Frames(2);
    CHECK(!g_claimed);
    CHECK(WaitFor("localhost:" + std::to_string(server.Port())));
    CHECK(Servers().size() == 3);
    Online::RemoveServer(Servers()[2]);   // (the list is the player's: taken off again)
    Tap(Down);
    Tap(Circle);   // Refresh
    Frames(2);

    // --- A click acts on what is under the pointer, not where the cursor was: hover one row, click another at once
    Hover(XRow, RowY(JoinRefresh));
    Frames(2);
    Hover(XRow, RowY(JoinRefresh));
    Click(XRow, RowY(JoinHelp));   // (no frame between the hover and the click)
    Frames(2);
    CHECK(Has("HELP WITH CONNECTING"));
    CHECK(Has("Open ports (UPnP)") && Has("On the same network") && Has("With a VPN"));   // (the sections fold: the first is open)
    Picture("p05-help");
    // Right click and the other buttons do nothing
    g_events.push_back({3, {0.5f, RowY(0) / 448.0f}});
    g_events.push_back({2, {0.5f, RowY(1) / 448.0f}});
    Frames(2);
    CHECK(Has("HELP WITH CONNECTING"));
    Tap(Cross);
    Frames(2);
    CHECK(Where().page == PageJoin && !Has("HELP WITH CONNECTING"));

    // --- Clicks near the edges: the top and bottom pixels of a row are that row's, the gap between two rows is nobody's
    Click(XRow, 56 + JoinShow * 26);        // the filter row's top edge: choosing it changes what is shown
    Frames(2);
    CHECK(Has("OpenOutbreak servers"));
    Click(XRow, 56 + JoinShow * 26 + 22);   // its bottom edge
    Frames(2);
    CHECK(Has("PS2 Outbreak servers"));
    Click(XRow, RowY(JoinShow));
    Frames(2);
    CHECK(Has("All servers"));
    Click(XRow, 56 + JoinShow * 26 - 2);    // the gap above (the row above ends 3 short of it): nobody's
    Frames(2);
    CHECK(Has("All servers"));
    // The right button does nothing; the wheel moves the cursor
    g_events.push_back({3, {0.5f, RowY(JoinPs2) / 448.0f}});
    Frames(2);
    CHECK(Where().page == PageJoin);

    // --- A server chosen: an OpenOutbreak server has a lobby of the game's own: the network setup is pointed at it (the disc's own ports on its address)
    CHECK(WaitFor("Test server"));
    Click(XRow, RowY(JoinTest));
    Frames(2);
    CHECK(g_originalCalls > 0 && Network::g_lobbyText == "127.0.0.1:8200:8590" && g_dns == "127.0.0.1");
    std::this_thread::sleep_for(std::chrono::milliseconds(1200));   // (a new visit to the row comes later than the title's own steps)

    // --- Back in: the PS2 servers' way hands over with their DNS and no lobby of ours, and the room rules of the last room are put aside
    Frames(3);
    CHECK(WaitFor("NETWORK PLAY"));
    Tap(Down);
    Tap(Circle);
    Frames(2);
    CHECK(WaitFor("obsrv.org"));
    for (int i = 0; i < JoinPs2 - JoinAddress - 1; i++) Tap(Down);   // (the header is skipped)
    Tap(Circle);
    Frames(2);
    CHECK(g_dns == "208.72.237.31" && Network::g_lobbyText.empty());
    CHECK(!Rules::RoomRulesSet());
    std::this_thread::sleep_for(std::chrono::milliseconds(1200));

    // --- HOST on a server of the list: the same hand-over, the lobby the server's
    CHECK(WaitFor("NETWORK PLAY"));
    Tap(Circle);   // HOST
    Frames(2);
    CHECK(Where().page == PageHost);
    Tap(Right);    // the test server (its name is its address until it has answered)
    Frames(2);
    CHECK(Has("127.0.0.1"));
    DownTo(HostGo - 1 - HostPlace);   // (no address row for a server)
    CHECK(Where().cursor == HostGo - 1);
    Tap(Circle);
    Frames(2);
    CHECK(Network::g_lobbyText == "127.0.0.1:8200:8590");
    std::this_thread::sleep_for(std::chrono::milliseconds(1200));

    // --- Back from the popup: the title's own "back to the menu" is called, the pad let go
    CHECK(WaitFor("NETWORK PLAY"));
    const int cancelsBefore = g_cancelCalls;
    g_pad = Cross;
    Frame();       // (the game's title takes over after this: no more frames of ours)
    g_pad = 0;
    CHECK(g_cancelCalls == cancelsBefore + 1 && g_cancelAddress == 0x5433D0 && !g_padCaptured);
    std::this_thread::sleep_for(std::chrono::milliseconds(1200));

    // --- The one-line rule on the longest data the screens take: a server and a name at their longest, every page, every help section open. Every frame is
    // checked as it is drawn (online_stubs.h): a text longer than its box fails the test
    CHECK(WaitFor("NETWORK PLAY"));
    SetUsername("WWWWWWWW", problem);
    ServerEntry wide;
    CHECK(AddServer("wwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwww:8700", wide, problem));
    Tap(Circle);
    Frames(3);
    for (int row = 0; row < 6; row++) { Tap(Right); Tap(Down); }
    for (int row = 0; row < 6; row++) Tap(Up);
    Tap(Cross);
    Frames(2);
    Tap(Down);
    Tap(Circle);
    Frames(3);
    for (int row = 0; row < 12; row++) { Tap(Down); }
    for (int row = 0; row < 12; row++) { Tap(Up); }
    Tap(Down);
    Tap(Down);
    Tap(Circle);   // Help
    Frames(2);
    for (int pass = 0; pass < 2; pass++)
    {
        for (int row = 0; row < 7; row++)
        {
            Tap(Circle);   // folds or unfolds the section under the cursor
            for (int down = 0; down < 12; down++) Tap(Down);
            for (int up = 0; up < 12; up++) Tap(Up);
            Tap(Down);
        }
    }
    Online::RemoveServer(wide);

    std::remove((std::string(folder) + "/online.txt").c_str());
    rmdir(folder);
    if (g_failures == 0)
    {
        std::printf("native_online_test: all passed\n");
    }
    return g_failures == 0 ? 0 : 1;
}
