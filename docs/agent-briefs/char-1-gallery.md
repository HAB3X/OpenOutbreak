# Agent "gallery": every character model on the discs
Inventory every character model in File 1 and File 2's data (the model ids in src/cheats.cpp ModelLabels: about 60, including Hunk and
Hunk:B, Unfinished character, U.S.S.1, Keeper1 and 2, Bloody guy, Maskman, Man9, Scholar1 and 2, Zombie Will, the NPCs) with
tools/bh_model.py, tools/bh_extract.py and the character tools (bh_characters.py, bh_character_patch.py). For each id, in each game: does it
exist, does it load in game (use the cheat row "Character model" or the patch tools and a snapshot), is it a full playable body, an NPC, a
zombie or extra body, test or unfinished. Make a picture per model (a contact sheet) in /private/tmp/claude-501/gallery (do NOT commit
pictures or game data). Write docs/research/characters-on-disc.md: one table per game (id, name, loads, kind, notes, which discs have
it) and the list of the 25 hidden File 3 characters, the 14 empty NPC slots, and the 40 collection NPCs, with evidence (addresses, ids).
Commit only the document and any small script. Report the branch and the three or four most useful findings for making them playable.
