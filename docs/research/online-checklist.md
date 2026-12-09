# Online: the plan and the checklist (2026-12-08, branch `online`)

## 2026-12-09 (branch `online5`): what is built now, and what was seen

The owner's design (2026-12-09): NETWORK PLAY on the title opens a small window with HOST and JOIN (drawn like the difficulty box); the JOIN and HOST pages are lists in the
Rule screen's style; after them the game's OWN online screens run as before (Select Capcom ID, the message of the day, Select Area, the area page, ROOM LIST, Rule,
character, waiting room), so a host and a joiner can both open rooms and pick characters. The pages of the old room directory (our own Host page and Room page, Quick join,
the rooms in the browser) are gone; the directory servers still list servers (their address, name, message of the day). Tests: `native_online_test`,
`native_online_audit_test`, `native_online_returning_test`, `lobby_host_test`, `online_control_test`, `lobby_server_test`, `rules_room_test`.

| Item | State |
|---|---|
| HOST / JOIN popup, JOIN page, HOST page (this computer's own lobby, or a server), Custom settings fold | built, tests pass, real pictures in `~/Documents/OpenOutbreak-review/online-fixed/host-and-join/` |
| File 2: the host's Start with a second real game | seen: both games logged into the game server and were in the scenario together (the opening scenes of Wild Things on both screens, then the play controls), in 2 of 6 two-game runs that reached the start. In the other 4 one game was cut off after the start. Cause found (online6, see online-original.md): a game that dialled the game server seconds after its peer; the lobby now answers the games' 0x6002 together (fixed, seen in runs) |
| The joiner's join | fixed: the lobby hands the host's answer (event data 0x670D to 0x670E) to the joiner; a player who logs into the game server late gets what the first one sent before; every player has an ID of his own |
| The joiner's "No character can be picked" | cause found and fixed: the start-up data was sent without its 16-bit length (online-original.md) |
| "(null)" on the Rule screen | gone (the C library's "(null)" text prints as nothing while our lobby is the target; seen) |
| The host's rule set and custom settings reaching every game | seen: the lobby tells each game's control connection when the host starts and both games log "this game plays by the host's custom settings" (the control connection says hello with the session its own login makes: before that it never matched). NOT seen acting in play (enemy health, speed and the rest were not measured) |
| Ready marks | built (Controls tab row `online_ready`, key G; the lobby's marks; the waiting room's panel), unit tests pass; see the note for whether a two-game run showed it |
| Map vote, mute, kick | NOT built |
| File 1 chat crash | cause NOT found; contained and seen: the line is dropped when the ring's index is not a line number, with a log line, and the game goes on (`online_original.py file1 handover`) |
| File 1 joining a host's room | NOT done: a second NEW GAME makes a room of its own (seen: two rooms, two bars); joining is LOAD GAME with main data, which needs a card with a cleared scenario (none made); File 1 has no ROOM LIST or Rule screen for the host (the game's flow: NEW GAME, character, the room is made) |


## Direction (latest instruction wins)

The owner wants the game's OWN lobby screens (Area Select, the area page, Room List, Rule, the waiting room, chat, member data) to be what players see, for PS2 servers and for
OpenOutbreak rooms, with OUR additions drawn on and inside them. So the screens built so far (browser, Host, Room, Help, Lobby pages, entries) are a prototype that stays only
as add-on pages for what has no original screen (front door, join by address or room code, server browser with history, rankings, Daily Challenge). The architecture and order are in
the lead's message of this session: (A) a lobby server in C++ speaking the game's own lobby protocol (not started), (B) the side channel = the directory protocol (built),
(C) hooks into the NET overlay's screens (not started; waits on A). A look-alike restyle of the prototype (black bars, boxes, orange cursor, measured from the five reference pictures) was
started and set aside unfinished: `~/Documents/OpenOutbreak-review/online-menu/lobby-look-restyle-unfinished.patch`.

## 2026-12-09 (branch `online3`): the look, the one-line rule, the returning-player bug

- The look: every screen drawn in `src/native_online.cpp` now has the game's lobby grid (black bars top and bottom, the title top left in white with the purple glow, boxes with a
  light blue edge on the dark blue ground with its scan lines, the chosen row orange with a white edge, header boxes, a two-line caption box under the list, the pad's
  button legend on the bottom bar, the waiting room's name plate, head count and big window). Measured from the owner's pictures in `~/Documents/OpenOutbreak-review/online-menu/reference/`.
- One line: `Wrap` is gone. A row's caption is one or two lines, each its own line (`Card`); notices are a list of lines; the help is separate short rows. Dynamic text (names,
  server messages) is cut with `Fit`; fixed text is never cut. The tests draw every frame through `CheckFits` (`tests/online_stubs.h`): a text longer than the innermost box it
  starts in fails the test, so a long line cannot come back. `native_online_test` also draws the longest room, host and rule set names, every host choice and every help section.
- Bug: with a saved name, Down then E on NETWORK PLAY did nothing. The Escape pressed at START on the way to the menu stayed unread in the key queue; the screen read it on its
  first frame as Back and returned to the title. (With no name the name entry took that Back, so the browser still showed.) `Begin` now drops what was pressed before the screen
  came up (`DropEarlierInput`); `native_online_returning_test` covers it.

## The plan, in order (the owner's decisions, the lead's briefs and every later instruction merged)

| # | Step | State now |
|---|---|---|
| 0 | Foundation: the room directory (messages, server, client), sessions, saved servers and rule sets, the username, servers on the local network, UPnP, the browser, Host a game, the room, Help, the preview, the scroll bar | BUILT; tested against the mock and the loopback (below) |
| 1 | The screens in the look of the game's own Network Play screens (frame, title plate, window, green chosen bar), pictures at 4x of every page in both games beside the game's own references | PARTLY: the look is imitated with boxes (not the NET overlay's own graphics); the real-game pictures wait for a game slot, a build is running |
| 2 | PS2 servers: choosing one hands over to the game's own login and lobby, as before | BUILT (the hand-over calls the game's own step with obsrv's DNS); checked in the harness and, up to the caution screen, in the game; the setting "skip what can be skipped" is NOT built |
| 3 | Offline preview: Network Play with no connection, made-up rooms, chat, records, every lobby page; switch `--online-preview`, `$BH_ONLINE_PREVIEW` or the option "Online: browse without connecting" | BUILT; every page audited below; pictures of the pages in the game: PENDING |
| 4 | Order 1: host, join by address and the waiting room, between two real instances | NOT DONE as two real games (one game at a time); done as the game's screens plus a scripted second player on the loopback |
| 5 | Order 2: host in three steps (map with the game's own preview, difficulty and mode with a line each, the room); waiting room with the map's picture and the rules summary | NOT STARTED (the Host page is one page with the four rules, rule sets, folded advanced rows; no map picture, no mode choice) |
| 6 | Order 3: chat (built, one line), ready marks, kick, mute, AI partners in empty slots, the AI taking over a dropped player | chat BUILT; the rest NOT STARTED |
| 7 | Order 4: room codes | NOT STARTED (join by address is built) |
| 8 | Order 5: fastest-clear rankings, Daily Challenge | NOT STARTED |
| 9 | Item 202: the PS2 chores (list written in `docs/research/ps2-chores.md`); the technical ones answered silently, the login screens shown | RESEARCH ONLY: nothing is hooked |
| 10 | Disc scan of the online modes (`docs/research/online-modes.md`) | first part written |
| 11 | Not in this plan any more: voice chat (dropped), a full rule-set editor (kept small), cross-play (parked); local server hosting from the launcher (item 5) and local co-op (item 7) are NOT STARTED |

What only a real server or a second real player can prove: the game's own lobby flow after the hand-over (login, Capcom ID, areas, rooms, Start scenario), the PS2 lobby path "unchanged"
beyond the caution screen, a match started from one of our rooms, the host's rules acting in play on every machine, UPnP on a real router, and the game server on port 8590.

## How each part was tested

- Unit tests (no game): `online_protocol_test`, `online_directory_test`, `online_session_test`, `online_lan_test`, `online_upnp_test` (a router made up in the test), `rules_room_test`.
- The screens driven frame by frame with the pad, keys and mouse against a server on the loopback and a scripted second player (`native_online_test`: hover, click, a click right after
  hovering another row, row edges, right click, the wheel, name checks, rule sets, join by address, the host's rules reaching the joiner, a PS2 player in the room, the hand-over, back).
- The page audit (`native_online_audit_test`, both games, the preview's pages): the table below.
- In the game itself (headless, muted): `tools/online_screens.py`. One tour reached the screens and the hand-over in File 1; its pictures were not written (the snapshot folder did not exist: fixed in the driver). The pictures of the new screens are pending.

## Page audit (mouse hover, click, click-after-hover "flick", row edges, wheel, scroll bar drag, keyboard keys, pad), both games

pass = worked in the test; - = does not apply (the page does not scroll). Run `native_online_audit_test` to repeat.

| Page | hover | click | flick | edge | wheel | bar | keys | pad |
|---|---|---|---|---|---|---|---|---|

**File 1**

| File 1 Lobby (the pages' list) | pass | pass | pass | pass | - | - | pass | pass |
| File 1 SELECT SERVER | pass | pass | pass | pass | - | - | pass | pass |
| File 1 MESSAGE OF THE DAY | pass | pass | pass | pass | - | - | pass | pass |
| File 1 CHAT LOG | pass | pass | pass | pass | pass | pass | pass | pass |
| File 1 MEMBERS OF A ROOM | pass | pass | pass | pass | - | - | pass | pass |
| File 1 PARTNERS | pass | pass | pass | pass | - | - | pass | pass |
| File 1 MESSAGES | pass | pass | pass | pass | - | - | pass | pass |
| File 1 PERSONAL INFORMATION | pass | pass | pass | pass | - | - | pass | pass |
| File 1 PERSONAL RECORDS | pass | pass | pass | pass | pass | pass | pass | pass |
| File 1 RANKINGS AND UPDATES | pass | pass | pass | pass | pass | pass | pass | pass |
| File 1 AFTER THE GAME | pass | pass | pass | pass | - | - | pass | pass |
| File 1 ACTION LOG | pass | pass | pass | pass | - | - | pass | pass |
| File 1 SERVER NOTICES | pass | pass | pass | pass | - | - | pass | pass |
| File 1 ROOM KINDS | pass | pass | pass | pass | - | - | pass | pass |
| File 1 Host a game | pass | pass | pass | pass | - | - | pass | pass |
| File 1 A room | pass | pass | pass | pass | - | - | pass | pass |
| File 1 Help with connecting | pass | pass | pass | pass | - | - | pass | pass |
| File 1 Server and room list | pass | pass | pass | pass | - | - | pass | pass |

**File 2**

| File 2 Lobby (the pages' list) | pass | pass | pass | pass | - | - | pass | pass |
| File 2 SELECT AREA | pass | pass | pass | pass | - | - | pass | pass |
| File 2 MESSAGE OF THE DAY | pass | pass | pass | pass | - | - | pass | pass |
| File 2 CHAT LOG | pass | pass | pass | pass | pass | pass | pass | pass |
| File 2 MEMBERS OF A ROOM | pass | pass | pass | pass | - | - | pass | pass |
| File 2 PARTNERS | pass | pass | pass | pass | - | - | pass | pass |
| File 2 MESSAGES | pass | pass | pass | pass | - | - | pass | pass |
| File 2 FRIEND LIST | pass | pass | pass | pass | - | - | pass | pass |
| File 2 SEARCH FOR A FRIEND | pass | pass | pass | pass | - | - | pass | pass |
| File 2 QUICK START | pass | pass | pass | pass | - | - | pass | pass |
| File 2 PERSONAL INFORMATION | pass | pass | pass | pass | - | - | pass | pass |
| File 2 PERSONAL RECORDS | pass | pass | pass | pass | pass | pass | pass | pass |
| File 2 RANKINGS AND UPDATES | pass | pass | pass | pass | pass | pass | pass | pass |
| File 2 AFTER THE GAME | pass | pass | pass | pass | - | - | pass | pass |
| File 2 ROOM KINDS | pass | pass | pass | pass | - | - | pass | pass |
| File 2 Host a game | pass | pass | pass | pass | - | - | pass | pass |
| File 2 A room | pass | pass | pass | pass | - | - | pass | pass |
| File 2 Help with connecting | pass | pass | pass | pass | - | - | pass | pass |
| File 2 Server and room list | pass | pass | pass | pass | - | - | pass | pass |

Keys tested through `ps2_take_key`: Escape (back), Page Down, End, Home (lists), Delete. The keyboard's arrows and Enter are the pad's bits (the runtime maps them), so they are the "pad" column.

## The checklist (one line each; WORKS, FAILS, ONLY AGAINST THE MOCK, NOT TESTED)

| Item | Game | State | How tested | Result | Evidence |
|---|---|---|---|---|---|
| Server choice (servers listed, PS2 server, saved, LAN) | both | built | harness + audit | ONLY AGAINST THE MOCK | native_online_test, audit |
| Room list | both | built | harness + audit | ONLY AGAINST THE MOCK | same |
| The waiting room: members, rules, scenario, host, start, leave, chat line | both | built | harness (scripted second player) | ONLY AGAINST THE MOCK | same |
| Map picture and description, difficulty and mode lines | both | NOT STARTED | - | NOT TESTED | - |
| Ready marks, kick, mute, AI takeover | both | NOT STARTED | - | NOT TESTED | - |
| Chat (one line, a log of the last five) | both | built | harness | ONLY AGAINST THE MOCK | native_online_test |
| MOTD (the server's, on its card) | both | built | harness | ONLY AGAINST THE MOCK | card text |
| Lobby pages with made-up data: areas, MOTD, chat log, members and block, partners, messages, personal info, records, rankings, after-game, room kinds | both | built (preview only) | audit | WORKS in the test; pictures in the game PENDING | audit table |
| File 2 only: Quick Start page, friend list, friend search | File 2 | built (preview only) | audit | WORKS in the test | audit table |
| File 1 only: server notices, action log | File 1 | built (preview only) | audit | WORKS in the test | audit table |
| Quick join (File 2) | File 2 | built (joins the fullest open room) | harness: button present | NOT TESTED beyond the button | - |
| Host rules sent to every OpenOutbreak player before the scenario loads | both | built | harness: the joiner gets START with the rules; rules_room_test | ONLY AGAINST THE MOCK | native_online_test |
| The rules acting in play | both | built | rules_room_test only | NOT TESTED in play | - |
| A room with a PS2 player keeps the original rules and the screen says so | both | built | harness | ONLY AGAINST THE MOCK | native_online_test |
| Saved rule sets (named, per player, on the room card) | both | built | session test + harness | ONLY AGAINST THE MOCK | same |
| Join by address, bad address refused | both | built | harness | ONLY AGAINST THE MOCK | same |
| Servers on the local network | both | built | online_lan_test, browser test | ONLY AGAINST THE MOCK (loopback) | same |
| UPnP | both | built | online_upnp_test against a router made up in the test | ONLY AGAINST THE MOCK; a real router NOT TESTED | same |
| Help for VPN and ports (folding sections) | both | built | audit | WORKS in the test | audit |
| Username (set before hosting or joining, checks, changeable) | both | built | harness | ONLY AGAINST THE MOCK | same; there is no handle-name code in src/network.cpp to reuse; the PS2 handle name is NOT filled from it |
| PS2 servers: hand-over to the game's own login | both | built | harness (original called, DNS set); File 1 game tour reached the hand-over | ONLY AGAINST THE MOCK | log line "online: on to the game's network setup" |
| The original lobby path unchanged (log comparison) | both | scenario written (`ps2`, `original`) | NOT RUN: no game slot yet | NOT TESTED | - |
| Preview switch (CLI, env, setting row) | both | built | harness (forced), audit | WORKS in the test; the CLI flag and the row NOT TESTED in the game | - |
| Cheats only for the host; Classic camera forced in network play | both | in the code (`src/cheats.cpp`, `src/modern_camera.cpp`; File 2's player number address 0x4912BD is in the layout) | read | NOT TESTED live | - |
| Local server hosting from the launcher, rankings | both | NOT STARTED | - | NOT TESTED | - |
| Local co-op | both | NOT STARTED | - | NOT TESTED | - |
| Voice chat | both | DROPPED by the owner | - | - | - |
| Item 202: the PS2 chores hidden | both | research only | - | NOT TESTED | docs/research/ps2-chores.md |
| The screens in the game's Network Play look | both | imitated | picture comparison pending | NOT TESTED in the game | - |
| 4x pictures of every page, both games | both | pending a game slot | - | NOT TESTED | - |


## Second agent's additions (2026-12-08), with what was tested and against what

| Item | State | How tested | Result |
|---|---|---|---|
| A lobby server of our own the games' network code can log into (`src/lobby_server.*`, `lobby_wire.*`) | built, File 2 and File 1 editions | `lobby_server_test`: a scripted game client (two logins, area, room, a game with rules, title, password, join, chat, start, host leaving) | ONLY AGAINST OUR OWN CLIENT; no real game has logged in yet |
| The rule list carries OpenOutbreak's additions (custom difficulty, its four numbers, AI partners), fixed while a PS2 player is in | built (`Settings::extras`) | `lobby_server_test` | ONLY AGAINST OUR OWN CLIENT |
| File 1's differences (two areas, ten rooms, start-up data, 18-byte game details, port 8690, East Town auto-start) | built, patches not sent | `lobby_server_test`; list in `lobby-file1-differences.md` | ONLY AGAINST OUR OWN CLIENT; the start-up blobs' bytes are a guess |
| Game server relay (`src/game_relay.*`) | built | `game_relay_test` | WORKS in the test; the match itself is untried |
| BH_LOBBY redirect of ports 8200, 8300, 8590, 8690 and DNAS answered as passed | built | compiled, not run | NOT TESTED in a game (waiting for a game slot) |
| Waiting-room verbs on the directory: READY, VOTE, LOCKMAP, SETROOM, KICK, MUTE, DROPPED | built | `online_waiting_room_test` | WORKS against the directory server |
| The Room page: ready, vote, lock, difficulty, mute and kick rows; the host's address and room code hidden until chosen | built | `native_online_test` (ready mark seen), `native_online_audit_test`, stand-in pictures | WORKS in the test; not seen in the game's own font. No copy button: the runtime has no clipboard call yet |
| Room codes, join text (code, address, address:port), server history (twenty) and favourites | built | `online_code_test` | WORKS in the test; the browser's own rows for history and favourites are NOT drawn yet |
| Seed, Daily Challenge day on a room; a run's RESULT with its replay's hash (never `verified` from a message) | formats only | `online_protocol_test` | formats WORK; rankings, replay check and ghost races NOT BUILT |
| Custom difficulty online: host row, room card, greyed with a PS2 player | host page and Room page rows built (Custom skipped in the cycle while a PS2 player is in); room rules applied on every machine through `Rules::SetRoomRules` | `native_online_test`, `rules_room_test` | ONLY AGAINST THE MOCK |
| The original screens showing our rooms | NOT DONE: waits on the real game logging into the lobby server | - | NOT TESTED |

### Two games on this machine, file2, join by code (2026-12-08 22:01)

Pictures: /private/tmp/claude-501/online/two-file2-code/a/shots and /private/tmp/claude-501/online/two-file2-code/b/shots.

- FAIL: A hosts a room with the Custom difficulty and non-default numbers: no 'room made' line in A's log
- FAIL: B joins by code (3Z000-03MW9-F): no 'room entered' line in B's log
- FAIL: A sees B in the room: A never logged a room with both players
- FAIL: B sees A in the room: B never logged a room with both players
- FAIL: B sees the host's rules (multipliers logged): no line with the host's rules in B's log
- FAIL: chat from A reaches B: not in B's log
- FAIL: chat from B reaches A: not in A's log
- FAIL: the ready mark shows on A: no 'ready [Mark]' line in A's log
- FAIL: A locks the map and B is told: no 'map locked' line in B's log
- FAIL: B's vote reaches A: no vote line in A's log
- FAIL: A starts; both receive the same scenario, rules and seed: A: None None / B: None None

### Two games on this machine, file2, join by address (2026-12-08 22:15)

Pictures: /private/tmp/claude-501/online/two-file2-address/a/shots and /private/tmp/claude-501/online/two-file2-address/b/shots.

- FAIL: A hosts a room with the Custom difficulty and non-default numbers: no 'room made' line in A's log
- FAIL: B joins by address (127.0.0.1:54578): no 'room entered' line in B's log
- FAIL: A sees B in the room: A never logged a room with both players
- FAIL: B sees A in the room: B never logged a room with both players
- FAIL: B sees the host's rules (multipliers logged): no line with the host's rules in B's log
- FAIL: chat from A reaches B: not in B's log
- FAIL: chat from B reaches A: not in A's log
- FAIL: the ready mark shows on A: no 'ready [Mark]' line in A's log
- FAIL: A locks the map and B is told: no 'map locked' line in B's log
- FAIL: B's vote reaches A: no vote line in A's log
- FAIL: A starts; both receive the same scenario, rules and seed: A: None None / B: None None

The run above failed every step for one reason found in its pictures: the driver's first keys landed on the browser's "Show" button instead of "Playing as" (the cursor does not start where the driver assumed), so the typing moved on to the server row and chose it, and the game went on to its own NET file question. Nothing was wrong with the room code. The driver now sets the names in the settings file and moves the cursor to a button from a known corner (Up and Left first); the next runs use it.


## 2026-12-09 (branch `online4`): the game's OWN screens against our lobby, seen in real runs

How: `docs/research/online-original.md`. Driver: `tools/online_original.py` (a scripted run per game, a picture of each screen, expectations on the log); the second player
is `build/lobby_peer`. Pictures: `~/Documents/OpenOutbreak-review/online-original/`.

| Item | Game | State | How tested | Result |
|---|---|---|---|---|
| The console's questions (NET file, card format, saved-by-itself) answered | both | built (`Network::FlowStep`) | real run: the game goes on to the connection screens with nothing asked | WORKS, both games |
| Past the KDDI portal to our lobby (the game's own page parser filled, DNAS answered, names answered by the runtime) | both | built | real run against `lobby_server_main`: login, Capcom ID, message of the day | WORKS, both games |
| SELECT CAPCOM ID, message of the day | both | the game's own | real run, pictures | WORKS |
| Select AREA, the area's page, ROOM LIST, RULE (with our two added rows), the waiting room, the member list | File 2 | the game's own, driven by our lobby | real run, pictures, `lobby_peer` joining the host's room | WORKS |
| The same in File 1 | File 1 | the host's way: NEW GAME, character select, the game makes its room on our lobby (6407, 6609, 660B, 6509, 6504) and waits in J's Bar; a second player joins (lobby_peer, no chat) | real run, pictures, the lobby's own list of games | WORKS as far as that; the joiner's way (SELECT SERVER, room list) NOT REACHED (needs main data); a chat line crashed the waiting game: contained now (the line is dropped and logged), the cause is open (see online-original.md) |
| Our browser hands over to these screens (an OpenOutbreak server) and the PS2 server's way still goes to the game's own login | both | built | real run (`handover`, `ps2`), `native_online_test` | WORKS (File 2 handover seen to the waiting room; the PS2 way seen up to the caution and the first screens after it) |
| The waiting room's panel: rule set, AI partners, difficulty, players, hidden address | File 2 | built (`src/online_room*.cpp`) | `online_room_test` (against the lobby server's real answers), real run, pictures | WORKS: the reveal by the keyboard's O and by a click, and its hiding after eight seconds, seen in a run |
| The host's Start with a second player in | File 2 | the game asks for the game's details, leaves the lobby, then fetches a web page (HTTP, the portal's "start game" address) | real run | FAILS: "A network error occurred"; the page is not known (see online-original.md) |
| Ready marks, map vote, mute and kick, our own chat | both | NOT BUILT | - | NOT DONE |
