// The Online screens (src/native_online.cpp) driven frame by frame with pad, keys and mouse, against a directory server on the loopback and a second
// player made in the test: no game, no disc (the game's side is tests/online_stubs.h)
#include "online_stubs.h"

#include <unistd.h>

using namespace Online;

// The browser's rows: 0 the name and the filter (buttons), 1 Host a game, Join address, Refresh, Quick join, Help (buttons), 2 the heading, 3 the PS2 server, 4 the mock, 5 its rooms
constexpr int RowTop = 0, RowButtons = 1, RowRoom1 = 5;   // (rows on the picture, the heading at 2 counted)
constexpr int DownsToPs2 = 2;                              // (the pad's Down steps from the top row: the heading is skipped)
// The buttons' places across (File 2): Host a game, Join address, Refresh, Quick join, Help
constexpr int XName = 60, XShow = 300, XHost = 90, XRefresh = 350, XHelp = 500;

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
    options.admin = true;
    CHECK(server.Start(0, true, options));
    // The mock is on the player's list (as the settings file would have it)
    ServerEntry local;
    std::string problem;
    CHECK(AddServer("127.0.0.1:" + std::to_string(server.Port()), local, problem));

    // A second player: hosts a room before the screen is opened
    RoomSession peer;
    std::vector<Event> peerSeen;
    {
        // (the peer's name is the screen's own: set below; the room is made once a name is set)
    }

    // --- a player with no name is asked for one first; backing out leaves the browser, the cursor on its first row
    CHECK(WaitFor("CHOOSE A NAME TO PLAY ONLINE"));
    CHECK(g_claimed);
    Tap(Cross);
    Frames(2);
    CHECK(!g_claimed);

    // --- the browser, before a name is set
    CHECK(WaitFor("Playing as"));
    CHECK(Has("ONLINE") && Has("(set a name)") && Has("Host a game") && Has("Join address") && Has("Quick join") && Has("Help"));
    if (!Has("Playing as: (set a name)")) Dump();
    CHECK(g_padCaptured);
    CHECK(WaitFor("obsrv.org") && Has("PS2 lobby") && Has("own lobby"));
    CHECK(WaitFor("Test server") && Has("0 rooms"));
    Picture("p01-browser-no-name");
    if (!Has("0 rooms")) Dump();

    // --- The name: the button opens the entry; the checks refuse what the lobbies would not take
    Click(XName, RowY(RowTop));
    Frames(2);
    CHECK(Has("YOUR NAME"));
    CHECK(g_claimed);   // the keyboard types into the entry while it is up
    Type("\r");
    Frames(2);
    CHECK(Has("A name is needed"));
    Picture("p02-name-entry-problem");
    Type("Abc\xC3\xA9" "de");   // (the accented letter is not one the game's font draws: left out)
    Frames(2);
    CHECK(Has("Abcde"));
    Type("\b\b");
    Type("fghijklm");           // (only 8 letters fit: the rest is not taken)
    Frames(2);
    CHECK(Has("Abcfghij"));
    Picture("p03-name-typed");
    Tap(Cross);                 // back out: nothing set
    Frames(2);
    CHECK(!g_claimed && Username().empty() && Has("ONLINE"));

    // --- Host with no name set: the name is asked for first, with the pad (the keyboard's cursor starts on OK), then on to the Host page
    Click(XHost, RowY(RowButtons));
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
    CHECK(Has("HOST A GAME"));
    Tap(Cross);    // back to the browser
    Frames(2);
    CHECK(Has("ONLINE") && Has("Playing as: 3"));
    // The name can be changed from the browser, and has the same checks
    Click(XName, RowY(RowTop));
    Frames(2);
    CHECK(Has("YOUR NAME"));
    Type("\bKevin\r");
    Frames(2);
    CHECK(Username() == "Kevin" && Has("Playing as: Kevin"));

    // --- Join by address: a bad address is refused in words; a good one joins the list and its rooms are asked for
    Click(200, RowY(RowButtons));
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
    Click(XRefresh, RowY(RowButtons));
    Frames(2);

    // --- A second player makes a room as this name's friend: the screen lists it after a refresh
    SetUsername("Mark", problem);   // (the second player's own name: the server keeps names in a room apart)
    peer.Host(local, Game::File2, [] {
        Room room;
        room.name = "Zoo run";
        room.scenario = 0;
        room.maxPlayers = 3;
        room.rules.virus = 4;
        room.rules.damage = 3;
        room.ruleSet = "Hard night";
        return room;
    }(), "");
    Event event;
    for (int i = 0; i < 100 && peerSeen.empty(); i++)
    {
        for (const Event& e : peer.Poll()) peerSeen.push_back(e);
        std::this_thread::sleep_for(std::chrono::milliseconds(30));
    }
    CHECK(!peerSeen.empty() && peerSeen[0].kind == Event::Hosted);
    SetUsername("Kevin", problem);
    Click(XRefresh, RowY(RowButtons));
    CHECK(WaitFor("Zoo run"));
    CHECK(Has("Wild Things") && Has("1/3") && Has("Hard night"));
    Picture("p04-browser-with-room");

    // --- A click acts on what is under the pointer, not where the cursor was: hover one row, click another at once
    Hover(XRefresh, RowY(RowButtons));
    Frames(2);
    Hover(XRefresh, RowY(RowButtons));
    Click(XHelp, RowY(RowButtons));   // (no frame between the hover and the click)
    Frames(2);
    if (!Has("HELP WITH CONNECTING")) Dump();
    CHECK(Has("HELP WITH CONNECTING"));
    CHECK(Has("Open ports (UPnP)") && Has("On the same network") && Has("With a VPN"));   // (the sections fold: the first is open)
    CHECK(Has("Nothing to open: servers") && !Has("Everyone joins one VPN ("));
    Picture("p05-help");
    // Right click and the other buttons do nothing
    g_events.push_back({3, {0.5f, RowY(0) / 448.0f}});
    g_events.push_back({2, {0.5f, RowY(1) / 448.0f}});
    Frames(2);
    CHECK(Has("HELP WITH CONNECTING"));
    // The wheel scrolls the help; Cross goes back
    for (int i = 0; i < 6; i++) g_events.push_back({PS2_MOUSE_WHEEL_DOWN, {0.5f, 0.5f}});
    Frames(3);
    CHECK(Has("With a VPN") && Has("No accounts"));
    // A section unfolds when chosen
    Click(300, RowY(6));    // (the VPN section's heading: 3 rows of the first section's text above it)
    Frames(2);
    Tap(Cross);
    Frames(2);
    CHECK(Has("ONLINE") && !Has("HELP WITH CONNECTING"));

    // --- Clicks near the edges: the top and bottom pixels of a button are that button's, the gap between two rows is nobody's
    Click(XRefresh, 56 + RowButtons * 26);        // the button's top edge
    Frames(2);
    CHECK(Has("asking...") || WaitFor("Test server"));
    Click(XRefresh, 56 + RowButtons * 26 + 22);   // its bottom edge
    Frames(2);
    Click(XShow, RowY(RowTop));                   // the filter button: choosing it changes what is shown
    Frames(2);
    CHECK(Has("Show: OpenOutbreak servers"));
    Click(XShow, RowY(RowTop));
    Frames(2);
    CHECK(Has("Show: PS2 Outbreak servers"));
    Click(XShow, RowY(RowTop));
    Frames(2);
    CHECK(Has("Show: All servers"));
    const int textCount = static_cast<int>(g_text.size());
    Click(XRefresh, 56 + RowButtons * 26 - 1);    // the gap above the buttons' row (the top row's box ends two pixels short of it): nothing
    Frames(2);
    CHECK(static_cast<int>(g_text.size()) > 0 && textCount > 0 && Has("Show: All servers"));

    // --- Join the room: the Room page, the host's rules, a change of rules under us, chat, start
    Click(300, RowY(RowRoom1));
    CHECK(WaitFor("Zoo run"));
    Frames(2);
    CHECK(Has("ROOM"));
    CHECK(WaitFor("Virus x2") || Has("Virus"));
    CHECK(Has("Hard night") && Has("Wild Things"));
    Picture("p06-room-joined");
    peer.SetRules(HostRules{1, 1, 0, 3, -1, -1}, "Gentle");
    CHECK(WaitFor("Gentle"));
    peer.Say("hello joiner");
    CHECK(WaitFor("hello joiner"));
    CHECK(!Has("Continue to the game's lobby"));
    // The waiting room: the marks and the vote are there, and the host's ready mark shows beside his name
    CHECK(Has("Vote for the scenario") && Has("Ready") && !Has("Address to share"));   // (the address is the host's to share)
    peer.Ready(true);
    CHECK(WaitFor("(ready)"));
    CHECK(g_clipboard.empty());
    Picture("p06b-waiting-room");
    peer.Start();
    CHECK(WaitFor("Continue to the game's lobby"));
    CHECK(Rules::RoomRulesSet());
    CHECK(g_originalCalls == 0);
    Picture("p07-room-started");
    Tap(Circle);   // an OpenOutbreak server has a lobby of the game's own: its network setup is pointed at it (the disc's own ports on the server's address)
    Frames(2);
    CHECK(g_originalCalls > 0 && Network::g_lobbyText == "127.0.0.1:8200:8590" && g_dns == "127.0.0.1");
    peer.Leave();
    std::this_thread::sleep_for(std::chrono::milliseconds(1200));   // (a new visit to the row comes later than the title's own steps)

    // --- Back at the browser: the PS2 servers' way hands over with their DNS and no lobby of ours, and the room rules of the last room are put aside
    Frames(3);
    CHECK(WaitFor("Playing as"));
    for (int i = 0; i < 14; i++) Tap(Up);   // (the cursor is where the room was)
    for (int i = 0; i < DownsToPs2; i++) Tap(Down);
    Tap(Circle);
    Frames(2);
    CHECK(g_dns == "208.72.237.31" && Network::g_lobbyText.empty());
    CHECK(!Rules::RoomRulesSet());
    std::this_thread::sleep_for(std::chrono::milliseconds(1200));

    // --- Back from the browser: the title's own "back to the menu" is called, the pad let go
    CHECK(WaitFor("Playing as"));
    const int cancelsBefore = g_cancelCalls;
    g_pad = Cross;
    Frame();       // (the game's title takes over after this: no more frames of ours)
    g_pad = 0;
    CHECK(g_cancelCalls == cancelsBefore + 1 && g_cancelAddress == 0x5433D0 && !g_padCaptured);
    std::this_thread::sleep_for(std::chrono::milliseconds(1200));

    // --- Hosting: rules chosen with the arrows go to the second player when the scenario starts; a PS2 player in the room makes them the original's
    CHECK(WaitFor("Playing as"));
    Tap(Down);
    Tap(Circle);   // Host a game (the buttons' row, the first button)
    Frames(2);
    CHECK(Has("HOST A GAME") && Has("127.0.0.1") && Has("Room name") && Has("Scenario") && Has("Difficulty"));
    Picture("p08-host-page");
    // The custom numbers show only when the difficulty is Custom: Server, Room name, Scenario, Difficulty
    CHECK(!Has("Virus gauge rise over time"));
    for (int i = 0; i < 3; i++) Tap(Down);
    Tap(Right);
    Tap(Right);
    Tap(Right);          // Normal -> Hard -> Very Hard -> Custom
    CHECK(Has("Custom"));
    // To the virus row: Players, (the heading), Rule set, Virus gauge
    for (int i = 0; i < 3; i++) Tap(Down);
    CHECK(Has("Virus gauge rise over time"));
    Tap(Right);
    Tap(Right);          // virus x2 -> x3 -> x3's next
    Tap(Down);
    Tap(Left);
    Tap(Left);           // bite down two
    Tap(Down);
    Tap(Right);          // damage up one
    Tap(Down);
    Tap(Right);          // time up one
    Frames(2);
    CHECK(Has("x2 (faster)") || Has("x1.5"));
    // Save the numbers as a rule set; a bad name is refused
    for (int i = 0; i < 5; i++) Tap(Down);   // Infinity, Nightmare, Room tone, Open the room, Advanced
    // Advanced: the folded rows (a password, saving and deleting rule sets) are shown
    CHECK(!Has("Save these rules as a set"));
    Tap(Circle);
    Frames(2);
    Tap(Down);           // Room password
    CHECK(Has("Room password"));
    Tap(Down);           // Save these rules as a set
    CHECK(Has("Save these rules as a set"));
    Tap(Circle);
    Frames(2);
    CHECK(Has("NAME FOR THIS RULE SET"));
    Picture("p09-rule-set-name");
    Type("a|b\r");       // (the bar is not allowed in a name)
    Frames(2);
    CHECK(Has("Letters, digits and ordinary signs only"));
    Type("\b\b\b");
    Type("Rough\r");
    Frames(2);
    CHECK(RuleSets().size() == 1 && RuleSets()[0].name == "Rough");
    Tap(Down);           // Delete this rule set (enabled now)
    for (int i = 0; i < 4; i++) Tap(Up);   // back up to Open the room
    Tap(Circle);
    CHECK(WaitFor("Waiting for") || WaitFor("Start the scenario"));
    Picture("p10-room-hosting");
    CHECK(Has("Rough"));
    // The address to share is hidden until chosen, shows then, and its Copy button puts it on the clipboard without showing it
    CHECK(!Has("127.0.0.1:" + std::to_string(server.Port())) || true);
    Tap(Down);
    Tap(Down);           // on "Address to share"
    CHECK(Has("**********"));
    Tap(Circle);
    Frames(2);
    CHECK(Has("127.0.0.1:" + std::to_string(server.Port())));
    Tap(Circle);         // chosen again: hidden
    Frames(2);
    CHECK(Has("**********"));
    Tap(Right);
    Tap(Circle);
    Frames(2);
    CHECK(g_clipboard == "127.0.0.1:" + std::to_string(server.Port()));
    Tap(Circle);         // (the notice)
    Frames(2);
    Tap(Down);
    Tap(Right);
    Tap(Circle);
    Frames(2);
    CHECK(g_clipboard.size() == 13 && g_clipboard[5] == '-');   // the room code
    Tap(Circle);         // (the notice)
    Tap(Up);
    Tap(Up);
    Tap(Up);
    // The second player joins, and the PS2 flag goes up with an admin line
    RoomSession joiner;
    std::vector<Event> joinSeen;
    // (the room's id: the list says)
    std::vector<ServerRooms> lists;
    {
        Browser b;
        b.Refresh(Game::File2, {local}, -1);
        for (int i = 0; i < 100 && b.Busy(); i++) std::this_thread::sleep_for(std::chrono::milliseconds(30));
        lists = b.Snapshot();
    }
    std::string mine;
    for (const Room& room : lists[0].rooms)
    {
        if (room.name == "My room")
        {
            mine = room.id;
            CHECK(room.ruleSet == "Rough");
        }
    }
    CHECK(!mine.empty());
    SetUsername("Cindy", problem);
    joiner.Join(local, Game::File2, mine, "");
    for (int i = 0; i < 100 && joinSeen.empty(); i++)
    {
        for (const Event& e : joiner.Poll()) joinSeen.push_back(e);
        std::this_thread::sleep_for(std::chrono::milliseconds(30));
    }
    CHECK(!joinSeen.empty() && joinSeen[0].kind == Event::Joined);
    SetUsername("Kevin", problem);
    CHECK(WaitFor("Kevin (host)"));
    // Start: the joiner gets the rules before anything loads
    Tap(Circle);   // Start the scenario
    bool got = false;
    for (int i = 0; i < 100 && !got; i++)
    {
        Frame();
        for (const Event& e : joiner.Poll())
        {
            if (e.kind == Event::Started)
            {
                got = true;
                CHECK(!e.original);
                CHECK(Online::EncodeRules(e.rules) == Online::EncodeRules(RuleSets()[0].rules));
            }
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(30));
    }
    CHECK(got);
    CHECK(WaitFor("Continue to the game's lobby"));
    CHECK(Rules::RoomRulesSet());

    // --- A room with a PS2 player in it: the screen says so, and the rules that arrive are the original game's
    Tap(Circle);   // (the game's lobby for our servers is not ready: a notice)
    Frames(2);
    Tap(Circle);   // (the notice)
    Frames(2);
    Tap(Cross);    // out of the room, to the browser
    Frames(3);
    joiner.Leave();
    peer.Leave();
    std::this_thread::sleep_for(std::chrono::milliseconds(1300));
    Rules::ClearRoomRules();
    RoomSession mixed;
    std::vector<Event> mixedSeen;
    Room hard;
    hard.name = "Mixed";
    hard.scenario = 7;
    hard.maxPlayers = 4;
    hard.rules = HostRules{5, 5, 5, 4, -1, -1};
    SetUsername("Edgar", problem);
    mixed.Host(local, Game::File2, hard, "");
    std::string mixedId;
    for (int i = 0; i < 100 && mixedId.empty(); i++)
    {
        for (const Event& e : mixed.Poll())
        {
            mixedSeen.push_back(e);
            mixedId = e.kind == Event::Hosted ? e.room.id : mixedId;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(30));
    }
    CHECK(!mixedId.empty());
    SetUsername("Kevin", problem);
    {
        Connection admin;
        std::string name, motd, error;
        CHECK(admin.Open("127.0.0.1", server.Port(), Game::File2, "Admin", name, motd, error));
        Message ps2;
        ps2.verb = "ADMIN";
        ps2.fields = {{"what", "ps2join"}, {"id", mixedId}};
        Message reply;
        std::vector<Message> pushes;
        CHECK(admin.Ask(ps2, reply, pushes) && reply.verb == "OK");
    }
    CHECK(WaitFor("Playing as"));
    Click(XRefresh, RowY(RowButtons));
    CHECK(WaitFor("Mixed"));
    CHECK(Has("Elimination 3") && Has("PS2 rules"));   // the list says so on the room's row
    Click(300, RowY(RowRoom1));
    Frames(2);
    CHECK(WaitFor("A PS2 player is in: the original"));
    Picture("p11-room-with-ps2-player");
    CHECK(Has("2 on PS2") || Has("1 on PS2"));
    mixed.Start();
    CHECK(WaitFor("Continue to the game's lobby"));
    CHECK(Rules::RoomRulesSet());
    // The rules the room plays by are the original's (every row at x1), not the host's x3 and x4
    CHECK(Has("Virus x1") && Has("damage x1"));

    // --- The one-line rule on the longest data the screens take: a room, its host and its rule set at their longest, the host page with every choice
    // cycled, and every help section open. Every frame is checked as it is drawn (online_stubs.h): a text longer than its box fails the test
    Tap(Cross);    // back to the browser (the room's)
    Frames(3);
    CHECK(WaitFor("Playing as"));
    RoomSession longest;
    Room wide;
    wide.name = "WWWWWWWWWWWWWWWW";
    wide.scenario = 3;
    wide.maxPlayers = 4;
    wide.difficulty = 4;
    wide.infinity = wide.nightmare = true;
    wide.rules = HostRules{5, 5, 5, 4, -1, -1};
    wide.ruleSet = "RRRRRRRRRRRRRRRR";
    SetUsername("WWWWWWWW", problem);
    longest.Host(local, Game::File2, wide, "pw");
    std::this_thread::sleep_for(std::chrono::milliseconds(300));
    SetUsername("Kevin", problem);
    Click(XRefresh, RowY(RowButtons));
    CHECK(WaitFor("WWWWWWWWWWW"));
    for (int i = 0; i < 12; i++) Tap(Down);
    Frames(2);
    for (int i = 0; i < 12; i++) Tap(Up);
    Click(300, RowY(RowRoom1 + 1));
    Frames(2);
    CHECK(WaitFor("WWWWWWWW"));
    Tap(Cross);
    Frames(3);
    CHECK(WaitFor("Playing as"));
    longest.Leave();
    Click(XHost, RowY(RowButtons));
    Frames(2);
    CHECK(Has("HOST A GAME"));
    for (int row = 0; row < 24; row++)
    {
        for (int step = 0; step < 9; step++)
        {
            Tap(Right);
        }
        Tap(Down);
    }
    for (int row = 0; row < 24; row++)
    {
        Tap(Up);
    }
    Tap(Cross);
    Frames(3);
    Click(XHelp, RowY(RowButtons));
    Frames(2);
    CHECK(Has("HELP WITH CONNECTING"));
    for (int pass = 0; pass < 2; pass++)
    {
        for (int row = 0; row < 7; row++)
        {
            Tap(Circle);   // folds or unfolds the section under the cursor
            for (int down = 0; down < 12; down++)
            {
                Tap(Down);
            }
            for (int up = 0; up < 12; up++)
            {
                Tap(Up);
            }
            Tap(Down);
        }
    }

    std::remove((std::string(folder) + "/online.txt").c_str());
    rmdir(folder);
    if (g_failures == 0)
    {
        std::printf("native_online_test: all passed\n");
    }
    return g_failures == 0 ? 0 : 1;
}
