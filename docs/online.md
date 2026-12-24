# The Online screens and the OpenOutbreak room directory

What a player sees: choosing NETWORK PLAY on the main menu opens our own screens (the game's boxes and font, the pad, keys and mouse) in place of
the game's first network screen. They list servers and rooms, host a game, join one, and then hand over to the game's own network code, as it
always worked. Switch them off with `BH_ONLINE_SCREENS_OFF=1` (the game's own first screen comes back untouched).

## What a "server" is

- A **PS2 server** is obsrv.org's revived network (DNS 208.72.237.31). It has no room directory: its rooms live in the game's own lobby, with the
  original rules. Choosing it hands over to the game with that DNS, as before.
- An **OpenOutbreak server** is a DNS address the game's own network code is pointed at (`ps2_network_set_dns`) that answers DNAS, the browser
  and the lobby like obsrv's does, plus a **directory** on TCP 8700. The directory lists rooms for the screens and carries the host's rules to
  the players before the scenario loads. The code of the directory's server is `src/online_server.cpp`; the launcher's server hosting (not built
  yet) is to run the same code.

## Files

| File | What |
|---|---|
| `src/online_protocol.*` | the messages (one line, key=value, percent-escaped), rooms, rules, the username check. No sockets |
| `src/online_socket.*` | TCP and UDP for Windows, macOS and Linux, every wait with a time limit |
| `src/online_server.*`, `src/online_client.*` | the directory's server (rooms in memory) and client |
| `src/online_session.*` | the player's name, saved servers and rule sets (`online.txt` in the settings folder), the browser's background refresh, one room's session |
| `src/online_lan.*` | servers on the local network announce themselves (UDP 8701), the browser listens |
| `src/online_upnp.*` | opens the lobby's two ports on the router (UPnP) while this computer hosts: a one-hour lease, renewed, given back at the stop or at quit |
| `src/online_pump.*` | one thread for every connection of a server: limits on connections, a time limit to log in, slow peers dropped, a stop that never waits |
| `src/relay_link.*` | "Reconnect after a drop": the keeper that holds a game's connection to the game server and makes a drop good |
| `src/native_online.*` | the screens, and the title's NETWORK PLAY row's hook (File 1 0x5423B0, File 2 0x551060) |
| `tools/online_mock_server.cpp`, `tools/online_screens.py` | a mock server for trying the screens, and the headless driver that takes the pictures |
| `tests/online_*_test.cpp`, `tests/native_online_test.cpp`, `tests/rules_room_test.cpp` | the tests; `native_online_test` drives the screens frame by frame with pad, keys and mouse against a server on the loopback |

## The host's rules

The host sets four numbers (virus rate, bite infection, damage taken, time pressure: the choice numbers of the Difficulty rows, `src/rules.cpp`) when
making a room. When the host starts the scenario the server sends every player the rules the room plays by (`START`). `Rules::SetRoomRules` keeps
them; they act while the game is in network play and are put aside at the next visit to the screens. A room with a PS2 player in it sends the original
numbers (every row at x1) and the screen says so. Partner AI and inventory size are in the protocol (`p` and `i`) but not read yet: those rows do
not exist on this branch.

## What has been checked, and against what

See `docs/research/online-checklist.md`. Nothing here has been run against obsrv.org or any real server, nor with a second real player.


## The lobby server of our own (2026-12-08, second online agent)

The games' own screens (Area Select, the area page, Room List, Rule, the waiting room, chat, member data) are what a player sees, for the PS2 servers and for ours.
For ours, `src/lobby_server.*` is a lobby server written from the command list (`src/lobby_wire.h`): the game's network code logs into it as into any
server of the original network. It keeps seven areas (Free Area, Nightmare, Survival, Panic, Infinity, Elimination, Showdown), six rooms to an area and
twenty slots to a room; a slot's rules are sent as the game's own rule list (number of players, wait limit, difficulty level, and the area's nightmare,
friendly fire or infinity), so the Rule screen shows and sets them with the game's own drawing. More rules (map, mode, Custom numbers, partner AI,
inventory size, seed) are more entries of the same list: that is how our additions get onto the game's own Rule screen.

- `build/lobby_server_main [PORT] [--any-address]` runs it (8200 by default, the port the discs dial; loopback only unless told).
- `tests/lobby_server_test.cpp` is a scripted game client: two logins, area, room, a game with rules, title, scenario and password, a join with a wrong
  and a right password, chat, start, the details the game asks for after "get ready", the host leaving.
- `BH_LOBBY=127.0.0.1:LOBBY_PORT[:GAME_PORT]` points the game's connections to ports 8200 and 8590 at it (`Network::RedirectLobby`, in the AVE wrapper's
  Open) and answers the DNAS step as passed (`Network::DnasStep`, File 2 0x591670, File 1 0x593740). Unset, the game's own path is untouched.
  `tools/lobby_probe.py` boots a game against the server and prints what the log shows.

What only a real server (or a real game's run) can prove: the server answers what the commands list says the screens ask. Nothing proves yet that each
screen draws what it is sent; that needs the game to get past the KDDI browser step (below).

## Rankings and the Daily Challenge (carried, not built)

`Room` carries `seed` and `dailyDay`; `RunResult` (message RESULT) carries a run's player, game, scenario, difficulty, rules, seed, day, clear time in frames,
the replay file's hash and size. A result counts only when its replay (tools/replay_run.py, runtime/src/replay.cpp) plays back to the same time:
`verified` is set by the server alone and never read from a message. Ghost races (racing another run's replay) use the same file. Nothing of the ranking
itself is built.

## Switches for testing, and what the player uses (owner's rule: no hidden hotkeys, every feature a visible row)

- Player: the Options row "Online preview mode" (Game settings tab, group Online) opens the Online screens on made-up rooms; the screens are reached by
  NETWORK PLAY. Everything on the screens is a visible row or button: Host, Join, Refresh, Help and the server rows' Pin and Forget; in a room Ready, Vote, Lock,
  Difficulty, each player's Mute and Kick, the address and the room code (hidden until chosen) with their Copy buttons, Say something, Leave.
- The screens read Escape (back, as everywhere), the pad, the mouse and typing into the on-screen keyboard. No other key does anything on them (the Delete, Page
  Up and Down, Home and End shortcuts of the first version were taken out; the lists scroll with the pad, the wheel and the bar).
- Testing only, not for players: `BH_LOBBY`, `BH_ONLINE_SCREENS_OFF`, `BH_ONLINE_PREVIEW`, `--online-preview`, and the test tools' `BH_BUILD`.
