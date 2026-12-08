# Agent "hidden": the hidden characters on the character select
Make the hidden characters playable offline in both games (and prepare for online rooms of OpenOutbreak players): the 25 hidden File 3
characters in File 2 (including Hunk and Hunk:B), the 40 NPCs, and whichever of the models in src/cheats.cpp ModelLabels turn out fit
to play. Study how the character select builds its list and what each slot needs (the NPC mask is three words in the save block, see
src/cheats.cpp NpcWords and SaveNpcs; the character tables and records in the decomp, read only). Add entries to the select, each with a
character record (hit points, speed, abilities the select screen shows), starting from the nearest main character, and the right motions. No
model that crashes may be offered. Tell what fails and why. Work with the "gallery" agent's findings in docs/research/characters-on-disc.md
when it appears (it may still be in progress; do not wait for it, start with the select's list and the mask). Commit in small commits on
your branch; report the branch, what plays, what does not.
