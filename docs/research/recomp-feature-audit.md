# Feature audit of the other Outbreak recomps, mods and tools (2026-12-08)

Read from each project's README and changelog in `~/Developer/outbreak-decomp/repos/`. Status: **have** (done here), **queued** (an
item in `docs/HANDOFF_TODO.md`), **new** (added to the list by this audit, items 146 to 156).

| Source | Feature | Status |
|---|---|---|
| reo-ninjacornix (REO recomp) | Modern camera, first person, mouse look | have (being rebuilt from the decomp, 120, 121) |
| | Boot straight to the main menu (logos and notices skipped) | have (Skip intro movies; check the notices too) |
| | Network Game straight to the server list, about 10 s instead of 40 | new 148 |
| | HDD INSTALL removed from both main menus | new 149 |
| | Analog movement as a native implementation | queued 132 |
| | V-sync On, Off, Adaptive | new 147 |
| | Internal resolution Native, 2x, 4x; named window resolutions (HD, FHD, QHD, 4K) | have (1x to 8x, a list of sizes) |
| | Performance counter: FPS, frame time, game updates per second | new 146 |
| | Master, Music, Effects, Voice and UI volumes; output device; spoken subtitles | queued 107, 65 (Voice and UI added) |
| | Rumble switch; DualShock 4 and DualSense input | have |
| | DualSense light bar by health (green, yellow, red) | new 150 |
| | Unlock everything: scenarios, difficulties, costumes, NPCs, collection | have |
| | Unlock the 25 hidden File 3 characters in File 2 solo | new 151 |
| | Maximum result points, infinite escape time | have |
| | Randomizer: items, guns, ammo, enemies (56 profiles), seed per game, host settings adopted by joiners | queued 82 (details added) |
| | PAK asset replacement, executable string edits, timed examine messages for mods | queued 10, 74 |
| | Memory card profiles | new 152 (with the save manager, 136) |
| | Disc reads in the background (no freezes) | check: new 153 |
| | Dedicated server hosting with fastest-clear rankings | queued 2, 61 (rankings added, 154) |
| | Hidden cursor over a focused fullscreen game | have |
| Outbreak Web and Desktop | Screen kept awake while only a controller is used | new 155 |
| | No slowdown when the window loses focus (or pause there) | have (Pause in the background) |
| | Memory cards, player name and bindings kept in the profile; export and import | have (28) |
| Outbreak Status Tracker DX and the older trackers | Live map: teammates and facing, enemies and HP, items and SP items, visited rooms, Danger and Down flashes, gas room indicator, Flashback maze guide | queued 38, 47 (extended, 156) |
| Raccoon's ModernCam, FirstPerson, Cheats, GreatestHits cheats | the features of each | have; being rewritten (92 to 94) |
| Apocalypse mod (File 1 and 2) and Madness mod (File 2) | Community stage mods: changed enemy behaviour, timers, item economy, new areas; mod.json with a CRC check | new 157: load their format, or document how to port them |
| outbreak-translation repos | Translations | have (20) |
| bioserver, stormcrow, pal servers | DNAS replacement, web front, accounts, rankings | queued 1, 2 |
| REOF2 decompilation (Windows boot to menu) | a decomp of File 2 for reference | reference only |
| Dead Aim tool (Bullseye) | not Outbreak | none |

Everything marked new is in `docs/HANDOFF_TODO.md` as items 146 to 157.
