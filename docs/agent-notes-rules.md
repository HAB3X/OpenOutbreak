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
