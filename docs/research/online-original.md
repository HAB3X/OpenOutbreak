# The game's own online screens driven by our lobby server (2026-12-09, branch `online4`)

What it takes for the games' own Network Play screens (SELECT CAPCOM ID, the message of the day, Select AREA, the area's page, ROOM LIST, RULE, the waiting
room, the member list) to show our rooms. Everything here was seen in a real headless run (`tools/online_original.py`, `tools/lobby_probe.py`); the addresses
come from the recompiled code (`build/generated/*_code`), the runs' memory and the run counts of a build with `-DPS2_TRACE_ENTER`. Nothing of the decompilation is
copied: the names are ours.

## The path, step by step (File 2's addresses; File 1's are in the table below)

1. **Our browser** (`src/native_online.cpp`) lists the PS2 server and our servers. Choosing an OpenOutbreak server calls `Network::UseLobby("ADDRESS:LOBBY_PORT:GAME_PORT")`
   (the disc's own ports on the server's address unless the server's `online.txt` line names others), then the title's own Network Play row runs. Choosing the PS2 server
   calls `Network::ClearLobby()`: the game's own path, untouched.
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

Found on the way: with the host in the bar, a chat line from the second player (0x6702 from our server) crashes the game (SIGBUS, an address derived from a pointer that is 0, in netwk
0x5A81D0, the function that appends a line to the chat log; its table's pointer is a word at 0x3064F4). The room-joined message alone (0x6503) is taken without trouble. So in this
state File 1 has no chat log to append to; what real servers send to a File 1 player who waits in the scene is not known here. `Network::ChatLineStep` (File 1's 0x5A81D0 is
overridden) drops the line while that table does not exist and says so once in the log: CONTAINMENT, the cause stays open. With it the File 1 run (`tools/online_original.py`) sends the
same chat line as File 2's and the game goes on (seen: the log line, two players in the lobby's list, no bus error).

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
- Every game that logs in had the same portal key (`1234567890`), so two games could not be told apart: the key is made once per game now (`Network::SessionText`).

Seen in a real run (File 2, `tools/online_two_original.py file2`): the host's game logs into the game server (`lobby (port N): got 1031 / sent 1031`) and goes on into the scenario's
loading screen. With only a scripted second player (not a game) the host then waits and ends with the same error after about 30 seconds, as the match's other player never logs into the
game server: the match needs two real games.

## What a joiner needs (File 2)

The game decides on the joiner's side which character the joiner plays: "No character can be picked, so can't enter" comes up when the characters the joiner has are all taken in the
room. A fresh card has one (Kevin; the Rule screen's Character and Scenario rows are not selectable), so two games on fresh cards cannot be in one room. For test runs
`lobby_server_main --distinct-characters` tells each player a different character byte (the record's byte 0xCE) of the others: a test switch, never on for players.

## Running a server for these screens

`build/lobby_server_main [PORT] [--file1] [--extras] [--any-address]` is the lobby (File 2's on 8200, File 1's on 8300 by default; `--extras` adds our two Rule rows;
`--any-address` listens beyond the loopback). Our browser's server line is `server=NAME|HOST|DIRECTORY_PORT|FAVOURITE|LAST_SEEN|LOBBY_PORT|GAME_PORT` in `online.txt`; with no lobby
port the disc's own ports on HOST are used. The directory server (`online_mock_server`, `src/online_server.h`) is a separate program from the lobby; nothing starts the lobby from the
launcher yet. `build/lobby_peer PORT NAME` is a scripted second player (`--slot 0` joins the first open game of the room).

## Seen working, not seen

See `~/Documents/OpenOutbreak-review/online-original/note.md` for the pictures. Not done: ready marks, the map vote, mute and kick, chat on our side (the game's own chat works),
File 1 beyond the main-data menu, a second REAL game joining (a fresh card has only one character, so the second player is `build/lobby_peer`), the host's rule set reaching
the other players' play (only the lobby carries it so far), anything with a real PS2 server (nothing was sent off this Mac).
