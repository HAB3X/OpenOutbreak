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
| `src/online_upnp.*` | opens a server's ports on the router (UPnP) |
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
