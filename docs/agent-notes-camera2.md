# camera2's log (branch camera2, worktree ~/Documents/bh-camera2)

Work: items 4, 5, 13 and the first-person view's free aiming (owner's order: free aim with mouse, stick and keyboard, a native
crosshair, shots that leave along the aim and hit what the crosshair is over).

## 2026-12-08
- Claimed in QUEUE.md. Worktree cut from openoutbreak-launcher; the base code (hud, rules, perf counter) was only in the lead's
  working copy and on the display branches, so commit aeeeaef was cherry-picked first.
- The other camera agent ("camera", branch camera) owns the third-person rebuild. I add src/first_person_aim.{h,cpp} and touch
  src/first_person.cpp only where she aims (pitch, the crosshair call, publishing the aim), plus the two override chains in
  src/file1.cpp and src/file2.cpp (Shot_Fire and the gun's elevation). The SendMessage to "camera" found no such agent, so this
  note is the notice.

### What the decomp says about shots (read before writing)
- Shot_Fire (charmot.c, File 1 0x5521B0, File 2 0x551B60) makes a Shot (shot.h) with a copy of her model matrix (+0x50) and her
  feet position (+0x38). create_shot / create_pose_shot (a_more30.c) are the same for thrown and special weapons.
- The shot's hit definition is attached by attach_contact_descriptor_from_three_banks_to_owner_packet (0x5A9960). Kind 1 is a
  segment: the start's offset (+0, three floats) and the direction (+0xC) in the shot's matrix axes, a length (u16 +0x18) and a bone
  (u16 +0x1A, 0xFFFF: the shot's own matrix). The segment is built every frame from the shot's +0x50 and +0x38 in
  query_owner_bound_segment_against_scene_and_actor_regions_with_contact_effects_candidate (0x5AA410, read from the assembly).
- So the original has no vertical aim in its shot: her elevation (record +0xBC8, set by update_local_actor_resource_pose_pitch_candidate,
  effects.c, +-0x2000 = +-45 degrees from the stick) bends her pose only, and every bullet leaves along her model matrix.
  I add the vertical aim exactly there: after Shot_Fire made the shot, its matrix is turned (shortest arc) so the segment, which
  keeps the game's own start offset, runs toward the crosshair's point. See src/first_person_aim.cpp, Aim().
- Hit volumes: enemies have hit spheres (hits.c: offset, radius, bone, 0x14 bytes each, world centres per frame at +0x1DC). Damage
  is the weapon's `damage` added to the target's total whichever sphere is hit (ADD_DAMAGE), so the data has no body parts:
  see the report for what that means for headshots.

### Findings from the first game runs (File 1 bar and File 2 zoo, headless, tools/aim_check.py)
- Eye height in play 161 to 171 units above her feet; the units are centimetres (enemy feet at y 0, hit spheres 25 to 32 across).
- The gun's elevation is the s16 at +0xBC8 (File 1) and +0xBE0 (File 2): 45 degrees at +-0x2000. With the free aim on, the gun is held
  at the view's pitch after the game's own function eased it from the stick; the checks read +45.0 at the top and -45.0 at the bottom.
- The crosshair's ray test sees enemy hit spheres at 120 to 3000 units and the walls through the game's own segment query
  (query_grid_b_first_list_with_triangle_segment_hit, File 1 0x54D420, File 2 0x54BAB0).
- The game's boxes drawn over each other: the second box does not show (the first wins), so the crosshair is made of boxes that
  never overlap, each bar with a dark edge of four thin boxes around it.
- Nothing is in her hands at the start of either game: the check opens the status screen and equips the first item.
- Shot code facts: the gun's shots come from Shot_Fire through the motion events (MotEvent_Attack, what 2, then 3 to end it), the shot
  is an object with its own matrix copy, so turning that matrix after Shot_Fire made it is enough; bone-bound attacks (melee)
  are left as the game has them.

### Keyboard look
- Four controls on the Controls tab (First person: look left, right, up, down; J L I K), "port" controls read as held through the new
  runtime call ps2_control_held (input.cpp), added to the view's look input in FirstPerson::Frame.

### Rows added (all on the Camera tab, group "First person: aiming", saved by the runtime in options.txt)
Free aim, Aim speed, Aim crosshair, Aim cross colour, Mark enemies = 5 rows of the 192; plus 4 controls (not settings rows).
