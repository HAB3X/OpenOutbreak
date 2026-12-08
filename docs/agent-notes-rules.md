# Agent notes: rules (2026-12-08)

Group 7 of the queue: the rows of the Difficulty screen's Custom settings, the Classic control scheme, named rule sets.
Branch `rules` (worktree ~/Documents/bh-rules), cut from openoutbreak-launcher b84bea1 (the lead's Difficulty screen).

## What the lead said (message during the work)
The difficulty choice is the game's own box (Easy, Normal, Hard, Very Hard) with our Custom under it; there are no presets and
no Rules tab; the numbers apply only with Custom. Rows extend that page; partner AI and inventory rows are partner-ai's, host rules
are online's, the Comfort tab is comfort's.

## Rows added (src/rules.cpp), all on the Difficulty tab, group by group
- Custom settings: Virus gauge rise over time, Virus gauge added per bite, Damage taken per hit (the lead's), Escape time (was
  "Scenario timer speed": now a percentage of the time the countdowns last, a bar).
- Enemies: Enemy health, Enemy walking speed, Enemy sight distance.
- Items: Ammunition found, Healing strength, Item randomiser (Off, Items, Items and guns), Random ammunition amounts, Randomiser seed.
- Controls tab: Control scheme (Modern, Classic (PS2)), src/classic_controls.cpp.

## Hooks (src/rules_hooks.cpp; addresses in the header of that file; the toml overrides are in config/file1.toml and file2.toml)
Every hook is the game's own function and a correction of what it made; every rule is gated by Rules::Applies (Custom chosen, single
play), so the online rooms, the PS2 servers and the game's own levels run the game's functions alone. (There is no Mods::Original in
this tree; Applies is the gate.)

## Checking
tools/rules_check.py GAME OUT [--options FILE] drives the real menus to Custom + START, with BH_RULES_LOG=1: the hooks write what they changed.

## What was added after the lead's message (all on branch rules)
- Rule sets (src/rule_sets.cpp): the "Rule sets" group at the top of the Custom page: a Rule set row (Custom or one of up to 8 saved sets; picking a
  set puts its numbers back; it shows the set whose numbers are the ones now), "Save these numbers as a rule set" (stepping it to Save asks for
  the name in a box of the game's own look: the keyboard types, the pad and the mouse choose letters) and "Delete the rule set shown". The sets are
  in rulesets.txt in the settings folder. No hotkeys: the owner's order (2026-12-08) is that everything is a native row; I first made two buttons
  with F2 and F3 and removed them for rows. `Rules::Snapshot` and `Rules::Restore` carry every rule row's choice as one list: the online agent's host
  rules (4 numbers in its HostRules) should move to them.
- Classic (PS2) control scheme (src/classic_controls.cpp): Controls tab, group Scheme, one row. Classic sets Controller type A, Camera: View
  Original, Turn her to the camera Off, Modern aim Off, Free gun elevation Off, Lock on enemy Off, Crosshair Off, Display: Frame rate 30 and the
  Button prompts to PlayStation; Modern gives back what they were. The row is derived from those rows (shown Classic only while all are), so a
  row changed by hand makes it Modern. It looks the rows up by tab and name and says once on stderr when one is missing (the camera and display agents
  rename rows: their names must stay or the table in classic_controls.cpp follows them).
- The Custom level now lasts through the scenario: the lead's SelectFrame cleared it the moment the select went away, so no rule ever acted in play. It is
  cleared when the title's code is loaded again (the game is back at its menus).
- runtime: ps2_prompt_choice, ps2_set_prompt_choice, ps2_settings_directory (runtime.h, ui/menus.cpp).

## Not done
- Enemy respawn, friendly fire, enemy aggression beyond the sight distance (no hook found that is safe to check here), and the key item placement
  of 158. Reasons are in the final report.

## Checks (2026-12-08/09, both games, through the real menus: tools/rules_check.py)
- File 1 (J's Bar) and File 2 (the zoo): Custom reached by the keyboard, START; the hooks wrote: enemy health 900 to 1800 and 820 to 1640, zombies left out
  (3 of 14 sets in File 1 at 50 %, 2 in File 2), enemy speed factor x2, sight distance 150 to 450 (File 1), items: 71 (File 1) and 103 (File 2) swapped within
  the room with the same items before and after (key items stay), ammunition 10 to 20 at 200 %.
- Rule sets saved through the name box (keys through the control pipe), shown as the matching set, changed row shows Custom, the set put back puts the numbers back;
  rulesets.txt written. Pictures in ~/Documents/OpenOutbreak-review/rules.
- Not seen: healing strength (needs a herb used in play), sight distance in File 2 in 60 seconds, escape time (the lead's timer hook with new labels), the Classic row's
  effect in play (it sets rows other agents own).
- The box's own text typing (SDL text events) cannot be driven from the control pipe: the grid, the arrows and Return were.

## Left over
- Enemy respawn: Enemy_SaveRoomToSets (File 1 0x6880C0, File 2 0x695A50) keeps each enemy's hit points as the room is left; a respawn would put hit points
  back there. Not checked in play (needs a kill and a room change), so not shipped.
- Friendly fire: the player's shots (Shot_Update) do not look for partners; a hook there needs the shot's hit test read in full.
- Key item placement (158) and enemy aggression beyond the sight distance.
- online: HostRules has four numbers; Rules::Snapshot and Rules::Restore carry every row.
