# What the online modes are, from the discs (2026-12-08)

Method: the Shift-JIS and ASCII strings of the network overlays and the executables were read directly (`work/file1/NETWK.BIN`, `DEMO.BIN`, `SLPM_654.28`;
`work/file2/BIN/3.DAT`, `SLPM_656.92`), then set beside the translations and the revived server's source (`bioserver-permission`, read only).
Each line says where it comes from: **SEEN IN DATA** (file and offset), **SEEN IN TEXT** (the translation tables), **SEEN IN SERVER SOURCE** (obsrv's Java, not the disc), **INFERRED**.

The finding that matters: **the area names (Free Area, Nightmare, Survival, Panic, Infinity, Elimination, Showdown) and the rules each area sets are not on either disc.**
The discs only say "AREA %02d" (File 1, NETWK.BIN 0xBA4C0) and show what the server sends. Those names and their flags are obsrv's server's (SEEN IN SERVER SOURCE:
`bioserv2/Areas.java`, `RuleSet.java`: per area the rules "number of players" (2-4), "wait limit" (3, 5, 10, 15, 30 minutes), "difficulty level" (easy to very hard), and
"nightmare", "friendly fire" or "infinity" as fixed or changeable flags). The game reads whatever rules the server lists (command 0x6603-0x660E), so rooms can have any rules a server defines.

## File 1 (Biohazard Outbreak)

| What | Evidence |
|---|---|
| Two kinds of server: **Scenario mode server** and **Free mode server** | SEEN IN DATA: NETWK.BIN 0xBA8F0 "シナリオモードサーバー", 0xBA910 "フリーモードサーバー" (then the KDDI page .../00000002/CRS-top.jsp at 0xBA930) |
| Server list columns: server name, most players, players now | SEEN IN DATA: NETWK.BIN 0xAD648, 0xAD660, 0xAD678 |
| Areas numbered "AREA %02d", chosen with "choose a room area"; "to make a new room choose Empty (空き)" | SEEN IN DATA: NETWK.BIN 0xBA4C0, 0xB1330, 0xB13C0 |
| Room kinds: DVD-ROM room, HDD room, HDD-only room ("enter with the HDD install setting") | SEEN IN DATA: NETWK.BIN 0xB0A90-0xB0D60 |
| A room can have a password; can be full; can be dissolved by its maker; "go on to the next scenario?" after a match | SEEN IN DATA: NETWK.BIN 0xB0FF0, 0xAF7F0 / 0xB0120, 0xB02B0, 0xB09A0 |
| Room screen: Rules, Members, Start scenario, Wait, Leave, "scenario starting soon" | SEEN IN DATA: NETWK.BIN 0xB1538, 0xB16B0/0xB16D0, 0xB11E0, 0xB2010, 0xB2150, 0xB2660 |
| Difficulties EASY, NORMAL, HARD, VERY HARD; options NO PARTNER, INFINITY, EXTRA SCENARIO | SEEN IN DATA: DEMO.BIN 0x20910, 0x22D81-0x22E21 (the single-play select) |
| Free mode keeps its own fastest-clear times for each difficulty ("フリーモード:EASY...") | SEEN IN DATA: DEMO.BIN 0x218D0-0x21940 (the records page) |
| Five scenarios: Outbreak, Below Freezing Point, The Hive, Hellfire, Decisions, Decisions | SEEN IN TEXT: `translations/file1/demo.tsv`, `pictures.toml` |
| Records kept for the network (the personal pages): clears per scenario, fastest clear time, no-weapon clears, no-damage clears, result points, play time, distance, character use, weapon use, items, trades, survival, partners helped | SEEN IN DATA: NETWK.BIN 0xB2560-0xB2660 and the format strings 0xBA640-0xBA6E0 (`%10dポイント`, `%4d時間%2d分%2d秒`, `%7d.%03dkm`) |
| Server patch and shutdown notice (command 0x6121-0x6125, 0x6003) | SEEN IN SERVER SOURCE: `bioserv1/Commands.java` (File 2's has neither) |
| After-game action log | SEEN IN TEXT: `translations/file1/netaq.tsv` (its own overlay NETAQ.BIN) |
| Online-only items, characters, costumes or unlocks | NOT FOUND in the strings read |

## File 2

| What | Evidence |
|---|---|
| Scenario table: training ground, wild things, underbelly, flashback, desperate times, end of the road, elimination 1, 2, 3, showdown 1, 2, 3 | SEEN IN DATA: SLPM_656.92 0x142650-0x142700 (12 names; training ground is single play only: INFERRED) |
| Options NO PARTNER, INFINITY, NIGHTMARE, DEFAULT in the single-play select; the online rules "infinity" and "nightmare" are these | SEEN IN DATA: SLPM_656.92 0x141A48-0x141A68; the online use SEEN IN SERVER SOURCE |
| Area kinds: **DVD-ROM-only area**, **HDD-only area**, and an **event area** with a limit on how many times a player may take part ("your event limit is 0") | SEEN IN DATA: 3.DAT 0xAB6D0-0xAB7F0, 0xAC340-0xAC480 |
| Room kinds: disc room, install room, disc-only, install-only | SEEN IN DATA: 3.DAT 0xABE60-0xAC130 |
| **Room-title presets**: difficulty tags EASY, NORMAL, HARD, V.H., and tones "anyone welcome", "fastest clear", "beginners wanted", "intermediate wanted", "advanced wanted", "looking for SP", "relaxed play", "first play" | SEEN IN DATA: 3.DAT 0xAE498-0xAE520 (and the list at 0x9B280-0x9B320) |
| **Chat presets**: hello, nice to meet you, thanks, "anyone up for a scenario?", sorry, signing off, good work, "the password is", "joining", "making a room" | SEEN IN DATA: 3.DAT 0xAE3B0-0xAE498 |
| **Quick Start**: "wait until an opponent is found" | SEEN IN DATA: 3.DAT 0x99A70 |
| **Friend list** (and removing from it), blocking a person's chat | SEEN IN DATA: 3.DAT 0x99FB8, 0xADEC0, 0x99940 |
| Records: same set as File 1 (clears per scenario, fastest clear time, no-weapon and no-damage clears, result points, play time, distance, character use, items) | SEEN IN DATA: 3.DAT 0xADC50-0xADCE0 and the formats at 0xB60B0-0xB60F8 |
| Online-only items, characters, costumes or unlocks | NOT FOUND in the strings read |

## What our Host and Join screens carry for each (state)

| Mode, area or room feature | Where it is on our screens | State |
|---|---|---|
| Scenario (5 in File 1; 11 in File 2: the two new sets included, training ground left out) | Host: Scenario row; the room's card | built |
| Difficulty Easy, Normal, Hard, Very Hard, Custom | Host: Difficulty row; the room's card | built (carried and shown; not acted on in play by us) |
| Custom numbers (virus gauge, bite, damage, timers) | Host: shown only while the difficulty is Custom; sent to every OpenOutbreak player | built; the numbers act in play (`rules_room_test`); in a real match NOT TESTED |
| Infinity, Nightmare (File 2) | Host: Room options rows; the room's card | carried and shown; NOT acted on in play |
| File 1's Free mode vs Scenario mode | Host: Game mode row (File 1) | carried and shown; its own rankings NOT BUILT |
| Room tone presets (File 2) | Host: Room tone row; the card | built (a label, as in the game) |
| Chat presets | - | NOT BUILT (our chat is free text) |
| Players 2-4, password | Host rows | built |
| Wait limit, friendly fire | - | NOT BUILT (server-defined; not on the discs) |
| Area names and flags (Free Area, Nightmare, Survival, Panic, Infinity, Elimination, Showdown) | - | NOT BUILT: server-defined. A server choice is built; an area choice inside a server would need the server to list areas (the directory has none yet) |
| HDD-only / DVD-only / install / event areas and rooms | - | not applicable: a PC build has no HDD install; event limits are a PS2 server feature |
| Quick Start, friend list, friend search (File 2) | Browser: Quick join; Lobby pages with made-up data (preview only) | Quick join built; the others only as preview pages |
| Records and rankings pages | Lobby pages with made-up data (preview only) | preview pages only; no real records kept |
| Server patch / shutdown notice (File 1) | Lobby page "Server notices" (preview only) | preview page only |
