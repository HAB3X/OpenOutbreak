// Room codes (src/online_code.h) and what the player types to join (src/online_session.h): no disc needed
#include "online_code.h"
#include "online_session.h"

#include <cstdio>
#include <cstdlib>
#include <unistd.h>

using namespace Online;

static int g_failures = 0;
#define CHECK(condition)                                                          \
    do                                                                            \
    {                                                                             \
        if (!(condition))                                                         \
        {                                                                         \
            std::printf("FAIL line %d: %s\n", __LINE__, #condition);              \
            g_failures++;                                                         \
        }                                                                         \
    } while (0)

int main()
{
    // A code round trips, for ends of the ranges too
    const struct { const char* address; int port; } cases[] = {{"192.168.1.20", 8700}, {"0.0.0.1", 1}, {"255.255.255.255", 65535}, {"10.0.0.7", 8200}};
    for (const auto& c : cases)
    {
        const std::string code = MakeRoomCode(c.address, c.port);
        std::string address, problem;
        int port = 0;
        CHECK(code.size() == 13 && code[5] == '-' && code[11] == '-');
        CHECK(ParseRoomCode(code, address, port, problem) && address == c.address && port == c.port);
        CHECK(LooksLikeRoomCode(code));
    }
    // Typed loosely: small letters, spaces, no dashes, a letter O for the digit zero
    {
        const std::string code = MakeRoomCode("192.168.1.20", 8700);
        std::string loose;
        for (const char ch : code)
        {
            if (ch != '-')
            {
                loose += static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
                loose += ' ';
            }
        }
        for (char& ch : loose)
        {
            ch = ch == '0' ? 'o' : ch;
        }
        std::string address, problem;
        int port = 0;
        CHECK(ParseRoomCode(loose, address, port, problem) && address == "192.168.1.20" && port == 8700);
        // One letter wrong is caught by the check character
        std::string wrong = code;
        wrong[0] = wrong[0] == 'A' ? 'B' : 'A';
        CHECK(!ParseRoomCode(wrong, address, port, problem) && !problem.empty());
        CHECK(!ParseRoomCode("ABC", address, port, problem));
    }
    // A name is no code; a bad address or port makes none
    CHECK(MakeRoomCode("example.com", 8700).empty() && MakeRoomCode("1.2.3.4", 0).empty() && MakeRoomCode("1.2.3.256", 80).empty());
    CHECK(!LooksLikeRoomCode("192.168.1.20") && !LooksLikeRoomCode("friend.example") && !LooksLikeRoomCode(""));

    // What is typed to join: a code, an address, an address and a port
    char folder[] = "/tmp/online_code_testXXXXXX";
    CHECK(mkdtemp(folder) != nullptr);
    UseFolder(folder);
    ServerEntry server;
    std::string problem;
    CHECK(ResolveJoinText(MakeRoomCode("10.1.2.3", 9000), server, problem) && server.address == "10.1.2.3" && server.port == 9000);
    CHECK(ResolveJoinText("friend.example", server, problem) && server.address == "friend.example" && server.port == DirectoryPort);
    CHECK(ResolveJoinText("friend.example:9001", server, problem) && server.port == 9001);
    CHECK(!ResolveJoinText("friend.example:0", server, problem) && !ResolveJoinText("", server, problem) && !ResolveJoinText("bad address!", server, problem));

    // History and favourites: a visit puts a server on the list, newest first; a favourite stays on top; the history keeps twenty; all of it survives a restart
    ServerEntry a, b;
    CHECK(AddServer("alpha.example", a, problem) && AddServer("beta.example", b, problem));
    NoteVisit(a);
    SetFavourite(b, true);
    {
        const std::vector<ServerEntry> list = Servers();
        CHECK(list.size() == 3 && !list[0].directory && list[1].address == "beta.example" && list[1].favourite && list[2].address == "alpha.example" && list[2].lastSeen > 0);
    }
    for (int n = 0; n < 25; n++)
    {
        ServerEntry extra;
        extra.address = "host" + std::to_string(n) + ".example";
        extra.name = extra.address;
        NoteVisit(extra);
    }
    {
        const std::vector<ServerEntry> list = Servers();
        int plain = 0;
        bool favourite = false;
        for (const ServerEntry& e : list)
        {
            plain += e.directory && !e.favourite ? 1 : 0;
            favourite = favourite || (e.address == "beta.example" && e.favourite);
        }
        CHECK(plain == 20 && favourite);
    }
    UseFolder(folder);   // read again from the file
    {
        const std::vector<ServerEntry> list = Servers();
        CHECK(list.size() == 22 && list[1].address == "beta.example" && list[1].favourite);
    }
    std::remove((std::string(folder) + "/online.txt").c_str());
    rmdir(folder);
    std::printf(g_failures == 0 ? "online_code_test: ok\n" : "online_code_test: %d failures\n", g_failures);
    return g_failures == 0 ? 0 : 1;
}
