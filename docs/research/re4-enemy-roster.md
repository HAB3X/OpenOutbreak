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
| em26 | the cow (the village's cattle: chews, lows, butts when hurt): ported | 589 | 213 KB, BIN 1, FCV 9 | 27 |
| em27 | the lake fish | 1,028 | 57 KB | 10 |
| em28 | the chicken | 796 | 124 KB | 19, 1 |
| em29 | the bats | 1,300 | 95 KB | 12 |
| em2a | traps (bear trap, ...) | 1,024 | 308 KB | 3, 3, 3 |
| em2b | the giant (El Gigante) | 6,397 | 4.8 MB, BIN 14, FCV 118 | 68-78 |
| em2c | the insect boss and its tail | 6,445 | 3.0 MB, FCV 81 | 201, 20 |
| em2d | the camouflaged insect (Novistador) | 6,517 | 3.2 MB, BIN 6, FCV 66 | 91, 57, 8 |
| em2e | the small spider (crawls about, on walls too) | 492 | 34 KB, no motions | 4 |
| em2f | the lake monster (Del Lago) | 1,801 | 1.7 MB | 35, 29, 10 |
| em30 | a stationary boss, three parasite heads | 557 | 1.2 MB, FCV 14 | 145-149, 7 |
| em31 | a giant (types 0 body, 1 ...) | 5,208 | 3.0 MB, FCV 83 | 83, 143, 60 |
| em32 | the caged container boss (U-3) | 5,054 | 5.6 MB, FCV 98 | 101-120, 16 |
| em34 | em33/em34/em37: Mendez, Salazar and Saddler walking up to the player (their story appearances) | 637 | 2.7 MB, FCV 7 | 113-201 |
| em35 | the beam hall boss (Mendez) | 5,127 | 3.6 MB, FCV 83 | 78-85 |
| em36 | the regenerating enemy (Regenerador, Iron Maiden) | 5,241 | 3.1 MB, BIN 32, FCV 75 | 48 |
| em38 | a boss of several enemies (Salazar's) | 2,805 | 2.6 MB, FCV 54 | 59, 19-21 |
| em39 | the knife fight / ruins boss (Krauser) | 8,840 | 4.3 MB, FCV 170 | 131, 12 |
| em3a | the helicopter | 1,621 | 444 KB | 13, 11 |
| em3b | the truck, the mine carts | 995 | 326 KB | 8, 7 |
| em3c | the Armadura (the Plaga in a suit of armour): swings, kicks, its head bursts and its Plaga bites | 2,474 | 1.3 MB, FCV 55 | 31, 18, 26 |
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

## The Regenerador (em36), 2026-10-28

- **The Regenerador's body.** em36.dat's entry 0 is the core (hips and legs' roots, 46 bones and two unused records past them); entries 1-14 are
  em36PartsSet's swapped models in pairs, whole then stump: the torso, head, right arm, left arm, right leg, left leg, and the
  body over the core (whose second is the death's). Each pair is a node set (copies of the bones its model's vertices hang on), so
  the brain shows one of each (SetShown). The body builds as meshes of 32 matrices or fewer.
- **The Iron Maiden** (types 2 and 3) is entry 17 with its own swapped models 18-31 (the same sets 1-14). Its skeleton is the
  Regenerador's 46 bones and 14 spine bones (46-59, em36_spine_parts) on them, so both types are built on it, in one layout.
- **The node limit: 128.** A model is drawn with its nodes' matrices in the PS2's 16 KB scratchpad (0x70000000): the layout with
  both types' sets as copies (164 nodes) crashed the draw touching 0x70004000; 128 drew. regen_nodes keeps it to 122: a bone only
  one set's model hangs on (and everything under it) is that set's node itself, not a copy, and the plain nodes past the zombie's
  22 that no model hangs on are left out (WriteLocals takes a node's turn from its bone's world, so its parent can be any node).
- **A build that crashed and why it wasn't the body.** Builds of it stopped the game's VIF1 at the room's start for a while; the
  cause was a runtime binary older than the patch's tools (the models' heap moved to the extra main memory, de947d9): a Ganado
  built then crashed the same way. Rebuilt, the 252,800-byte body plays.
- **Hits.** Outbreak's three spheres say only that the record was hit. RE4's hit code finds the part itself (DamageYarare); here the
  shot's line (from the shooter's hand 1200 mm up, along his facing and gun elevation +0xBC8: Hit::direction) is met with
  em36's own capsules (YarareAdd's offsets, radii and lengths), a lost limb's switched off (em36YarareCk), the weak points' only
  through the thermal scope. The game's weapon damage is taken first; a weak point's 1000 is put in its place (Hit::taken).
- **The thermal scope (what the weapons side needs to give).** RE4 shows and lets the rifles (9, 0xA, 0x28) hit the weak points only with STA_THERMO_GRAPH (the Infrared
  Scope's view). The weapons side has no Infrared Scope and no scope view: World::ThermalScope is false unless
  BH_RE4_THERMAL_SCOPE=1. What it needs: RE4's Infrared Scope item, fitted to the Rifle and the semi-auto Rifle (RE4 weapons 9,
  0xA and the Rifle's scoped 0x28); the scoped first-person view while aiming one; the thermal look in it, the em36 weak points'
  models (em36.dat's 0x81 with 0x82, on parts 3, 2, 0x2D, 0, 2 at em36WeakInit's offsets) drawn only then; and
  World::ThermalScope true while it is up (OutbreakWorld's, src/re4_enemies.cpp). The hits need nothing more: a rifle shot's line
  is already met with the weak points.
- **Measured in the bar:** walk, grab and bite (HP logged), the arm swing, torso and arm lost and grown back, death by damage; the
  weak points' rule in re4_ganado_test.

## The floor Plaga on its host's record (2026-10-28)

RE4's Plaga out on the floor is an enemy of its own (em25, its own hit spheres). Outbreak's hits, the player's aim and the room's
collision all work on enemy records (0x3FFCA0, 50 of them), and the Plaga has none. Two ways were weighed:

- **A record of its own.** It would need a free slot made at run time (the room's enemy table, its class, model and sphere tables,
  Outbreak's spawn code run for it), and the room's enemy count and "room cleared" checks would see an enemy the room never had.
- **Its dead host's record (chosen).** The host is dead and still from the moment the Plaga leaves it, so its record is free to
  carry the Plaga: Re4Enemies (PlagasFrame) puts the record where the Plaga is, gives it the Plaga's life and facing, and puts the
  record's hit spheres on the Plaga's head, middle and tail (bones 3, 1, 26; RiderSpheres). A hit on the record is the Plaga's
  (RiderHit: em25SetDmVal's twice the weapon's life, the flash's death outright, the Plaga's own reaction).

What it costs, and how it is kept out of the way:

- **The corpse has no collision of its own** while the Plaga has the record (the record is where the Plaga is). The corpse is drawn
  where it fell by moving its nodes (WriteLocals' corpse transform), not by moving the record. RE4's corpses don't block either.
- **The record looks alive to Outbreak** (its life the Plaga's) until the Plaga dies: aim and hits go to it, as they should.
- **Outbreak's own death and cleanup of the record wait for the Plaga.** RE4's brains run the record's frame in place of
  Outbreak's (0x664290), so Outbreak's death routine never runs for it. When the Plaga dies or its 900 frames run out, the record
  goes back to the corpse's place and facing at life -1 ("gives enemy N's record back").
- **One Plaga per host.** A host's record carries only its own Plaga (Slot::rider). A Plaga born on the floor with no host
  (P_Birth) would still have no record.
- **The player's aim.** The game tilts the player's gun at nothing for an enemy (only his pad does), and the record's nodes are
  the lying host's, so his level shots went over the Plaga. Re4Enemies::GunElevation tilts it down at the Plaga's middle from his
  hand (his node 0xB) while the record is his aim target, as it does for any RE4 enemy sitting under his hand (below).
- **Measured in the bar** (headless, Kevin's .45 equipped from the status screen, kept 2.5 m off it): the Plaga took the record
  ("plaga 1 takes enemy 47's record"), two shots hit it ("hp 1000 -> 280", then "280 -> -530"), it died and the record went back
  to the corpse at life -1. Without the tilt, one shot in about fifteen hit it. The ridden record stayed targetable (its +0xC94
  flags 0) and the room's aim picked it.
- **Hits ignored by the dead host don't apply.** A dead Ganado ignores hits (group 3), but a record with a rider passes its hits
  to the Plaga instead (EnemyDamage).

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
- **The startle.** STA_PL_FIRE is World::PlayerFired (GuestWeapons::PlayerFiredThisFrame). Measured: crows waiting 7 m from
  Kevin took off at his shots (7.1 to 7.3 m).
- **Not done yet:** its effects (EFF_EM23: blood, feathers), the dropped item, the burning death's darkening.

## em29, the bats: ported (2026-10-28)

The brain is re4::Bat (packs/re4/re4_bat.h); its header lists what is ported and the stand-ins.
- **Body.** Entry 0 (12 bones) laid out by pinned_nodes: the body on node 10, the head on 21; drawn 1.5 times its size, as
  em29_R0_Init's scale (Enemy::Scale).
- **What RE4 does with them.** They wait on the ground or hang from the ceiling until the player comes within 5 m, then fly
  about him (toward him, back to their start past their guard radius, shying off within 60 cm), kept 100 mm to 2500 mm over
  the floor and pushed apart. A handgun takes 999 or 1000 of their 1000, most else 9999. Shot, they fall, then die or get up
  and wait again. A dead bat fades and comes back at its start while another lives, until ten have died in the room, when the
  rest fly off and fade. They never attack him.
- **Unreachable in RE4, not ported:** AtkDash (a swoop, 10) and AtkRush (the swarm on his head, 20 a touch, opened by
  AtkDash's CTRL12_ID_EM29_RUSH). Nothing sets routine 4 or 5:
  - the decomp: Walk's timer starts Walk again (setRno(1, 2)), there's no setRno(1, 4 / 5), and no room code drives the bats;
  - the PS2 em29.rel (BIO4DAT.AFS; its routine table at 0x7390: WaitLand 0x870, WaitCeiling 0xad8, Walk 0xd08, Turn 0xfe8,
    AtkDash 0x11e0, AtkRush 0x13f0) stores only 1, 2 and 3 to r_no_1 (+0x119), in either the byte stores or any wider one;
    its Walk restarts Walk too.
- **Their own life.** em29DmCk's damage is the bat's own, whatever the weapon's power, so the brain keeps its life as its last
  frame left it and undoes the game's damage to the record (the crow too).
- **Measured in the bar** (headless; every enemy a bat, BH_RE4_ENEMIES_LOG):
  - they waited on the floor and flew up (Walk 2 <-> Turn 3), 0.9 to 1.7 m over the floor;
  - a pistol hit on the ground left one at 1 (Dm_Land, Dm_Recovery, then flying); the next killed it (Dm_Air, Die_Normal);
  - a dead bat came back at its start while another lived (Die_Reset, then Walk);
  - shot while lying on the floor, a bat fell through it until the fall's floor test took a floor at its own height (fixed:
    RE4's line test from pos_old meets it);
  - with Original game on, no RE4 code ran.
  - Pictures: the scratchpad's evidence/bat_by_kevin.png, bat_down.png. Not pictured in flight: the partners shot them down
    within seconds.
- **Not checked:** ten dead and the rest flying off (the bar has three bats), a ceiling bat (a placement's height: the Studio
  puts enemies on the floor), the escape point (a stand-in).
- **Not done yet:** their effects (EFF_EM29), the grenade's and the flash's blasts on them, fading drawn as a fade (it shows
  or not). Their hit spheres are the zombie's radii, about twice RE4's 15 cm.

## em24, the snake: ported (2026-10-28)

The brain is re4::Snake (packs/re4/re4_snake.h); its header lists what is ported and what isn't yet.
- **Body.** Entry 1 (15 bones, two chains from bone 0: 1-5 to the head, 6-14 to the tail) laid out by pinned_nodes: the head on
  node 21, the middle (7) on 10; drawn 1.1 to 1.25 times its size, as em24_R0_Init's.
- **What RE4 does with it.**
  - Set 0 is a snake in a box: coiled, facing the player, out of the hits' way until its box is opened (its placement flag's
    bit 0). 45 frames later it springs at him, the bite on its head taking 100 (never his last), and lands free.
  - Any other set is a free snake: it slithers about away from him and pauses when it's held back.
  - Every hit kills it but the mine's, the flash's and 0x14, 0x16, 0x2A. It sinks and fades away.
  - Only the box snake's spring ever hurts him.
- **The release hook.** Snake::Release() sets the flag's bit 0, as RE4's room code does when the box breaks. Until RE4's
  breakable crates exist (below), a placement opens it: an enemy edit's re4_flag 1 (brains.txt "flag 1").
- **Unreachable in RE4, not ported:** CoilWait and Coil (coiled up facing him) and R0_Damage. Nothing sets routine 1 or 3,
  neither in the decomp (no setRno(1, 1 / 3); em24DmCk goes straight to dying) nor in the PS2 em24.rel (its routine table at
  0x5c10: BoxWait 0x8e8, CoilWait 0xc10, Free 0xd40, Coil 0x1160; its r_no_1 stores set 0 and 2).
- **Measured in the bar** (headless; every enemy a snake, BH_RE4_ENEMIES_LOG):
  - box snakes (flag 1) placed 1.2 m in front of Kevin: one sprang (its sound 4), bit him ("hurts the player 100 (RE4's
    points): hp 2300 -> 2108"), and went free;
  - snakes shot while they waited their 45 frames, or while free, died (one hit each) and sank 4 cm out of sight;
  - free snakes (set 2) slithered about and never bit;
  - with Original game on, no RE4 code ran. The bodies are still the patch's: on Outbreak's zombie brain they came at Kevin
    and hurt him (2300 -> 2080), as the dog's did.
  - Picture: the scratchpad's evidence/snake_free.png.
- **Not done yet:** its effects (EFF_EM24), the egg it drops (id 8, 9 or 0xA), its tilt on slopes, the fire's kill, water.

## RE4's breakable boxes and barrels: ported (2026-10-28)

RE4 makes them enemies (cEmBox, game/embox.cpp; enemy id 0x43). EtcModel.cpp's Et01, Et02, Et11 and Et1e make the wooden
boxes and the barrels (box types 0, 1, 3 and 5). So here each is an enemy too: re4::Box (packs/re4/re4_box.h), its etc model
its body, each etc id a module (et01, et02, et11, et1e).
- **What RE4 does with them.**
  - Shots and the knife break them (1000 hit points; 1000 from a handgun, the knife (0x10), a rifle or a far shotgun, 9999 from
    the rest). The incendiary, the flash, the mine, 0x14 and 0x2A do nothing.
  - Breaking plays its type's sound (pl00's block 1: 0x1A a box, 0x3C a barrel) and drops the item the room's scenario item
    area links to it. That item is an RE4 ITEM_ID, or 0x1001/0x1002 for RandomItemCk's drop by what the player is short of.
  - There is no kick: cEmBox's action button only shows the "shoot it" hint, in four village rooms.
  - The room's code releases a snake inside (em24's flag bit 0): Snake::Release, called for a snake within the box's reach.
- **In the Studio.** RE4's wooden boxes and barrels put down as RE4 objects are made enemies by the build
  (bh_studio.re4_boxes_as_enemies). Each is a copy of the scenario's first zombie at the object's place, with the box's body,
  dropping the object's "re4" "item". Their bodies are the room objects' models, their repeating textures tiled (a barrel's goes
  round it twice), with two vertexless bones at half and 0.85 of the box's height for the hit spheres.
- **Outbreak's aim.** Outbreak has no free aim. Measured in the bar:
  - a ready-forward shot (R2, no target) hits a record even when it's untargetable (+0xC94 bit 0), but flies at a barrel's
    height, over a small box (seven shots, none hit);
  - the aim's target finder skips untargetable records and set-aside ones (0x100), as the partners skip set-aside ones.
  - So a barrel is untargetable and set aside: shot with R2, never picked over a zombie.
  - A wooden box is neither, but:
    - the partners leave it alone (PartnerAi::SetIgnored with Re4Enemies::PartnersLeave), and the snake in its closed box too,
      from the room's first frame (the class's choice before the brain's first frame: unflagged, a partner went for the boxed
      snake and broke the boxes round it);
    - the player's aim picks a box only when no enemy would do (Re4Enemies::AimTarget, an override of the target finder
      0x62D6A0, which the aim step 0x555210 calls; it writes the target at +0x24). Measured: with no zombie about, the aim locked
      on a box; with zombies come in, on them (classes 13 and 11), and on the box again with none in range.
  - The gun's elevation (game 0x556800, +0xBC8, s16 to +-0x2000): a partner's is set toward its target (0x346E40: the character,
    0xB, the enemy, its aim part +0x551); the player's only follows his pad, up or down (+0xF80's held bits 1 and 2, measured:
    the stick pushed down takes it to -0x1FFF, a fixed angle). So locked on a small box his level shots went over it.
    Re4Enemies::GunElevation does for the player what the game does for the partners: while his aim target is an RE4 enemy
    whose aimed point sits under his hand (a box, a snake, a Colmillo; a Plaga riding its host's record, whose aimed point is
    the Plaga's middle), his gun is tilted down at it from his hand (node 0xB) to the target's aim node (+0x551), as 0x346E40
    does for the partners. It's the one place that decides his tilt at RE4 targets; ModernCamera's free aim keeps its own.
    Measured: his aimed shot broke a small box, its snake sprang and bit him; his aimed shots broke the crates round him.
- **Broken.** It has no hit spheres (shots fly past; one standing broken in the way caught Kevin's), and it's hidden. Its life is
  its record's (0 broken), as the game moves enemies between records.
- **Measured in the bar:**
  - partners' and Kevin's shots broke boxes and barrels, each with its sound, its item logged;
  - a box with a snake inside broke, and the snake sprang and bit Kevin ("hurts the player 100 (RE4's points): hp 2300 ->
    2108");
  - pictures: the scratchpad's evidence/box_standing.png, box_broken.png.
- **Its item.** World::DropItem lays it with GuestWeapons::DropItem (the scenario's drop kinds are made when it has RE4 drop
  sources). 0x1001 and 0x1002 are rolled first by RE4's RandomItemCk(0x10, flag 0 or 1) (src/re4_random_item.h: what he's
  short of, from his RE4 rounds, herbs and life; a count of 0 the item's box count). Measured: four crates with 0x1002 rolled
  money, Handgun Ammo x10 twice and a Flash Grenade; the Handgun Ammo was laid where its crate stood and Kevin picked it up
  ("Got Handgun Ammo", 10 in his inventory: evidence/box_drop_pickup.jpg). Refused by DropItem, with its log line: money (no
  kind yet) and the grenades (no RE4 drop kind yet).
- **Not yet:**
  - the break's effects (et01.eff's boards and the rest) and the vases' break models;
  - the nest and the vases (types 4, 6, 7: their rooms' own sound banks);
  - the fire's break.


## em2d, the Novistador: ported on the floor (2026-10-28)

The brain is re4::Novistador (packs/re4/re4_novistador.h); its header lists what is ported and what isn't yet.
- **Body.** Entry 1 (91 bones, 52 with vertices) laid out by pinned_nodes with `keep` (only the bones with vertices and their
  parents: 55 nodes): the chest (3) on node 10, the head (5) on 21. Its 55 nodes are past one mesh's 32 matrices, so
  outbreak_character.build splits it into two meshes (32 and 21 matrices).
- **What RE4 does with it, ported.**
  - It waits crouched until it finds the player, then walks at him camouflaged.
  - Its attacks, by distance: the slash within 2 m (500), the leap at 2.5-3.5 m, the poison spat or the head bite at 3-4 m.
    - The leap knocks him down (300), or, when he's down to 300 or less (half the time), lands on his face: 500 a bite while
      he mashes, torn off at over 30 presses, else bitten again and killed at 1.
    - The head bite kills outright and takes his head.
  - Its flinches, its fall onto its back, getting up, its deaths, and the corpse sinking and fading.
- **The player's side** of the face grab and the knock-down plays em2d.dat's own player motions (0x5F, 0x63, 0x61, 0x62,
  0x64, 0x66), baked onto every character as ids 621-626 (re4_player_motion.py's NOVISTADOR_MOTIONS).
- **The poison** is re4_thrown's Spit (obj08), with em2d's power (500), effects (EFF_EM2D 0xB, 0xA, 0x1D) and sound (0x18).
- **The camouflage.** RE4 fades the body to a refracting shimmer (model alpha toward 32) while it walks the floor, with a
  20-frame glimpse (alpha toward 128) every 150-299 frames. It comes out of it to attack, when hit, when poisoned, and once
  the player is dead. Outbreak draws a character whole or not at all, so the body is hidden while that alpha is under 64.
- **Not done yet:**
  - JumpDown: em2dJumpDownCk finds ledges by the collision's attribute bits (0x102010), which Outbreak's files don't carry.
  - The nest (set 4's R213NestWait).
  - The kick that throws it off his face: RE4's action button, which the World doesn't have.
  - The melted head of the face-grab death.
  - Its effects and eye glow, the catch cameras, doors, fire, and the room's return points.
- **The flyer** (type 4, its winged body em2d.dat entry 9; RE4 set 1, brains.txt "type 4" from the body choice em2d:4):
  hovering, flying at him or off, up and down, turning, the slash from the air, the dive that lands on his face (A_CatchHit:
  the same bite, flying off after) or knocks him down, taking off and landing (ToAir, ToGround, for set 1 only). In the air a
  hit does 18 or 25 times its damage: one shot downs it (Dm_Air, Die_Air). It has no camouflage. Its ceiling (A_Up's limit) is
  20 m up, RE4's answer with nothing over it, until the room has a ceiling to find. Both bodies share one layout (bones 1-56).
  Measured in the bar: one hovered and flew about, was shot down in one hit and died on its back; another dove onto Kevin's
  face (621), bit him twice (2300 -> 1342 -> 384), was torn off (624) and flew off (A_Back). Picture:
  evidence/novistador_flyer.jpg.
- **Walls and ceilings** (2026-10-28). Two pieces Outbreak lacked were built:
  - *A ray against the room* (World::SceneryHit, RE4's SatMgr.hitCheck): the nearest of the walls file's, the ground file's
    and the room's ceiling triangles a segment crosses, its point and its surface's normal facing the ray (src/collision_ray,
    unit-tested on six of the bar's own wall triangles; Parts::WallHit, GroundHit).
  - *Ceilings.* Outbreak's collision files have none. Measured, the room models do where the camera sees them: rays up from
    the floor every 50 cm met a model triangle over 32% of the bar's floor (most at 3.5-4 m) and 29% of File 2's r0400300.
    So a room's ceiling is its model's near-flat triangles over the floor (tools/guest/re4_ceilings.py, written by the Studio
    build to the pack's ceilings/ for a room with a Novistador, read by src/re4_ceilings), and where the model has none, a
    height the Studio gives the room (the room edit's "ceiling", in the room's units), else none (RE4's 20 m up).
  - The record's radius against the walls is +0x1B8 (a float, cm: 50 for every character in the bar). Kept as it was, a
    Novistador stopped 65 cm short of a wall; RE4 drops the scenario check while it walks a surface (cEm2d::move: none on a
    wall, 210 mm falling or hanging), so the brain's Enemy::WallRadius sets it (0, 21 cm) and the runtime puts it back.
  - Its body is turned to the surface by Enemy::BodyTurn (its frame, em->mat, against its facing), applied to its posed bones.
  Ported: up a wall it meets (Walk, SideStep, em2dWallWalkCk), up to the ceiling (ToCeiling; DownJump from its back), over a
  low wall (WallOver), W_Wait, W_Walk (its surface's normal from four probes, em2dSetWallMatrix2), the slash and the spit
  from a surface, W_Turn180, W_Fall onto him (his face, or knocked down), hanging from the ceiling (set 2: C_Wait, C_Fall),
  the wall walk test (set 5), and Dm_Wall, Dm_Ceiling, Die_Wall, Die_Ceiling.
  Measured in the bar (headless; the Studio's height 360 for the bar): one went up to the ceiling (3.6 m, upside down),
  walked it, slashed Kevin from it (2300 -> 1342 -> 384), spat from it, and dropped onto his face (W_Fall, then JumpAtkHit:
  2011 -> 1053 -> 95); set 5 walked up the bar's window wall, along the ceiling and down again; a four-minute run with the
  partners shooting had it shot off a wall (Dm_Wall) and killed, with no crash; with Original game on, none of it ran.
  Pictures: evidence/novistador_wall_ceiling.jpg (on the window wall, hanging over Kevin, on his face after the drop).
- **Measured in the bar** (headless, the partners' guns emptied, BH_RE4_ENEMIES_LOG; placed 5 m from Kevin):
  - It found him and walked at him unseen (alpha 32, a glimpse now and then).
  - It spat: "hurts the player 500 (RE4's points): hp 2300 -> 1342".
  - It leapt and knocked him down (his motion 626, 300 off).
  - It slashed: 500 off, killing him at 767.
  - Later it leapt onto his face (621), bit him (623: 2002 -> 1044 -> 86) and was torn off (624). Then it slashed again.
  - Shot by the partners (before their guns were emptied), it flinched, fell on its back, got up, and died (Die_Down, then
    Die_Lost).
  - With Original game on (options.txt "Gameplay: Original game = On"), no RE4 code ran.
  - Pictures: the scratchpad's evidence/novistador_bar.jpg (on his face, the bite, torn off; stalking unseen, and visible as
    it attacks) and novistador_body_bind.jpg.

## Cross-cutting: the kick prompt (not yet)

RE4 lets the player kick an enemy off or away with the action button at set moments: em2dActEvtSetKick (the Novistador on
his face or about to leap: JumpAtkCounter, plem2dKick) and the Ganado's stun kick. Both need player-side work: an action-button
prompt the World can raise (ActBtn.set) and the kick motion on every character (em2d.dat's 0x60 for the Novistador, Leon's
and Ada's own kicks). Until then, the Novistador's face grab is ended only by mashing.

## em3c, the Armadura: ported (2026-10-28)

Identified by its models (em3c.dat: two armours, entries 1 and 5; their chainmail, 3 and 7; two weapons, 8 and 10; the Plaga
heads, 71 with its tentacles 68, and 82) and its code (StartWait as still armour, the burst head and the parasite in its place).
The brain is re4::Armadura (packs/re4/re4_armadura.h); its header lists what is ported and what isn't yet.
- **Body.** Each type's armour, chainmail and weapon built into one model on the armour's 31 bones (they hang on the same bones
  by number, em3cModelInit's addModel): the hips (1) on node 10, the head (4) on 21; 1.2 times its size.
- **cObj16, ported for every module that uses it** (packs/re4/re4_obj16.h: RE4's Plaga heads, also em10's, em22's, em25's and
  em36's): its life, idle cycle, bite, decapitation, hit reaction, neck turned to him and its hits. Drawn by the runtime as RE4's
  own posed models (Enemy::Objects; the pack's objects.efm, objects.txt and object_ENTRY.txt: re4_as_enemy.py's DRAWN_OBJECTS).
- **The armour falling apart** (em3cPartsBombSet and Control: five-point pieces bouncing on its floor) and the head shrunk once
  it has burst: Enemy::Repose changes the posed bones after the motion.
- **The player's side** of the kick and the bite is em3c.dat's own knock-down (0x61), baked as id 627.
- **Measured in the bar** (headless):
  - A light Armadura's head burst under the partners' shots (sounds 7, 0x36, its head landing 8), its Plaga grew with its four
    tentacles, and its spitting head's open mouth took 500 off Kevin; its swing took 780 (2300 -> 1342 -> 0). Shot down, it fell
    apart (sound 4) and faded.
  - A dark Armadura's head burst at Kevin's shot; its Plaga's decapitation took his head (9999, "took the player's head").
  - With Original game on, no RE4 code ran.
  - Pictures: evidence/armadura_light.jpg, armadura_dark.jpg.
- **Not yet:** the ambush grab (set 2: its escape is the action button), doors, its effects (EFF_EM3C), the partner, the
  kick's mirrored knock-down (from behind). Set 1 stands still until its RE4 flag bit 0, as RE4's room scripts set it.

## em2e, the small spider: ported (2026-10-28)

Identified by its model (em2e.dat entry 0: a 4-bone spider, two textures) and its code (no motions: em2eFootMove swings its
legs; it dies to his step or any hit). The brain is re4::Spider (packs/re4/re4_spider.h).
- **Body.** Its 4 bones, the body (1) on node 21: one hit sphere. Out of the partners' and the aim's way (EM_STATUS_LOCKOFF).
- **What RE4 does with it:** waiting, crawling (10 mm a frame) and turning at random, its legs swinging; set 0 on the floor,
  any other on the surface 2 m ahead of it (em2eSetWallMatrix: walking the wall, its body turned to it, no wall collision).
  On the floor the player's step within 40 cm squashes it (RE4's STA_PL_SE_FOOT, his footstep: here, his moving this frame);
  any hit kills it.
- **Measured in the bar:** three spiders crawled about the floor; Kevin set onto one squashed it (its sound 4); three placed
  with set 1 went onto the window wall and crawled on it; Original game on, none of it ran. Pictures:
  evidence/spider_floor.jpg (before and after the squash), spider_wall.jpg.
- **Not yet:** its effects (EFF_EM2E: the squash, the splat on a wall).

## em26, the cow: ported (2026-10-28)

Identified by its model (em26.dat entry 0: a 27-bone cow, two hides) and its code (em26.cpp: chewing, lowing, the butt once
hurt). The brain is re4::Cow (packs/re4/re4_cow.h).
- **Body.** Its 27 bones, the body (YarareInit's part 2, bone 1) on node 10, the head (part 5, bone 4) on 21: two hit spheres.
  Half the herd plays its motions mirrored (RE4's random flag 0x10). Out of the partners' and the aim's way (EM_STATUS_LOCKOFF).
- **What RE4 does with it:** chews (motion 8, looping, its breath now and then), one loop's end in four lows (motion 9, its
  voice 4); a hit (not the incendiary, the flash, the mine, 0x16, 0x2A or the knife) takes its damage, a hit on its head or its
  tail or one in five flinches it (0xA body, 0xB / 0x10 head, 0xC tail); once it has taken over 500 in all (RE4 never resets
  it) and the player stands within 1 m of its head, level with it, it butts to his side (0xE / 0xF with sequences 0x16 / 0x17:
  em26_atk_info, 300, never his last life); dead, it drops its item and collapses (0xD with its sequence by its set number), the
  corpse staying.
- **Measured in the bar:** a cow chewed and lowed by the window; the partners' kicks flinched it; Kevin put beside its head
  once it was hurt was butted down (575 a time, never below 2; measured with the 500 lowered to 0 in a test build, the hurt
  partners can't run up reliably in the bar); a test build's first hit killed it and it collapsed and lay there; Original game
  on, none of it ran. Pictures: evidence/cow_butt_a.png, cow_butt_b.png, cow_dying.png, cow_dead.png.
- **Not yet:** its effects (EFF_EM26), fire's death and the darkened corpse, a sphere on its tail (part 0x18: the tail flinch
  only comes by the one-in-five). Outbreak's shoves (a partner's) push it about as they push a zombie; RE4's cow is not pushed.
