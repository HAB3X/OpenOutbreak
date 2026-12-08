# Agent "costumes": choose a costume when you pick a character
On the character select of both games, let the player choose the character's costume if they want (A, and B or C where unlocked), in
the game's own UI style (boxes and font like src/native_settings.cpp; src/menus_select.cpp has the select screens' pointer finders).
Optional: a setting "Costume choice on the character select" (ModSettings row, off by default is fine) so the original flow is kept.
Find in the decomp (~/Developer/outbreak-decomp/repos/Outbreak-decomp, read only) how the select stores the costume and how the game
applies it; the save block's costume bytes (src/cheats.cpp SaveCostumes: a byte per character, bit 0 Type B, bit 1 Type C) and the record's
alternative costume field (src/cheats.cpp CharacterFields altCostume) are the known pieces. Only unlocked costumes are offered. Works
offline, in OpenOutbreak online rooms (check how the choice is sent to the host and to other players; a room with a PS2 player keeps the
original behaviour), mouse, keyboard and pad. Check with pictures in both games. Commit in small commits on your branch.
