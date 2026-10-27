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

## em22, the Colmillos: ported (2026-10-28)

The brain is re4::Colmillo (packs/re4/re4_dog.h). Its header lists what is ported, what stands in where the World has no answer
yet (route finding, the player aiming at it), and what isn't done yet.

- **Body.** It is built as a zombie's model by re4_as_enemy.py's dog_nodes:
  - its bones sit in the zombie's 22 nodes where they do the same job;
  - Outbreak's hit spheres sit on nodes 21, 10 and 3, which hold its head, chest and body;
  - its other bones carrying vertices come after those, 33 nodes in all.
- **Node limit (measured).** A mesh's palette of node matrices must stay at 32 or fewer.
  - With all of its bones, the dog's mesh used 34 and the game drew nothing of it, though its brain ran, it bit and it was hit.
  - The Ganado's body (palette 26) built through the same pipeline drew.
  - File 1's own models use at most 32 (E07_00); most use 24 or fewer.
  - With its back plates (31-34) weighted to their parents, the dog uses 30 and draws. Those are the plates em22OpenBack opens
    for the parasites.
  - The rule for later modules:
    - Weighting a bone to its parent is fine for small parts (the dog's plates).
    - A body that really needs more than 32 matrices is split into several meshes by bone groups, each of 32 or fewer. That
      covers the bosses, with 85-201 bones.
    - Bones are never weighted away to make a body fit.
- **Player motions.** The player's side of its attacks is em22.dat's own player motions (0x35-0x38, 0x4D), laid as table 6's
  616-620. They map to World::HeldMotion's DogPinned to DogLashed.
- **Kind 1 or kind 2.** It is hosted as kind 1, the zombie, like the Ganado.
  - The kind tables are at 0x6D7040 (the routine index by kind) and 0x6D7110 (the routines).
  - Kind 1's frame routine is 0x664290, which Re4Enemies overrides. Kind 2's (Outbreak's dog) is 0x5D4430, which nothing hooks.
  - Re4Enemies' hit check (HitOf) reads the zombie's spheres.
  - Kind 2 would need the framework to hook 0x5D4430 and read the dog's spheres, for no gain measured: on kind 1 it hunts,
    bites, is hit on its head, chest and body, and dies.
- **Measured in the bar** (headless; three dogs, File 1, BH_RE4_ENEMIES_LOG):
  - It hunted Kevin: run about, charge, turn, growl.
  - It leapt and pinned him (616), bit him while he mashed (617), took 200 of RE4's points for a failed mash (1179 -> 796), and
    killed him at 1 (619).
  - A second dog didn't leap onto him while he was held.
  - Pistol hits made it flinch (Dm_Small), except while its parasites grew, as em22DmCk's 0x22 flags have it.
  - A kill blew it away (Dm_Blow) and the corpse sank (Die_Lost).
  - With Original game on, no RE4 code ran: no log lines, no bites.
- **Not done yet:**
  - the parasites drawn: the lash hits him unseen (em25's model is drawn now, Re4Effects::ShowPosed: a parasite drawn on its parts
    could use the same);
  - (fixed since: a scene's motion before its brain takes over is its module's idle, re4::SceneIdle; the Studio lays the
    player's RE4 motion banks for RE4 enemies too.)

## The framework for small creatures (2026-10-28)

- **Off the floor.** Outbreak's floor pass (0x606150, run for every character after the frames) puts a character's height on
  the floor under it (+0x170) unless its byte +0xBA5 is set. That byte is the game's own "off the floor" flag, set by its
  jumps, climbs and falls, and cleared by each frame routine (FrameBefore clears it as the zombie's does). A brain in the air
  says so (Enemy::Airborne) and the host sets it after Step.
- **Hit spheres.** A zombie record's spheres come from its class's static table (0x6DFC80: the head on node 21, radius 25 cm;
  the body on node 10, 32 cm; the legs 70 cm under node 3, 30 cm), shared by every zombie and recounted each frame by
  0x5AB840 (the count at +0x1E0). A small creature keeps the first two (Enemy::HitSpheres, applied by
  Re4Enemies::EnemySpheres, an override of 0x5AB840); the legs' sphere would hang in the air beside it.
  - The radii stay the zombie's: a bat's hit zone is about twice RE4's (15 cm), a crow's about RE4's (25).
  - If a creature's play suffers from it (bats too easy to hit), the next step is per-enemy radii by a native sweep override
    (as GuestWeapons::Sweep's, 0x5AA9B0), not guest memory.
- **Swapped models.** A body's models its brain swaps (em23SetWing's folded and spread wings) hang on node sets, copies of
  their bones (outbreak_enemy.SetBone, nodes.txt's third word), shrunk to nothing while Enemy::SetShown says not.
- **Layout.** re4_as_enemy.pinned_nodes lays a small skeleton into a zombie's record: chosen bones on nodes 21 and 10 (the
  spheres'), the rest after their parents, padded to 22 nodes.
- **Placement.** RE4's set and flag (cEm::set, cEm::flag) come from an enemy edit's re4_set and re4_flag, through brains.txt's
  "set N" and "flag N".
- **No ceilings.** Outbreak's rooms have floors and 2D walls only (Re4Objects::GroundHeight, Parts::WallBetween), no ceiling
  collision, so a flyer indoors goes up through the roof where RE4's checkAir would have stopped it at the ceiling.

## em23, the crow: ported (2026-10-28)

The brain is re4::Crow (packs/re4/re4_crow.h); its header lists what is ported and the stand-ins.
- **Body.** Its body (entry 1) and both wing models (entry 3 folded, set 1; entry 2 spread, set 2), 38 nodes, one mesh of 31
  matrices.
- **What RE4 does with it.** It pecks about on the ground until the player comes within 5 m (10 m while he shoots), takes off
  turning away, circles over him at 8 to 12 m for good, and is shot down (900 to 1099 from a handgun, 9999 from most else): dead,
  or flapping back up to take off again. It never attacks him.
- **Unreachable in RE4, not ported:** Landing, ToCorpse and Eat (landing on a corpse the room hands it, pecking at it) and
  TakeoffDash. Nothing sets routine 5 (Landing), which is their only way in:
  - the decomp has no setRno(1, 5) in em23.cpp and no room code setting pCorpse;
  - the PS2 em23.rel (BIO4DAT.AFS; its routine table at 0x6c90, Landing 0x18e8) has no store of 5 to r_no_1 (+0x119): its
    stores set 1, 2, 3 and 4.
- **Measured in the bar** (headless; every enemy a crow, BH_RE4_ENEMIES_LOG):
  - they waited on the floor by the door, took off (Wait 1 -> Takeoff 2 -> Turn 4) when Kevin came within 5 m, and held 10 to
    11 m over the floor, through the bar's roof (no ceilings in Outbreak);
  - the partners' pistol hits landed on its spheres 0 and 1 only, and killed one (683 hit points, 900+ off): Dm_Air, then
    Die_Normal;
  - with Original game on, no RE4 code ran (no log lines).
  - Pictures: the scratchpad's evidence/crow_ground.png, crow_takeoff.png, crow_flying.png, crow_dead.png.
- **Not done yet:** its effects (EFF_EM23: blood, feathers), the dropped item, its random size, the burning death's
  darkening. STA_PL_FIRE, the player shooting, is a stand-in (never), so it startles at 5 m only. That needs the weapons' fire
  gate to say when a shot went off.
