# The game server (port 8590 / 8690): design and what is built (2026-12-08)

What the original servers did (read from bioserver's game server handler, the same in both games): the server sends a query 0x1031 (from 0x28) as soon as
a game connects; the game answers (from 0x82, kind answer) with its session, ten digits (two groups of five, each the session's four digits plus the
frame's id). A session unknown to the lobby is cut off. From then on **every byte the game sends is passed, unread, to the other players of the same
game** (the game number the lobby gave the room when the host started it). A connection that stays silent for two checks is dropped.

Built: `src/game_relay.*`, which does this and nothing more, taking "which game is this session in" from the lobby (`Server::GameForSession`), so a game with
PS2 players and ours relays what the PS2 servers relayed. `tests/game_relay_test.cpp` runs three players in two games and a stranger.

Not built, for want of a game to look at:
- the silence check (two missed checks drop a player; a dropped player's AI takeover is the room-side work of step 5);
- anything in the match that depends on the relay being on another host (a game started from a room on the Internet needs port forwarding, as the help page says).

What only a real game can prove: that the games accept the relay's silence at the start (the original server sent nothing after its query) and that two
OpenOutbreak games started from our lobby find each other. The relay makes no change to what the games exchange, so the risk is in the lobby's start-up
answers, not here.
