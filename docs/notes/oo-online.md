# Online: the sweep's fixes, reconnect, and a design for enemy desync (oo-online, 2026-12-24)

Branch `oo-online`, on top of `openoutbreak-one` 3ca5eca. Everything here is built and unit-tested. No game was run and no second
computer was used; the last section lists what needs one.

## What was wrong and what was done

The host's game runs three small servers inside itself: the lobby (the game's own network screens talk to it), the relay (passes the
match's bytes between the players) and, for a dedicated server, the room directory. All three had the same weaknesses.

| Finding | What it meant | What it does now |
|---|---|---|
| H1 | A thread for every connection, never cleaned up; no limit on connections; no time limit to log in. A few hundred idle connections could use up the game's file handles or crash it | One thread serves every connection (`src/online_pump.*`). Lobby: 48 connections at most, 16 from one address. Relay: 16 and 8. Directory: 64 and 16. A connection has 10 seconds to log in. A connection that ends is taken out of the lists. If the one thread cannot be made the server does not start, and the game goes on |
| H2 | A player who stopped reading froze everyone, and the host's game hung on leaving | Nothing is sent while a lock is held: bytes are queued and go when the player takes them. More than 256 KB waiting (1 MB on the relay), or none taken for 10 seconds, and that player is dropped. Stopping a server returns within moments |
| H3 | "Open ports (UPnP)" forwarded 53, 80 and 443 for ever | Only the lobby's port and the game server's port, only while this computer hosts, with a one-hour lease renewed every half hour. They are given back when hosting stops, when the player is back at Network Play, and when the game quits. A crash leaves nothing open past the hour. A router that only knows leases without end gets one, and the port is still given back |
| M1 | Any client could take over another player's slot | A slot must be free, with nobody in it, to be made. Making a second game leaves the first |
| M2 | Unchecked area, room and slot numbers; the slot table grew without limit | A number that does not exist is refused when it would change something, and answered as a free slot when it is only asked about, with nothing kept. The table holds at most areas x rooms x 20 slots |
| M3 | The host's scenario byte reached joiners' game code unchecked | Scenario must be 0 to 11 (File 2) or 0 to 5 (File 1); type must have each half 1 or 2. Anything else leaves the slot as it was. Titles, passwords, names, chat and game-to-game events are cut to a length. A handle another player has is not given out twice |
| M4 | An eight-digit session was the only key | Three things. A session is tied to the address it logged in from, in the lobby and in the relay. A game of ours gets a 128-bit secret on its control connection and must show it to speak for the session again. An address with five refused logins is not listened to for a minute |
| M6 | A START or CHAT queued in one room reached the next | Leaving a room clears what was waiting to be sent and to be read |
| M8 | Rankings accepted 4 MB replays but cut lines at 8 KB | One rule: a line is at most 8,192 bytes, and a replay is not in a line. The RESULT line says how many bytes follow (4 MB at most) and exactly that many follow it. `Connection::SubmitResult` is the client side |
| M10 | Finished matches were never forgotten | The relay tells the lobby when a game's last player has gone. A game whose players never dialled the relay is forgotten after two minutes |

Also done because they were in the same code: L4 (a server cannot fill the client's memory), L11 (the limits above), L12 (no SIGPIPE
on Apple), and a 5-second limit on every blocking send the clients make.

### Choices worth knowing

- **Questions about slots that do not exist are still answered.** Refusing them might break a screen nobody has seen ask; answering
  as "free" keeps the bytes the same as before and keeps nothing.
- **Host-only checks were not added** to "set scenario", "set rule", "set title" and "start". File 1's joiners appear to send 0x6509
  themselves (tools/online_two_original.py waits for it on the joiner), so a host check could break File 1. It needs a run to see who
  sends what.
- **Scenario numbering is not certain.** Whether the games count scenarios from 0 or from 1 has not been read off a game, so both 0
  and the count are let through. The type byte has only been seen as 0x11.
- **Address tying can lock out a player whose two connections leave by different internet addresses** (rare: some carrier networks).
  If it happens the relay's log says "logged into the lobby from another address".
- **An older OpenOutbreak build can still say hello** (eight digits, no secret) for a session nobody holds a secret for.

## Reconnect after a drop (item 14)

Three layers, from the cheapest up.

1. **The lobby.** A player whose line died logs in again with the session his game has. His old connection, which the server had not
   yet noticed was dead, is closed in his favour at once, so he is not kept out by his own ghost. The game he was making goes with
   it, as when a host leaves. On for everyone.
2. **The control connection** (our game's second connection to the lobby) is made again by itself after a drop, for two minutes each
   time, shows its secret, and sends again what it had published. On for everyone.
3. **The match itself**: the row **Reconnect after a drop** (Gameplay, under Online; Off by default; kept in Classic). The game's own
   code only knows how to stop the match when its connection to the game server ends. With the row on, the game dials a keeper on
   its own machine (`src/relay_link.*`) and the keeper holds the real connection. After a drop the keeper dials the relay again,
   shows the secret, and each side says how many bytes it has received and sends what the other missed. The relay keeps the place
   for 30 seconds; the keeper tries for 20. If it does not work the keeper closes the game's connection and the game shows its own
   lost-connection message. In the test the line is cut six times while both sides send, once in the middle of a megabyte, and no
   byte is lost or repeated.

The row is Off by default because nobody has seen what the *other* players' games do while one player is silent for a few seconds.
They may run their own timeout. That is the one thing a unit test cannot show.

**Worded errors.** Every refusal the lobby sends is one line in the game's own markup, shown by the game's own lobby screens: "game is
full", "wrong password", "not possible", and the new "slot is in use". The Help page's router status lines are one line each (58
characters at most). A connection the server closes (too many connections, no login in time) shows the game's own message; our
lobby has no way to put words into that screen.

## Enemy desync in co-op (item 15): what the others do, and a design for ours

Read only, nothing copied. Sources: Ninjacornix's RE: Outbreak (`docs/NETWORKING.md`, `docs/NATIVE_NETCODE.md` and the headers of
`network/native/`), and igorgum's fork's README and changelog on GitHub. igorgum's fork says enemies "no longer teleport" after a
netcode refactor but does not say how; its changelog only adds that the host's seed fixes the enemy plan before actors load, so
loading order cannot change which enemies appear.

### What RE: Outbreak found and did

- The server only passes bytes. It never simulates the world. Ours is the same.
- The original game sends in batches: File 1 about once a second, File 2 about twice. Enemies standing in different places on two
  screens is mostly this, not lost data.
- The game already smooths other actors: a correction over 15 steps, and a snap when the gap is over 500 units.
- Their fixes, each agreed by every player in the room before the scenario starts, otherwise the room plays the old way:
  1. the batch queue is emptied every 100 ms instead of every 0.5 to 1 s;
  2. player position and facing go in a separate stream of small packets that may be lost (20 a second at most), played back
     50 to 150 ms late so they can be smoothed, and fed into the game's own correction so its animation and collision rules still hold;
  3. the events that must not be lost (enemy health, behaviour change, death, doors, items) go by the game's reliable mode;
  4. each room's owner (the game picks one; it is not always the host) publishes a checksum of its enemies: identity, kind, health,
     alive or not. Three mismatches in a row ask the owner to send fresh state, at most once in five seconds.
- What they say they have not solved: building an enemy that is missing on one screen, death and revival, inventories.

### How ours differs

Our games are the Japanese discs, whose match goes over one TCP connection through our relay, not over UDP. So nothing is ever lost
or reordered, and "reliable mode" is not our problem. Our problems are the slow batch and, on a bad line, TCP holding everything
back while it resends one packet.

### Design for ours, in the order to build it

Each step is its own row, off by default, and is used only when every player in the slot is ours: the lobby already knows this (it
is how the rule set works), and the start message to each game can carry it. With a PS2 player in the slot, or in a Classic
scenario, the match is the original.

1. **Measure.** The relay can already log every chunk with its time. Add the gap between chunks per player, and run the
   network-play replay scripts with two games on one Mac. This gives the real batch interval of the Japanese discs and a number to
   beat. No change to play.
2. **Faster batches.** Find the two interval values in our decomp (RE: Outbreak gives the US File 1 addresses; ours must be found by
   function, not copied by address) and set them to 0.1 s. One small hook per game. Expected to remove most "enemy in the wrong
   place" reports by itself.
3. **A fresh-position side stream.** A UDP port beside the relay's, opened with the session's secret (the relay hands back a short
   number, so the secret is sent once). Players and room-owned enemies send position and facing up to 20 times a second; the
   receiver plays them 50 to 150 ms late and hands them to the game's own correction routine, not straight into the actor. The TCP
   stream stays the truth for everything else. If the side stream goes quiet for 300 ms the game's own updates take over, so the
   worst case is today's behaviour.
4. **Room checksum and repair.** The room's owner sends a checksum of its enemies every 2 s on the control connection. After three
   mismatches the other game asks, and the owner sends health and state again through the game's own senders. Never replay a saved
   packet, never invent one.
5. **Same enemies for everyone.** When the item or enemy randomiser is on, the host's seed fixes the whole plan before the scenario
   loads (igorgum's point). Our START already carries one seed for the directory flow; the lobby flow needs it in the start message.

Not planned: lockstep, rollback, or a server that simulates the game. They would mean rewriting the game's own netcode.

## Tests added (the whole set passes: 37 of 37, two of them skipped as on the base because they need a game run)

- `online_pump_test`: 200 connections against a limit of 8; per-address limit; refused address; no login in time; a partial login;
  a peer that stops reading while another is answered; stop with a stuck peer in under a second; bytes that are no message.
- `lobby_guard_test`: M1, M2 (sixty thousand slot numbers), M3, long texts, a duplicate handle, junk frames, M4 (hello without the
  secret, with a wrong one, the old bare hello, the real one coming back), the failure limit, 300 idle connections, a player who
  stops reading, a player logging in again after a drop, M10.
- `relay_link_test`: who may log in to the relay; a match through the keeper with six drops; a relay that never comes back; a relay
  that has forgotten the place; pass-through with no secret; 100 idle connections; M10 on the relay.
- `online_upnp_test`: leases of 3,600 s, renewal, removal at close and at destruction, the "leases without end only" router, and
  this computer's lobby opening exactly its two ports and giving them back.
- `online_rankings_server_test`: a 300,000-byte replay with newlines in it, an over-limit one refused, a server with no rankings.
- `online_session_test` (M6), `online_control_test` (the secret, a stranger's hello, the lobby going away and coming back),
  `network_flow_test` (the game's dial sent to the keeper only when the row was on as the lobby was chosen).

## What needs a game run or two computers

1. **Two computers:** Reconnect after a drop in a real match (pull the cable for 5 seconds): does the other player's game wait, and
   does the match go on. Then decide whether the row should default to On.
2. **Two computers:** UPnP on a real router: the two ports appear, renew after half an hour, and go when the host leaves or quits.
3. **Two computers or two games on one Mac:** a full host and join on the new lobby and relay code (File 2, then File 1), to
   confirm the single-thread servers behave like the old ones in real play. The unit tests replay the same conversations, but no
   real game has dialled them yet.
4. **A game run:** the Help page with the changed rows and lines, for review pictures (none were taken: no game runs today).
5. **A game run:** a File 1 joiner, to see whether it sends "set scenario" itself (decides the host-only checks).

## What is left

- Host-only checks on set scenario, rule, title and start (after item 5 above).
- L1, L2, L5, L10 of the sweep (names from servers, settings files written in place, kick by name): not online-server findings in
  this brief; untouched.
- The game side never sends RESULT yet; `SubmitResult` is ready for it.
- "Open ports (UPnP)" is remembered only until the game quits; the player turns it on again next time.
- The full game was not linked on this branch. The changed game sources (network.cpp, mods.cpp, native_online.cpp) were compiled
  for both games; the merge build will link them.
- Desync steps 1 to 5 above are a design only.
