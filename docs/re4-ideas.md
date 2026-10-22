# Ideas from the Resident Evil 4 decompilation for our Biohazard Outbreak port

Research note, 2026-10-23. Read-only study of the RE4 (GameCube debug build) decompilation at
`~/Downloads/re4-master/` against this port's docs and source. Nothing here is code from the decompilation: its `src/` and
`include/` are Capcom's and Nintendo's property, published for research and preservation, so this note records **designs,
algorithms and tuning approaches in our own words**, with the file and function names as pointers for whoever reads them
next. Every implementation below is to be written fresh against Outbreak's own memory. Numbers quoted from RE4 are
rounded hints about the shape of its tuning, not values to copy: our units, frame rates and enemies differ, and ours get
tuned with our harnesses.

## What was read, and how far to trust this

Read in full or nearly so: `game/cam_qfps.cpp` (the over-the-shoulder camera), the area/cut/smoothing parts of
`game/cam_ctrl.cpp`, the aim/lock-on/sway parts of `game/pl_wep.cpp`, `game/game.cpp`'s difficulty points (`GameAddPoint`),
the damage and drop parts of `game/em_sub.cpp`, the partner's follow/analysis code in `game/pl_npc.cpp` and `game/pl_sub.cpp`.
Read in part (comments of every routine, bodies of the ones that matter): `em10/em10.cpp` (the Ganado, 28 thousand lines: I
read roughly the damage dispatch, the find/notify/stay/attack-decision/route-target functions, and the routine list),
`wep/pl_handgun.cpp`, `wep/pl_knife.cpp`, `game/cam_extra.cpp`, `game/db_cam.cpp`, `game/db_work.cpp`, `game/objWep.cpp`
(laser sight). Skipped as irrelevant: the matching/compiler research, CRI/sound, effects other than the laser, the room scripts.

Things I did **not** do: I did not read Outbreak's own game code. What "Outbreak does today" below comes from this
repository's docs (`docs/mods.md`, `docs/research/partner-ai.md`, `docs/adr/0002`, `STATUS.md`, `docs/HANDOFF_TODO.md`)
and from the port's sources (`src/modern_camera*.cpp`, `src/partner_ai*.cpp`, `src/cheats.cpp`). Where an idea needs an Outbreak
address or field I do not have, it says so under "unknown". The decomposition is of a *debug GameCube build* of RE4, not
the retail game, and it carries only code, not the camera/enemy data files (`B40x` camera data, ESL, EMI), so how rooms
tune things is visible only through the loaders.

---

## (a) Summary: ideas ranked

Ranked by what the owner gets for the effort. "Easy" is days of work on pieces we already have; "medium" is a new
feature on known hooks; "hard" needs reverse engineering Outbreak functions we have not found yet.

| # | Idea | Player notices | Difficulty | Value |
|---|---|---|---|---|
| 1 | **Real line-of-fire test for the partner director** (cast the shot against walls and characters before pulling the trigger) | Partners start shooting as soon as a zombie is near you instead of only when it is within a short range, and stop shooting through you or each other | Easy | High |
| 2 | **Zombie crowd director**: a ring limit with hold-back, staggered attack permission, spread of targets between you and the partners | Horde fights read as a crowd with a front line rather than everything piling on one character; partners get a share of the attention; fewer instant surrounds | Medium to hard (needs the zombie think found) | High |
| 3 | **Adaptive difficulty mode** (a rank that rises with good play and falls with deaths and damage, scaling enemy damage taken, damage dealt to players, and optionally enemy aggression; plus a "last-hit mercy") | The game gets quietly kinder after you are beaten up and tougher when you cruise; no more 3000-damage bar runs | Medium | High |
| 4 | **Aim assist that yields to the mouse** (a short soft-lock when the aim starts, scored by a forward cone, cancelled by any mouse motion, a key to cycle targets) | Aiming with the mouse in the Modern camera finds the nearest sensible zombie without fighting the game's auto-aim; switching targets is one key | Medium | Medium-high |
| 5 | **Partner formation**: a follow slot beside/behind the player in the player's frame instead of "go to the player", facing outward, stepping out of the player's firing line when they aim | Partners stop standing in front of your gun and stop stacking on top of you | Medium | Medium |
| 6 | **Camera polish on the Modern camera**: probes at the near-plane's corners as well as the centre line, pitch-dependent boom (look down: higher and further), a per-room profile written from the F8 Camera tab | Fewer clipped corners and wall peeks in the bar's tight spots; rooms that are too tight get their own framing | Easy (probes), medium (profiles) | Medium |
| 7 | **A developer overlay** (enemy list with state, line-of-sight and target lines, partner plan and target, camera probe lines, rank and shot/hit counters) | Nothing for the player; for the owner, the AI and camera become visible while tuning | Medium | High for us |
| 8 | **Zombie perception**: hear gunfire and running, alert neighbours within a radius, lose sight and wander to a room waypoint | Zombies react to noise and to each other, and lose you when you break line of sight | Hard | Medium |
| 9 | **True-aim laser dot** with a "do not fire" state when the line hits a friend (HANDOFF_TODO 44) | Classic-camera aiming shows where the shot lands, and warns on a friend in the line | Medium | Medium |

Ideas 1, 3 and 7 combine well: #7 is what lets us measure #2 and #3, #1 is the safest first step.

---

## (b) The ideas

### 1. A real line-of-fire test for the partner director

**What RE4 does.** The player's gun has a laser sight whose end point is not decoration: a routine that finds the shot's
target position (`GetWepTargetPos`, used by `cObjWep::drawLaserSight` in `game/objWep.cpp`) casts the actual shot line from the
muzzle through the scenery, objects and the characters, and reports the first thing hit, the enemy it belongs to, and the
surface attribute. If the first thing hit is flagged "don't fire" (an ally or a protected object), the sight raises a flag
that blocks the trigger for that frame. The same function gives the dot its position. Enemies use the same style of test for
their own thrown or fired attacks: a cheap line from chest to chest against the scenery's walls before they commit
(`em10ThrowScaCk`), and their sight check (`EM10_ROUTE_SIGHT_CK`, in `em10RouteCk`) casts the line from a point beside the
enemy, alternating left and right on alternate frames, to the player's head, so that one thin obstacle never blinds them
permanently and the cost is one ray per frame.

**What Outbreak does today.** The director's own shots are the weakest part of the new AI: `STATUS.md` says "the director's own
shots are less accurate than the game's attack routine (it can't see what's in the line of fire), so it shoots only when an
enemy is within 500 of the player", and `Tunables` carries `shootRange`, `urgentToPlayer`, and the missed-shot counter that
hands control back after six presses. The camera already has the missing pieces: `modern_camera_rig.cpp` has a
segment-versus-triangle test (`SegmentHitsTriangle`, `BoomClearOfSlabs`) and a wall list built from the room's collision
(`WallFromRecord`, walls at `0x3938C4` in File 1).

**What we would change.** In `src/partner_ai_brain.cpp` add a pure function `ClearShot(from, to, walls, characters,
ignoreIndex)` returning whether the segment from the partner's muzzle (approximated as chest height above the record's
position) to the enemy's chest meets a wall first or passes through another character's body (a vertical capsule around each
character record's position, `+0x38`, plus a radius; the player and the other partner count). `Aim()` becomes conditional on it,
and the two range rules (`shootRange`, `urgentToPlayer`) can be relaxed because the failure case is now detected rather than
assumed. Feed it the wall list from `modern_camera_game` (it already reads the room's walls for the camera) by moving that
reader to a small shared header; do not copy it. The alternating-side sight trick suggests a second use: test the line from
two points a little to either side of the partner on alternate frames, so a doorframe corner does not suppress firing forever.

**Risks.** The walls list is only loaded when the camera driver runs (check that it also loads with the camera in Classic
mode or move the loading). Character radii are guesses until measured: use the distance between two characters standing
hip to hip. Wall height filters: the camera's `WallFromRecord` drops low steps, which is right for cameras but may hide a
low barrier that blocks bullets.

**Verify.** Unit tests in `tests/partner_ai_brain_test.cpp` on made-up rooms (partner, player, enemy collinear gives no shot;
offset by a character width gives a shot). Then `tools/ai_scenario.py bar-idle New --seeds 6` and `zoo-idle`: compare time to
first partner attack, rounds fired per damage dealt, and, with a new counter in the telemetry, shots fired while the player
was within the line (should be zero).

**Unknown.** Whether Outbreak's bullets damage allies at all (the cheats list suggests "enemies don't damage you" is the only
protection; I found nothing on friendly fire). If they do not, the test still pays for itself in accuracy (no shots into walls).

---

### 2. The zombie crowd director

**What RE4 does.** The Ganado crowd feels staged because five small rules sit on top of the per-enemy state machine
(`em10/em10.cpp`):

1. **A ring limit (`em10StayCk`).** Before a Ganado commits to approaching, it counts the other active Ganados that are nearer to
   the player along the route. If more than a threshold are nearer, it stops and stands off, facing the player, re-checking
   every second or so (routine `Stay`). The threshold depends on the rank: at the lowest ranks only one or two may be closer,
   at normal ranks about four. Everything outside the ring waits its turn.
2. **An attack token (`ctrl12`, `game/ctrl12.cpp`).** The room owns a few countdown timers. When one Ganado starts an attack (or
   a throw), it sets the "attack" timer and every other Ganado is refused an attack until it runs out: tens of frames at low
   ranks, shorter at mid ranks, none at the top. A separate, longer timer does the same for thrown weapons. This is what makes
   a group strike in a rhythm instead of all at once. Attacks also start only if the Ganado sees the player (a line test), is
   roughly facing him, is within a vertical band, and, when still far, only if the player is running at it.
3. **A fair-play rule below a certain rank.** At low ranks attacks start only if the Ganado is inside the screen
   (`em10ScreenInCk`): enemies off camera do not strike. At the very lowest rank a coin flip turns an attack into a pause.
4. **Target spread (`em10RouteTargetSet`, `em10GetGoSub`).** Each Ganado chooses between the player and the partner: it takes the
   partner only if the partner is much nearer along the route (a margin of a couple of thousand units), keeps a chosen target
   (a sticky flag, so it does not flip every frame), and never lets more than two chase the partner at once.
5. **Staggered cleanup.** Dead bodies fade on a timer staggered by another ctrl12 timer so they do not all pop in one frame.

All of these read `Game_level`, the adaptive rank (see idea 3), so the same code is gentler or harsher.

**What Outbreak does today.** The zombies are the game's own. `docs/research/partner-ai.md` gives the enemy record
(File 1 `0x3FFCA0`, `0xD90` each, 50 of them; the character it is after at `+0x24`; position `+0x38`; facing `+0x92`; hit points
`+0x544`) and the per-character list of near enemies (`0x3840E0 + id * 0x32`, ending `0xFF`). `src/cheats.cpp` shows the
precedent for acting on the zombies' update: the enemies' update calls a movement routine (File 1 `0x62CA30`, reached from
the update whose return address is `0x6644B8`; File 2 `0x6318E0` and `0x674EB0`), and the "Zombies don't move" cheat simply skips
that call when the caller is the enemy update. I have no information about how the game picks the target or when it starts a
grab/attack.

**What we would change.** A native "crowd director" next to the partner director, as a pure brain plus a thin applier
(the same split as `partner_ai_brain.cpp` / `partner_ai.cpp`):

- *Hold-back.* Each frame compute, per character, the enemies that are after it, sorted by distance. Those beyond rank N hold:
  the applier skips the movement call for that zombie (as the cheat does) so it stands. This reuses a known seam. Whether a
  standing zombie shows a walking animation or slides is the first thing to look at in play; if it does, find the zombie's idle
  state byte and set it instead.
- *Attack permission.* Needs the function that starts a zombie's attack/grab; override it to return "not now" while a token
  timer runs, and set the timer when it lets one through. This is the part that needs reverse engineering (see "unknown").
- *Target spread.* Needs where `+0x24` is written. If it is a single "pick target" function, a wrapper that applies the
  sticky/cap/margin rules is straightforward; it also gives the partners a share of the zombies without changing the
  partner AI at all.
- *Fair-play rule.* A pure function: is the zombie's chest inside the camera's view? The camera block (eye, target, fov,
  aspect: `modern_camera_game.cpp`) already gives everything needed to build the test; use the *actual* camera (Classic's
  fixed cuts or the Modern rig), so Modern camera players, who see less behind them, benefit most. Make it an option ("mercy
  from behind"), off in the harder settings.

**Risks.** (1) Scenario scripts may wait for zombies to reach a point or count kills; a held zombie might stall a scene. Start
with the hold-back only in play (the same gate the Modern camera uses: loop task without the cutscene task) and release all
holds when a cutscene or a trigger area is active. (2) Zombies in Outbreak come in big numbers in a small space: a ring limit
of 4 may leave dozens standing and make the game feel slower; measure and keep it an option with strength levels. (3) File 2's
enemy types (mutants, big enemies) must be excluded by kind: look at the enemy kind byte (`+2` is 2 for an enemy; the type
field itself is not documented here). (4) It must stay offline-only, gated by the play mode byte like the partner director.

**Verify.** `tools/ai_scenario.py bar-idle` and `zoo-idle` with new telemetry: peak zombies within 300 of the player, within
300 of each partner, damage per second taken by the player, and share of zombie attention on the partners (count enemies
whose `+0x24` is a partner). Compare means over six or more seeds, as `partner-ai.md` insists. Add the cases where it must
*not* change anything: a single zombie, and a scene with the cutscene task running.

**Unknown (the work list).** (a) Where the zombie picks its target and where it commits to an attack; Ghidra on the update
whose return is `0x6644B8` (File 1) is the entry point. (b) The state byte that makes it idle in place. (c) Whether the zombies
have their own "alert" state already (`partner-ai.md` does not say). (d) Whether the game already has group pacing of its own
that this would fight.

---

### 3. An adaptive difficulty mode

**What RE4 does.** `GameAddPoint` (`game/game.cpp`) keeps a single score, the "points", clamped to a fixed range, and the rank
is the score divided by a thousand (a different divisor on the easy mode so it reaches fewer levels, and a fixed rank on the
top mode). Events add or subtract: a big negative for a death, medium for taking a big hit, small for taking a small hit, tiny
negatives for each missed shot by weapon class, positives for critical hits (head shots), kills, escaping a grab, recovery
item use, and a slow bonus per time spent in one particular room. The clever part is **symmetry by rank**: a positive event
is multiplied by a factor that is large at low ranks (double at the very bottom) and small at high ones, and a negative event by
the opposite, so the score drifts back to the middle unless the player really dominates or really struggles. The start score
depends on the mode.

The rank is then read everywhere:
- the damage the player takes is scaled by a factor from about half at rank zero to well above full at the top (and the same
  for the partner), reduced further with armour;
- the damage enemies take is scaled by a factor that falls from nearly double at the bottom to about half at the top (so
  effective enemy health is roughly the inverse);
- *mercy*: at the lowest ranks, a blow that would kill a player with more than a few hundred hit points leaves one hit point
  instead; at **every** rank there is a one-in-four chance of that survival (`em_sub.cpp`, the player branch);
- enemy aggression (idea 2's tokens, ring size, attack cooldown tables, dash cooldown shortened at high rank);
- grab-escape button mashing needs fewer presses at the lowest ranks;
- ammo and healing drops (`RandomItemCk`, `GetBulletPoint`, `GetRecoveryPoint`) are budget-driven by what the player holds, with a
  forced drop after a dry streak.

**What Outbreak does today.** Two fixed difficulty rows in File 1 (the select screen has Easy and Normal; File 2's rows I have not checked), each
presumably a table of constants in the game. The cheats already hook the two damage functions: enemy damage
`0x60F0C0` (a0 = the enemy record; the cheat writes the damage taken at `+0x138` before running the original) and character
damage `0x62F130` (hit flag at `+0x13F`), the death check `0x62EE10` (a0 = the character record), and File 2 has the equivalents
(`0x615A40`, `0x634720`, `0x634350`). `HANDOFF_TODO.md` item 42 asks for "difficulty sliders for enemy damage, item amounts and
virus speed", which is the manual version of the same thing, and the virus gauge has hooks already (`0x6359D0`, bite `0x62E6A0`).
`BH_AI_LOG` telemetry already records damage to each side and who was downed.

**What we would change.**
- A pure `src/difficulty_brain.{h,cpp}` (tested): the score, the event table, the symmetric scaling by rank, the multiplier
  functions, the mercy rule. All numbers in one `Tunables`-style struct. Events come from places we already see: damage to a
  character (the wrapper of `0x62F130`, big/small by size), an enemy dying (the damage wrapper sees hit points reach zero), a
  character downed (death check), recovery item use (`0x581B30`, the item-used override in `cheats.cpp`). Head shots and
  misses need the hit location and the shot count, which we do not have: start without them.
- An applier: before the original enemy damage runs, scale `+0x138` by the enemy factor; before the original character damage,
  scale whatever field carries the damage amount (the field is not known yet, see unknown); mercy inside the death check
  wrapper: if the character's previous-frame hit points (our own snapshot) were above the threshold, and the incoming blow would
  take them to zero or below, leave them at one.
- Optional in the PC menus' Gameplay tab as **Dynamic difficulty: off / gentle / full** with a visible rank readout (a small
  F-key overlay, see idea 7).
- It must not touch the *scenario's* own difficulty selection: it sits on top of whichever row the player chose, scaling
  around it, and does nothing in network play (same offline gate as the cheats).

**Risks.** Enemy damage-taken scaling interacts with the "one-hit kills" cheat, which also writes `+0x138`; order them (cheat last).
Scaling damage with integers loses small hits: use a fractional accumulator per enemy. Rank state must persist across room
changes and be saved with the session or at least not reset at each room; where to keep it between sessions is a product
decision (the game's save is the game's; a sidecar file in the port's folder is the safe option). Mercy can make the game feel
cheap: ship it only in "gentle" and measure how often it fires.

**Verify.** A scripted run where a "skilled" bot (the partner director standing in for the player's shooting) and an "idle"
player run the bar for four minutes: the rank should diverge, damage multipliers should follow, and the idle player's damage
taken per minute should fall relative to the unscaled game. `ai_scenario.py bar-idle` already provides the idle side with
means over seeds. Telemetry gets a `rank` column.

**Unknown.** How Outbreak's own difficulty rows are implemented (tables of constants, where, whether they scale enemy health or
damage or both); the field carrying damage in the character-damage function; whether Outbreak's items (it has finite items placed
per room, with no zombie drops as far as I know) need any of the RE4 drop logic: I think not.

---

### 4. Aim assist that yields to the mouse

**What RE4 does.** When the player raises the gun, `cPlWep::lockInit` picks a lock target once with a **score** (`rangeDist`,
`searchLockEm` in `game/pl_wep.cpp`): the distance to the target's lock point (a chosen part of its body), plus large penalties
for being outside a forward cone of about fifty degrees to either side, for being far, and for being very far; targets that
are dead, not lockable, or whose lock point is behind a wall (a line test) are skipped, and some bosses must be in front. If a
target is found within the cone, an "auto-tracking" timer of only ten frames arms (`m_LockTime`). While the timer runs the
aim is turned toward the target's lock point with a **rate limit**: the body can turn only a fraction of an angle per frame,
the waist twist handles small corrections, and the pitch moves by a small step per frame. **Any movement of the aim stick
zeroes the timer** (`lockMove`): the assist is a first nudge that yields instantly to the player. A second command cycles to
the next best target (skipping the current one). The assist is a config option ("auto aim"); with it off the aim starts at the
camera's pitch instead of the target's elevation. Separately, the weapon "sways" while aimed: a bounded random walk around the
aim centre with per-weapon ranges and step sizes, re-centred whenever the player moves the aim, and an extra kick at every shot
(`PlWepLockRand`); the aim turn limit and the acceleration of the aim stick (it ramps up over a few frames) are per-weapon
constants.

**What Outbreak does today.** The game aims with the target finder `0x62D6A0` when the aim stance starts (stance 2, target at
`+0x24`). The Modern camera has "Lock on enemy" (`modern_camera.cpp`): when the game has a target, the camera turns onto it at a
fixed smoothing (`LockTurn`) with a three-frame grace, and the mouse yaw is *ignored* while the lock is on (`dyaw = 0` while
locked). So with the mouse, the lock *fights* the player: you cannot move the aim off a target until the game drops it.
`HANDOFF_TODO.md` item 48 asks for "assisted aim, or snapping to targets for the mouse".

**What we would change.** Rework the lock into RE4's shape rather than keeping the lock fixed:
- *Yielding.* Any mouse motion (or stick motion) above a small threshold cancels the lock for a short window; with no motion,
  the lock re-engages. The soft nudge is then helpful rather than a wall.
- *Own target choice* (optional): use our own scoring over the enemy list we already read for the partner AI (distance plus
  cone penalty plus line-of-sight test against the camera's wall list) instead of, or to cross-check, the game's finder. This is
  also what makes target *cycling* possible (a key press re-scores with the current target excluded). Writing the chosen target
  into the aim record (`+0x24`) is the open part: unknown whether the game re-reads it every frame.
- *Rate limit.* The turn toward the target should be limited per frame so it looks like the character following the target, not
  a snap; our `SmoothAlpha` already gives the camera that.
- Leave sway and recoil alone for the first version (Outbreak's own gun animation carries its own recoil).

**Risks.** In a tight room the game's own aim lock is also what turns the character; if we pull the camera away from it, the gun
and the camera disagree (the Modern camera's "Modern aim" already ties them, `SetGunElevation`). Test with the free aim both on
and off. Target flicker between two zombies of equal score: add hysteresis (keep the current target unless another is clearly
better, the same idea as `keepTarget` in the partner tunables).

**Verify.** `tools/live` has `ctl.py` / `bot.py`; script a mouse sweep across two zombies and log, per frame, camera yaw,
target id and whether the lock was engaged. Acceptance: the camera follows the sweep within a frame or two of the first
motion, and re-engages when the mouse stops. A human playtest decides the feel; it cannot be judged from numbers.

**Unknown.** Whether the aim stance re-picks the target every frame (then our choice must go in before the finder), and what
the finder's own rules are (cone, range).

---

### 5. Partner formation: a follow slot and a clear firing line

**What RE4 does.** Ashley is a non-combat partner (`game/pl_npc.cpp`, class `cSubChar`), but her movement design is what a good
follower needs, and the director's `Follow` intent is cruder. Points:
- Her follow target is **not the player's position** but a *slot*: when the player is moving, a point offset in the player's own
  frame (a little to the side and ahead or behind, depending on whether the player is facing her), snapped to the floor and pushed
  back from any wall the line from the player's chest hits; when the player stands still, the player's position itself. A short
  delay (a few frames after the player stops moving) stops the target flicking between the two.
- She **runs when the player runs or when she is far**, walks otherwise, and stops within a modest radius; when stopped she
  turns to match the player's facing (or the opposite when the player is facing her).
- When the player aims and she is in the way (within a short distance, with a clear line), she moves *behind* the aiming player
  and crouches/covers; the aim-time check is explicit (`cSubChar::analyze`, the "player is aiming" status).
- She **looks back at an enemy behind her** from time to time (cosmetic: a blended head/torso motion).
- If a wall separates her from the player, a stuck-recovery puts her back next to the player a short distance away; commands
  (`SubCharCtrl`) include a warp-to-player mode. A secondary route (type 0xB in the EMI points) exists for her to take when the
  main route to the player is blocked by a height difference.

**What Outbreak does today.** The director has `Follow` (go to the player until within `followNear`), `Guard` (stand by the
player facing the threats), and `Fight`. It relies on the game's route code to path. `partner-ai.md` shows stuck time is already
small (0.5 s, 0 s). There is no concept of where *beside* the player to stand or of staying out of the firing line.

**What we would change.** In the brain, add a `Slot` computation: a point at an offset in the player's frame (alternate partners
get alternate sides, say left-behind and right-behind), pulled in from walls using the wall list, and used as the target of the
game's route code (File 1 `0x826850`, which the retreat feature already calls). While the player is aiming, choose a slot that is
not within a narrow cone ahead of the player (use the player's facing at `+0x92`); if a partner is inside that cone and a zombie is
not on top of it, move it out. Facing outward at the slot means the partner's `Guard` facing uses the nearest enemy else the
direction away from the player. Keep the look-back cosmetic out.

**Risks.** The route code takes a node index, not a point: the retreat feature solved that by choosing a *node* of the room's
graph near the wanted point (the node tables `0x84E2B8` / `0x805858`). A slot must therefore be quantised to a node, so it needs
a sensible spacing rule or partners will jitter between nodes: use the same "kept N seconds unless an enemy comes near it"
policy as the retreat. Over-engineering risk: the measured follow quality is already good; do this only if watching a play
session shows partners standing in front of you.

**Verify.** Telemetry: time spent in a forward cone while the player was aiming (new counter); average distance; the existing
stuck and away stats must not regress (compare to the table in `partner-ai.md`).

**Unknown.** Whether partners in Outbreak actually obstruct shots in practice (bullets may pass through allies). Check by
playing before building.

---

### 6. Camera polish for the Modern camera

The Modern camera is mature (hip/aim rig blend, follow heading, shoulder swap, recenter, alt view, wheel zoom, slabs and walls).
RE4's camera adds four ideas, ranked by usefulness.

**6a. Probes at the near-plane's corners (`CameraQuasiFPS::hitCheck`).** RE4 does not pull the camera in on the centre line
alone. It casts the boom's line three times: along the centre and along two lines displaced sideways by the half-width of the
near plane at the current field of view, and takes the closest hit of the three, with a nudge forward by the near distance. It
also runs a last test with small sideways offsets when nothing was hit, to push the camera off a wall it is merely touching.
The effect: the near plane never pokes through a corner or a thin wall edge, which is the usual cause of the wall flash in a
third-person camera. It also lets objects and characters (not only the scenery) block the camera.

Outbreak today: `ClampEyeToWalls` casts one ray, head to eye, and applies a margin along the boom
(`modern_camera_rig.cpp`, `tests/modern_camera_rig_test.cpp`). **Change:** add a variant that casts two more rays offset by a
near-plane half width (the rig knows the field of view and the aspect, `0x239D48`) and take the smallest fraction. Pure function,
unit tests on a corner. **Easy.** **Verify:** the bar's counters and doorways; a test with a wall corner where the single ray passes but a side ray hits. 
**Unknown:** whether the artefact exists in practice in Outbreak; look for a wall flash first.

**6b. Pitch-dependent boom (`calcOffset`).** RE4's offsets are stored for three sites (looking up, level, looking down), and the
actual offset is a blend by pitch: looking down moves the camera higher and further back, looking up lowers it. The camera does
not merely orbit with a fixed boom. This keeps the character from dominating the screen when looking down and the horizon
from vanishing in walls when looking up. Outbreak today orbits with `pitchTrim` and the slab test. **Change:** add up/down
`Rig` variants and blend by pitch in `EyeAndLook`. **Easy to medium**, but a taste question: try it as a toggle in the Camera
tab. **Unknown:** whether it improves things in the tight rooms where the slab clamp already acts.

**6c. A per-room profile written from the live tab.** RE4 rooms carry their own offset tables per camera area (calm/battle
variants, per character), and its debug tools (`db_cam.cpp`, the "shoulder offset editor", `t_camera`) edit the live offsets and
export them. We have the live half: F8 opens the Camera tab over the running game. **Change:** a "Save profile for this room"
button that writes the current distance, shoulder, height and fov to a small file keyed by the room id (File 1 `0x3065AC`), and
the driver loading it on room change. **Medium.** Pays off in the bar and other tight rooms. **Risk:** room id granularity (does one
id cover areas that need different framing? Outbreak's cuts, `0x3AEF50`, would give a finer key).

**6d. Lateral-only smoothing.** RE4 low-pass filters only the sideways component of the camera and target in the player's frame,
letting depth and height follow at once; the moves feel crisp when the character stops or turns and the shoulder swap is the only
slow motion. Our rig smooths the whole boom fraction in places (`camT`, `camRecover`). **Change:** none unless a play session
shows lag; keep as a thing to try.

**Also read, not recommended:** the calm/battle camera attribute with a hysteresis delay (which cut is used depends on whether
enemies are near; `areaHitCheck`) would need Outbreak's cut records to carry such an attribute, and I do not know that they do
(File 1's cuts are at `0x3AEF50`, 10 in the bar). Worth a look at the cut record's fields before ruling it out. The camera also
changes mode when the player's hip is far above his feet (falling, ladders); check how the Modern camera behaves on Outbreak's
ladders and stairs when playing.

---

### 7. A developer overlay

**What RE4 has** (all debug-build tools; the useful ones): a model-work viewer (`db_work.cpp`) that pages through enemies,
objects and lights and prints the selected record's fields (position, routine numbers, hit points, distance to the player) with a
marker at its position and its bounding boxes; a row of status text with the rank, points, kill count, and shots/hits for
accuracy; per-subsystem debug draws: enemy sight lines, the route-target line (the line from an enemy to the point it is
heading to, `DBG_RTP_DISP`), the camera boom's probe lines, collision of scenery and hit boxes, the camera cut rails; a
process-time bar per frame; and a camera tool that lists and plays any of the room's camera cuts and toggles areas
(`db_cam.cpp` page 1).

**What Outbreak has.** `BH_AI_LOG` writes telemetry to a file and `tools/ai_report.py` sums it; nothing is drawn in the game.

**What we would change.** An overlay layer (F-key) drawn by the runtime on top of the picture from a list of primitives that the
game side submits each frame: text lines and 3-D lines/points projected with the game's own camera block (we have eye, target,
fov, aspect). Contents, in order of value: (1) per-enemy text above each zombie (index, state byte, target, distance to its
target); (2) lines from each partner to its target and from each zombie to its target; (3) the partner director's decision and
`why`; (4) the Modern camera's boom rays and probe hits; (5) rank/score for idea 3; (6) the chosen cut and the list of cuts for
the room. This is the single most useful tool for ideas 1, 2, 3 and 5 because it turns the black box into a picture.

**Risks.** Which part is the runtime's job: drawing lines/text into the presented picture. `ps2_set_crosshair` and the PC menus
show the runtime can draw its own layer; whether it has a primitive for lines and text in 3-D is unknown to me, so this idea
may need a runtime change on its own branch. Overlay text must not be added to the game's own draw (it would change GS state).

**Verify.** Screenshot comparisons in the headless run (`--control` pictures); check the lines against the telemetry numbers.

**Unknown.** The runtime's overlay API; the cost of projecting through the game's camera block exactly (the widescreen patch
changes the aspect: use the same factor).

---

### 8. Zombie perception: noise, alert propagation, losing the player

**What RE4 does** (the find/notify code in `em10.cpp`): an idle Ganado finds the player if it sees him (its line test passes) and
he is inside a forward cone within a mid range, or within a close range regardless of direction, or if he is making footstep noise
within a medium radius (running is louder, by a wide margin: the radius grows several-fold); gunfire within a long route
distance wakes it; any Ganado that is hurt nearby (`em10SomebodyDamageNowCk`) wakes it; a global "alarm" (a bell) wakes all in
a radius and sends them to the alarm position. A Ganado that finds the player **alerts all others within a radius**
(`em10FindNotify`; the radius is shorter for the ones flagged as "quiet"). A Ganado that has not seen the player for a while
loses him (a timer that counts up while the sight flag is off), idles briefly, and **wanders**: it chooses a random wander
point from the room's data if there are any, else a random point of the route graph, with one pick in four being the point
nearest to the player; it keeps the point until it is within a short distance, then picks another (`em10GetWanderRouteEmi`,
the wander-step function).

**What Outbreak does today.** Unknown to me (see unknown). The game has some wake-up behaviour for zombies in rooms; the
partner telemetry would show enemy states if we log them.

**What we would change.** Only after idea 2's reverse-engineering, since both need the zombie think. A native "perception" layer
could (a) wake dormant zombies on gunfire and running within radii (the player's gunfire is observable through the weapon
override points we already have: the round-used override `0x581A00`), (b) propagate a wake to neighbours within a radius, (c) give
up and wander when the line of sight has been broken for N seconds, choosing among the room's route nodes, like the partner
retreat does.

**Risks.** Scenario-scripted zombies (cutscene entrances, set pieces) must not be woken early. A dormant-wake mechanic is also a
big lever on difficulty. Mark as research.

**Unknown.** Everything on Outbreak's side.

---

### 9. True-aim laser dot and a "don't fire" state

**What RE4 does.** The laser sight (`cObjWep::drawLaserSight`, `EspDrawLaserLine`, `esp19.cpp`) is a line effect from the muzzle to the
hit point returned by the same function that decides where the shot lands; it fades with length, is drawn as a thin beam and, for
a hit on an enemy, a point marker (`drawPoint`); when the hit entity is flagged don't-fire the trigger is blocked. The weapon also
uses a stored shot position (`m_ShotPos`) so the camera, the sway and the hit use one truth.

**What Outbreak has.** The Modern camera's crosshair is a screen-space overlay (`ps2_set_crosshair`) positioned from the camera; with
the Classic fixed cameras there is none (HANDOFF_TODO 44).

**What we would change.** Compute the bullet line from the character's position, facing and the gun elevation (+0xBC8, which the
Modern camera already sets), cast it with the same pure test as idea 1, project the hit to the screen with the game's own camera
block, and hand the point to the crosshair call. Colour change on hit-an-enemy gives the owner a hit/miss readout even without the
dot. **Medium** (needs the gun's muzzle offset; measure it).

**Risks.** The game's actual hit test may differ from our line (spread, auto-aim): the dot shows the *intended* line. Say so in the
setting's description.

---

## (c) In RE4, but not worth doing for Outbreak

- **Per-weapon camera offset tables, weapon draw/holster frame tables, aim-stick acceleration.** They tune RE4's weapons, motions and
  GameCube pad. Outbreak's weapons are different and its aim is the mouse; our camera has its own rig. Nothing transfers except the
  design (idea 6).
- **Camera rails, spline cuts, area-triggered fixed cameras, camera interpolation records between cuts.** Outbreak's own camera
  system already has fixed, rail and spline cuts (`docs/mods.md`: the dispatcher's handlers 1 to 3). Blending between *fixed* cameras
  would soften the genre's hard cuts, which is not what the fixed-camera mode is for. If wanted, it is a small option (lerp the camera
  block for a few frames after a cut), but I would not spend time on it.
- **Rifle scope, binoculars, focus blur, look-down camera, push-object camera, jet ski, boat/rail chase.** No counterpart.
- **Action prompt priority queue (`act_btn.cpp`).** Outbreak has its own prompts; the PC text work already restyles them. A
  priority queue is not a visible improvement.
- **QTE and button-mash windows scaled by rank; knife parry; melee context kicks.** Outbreak's grabs and struggles are its own
  system; we would have to find them first, and the gain is small compared with the damage scaling in idea 3. The one reusable
  fact is that RE4 shortens mashes at the lowest ranks.
- **Hit reactions chosen by body part, enemy state and weapon class** (`Em10DmSetWep_tbl`, the standard-bullet handler, the shotgun's
  near/far split). The design is excellent: a reaction is a function of what was hit (head, arm, leg, armoured part), what the enemy
  was doing (running, climbing, down, carrying) and how close the shot was; head shots stagger or burst, leg hits trip runners,
  near shotgun hits blow enemies away, far ones only flinch. For Outbreak it means reading the damage record (hit part, weapon
  class) and starting animation states we have not located; high effort and unclear return. Worth revisiting only after #2 gives
  us the zombie think.
- **Knife sweep continuous hit detection** (the blade traced from elbow to tip plus extra lines from the previous tip to the new
  one so a fast swing cannot skip a target). Good engineering, but we do not own Outbreak's melee hit test; only useful if a
  playtest shows melee that tunnels.
- **Merchant, attaché case puzzle inventory, bottle caps, water simulation, sand deformation, cloth, parasite and boss logic, scenario
  scripting.** Specific to RE4's content.
- **Dynamic item drops tuned to what the player carries** (`RandomItemCk`, the bullet and recovery budgets). In Outbreak items are
  placed by the rooms and I have no evidence zombies drop items; skip unless we find otherwise.
- **Performance tricks.** GameCube display-list and arena management (data controller MRAM/ARAM, primitive buffer bar) is not our
  bottleneck; ours are in the GS translation (`docs/PERFORMANCE.md`).
- **The "attack by Ashley" mechanics, carry-away, the `Take away` state, the `Catch` chain.** Outbreak's grabs differ.
- **Muzzle flash/lens flare/blood effects.** Rendering is the game's own; our visual work is the renderer (`docs/research/renderer.md`).
  RE4's hit marks differ by armour/flesh/water, which is a nice touch but unrelated to anything we can change without effect data.

## What I need from the owner

- Which of ideas 1, 2 and 3 matters most; I would build #7 (the overlay) and #1 first, since #1 is cheap and #7 is what the
  others are measured with.
- A playtest note on two points that decide whether ideas 5 and 6a are worth building: do the partners stand in your line of fire,
  and does the Modern camera show wall flashes in the bar?
- Permission for a runtime branch if the overlay needs lines and text drawing (idea 7).
