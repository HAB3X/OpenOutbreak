# File 1's lobby against File 2's (2026-12-08)

Source: the two revived servers' command lists and handlers, read side by side (bioserver, read only; nothing copied). Our lobby server (`src/lobby_server.cpp`) takes
`Settings::file1` and answers File 1 as follows. Everything not listed is the same in both games.

| What | File 2 | File 1 | In our server |
|---|---|---|---|
| Lobby port, game server port | 8200, 8590 | 8300, 8690 | both redirected by BH_LOBBY (`Network::RedirectLobby`); the game-server info answer (0x6916) gives 8590 or 8690 |
| Areas | Free Area, Nightmare, Survival, Panic, Infinity, Elimination, Showdown (server-defined) | East Town (standard rules), West Town (individual games) | two areas |
| Rooms in an area | 6, only "free" open | 10 (R1 to R10), all open | ten, all open |
| Room query 0x6308 answer | 10 bytes (room, count, 3, FFFF, 0) | 6 bytes: room number, 00 02, 81 40 | done |
| Start-up data, query 0x6881 | three blobs (0x25D, 4, 0x25D bytes) | one blob (0x125D bytes) | done; the blob's contents are a guess (FF fill), see below |
| Game details, query 0x6914 | 34 bytes: difficulty, friendly fire, nightmare, infinity | 18 bytes: difficulty only | done |
| Rules of a slot | players, wait limit, difficulty, plus the area's nightmare, friendly fire or infinity | players, wait limit, difficulty | done; the OpenOutbreak additions (`Settings::extras`) are the same in both |
| Starting | the host's client sends 0x6508 (or asks the timer 0x6409 at zero) | the same, and the server starts East Town's games itself when the wait ends | done (a tick of the server) |
| Patches | none | 0x6121 start, 0x6122 data (0x100 bytes), 0x6123 footer, 0x6124 line check (after 8 blocks), 0x6125 finish; 0x6003 shutdown with a notice | NOT sent: the server answers the version check as if the client were current. A client that insists on a patch is not handled |
| Character data | the same 0xD0 bytes | the same | - |

Not known from the sources, only to be learnt from a real game's run: what the 0x6881/0x6882 blobs hold (their bytes are in bioserver as fixed tables, not
described there), and whether File 1 starts the game server's login the same way (bioserver's handler is the same code). Both are marked in the tests as
"answered, not proven".
