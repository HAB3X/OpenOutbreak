// The Online screens without a server (online_preview.h)
#include "online_preview.h"

#include "mod_settings.h"
#include "online_client.h"
#include "online_server.h"

#include "ps2/runtime.h"

#include <atomic>
#include <chrono>
#include <cstdlib>
#include <memory>
#include <thread>

namespace Online
{
namespace
{
int g_row = -1;
int g_forced = -1;   // -1: not forced

struct Preview
{
    Server server;
    std::vector<Connection> hosts;
    std::thread greeter;
    std::atomic<bool> stop{false};
    ~Preview()
    {
        stop = true;
        if (greeter.joinable())
        {
            greeter.join();
        }
    }
};
std::unique_ptr<Preview> g_preview;
}

void AddPreviewSetting()
{
    static const char* const Choices[] = {"Off", "On", nullptr};
    g_row = ModSettings::Add({"Gameplay", "Online", "Online: browse without connecting",
                              "Network Play opens the game's own Online screens on made-up rooms, players and records, and connects to nothing. For looking at the screens",
                              Choices, 0});
}

bool PreviewOn()
{
    if (g_forced >= 0)
    {
        return g_forced == 1;
    }
    static const bool env = std::getenv("BH_ONLINE_PREVIEW") != nullptr;
    return env || ps2_online_preview() != 0 || (g_row >= 0 && ModSettings::Choice(g_row) == 1);
}

void ForcePreview(bool on) { g_forced = on ? 1 : 0; }

ServerEntry PreviewServer(Game game)
{
    if (!g_preview)
    {
        g_preview = std::make_unique<Preview>();
        ServerOptions options;
        options.name = "Preview server";
        options.motd = "Made-up rooms and players: nothing here is real";
        options.admin = true;
        if (!g_preview->server.Start(0, true, options))
        {
            g_preview.reset();
            ServerEntry none;
            none.name = "Preview server (not started)";
            none.address = "127.0.0.1";
            none.port = 1;
            return none;
        }
        struct Demo
        {
            const char* host;
            Game game;
            const char* name;
            int scenario, max;
            const char* password;
            const char* rules;
            const char* ruleSet;
            bool ps2;
        };
        const Demo rooms[] = {{"Kevin", Game::File2, "Zoo run", 0, 4, "", "v2,b2,d2,t2", "", false},
                              {"Mark", Game::File2, "Hard night", 2, 3, "", "v3,b3,d3,t3", "Hard night", false},
                              {"Cindy", Game::File2, "Friends only", 3, 4, "pw", "v1,b1,d0,t1", "Gentle", false},
                              {"Edgar", Game::File2, "Mixed room", 6, 4, "", "v5,b5,d5,t4", "Brutal", true},
                              {"Jim", Game::File1, "Bar and chill", 0, 4, "", "v2,b2,d2,t2", "", false},
                              {"George", Game::File1, "The Hive run", 2, 3, "", "v4,b2,d3,t2", "Rough", false},
                              {"Yoko", Game::File1, "No password", 3, 4, "", "v2,b2,d2,t2", "", true}};
        for (const Demo& demo : rooms)
        {
            Connection connection;
            std::string name, motd, error;
            if (!connection.Open("127.0.0.1", g_preview->server.Port(), demo.game, demo.host, name, motd, error))
            {
                continue;
            }
            Message host;
            host.verb = "HOST";
            host.fields = {{"game", GameName(demo.game)}, {"name", demo.name}, {"scenario", std::to_string(demo.scenario)},
                           {"max", std::to_string(demo.max)}, {"password", demo.password}, {"ruleset", demo.ruleSet}, {"rules", demo.rules}};
            Message reply;
            std::vector<Message> pushes;
            connection.Ask(host, reply, pushes);
            if (demo.ps2 && reply.verb == "OK")
            {
                Message admin;
                admin.verb = "ADMIN";
                admin.fields = {{"what", "ps2join"}, {"id", reply.Get("id")}};
                connection.Ask(admin, reply, pushes);
            }
            g_preview->hosts.push_back(std::move(connection));
        }
        // The hosts read what the server sends them, and greet whoever joins
        Preview* preview = g_preview.get();
        preview->greeter = std::thread([preview] {
            std::vector<int> greeted(preview->hosts.size(), 1);
            while (!preview->stop)
            {
                for (size_t i = 0; i < preview->hosts.size(); i++)
                {
                    Message m;
                    if (!preview->hosts[i].Receive(m, 20))
                    {
                        continue;
                    }
                    Room room;
                    if (m.verb == "ROOM" && ParseRoom(m, room) && static_cast<int>(room.members.size()) > greeted[i])
                    {
                        greeted[i] = static_cast<int>(room.members.size());
                        Message chat;
                        chat.verb = "CHAT";
                        chat.fields = {{"text", "Welcome, " + room.members.back() + "! Ready when you are."}};
                        preview->hosts[i].Send(chat);
                    }
                }
            }
        });
    }
    ServerEntry entry;
    entry.name = "Preview server";
    entry.address = "127.0.0.1";
    entry.port = g_preview->server.Port();
    (void)game;
    return entry;
}

const char* PageTitle(LobbyPage page, Game game)
{
    switch (page)
    {
    case LobbyPage::Areas: return game == Game::File1 ? "SELECT SERVER" : "SELECT AREA";
    case LobbyPage::Motd: return "MESSAGE OF THE DAY";
    case LobbyPage::Chat: return "CHAT LOG";
    case LobbyPage::Members: return "MEMBERS OF A ROOM";
    case LobbyPage::Partners: return "PARTNERS";
    case LobbyPage::Messages: return "MESSAGES";
    case LobbyPage::Friends: return "FRIEND LIST";
    case LobbyPage::FriendSearch: return "SEARCH FOR A FRIEND";
    case LobbyPage::QuickStart: return "QUICK START";
    case LobbyPage::PersonalInfo: return "PERSONAL INFORMATION";
    case LobbyPage::Records: return "PERSONAL RECORDS";
    case LobbyPage::Rankings: return "RANKINGS AND UPDATES";
    case LobbyPage::AfterGame: return "AFTER THE GAME";
    case LobbyPage::ActionLog: return "ACTION LOG";
    case LobbyPage::Notices: return "SERVER NOTICES";
    case LobbyPage::RoomKinds: return "ROOM KINDS";
    default: return "";
    }
}

bool PageExists(LobbyPage page, Game game)
{
    switch (page)
    {
    case LobbyPage::Friends:
    case LobbyPage::FriendSearch:
    case LobbyPage::QuickStart:
        return game == Game::File2;
    case LobbyPage::ActionLog:
    case LobbyPage::Notices:
        return game == Game::File1;
    default:
        return true;
    }
}

std::vector<std::string> PageLines(LobbyPage page, Game game)
{
    std::vector<std::string> out;
    auto add = [&](const std::string& line) { out.push_back(line); };
    switch (page)
    {
    case LobbyPage::Areas:
        if (game == Game::File1)
        {
            add("Server 1   Open        12 players");
            add("Server 2   Open         3 players");
            add("Server 3   Busy        40 players");
            add("Server 4   Closed       0 players");
        }
        else
        {
            for (const char* line : {"Free Area      Open     9 players", "Nightmare      Open     4 players", "Survival       Open     2 players",
                                     "Panic          Open     0 players", "Infinity       Open     1 player  (not ranked)",
                                     "Elimination    Open     5 players", "Showdown       Open     3 players", "Secret Area    Closed"})
            {
                add(line);
            }
        }
        break;
    case LobbyPage::Motd:
        for (const char* line : {"Welcome to the preview server.", "", "Nothing on this screen is real: the rooms, players, chat and records", "are made up so every page has something to show.", "",
                                 "Be kind in chat. Keep the room's rules.", "", "Next maintenance: never."})
        {
            add(line);
        }
        break;
    case LobbyPage::Chat:
        for (int i = 1; i <= 24; i++)
        {
            add(std::string(i % 3 == 0 ? "Mark" : i % 3 == 1 ? "Cindy" : "Kevin") + ": line " + std::to_string(i) + " of the chat log");
        }
        break;
    case LobbyPage::Members:
        for (const char* line : {"Kevin     Wins 12  Clears 30  Online 41 h", "Mark      Wins  8  Clears 21  Online 18 h", "Cindy     Wins 15  Clears 44  Online 60 h",
                                 "Edgar     Wins  2  Clears  5  Online  3 h"})
        {
            add(line);
        }
        for (const char* line : {"*Block Mark's chat", "*Block Mark's matches", "*Block Edgar's messages"})
        {
            add(line);
        }
        break;
    case LobbyPage::Partners:
        for (const char* line : {"Mark      online   in room Hard night", "Cindy     online   in the lobby", "Edgar     away", "*Yoko offers to be your partner: accept"})
        {
            add(line);
        }
        break;
    case LobbyPage::Messages:
        for (const char* line : {"Mark: want to play Wild Things tonight?", "Cindy: I made a room, password pw", "Edgar: gg", "Yoko: can I be your partner?",
                                 "*Mark's message: mark as read", "*Cindy's message: mark as read"})
        {
            add(line);
        }
        break;
    case LobbyPage::Friends:
        for (const char* line : {"Mark      online    last seen now", "Cindy     online    last seen now", "Edgar     offline   last seen 2 days ago", "Yoko      offline   last seen 9 days ago"})
        {
            add(line);
        }
        break;
    case LobbyPage::FriendSearch:
        for (const char* line : {"Where are they?", "Mark      Free Area, room Hard night", "Cindy     Nightmare, in the lobby", "*Go to where Mark is"})
        {
            add(line);
        }
        break;
    case LobbyPage::QuickStart:
        for (const char* line : {"Looking for opponents...", "", "Found 2 players for Wild Things.", "The scenario starts when the room is full.", "*Cancel QUICK START"})
        {
            add(line);
        }
        break;
    case LobbyPage::PersonalInfo:
        for (const char* line : {"Name         Kevin", "ID           PREVIEW-0001", "Handle       Kevin", "Region       Preview", "Playing since  Dec 2026", "Terms of use  accepted"})
        {
            add(line);
        }
        break;
    case LobbyPage::Records:
        for (const char* line : {"Clears by scenario", "  Wild Things       12", "  Underbelly         8", "  Flashback          5", "  Desperate Times    3", "  End of the Road    1",
                                 "Fastest clear time    18:42", "Play time              41 h 12 m", "Distance moved         212 km", "Character use          Kevin 40%",
                                 "Weapon type use        Handgun 55%", "Healing items used      61", "Item trades             34", "Survival                77%",
                                 "Avg. final infection   38%", "Allies saved from attack  19", "Dying allies helped up  11", "Times helped up when dying  6",
                                 "Scenarios cleared without damage  2", "Scenarios cleared without weapons  0", "Result points         48,210 pts"})
        {
            add(line);
        }
        break;
    case LobbyPage::Rankings:
        for (int i = 1; i <= 30; i++)
        {
            const char* names[] = {"Cindy", "Kevin", "Mark", "Edgar", "Yoko", "Jim", "George", "Alyssa"};
            add((i < 10 ? " " : "") + std::to_string(i) + "  " + names[i % 8] + std::string(10 - std::string(names[i % 8]).size(), ' ') + std::to_string(90000 - i * 2100) + " pts");
        }
        break;
    case LobbyPage::AfterGame:
        for (const char* line : {"Wild Things: cleared in 21:07", "Kevin     8,120 pts   rank 1", "Mark      6,940 pts   rank 2", "Cindy     6,015 pts   rank 3",
                                 "Edgar     4,300 pts   rank 4", "Back to the room"})
        {
            add(line);
        }
        break;
    case LobbyPage::ActionLog:
        for (const char* line : {" 2:10 Used Green Herb", " 4:32 Supported Mark", " 6:05 Hid in a locker", " 6:20 Under enemy attack, saved by Cindy", " 9:44 Opened a door with a key pick",
                                 "11:03 Made Healing Agent: Blue Herb", "14:50 Dying Edgar helped up"})
        {
            add(line);
        }
        break;
    case LobbyPage::Notices:
        for (const char* line : {"Server patch 4 downloaded.", "Installed: new rooms' list order.", "", "Notice: the server restarts at 04:00 (preview)."})
        {
            add(line);
        }
        break;
    case LobbyPage::RoomKinds:
        for (const char* line : {"Disc room        every player has the disc", "Install room     needs the installed data", "Disc-only room   rooms for disc players only",
                                 game == Game::File1 ? "HDD-only room    rooms for the hard drive only" : "Install-only room rooms for installed data only"})
        {
            add(line);
        }
        break;
    default:
        break;
    }
    return out;
}
}
