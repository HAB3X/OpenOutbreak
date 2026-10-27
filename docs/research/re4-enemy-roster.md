# RE4's enemy roster in Outbreak: what's left and how it's laid out on the disc

The Ganado (em10's code, with every Ganado pack em10-em20's bodies) is ported: packs/re4/re4_ganado.h. This is the rest of RE4's
enemy modules, from the GameCube decomp's module headers (~/Downloads/re4-master/src/emNN, reference only) and the PS2 disc's
BIO4DAT.AFS packs (surveyed 2026-10-27: entries by tag, each model's bone count from re4_bin.read).

| Module | What it is (decomp header) | Code (lines) | PS2 pack | Models' bones |
|---|---|---|---|---|
| em21 | the village dog (runs from the player) | 1,351 | 375 KB, BIN 1, FCV 17, SEQ 16 | 32 |
| em22 | the wolf-dogs (Colmillos): hunt along the route | 2,915 | 795 KB, BIN 3, FCV 46, SEQ 34 | 42, 10, 19 |
| em23 | the crow | 1,067 | 190 KB, BIN 3, FCV 19 | 24, 11, 7 |
| em24 | the snake (jumps from a box, or coils) | 619 | 200 KB, BIN 2, FCV 17 | 15, 1 |
| em25 | the parasite out of a host's head (Plaga) | 1,852 | 714 KB, BIN 2, FCV 32 | 36, 10 |
| em26 | a large stationary biter (unidentified) | 589 | 213 KB, BIN 1, FCV 9 | 27 |
| em27 | the lake fish | 1,028 | 57 KB | 10 |
| em28 | the chicken | 796 | 124 KB | 19, 1 |
| em29 | the bats | 1,300 | 95 KB | 12 |
| em2a | traps (bear trap, ...) | 1,024 | 308 KB | 3, 3, 3 |
| em2b | the giant (El Gigante) | 6,397 | 4.8 MB, BIN 14, FCV 118 | 68-78 |
| em2c | the insect boss and its tail | 6,445 | 3.0 MB, FCV 81 | 201, 20 |
| em2d | the camouflaged insect (Novistador) | 6,517 | 3.2 MB, BIN 6, FCV 66 | 91, 57, 8 |
| em2e | a small crawler | 492 | 34 KB, no motions | 4 |
| em2f | the lake monster (Del Lago) | 1,801 | 1.7 MB | 35, 29, 10 |
| em30 | a stationary boss, three parasite heads | 557 | 1.2 MB, FCV 14 | 145-149, 7 |
| em31 | a giant (types 0 body, 1 ...) | 5,208 | 3.0 MB, FCV 83 | 83, 143, 60 |
| em32 | the caged container boss (U-3) | 5,054 | 5.6 MB, FCV 98 | 101-120, 16 |
| em34 | em33/em34/em37: large biters | 637 | 2.7 MB, FCV 7 | 113-201 |
| em35 | the beam hall boss (Mendez) | 5,127 | 3.6 MB, FCV 83 | 78-85 |
| em36 | the regenerating enemy (Regenerador, Iron Maiden) | 5,241 | 3.1 MB, BIN 32, FCV 75 | 48 |
| em38 | a boss of several enemies (Salazar's) | 2,805 | 2.6 MB, FCV 54 | 59, 19-21 |
| em39 | the knife fight / ruins boss (Krauser) | 8,840 | 4.3 MB, FCV 170 | 131, 12 |
| em3a | the helicopter | 1,621 | 444 KB | 13, 11 |
| em3b | the truck, the mine carts | 995 | 326 KB | 8, 7 |
| em3c | a humanoid that grabs, kicks, its head bursts; parasite-head types | 2,474 | 1.3 MB, FCV 55 | 31, 18, 26 |
| em3d | the support helicopter (an ally) | 953 | 155 KB, no motions | 16 |
| em3e | the shooting gallery's targets | 742 | 1.0 MB, no motions | 1-2 |
| em3f | not in the decomp's modules (to identify) | - | 2.4 MB, FCV 97 | 56, 15, 12 |
| em18 | the merchant (not an enemy) | - | - | - |

The PS2 disc also has area packs past em3f (em44-em71, ema0-emae, "low" variants): Ganado bodies of other areas (34-42 bones,
em10's layout) and em71 (68-78 bones, El Gigante's). They are bodies for ported brains, not new enemies.

## What porting one needs

1. Its own brain in packs/re4 (as re4_ganado.cpp is em10's), against the shared World, from its module's routines.
2. Its pack folder written from its emNN.dat: skeleton, model nodes, FCV/SEQ motions, sounds (as re4_as_enemy.py writes em10/).
3. Its body built into an Outbreak enemy model (outbreak_enemy.nodes lays out em10's 34 bones; other skeletons need their own
   layout). Skeletons past an Outbreak zombie's node budget (the Ganado's 37 nodes already exceed the zombie's 23 and play)
   must be checked against the game's limits and the limits lifted in the runtime where they bite (the bosses: 85-201 bones).
4. Re4Enemies dispatching by module: done. A brain is a re4::Enemy (packs/re4/re4_enemy.h) made by re4::MakeEnemy(module);
   each module's pack is Re4Pack::Folder()/emNN, loaded on first use (src/re4_enemy_packs.h); brains.txt, at the pack's top,
   names a class's module ("CLASS em25"; "ganado" is em10's). A module ported adds its brain to MakeEnemy and its skeleton's
   type and node layout to tools/guest/re4_as_enemy.py's MODULE_TYPES and MODULE_LAYOUTS.
5. Bosses need their arenas' objects (El Gigante's houses, Del Lago's boat and lake, U-3's containers, Mendez's beams).
