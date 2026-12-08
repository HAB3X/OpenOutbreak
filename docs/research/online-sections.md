# What the online part of each game has (2026-12-08)

Written before the Host and Join screens were designed, so that none of the game's online parts is dropped. Evidence:

- the game's own texts for the network overlay (`translations/file2/network.tsv`, `translations/file1/netwk.tsv`, `translations/file1/netaq.tsv`);
- the screen code (`src/menus_lobby.cpp`, `src/menus_net.cpp`);
- the commands the revived servers speak (`bioserver-permission` bioserv1 for File 1, bioserv2 for File 2, `Commands.java`; read only).

What is known from the texts and the server's commands is marked "seen". What is only inferred is marked "inferred". Nothing here has been checked
against a live lobby yet (the owner's log of a real room is still to come).

## The path a player takes (both games)

1. Network setup: the memory card's NET file, the connection type, the connection (DHCP), DNAS, the manners/terms screens, the KDDI browser's login page.
2. Capcom terms of use, then **SELECT CAPCOM ID** (up to 3 IDs, each with a handle name; "Change HN", "Change pilot name"; register, delete, use).
3. **SELECT SERVER** (File 1) / **Select AREA** (File 2; "Choose a room area", "Choose another server").
4. The area's own menu (below), the **room list**, a **room's own screen**, the scenario, the **after-game lobby**.

Steps 1 and 2's setup screens are the PS2's chores (item 202). Steps 3 and 4 are what our Host and Join screens have to cover.

## Sections in both games

| Section | What it is | What it needs from the server |
|---|---|---|
| Server / area choice | Pick a server (File 1: a list with a card; File 2: areas such as Free Area, Nightmare, Survival, Panic, Infinity, Elimination, Showdown; the server decides which exist) | the area count, each area's name, description (markup), player count and status (open or locked): commands 0x6203-0x620A |
| Message of the day | An information page shown at login | 0x614C |
| ROOM LIST | Rooms in the area, each with a name, players and a status; enter a room, create ("New room...", "Making a room!") | room count, name, player count, status: 0x6301-0x6305 |
| A room's screen | Member slots, "Show the room's members", "Show the room's rules", **Rules** (the host sets them: number of players 2-4, wait limit 3/5/10/15/30 minutes, difficulty easy to very hard, plus nightmare, friendly fire or infinite ammo in some areas), scenario choice, a password (slots can be locked), Start scenario (host), Wait, Leave, "Scenario starting soon" countdown, scenario info and thumbnails | slot list and status (0x6401-0x6405), scenario and disc type (0x650A, 0x6509), rules and their choices (0x6601-0x660E, SETRULE 0x660B), password 0x660A, slot name 0x6609, join/leave/cancel/start (0x6406, 0x6502, 0x6501, 0x6508), the "get ready" broadcast and the game's details (0x6910-0x6917) |
| Chat | Text chat in the room and the area, the **chat log** (Square, F2), the software keyboard, "Don't say anything indecent" notice | chat in/out 0x6701, 0x6702 |
| Member list and block | Each player's statistics ("See the data of the players taking part"), **block** a player's chat, matches or messages ("block matches from now on?"; a limit of blocked players) | player stats 0x640A, 0x6503, 0x6913 |
| Partner (buddy) registration | A player offers to be your partner ("accept as your partner?"); the registered ones can be checked | buddy list 0x6707, online check 0x6703 |
| Private messages | Send a message to a registered partner and read the ones received ("Message sent", "received the message") | 0x6704, 0x6705 |
| Personal information and records | Your registered details; your records: clears by scenario, fastest clear time, play time, distance moved, character use, weapon type use, items used, trades, survival, average infection at the end, allies saved or helped up, scenarios cleared without damage or without weapons, result points | the character and its statistics 0x6190, the details form (browser pages) |
| Rankings / updates ("DATABASE", "PERSONAL RANK") | Updates and national rankings, terms of use; the ranking a player sees in the area lobby | 0x6145, the information pages 0x6801 (browser pages) |
| After-game lobby | After a scenario: the results, the players' statistics, an action log of the match (File 1's overlay netaq, for example "Used herb", "Supported another NPC", "Hid in a locker"), then back to the room or the lobby | 0x6210-0x6215, statistics for the rankings 0x6138 |
| Disc and HDD rooms | Rooms are marked for the disc (DVD) or the hard drive install ("Disc room", "Install room", "Install-only room"; File 1: "HDD-only room") | the scenario and type word (0x650A) |
| The game server (port 8590) | The match itself, after "get ready": the other players' play data | the game server's login 0x1031 |
| Logout and connection checks | Log off, "Quit net", the server's heartbeat and connection checks, the "Disconnected" and error screens | 0x6006, 0x6001, 0x6202 |

## Only in File 2 (seen)

- **QUICK START**: "Find opponents automatically and start a game"; "Wait until an opponent is found"; "Cancel QUICK START"; "Asking for a match".
- **Search where other users are** and "go to where they are?" / "moved to this player's area": finding a registered friend and joining their area.
- **Friends**: "See your registered friends' info" (a friend list screen, on top of File 1's partner registration).
- **Room greetings** (a mood a host picks for a room): "Easy-going play", "Experts OK", "All welcome", "Anyone up for a scenario?", "Anyone...", "Blunt", "Bare" (inferred as a room's tone setting from the strings, to be checked on a live room).
- **Elimination 1-3 and Showdown 1-3**, scenarios File 2 added (in its scenario list; the obsrv server has an area for each).
- **Show chat** and the **Sub-window** (F1) with "Chat log: Up/Down to scroll; Ad-lib to close" (File 2 names its Ad-lib key; File 1 uses Square).
- "Install area", "Install room" next to "Disc area" and "Disc room".

## Only in File 1 (seen)

- **Server patches**: the server sends the game a patch file before login (commands 0x6121-0x6125) and can shut a client down with a notice (0x6003). File 2's server has neither.
- The **aftergame action log** overlay (netaq) is File 1's own file; File 2's log is inside its network overlay (to be checked).
- "HDD-only room" wording, and rooms by DVD-ROM or HDD.
- Five scenarios (Outbreak, Below Freezing Point, The Hive, Hellfire, Decisions Decisions), File 2 has Wild Things, Underbelly, Flashback, Desperate Times, End of the Road, and the Elimination and Showdown sets.

## Left over in the texts, not a section

"To make a club" or "a race, choose (Open)" is a string from another Capcom game's network code. The terms-of-use, call-charge and phone-line texts are the
PS2's setup chores (item 202), not sections.

## What this means for our Host and Join screens

Every section above has a place:

| Section | Our screen |
|---|---|
| Server / area choice | the browser's server rows, and a server's area rows underneath it (the areas come from the lobby; ours shows the server and its rooms) |
| Room list, room screen, rules, password, scenario, players, wait limit | Host a game (the room's rows) and the room's details; Join |
| Chat, block, partners, messages, personal records, rankings, after-game | the game's own lobby screens stay (the game's network code runs underneath); our screens do not replace them, they sit in front of them and hand over |
| QUICK START and friend search (File 2) | a "Quick join" row on the browser (File 2 only) that joins the fullest open room; friend search stays the game's own |
| OpenOutbreak rules (virus, bite, damage, timers, partner AI, inventory) | extra rows of Host a game, sent to every OpenOutbreak player through the server's directory port before the scenario loads; shown on the room card |
| File 1 patches | not needed: a patch from an OpenOutbreak server is ignored (our servers send none) |

Our screens never replace a section the game's own screens already do well and the server runs; they set up the connection, the room and the rules, then the game's own lobby carries on.
