# The game's own online screens driven by our lobby server (2026-12-09, branch `online4`)

What it takes for the games' own Network Play screens (SELECT CAPCOM ID, the message of the day, Select AREA, the area's page, ROOM LIST, RULE, the waiting
room, the member list) to show our rooms. Everything here was seen in a real headless run (`tools/online_original.py`, `tools/lobby_probe.py`); the addresses
come from the recompiled code (`build/generated/*_code`), the runs' memory and the run counts of a build with `-DPS2_TRACE_ENTER`. Nothing of the decompilation is
copied: the names are ours.

## The path, step by step (File 2's addresses; File 1's are in the table below)

1. **Our pages** (`src/native_online.cpp`): NETWORK PLAY on the title opens a small window with two rows, HOST and JOIN, drawn like the game's difficulty box. JOIN is a list in the
   Rule screen's style: Join by address, Refresh, Help, Playing as, Show, then a header and the servers (the PS2 server, the player's own list, those found on the local network).
   HOST has Host on (this computer, or a server of the list), Playing as, the address a friend joins by (hidden until chosen, Copy), Custom settings (a fold of the host's rule rows:
   `Rules::CustomRowAt`) and Host. Choosing an OpenOutbreak server (JOIN) or Host calls `Network::UseLobby("ADDRESS:LOBBY_PORT:GAME_PORT")` (the disc's own ports on the server's address
   unless the server's `online.txt` line names others), opens the game's control connection (below), and the title's own Network Play row runs. Host on "This computer" first starts
   a lobby and game server inside the game (`src/lobby_host.h`, ports 8200 and 8590, File 1 8300 and 8690, on every address). Choosing the PS2 server calls `Network::ClearLobby()` and
   closes any control connection: the game's own path, untouched.
2. **The flow function** (netwk 0x5C99F0) runs the screens one after another; its state block (the word at gp-0x5C0C holds its address; File 1 keeps it at 0x68C5F0) has the
   screen in byte 0 (1 caution, 2 NET file, 4 connection type, 5 manners, 7 connection, 8 and 31 DNAS, 33 and 35 the KDDI portal, 37 and 40 the lobby) and its step in byte 1.
   `Network::FlowStep` runs before it each frame:
   - the NET file screen's questions are answered for the player (create the file? format the card? "saved by itself" notice): the cursor on Yes, then a press of the
     circle (`ps2_press_buttons`). File 2 keeps the NET file code's step at +353 (20 asks, 91 notes) and its message at +364 (5 create, 106 format, 7 the notice); File 1's
     screen is a flat state machine on byte 1 (21 asks to create, 23 to format). These are answered for both kinds of server: they are the console's housekeeping.
   - with our lobby as the target the caution (step 2 in File 2, 1 in File 1), the connection type and the manners (step 2) are answered too (first row, circle).
3. **DNAS** (0x591670) is answered as passed (`netwk_dnas_step`, already there), and every name the game looks up is answered with the server's address by the runtime
   (`ps2_network_set_name_answer`, `avetcp_dns.cpp`): the game looks up Sony's DNAS host before it reaches the DNAS step, and nothing may be asked of a server outside ours.
4. **The portal.** The KDDI portal is HTTPS (SSLv3) and cannot be served. Two flow screens talk to it: 33 (netwk 0x58BA80) and 35 (0x5CA6C0, the page browser). Both end at
   once as a login that succeeded. Before the second ends, `Network::PortalStep` leaves in the game's page tables what the pages would have, **by calling the game's own
   cell-storing function** (0x5719F0: a kind, a row and a text) the way its page parser calls it, so no address of the tables is written to by us:

   | kind | what the parser stores there | what we put |
   |---|---|---|
   | 2 | the session key (10 characters, base+17) the lobby's login sends | `1234567890` (our lobby accepts any) |
   | 6 | the page's status (base+542) | `OK` |
   | 7 | a server's `HOST:PORT` (base+559+98 a row) | `www01.kddi-mmbb.jp:8200` (File 1 `:8300`): the lobby dials its port, which the runtime sends to our lobby |
   | 8 | a server's `ID,NAME` cell, taken apart by the game's own function 0x57E2F0 | `0ad601082008,OpenOutbreak` |
   | 9, 10, 12, 13 | the server's notice, a spare, its players, its limit | `<BODY>OpenOutbreak lobby<END>`, two spaces, `0`, `999` |

   and the number of servers (a byte at gp-0x5BA4 in File 2, gp-0x5BB0 in File 1) is 1. The table's base is the word at gp-23948 (0x867E30 in File 2).
5. **The lobby** (0x549B90's states) then runs the game's own login against `src/lobby_server.cpp`: SELECT CAPCOM ID, the message of the day, Select AREA, the area page, the
   ROOM LIST, a room's RULE screen, the waiting room.

## What differs in File 1

File 1's flow function is the table-driven 0x596D90 (a table at 0x5E6AC0, screen number x 4; the screens are the same numbers), the NET file code is inlined in the screen
function 0x597740, the portal steps are 0x58B3D0 and 0x5985B0, the page functions 0x570950 (store) and 0x57CE00 (split).

After the message of the day File 1 asks the lobby for its areas by itself and picks one (6203 to 6207) and the room (6305: room 0 of East Town on our server), then shows NEW GAME /
LOAD GAME / PERSONAL RANK / DATABASE. There is no ROOM LIST or Rule screen for the host: NEW GAME is how a room is made. After the character select (and its OK) the game makes the
slot (6407), names it (6609), sets the rules (660B, 660C), the scenario (6509) and tells the lobby it is in (6504); then it loads the scenario's first scene, J's Bar, which is where
the host waits (seen: picture 07; `lobby_server_main` lists the game: area 1 room 0 slot 1 status 3, and 2 of 4 players once `lobby_peer` joins). LOAD GAME needs main data from a
cleared scenario, which a fresh card lacks (it does nothing), so a joining player's way (File 1's SELECT SERVER and its room list) was not reached.

Found on the way: with the host in the bar, a chat line from the second player (0x6702 from our server) crashes the game (SIGBUS in netwk 0x5A81D0, the function that appends a line to the
chat log). What is known (RAM dumps of a File 1 host, `f1-menu` on the room page and `f1-bar` in the bar): the callback table at 0x64B600 sends chat (entry 5) to netwk 0x54D9E0 in both states;
0x5A81D0 writes into the log at (word at 0x3065F4) + 0xD7640, whose line counter is at +3700 (50 lines). That word is the game's general work memory (the title, the options and the
network screens share it: the decompilation's `D_003065F4`); the page start-ups (0x5A7C80, called by the pages at 0x5AB490, 0x5AC0C0, 0x5B1820, 0x5B2890 and 0x5B2920) clear the log. In the bar
(front-end state 0xD, the "plaza" 3D scene) nothing clears it and the counter holds other data (0xAC003D00, 0x6000D839 on the room page: not a count). So the line is appended to memory that is
not a chat log. NOT known: how the original game avoids this when the lobby sends a chat line to a player in the bar (the original server does: a player in a slot gets the slot's chat). Whether
the original's scene data sits elsewhere, or the bar has a chat log of its own that our runs never reach, was not found. `Network::ChatLineStep` (File 1's 0x5A81D0 is overridden) drops
the line while the counter is not a line number and says so once in the log: CONTAINMENT, the cause stays open (a stale counter that happens to be below 50 would still be written to). The File 1
run (`tools/online_original.py`) sends the same chat line as File 2's and the game goes on (seen: the log line, two players in the lobby's list, no bus error).

## What the waiting room's panel reads (`src/online_room.cpp`, `src/online_room_panel.cpp`)

`LobbyTrace` now hands every whole lobby message to a listener. `OnlineRoom` keeps the rule list (0x6603 count, 0x6604 names, 0x6608 choice names, 0x6606 values, what the game itself
sets with 0x660B) and the player count (0x6403). A room whose rule list has our `rule set` row (our lobby server's addition) gets a panel in the lobby's own box look in the waiting room's big
window: rule set, AI partners, difficulty, players, and the address, hidden until the pad's Select (the keyboard's O, rebindable) or a click on its row shows it for eight seconds (seen: all of these
in a run). The row is a target of the menus' pointer (`Screen::Action`, a click that runs a function instead of pressing a button).
The Rule screen has room for two more rows than the game's own list, so the four Difficulty numbers come as one named rule set (`original`, `gentle`, `rough`, `brutal`:
`RuleSets` in `lobby_server.cpp`) and the AI partners as a switch.

## Start (File 2, seen in runs; branch `online5`)

The host's Start with a second player in makes the game ask the lobby for the game's details (0x6913 to 0x6917: players, session, difficulty, the game server's address), let go of its
slot (0x6002), and dial the game server (port 8590 for File 2, 8690 for File 1; our redirect sends it to the lobby's game port). `online4` saw "A network error occurred" because
nothing listened there: the game tried the game server three times (connection refused), and only then fell back to its portal page (`0.0.0.0:80`, the "start game" address
our portal answer leaves empty). **No web page is needed**: the HTTP fetch was the error path. What was wrong and is fixed:

- `lobby_server_main` (and the HOST page's own lobby, `src/lobby_host.h`) now starts the game server (`src/game_relay.h`) with the lobby.
- The game closes its lobby connection before it dials the game server, so the game server could not find the player's session among the logged-in players: the lobby now remembers each
  session's game (`Server::GameForSession`) after the player has left.
- 0x6002 was answered as a leave (the others were told the host cancelled the game). The original server only lets go of the slot quietly, and frees it when the last player has gone.
- Every game that logs in had the same portal key (`1234567890`), so two games could not be told apart: the key is made once per game now (`Network::PortalStep`; ten characters, of which the game's login uses the first eight as two four-digit numbers).

Seen in real runs (File 2, `tools/online_two_original.py file2 --verbose`, two real games): both games log into the game server (`lobby (port N): got 1031 / sent 1031`), and the game
server then carries the match's own traffic (below): the opening cutscenes of Wild Things on both screens (about 105 seconds), then the play controls on both, with both characters at the gate.

### The connection cut ("A network error occurred", the game's error picture) and what was found (online6)

The relay is not the cause: it passes every byte, as the original server did (`bioserver`'s `GameServerPacketHandler` is the same relay). What the games do at the start, from the
timestamps of a good run (`lobby_server_main --verbose`, with `PS2_LOG_TIME=1` in the games): the games dial the game server within 20 ms of each other; handshake `03 90/91 xx`
(0x90 is the host, 0x91 the joiner; the host sends its hello `03 90 00` once a second until it is answered); the clock exchange; then each game sends a 44-byte set-up frame at
once, the host follows with a 24-byte frame every 1.07 seconds until answered, and heartbeats `02 F0/F1` go every second; the 105-second movie; then the set-up frames of 144, 92, 48
and 28 bytes from both and 41-byte frames both ways every 1.5 seconds. What breaks it, found by stopping one game's process for a while (`--freeze` of the driver):
- A game quiet after the clock exchange (its peer's set-up frame never comes): the other game gives up about 36 seconds later, closes its connection and shows the error (two runs, 36.7 s).
- A game that dials the game server 3.7, 5.7 or 11.7 seconds after the other: the host's game, which has sent its hello to nobody, does not send the usual 44-byte frame but a larger one (0x50 type
  of 124 to 200 bytes) and the joiner never sends its set-up; the two are cut at the end of the opening movie. 8 of 8 runs (replaying the first player's hellos to the late one, replaying one, or
  dropping them all: no difference).
- Fix: the lobby answers the games' 0x6002 (the game lets go of its slot and dials as soon as it is answered) together, when every game of the match still in its slot has asked, or after
  `Settings::startHoldMs` (20 s). The games then dial within about 80 ms of each other whatever their countdowns did. The same stalls with the fix: 4 of 4 runs played on (one game 12 and 14 s late).
  Holding the answer of 0x6916 (the game server's address) instead also worked (2 of 2) but leaves the dials seconds apart.
Not reproduced: 20 natural two-game runs (three at once, with 14 busy loops, with one game at 30 % speed, through the HOST page's own lobby) never showed the cut, so what made one game late in the
earlier 4 of 6 runs was not seen; a game late for any reason is covered now (up to the 20 seconds). A game stalled after it has dialled (a frozen process) is not: the other cuts it after 36 s.

What the game server carries (File 2, seen with `lobby_server_main --verbose`, which logs the first bytes of every chunk): no lobby frames, the games' own messages, one length byte
first. 03 90/91 xx: a handshake; 07 20/21 and 08 30/31: a clock exchange (each side's float, answered); 2C/18/90/44/30/1C: the set-up frames (character tables, the scenario's
settings: 24 to 144 bytes), then 02 F0 / 02 F1 a second apiece (heartbeats), and from the start of play 29 70/71 24 ... (41 bytes, one from each game every few frames: a running
count at byte 8; what it carries was not decoded). The relay does not read any of it.

## What a joiner needs (File 2)

The joiner picks his character himself on the member list page that comes after the room list ("Character", with arrows, then "Enter"). On a fresh card he is offered all eight (not
only the ones the host does not use); before the start-up data was fixed (below) every area allowed no character, and he saw "No character can be picked, so can't enter". Seen in a run
(two real games, `tools/online_two_original.py file2`): the joiner's page shows the host (Player, KEVIN), the scenario (Wild Things) and a Character row on MARK.

## The control connection and what rides on it (`src/online_control.h`, `src/lobby_server.cpp`)

The original protocol has no word for OpenOutbreak's additions, and the game's own connection to the lobby is not ours to write into. So a game of ours opens a second TCP connection to
the lobby (to `Network::UseLobby`'s address and lobby port) whose first frame is `Cmd::Hello` (0x6FF0) with the game's session. The game cannot say its session from what it knows (the lobby decodes
the ten digits of the game's login: `Lobby::DecodeSession`), so the control connection waits for the game's own login (`OnlineControl::Feed`, fed by `LobbyTrace`) and says what that login says; with the
first version (the portal's key written as the hello) the lobby never matched the two and the game never heard the rules (seen in a run: "he has no control connection"). The lobby then knows every connection of that session is an OpenOutbreak game (`Client::ours`; a game with a PS2 player in its room plays the original
rules), and the control connection is no player (it never logs in). On it: `Cmd::PublishRules` (0x6FF1, game to lobby: the host's custom settings, one byte a row of `Rules::Snapshot`,
the seed fixed) and `Cmd::PlayRules` (0x6FF3, lobby to game, when the host starts: mode original, the Rule screen's "rule set" row's four numbers, or the host's custom settings, and the
AI partners flag). The Rule screen's rule set row has a fifth choice, `custom`, for the host's own settings. The game applies what it is told (`Rules::SetRoomRules` for a rule set,
`Rules::SetRoomSnapshot` for the custom settings; `src/online_room_panel.cpp`) and logs `[online] this game plays by ...`. NOT done: AI partners acting, and anything in play was not
seen with these rules (the numbers are checked in `rules_room_test` and the lobby in `lobby_server_test` and `online_control_test`).

A joiner's game then waits for its host's game to answer ("event data", commands 0x670D from a game and 0x670E from the server): the host's game sends the answer as a 0x670D with the
joiner's handle, and the server has to hand it on to the joiner as a 0x670E with the host's handle and the bytes as they were (it only said "ok" before, so the joiner's game
waited its 30 seconds and left). The lobby does this now (`Cmd::EventData`).

Every player must also have an ID of his own: the lobby gave every player the same handle ("OO0001"), and the game takes a notice of a player entering with the ID of one already in
the room for that player (the joiner's member list page never went on to the waiting room). Now `nextHandle` counts up.

## The lobby's start-up data (queries 0x6881 and 0x6882, File 2)

The game downloads three small files from the lobby after login: 0x6881 answers how many and how long, 0x6882 hands out a part of one as `u8 file, u32 offset, u32 length`, then **a blob
(a 16-bit length and the bytes)**. `online4` left the 16-bit length out, so the game read the first two bytes of the table as an empty blob and kept none of it: every area's character
mask was 0, which is why a joiner saw "No character can be picked, so can't enter" (the host was not affected: he is given Kevin without a choice). Files 0 and 2 are ten records of 0x3C bytes
(a record for each area, the game's "class", from 1) and five bytes; the game's own list code reads byte 3 of a record as the characters the area allows, the word at 0x14 as the
scenarios (eleven, bit n is scenario n + 1) a player may take if his records say so and the word at 0x18 as those every player may take. Our lobby builds them from its areas
(`AreaRecords`: every character; Elimination 6 to 8 and Showdown 9 to 11 for everybody, the rest by the player's records). The other bytes of a record (bytes 4 to 0x13 all ones, the rest
zero) and the five bytes after the ten are what the original server's table holds and nothing traced reads them: unverified. File 1 gets one file of 0x125D bytes whose contents are
NOT known (filled with ones, a record of three zeros every 0x40, the same five bytes): unverified, to be read off the game when File 1's Rooms and Scenario screens are driven.

## Running a server for these screens

`build/lobby_server_main [PORT] [--file1] [--extras] [--any-address]` is the lobby (File 2's on 8200, File 1's on 8300 by default; `--extras` adds our two Rule rows;
`--any-address` listens beyond the loopback). Our browser's server line is `server=NAME|HOST|DIRECTORY_PORT|FAVOURITE|LAST_SEEN|LOBBY_PORT|GAME_PORT` in `online.txt`; with no lobby
port the disc's own ports on HOST are used. The directory server (`online_mock_server`, `src/online_server.h`) is a separate program from the lobby; nothing starts the lobby from the
launcher yet. `build/lobby_peer PORT NAME` is a scripted second player (`--slot 0` joins the first open game of the room).

## Seen working, not seen

See `~/Documents/OpenOutbreak-review/online-original/note.md` for the pictures. Not done: ready marks, the map vote, mute and kick, chat on our side (the game's own chat works),
File 1 beyond the main-data menu, a second REAL game joining (a fresh card has only one character, so the second player is `build/lobby_peer`), the host's rule set reaching
the other players' play (only the lobby carries it so far), anything with a real PS2 server (nothing was sent off this Mac).
