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

## Second pass: the whole Ninjacornix/reo recomp (README, MODDING.md, CHANGELOG to v1.0.0, docs list), 2026-12-08
Status as before. "Have" means done in this port; "queued" an existing item; "new" an item added now (189 to 198).

| Feature of theirs | Status |
|---|---|
| Online co-op for up to 4, host from the launcher, join by address or from a LAN list, no accounts | queued 1, 2, 160 (LAN list, join by address, no accounts added: new 189) |
| UPnP port forwarding, VPN advice, the port table | new 189 |
| Local server with account creation and automatic room, native online transport | queued 154, 160 |
| Graphics: 4x internal, 16:9, 21:9, 32:9 | have 1x to 8x and 16:9; ultrawide queued 6 |
| FXAA and SMAA | FXAA have; SMAA new 190 |
| Aspect and fit modes (fit, fill, stretch) | new 191 |
| Brightness and gamma; texture and anisotropic filtering | have |
| Graphics preview in the settings | queued 105 (live preview) |
| Separate master, music, effects, voice, UI volume; output device; spoken subtitles | queued 107, 65 |
| Paused music no longer continues under movies and cutscenes | new 192 (check both games) |
| DualSense, DualShock 4, Xbox, keyboard, all remappable; rumble switch | have |
| DualSense light bar by health, haptics | queued 150, 57 |
| Seeded Randomizer for both games (items, guns, ammo, enemies), host settings adopted by joiners | queued 82 |
| Asset replacement packs: a zip with pak.json, replacements by archive entry, SHA checks, conflict detection, pack manager | queued 10, 74; the format and checks: new 193 |
| Gameplay mods as one JSON file | new 194 (first step before the scripting API, 172) |
| Executable string edits; mod-controlled timed examine messages | queued 10 (added to it) |
| Built-in cheats; maximum result points; infinite escape time; unlock everything; File 3 characters | have; File 3 characters queued 151 |
| Import PCSX2 data cheats (.pnach files) | new 195 |
| Memory card profiles; import another install's profile | queued 152; import: new 196 |
| Save backups and a logs page in the launcher | have (backups), queued 136 (manager) |
| Live slowdown checker (finds and reports frame slowdowns) | new 197 |
| GPU movie decoding option | new 198 |
| A document of where the port diverges from the original | new 198 (same item) |
| Start at the main menu; Network Game straight to the list; HDD INSTALL removed | have the first and last; second queued 148 |
| Modern camera both games, toggle key, mouse look and right stick | have; rebuilt from the decomp (120) |
| Windows x64 package, native Linux launcher, macOS notes | have all three packages in v0.2.0; checks queued 84 |
