# Agent notes: partner-ai (2026-12-08)

Branch `partner-ai` (worktree ~/Documents/bh-partner-ai), cut from openoutbreak-launcher fa52bcd.

## Done
- The Improved partner AI's abilities as switches (src/partner_ai_options.cpp, Policy in src/partner_ai_brain.h): Gameplay tab, group
  "Partner AI", also listed on the Difficulty custom page. Original is the default (the game's own partners untouched).
- A generic row-visibility hook (ModSettings Row::visible, AddFold, alsoTab): its own commit, for others to merge.
- Sharing items, handing over key items, using a recovery item at half hit points: all through the game's own item functions.
- Inventory size (src/inventory_size.cpp): Gameplay tab, group "Inventory", also on the Difficulty custom page; docs/research/inventory-size.md.
- Tools: tools/ai_abilities.py (one ability, one game, headless, from the AI log and memory), tools/inventory_check.py (the status
  screen with extra slots, pictures), tools/ai_scenario.py (--set for any row).

## Checked (see the report for the numbers)
Run `python3 tools/ai_abilities.py GAME CHECK --set "Difficulty: Partner AI = Improved"` through slot.py -k game.

## Left
- Rules presets do not set partner AI or inventory (the owner's brief: leave them).
- Online: the host's rules for everyone (item 161) are not here; every override is single play only.
- The partners' own replacement planning (SINGLE.BIN: room = kind 6 ? 8 : 4) still assumes the game's sizes.
