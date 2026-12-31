# Up to eight people

The disc has the player and two partners offline, and four players online. Here the player can take up to seven along, each of the eight once.

**What the game had room for already:** eight places in `gPlayers`, and no scenario person ever stands in one: those have a list of their own, `gNpcPool`, with ten
places. Also eight models, eight sets of moves, eight by eight feelings for each other, eight lists of who is near, and the enemies' interest in ten.
Each scenario names a start place for every one of the eight.

**What counted to four, or offline to three:**

| What | Now |
|---|---|
| Jobs (doors, questions, picking up): three lists | eight (`port/larger.tsv`). A third partner already wrote past the end of them |
| A person's own story flags: three banks, then the scenario's | the fourth and later have banks of their own. A third partner wrote into the scenario's |
| Start places, looking for a person by character, making room for a scene | all who play |
| Enemies choosing whom to go for | all who play |
| Sounds: a voice and a weapon each, 14 banks | 32 banks |
| Spoken lines and their voices: four, then the scenario's people | four more places |
| Whose an item is: 1 to 4, from 5 on the scenario's people | from 9 on, only when more than four play, because servers and other players know 5 |
| Memory for models and textures: 14 MB, 12.6 used with two partners | a second store of 24 MB for what no longer fits (`port/library/more_memory.c`) |
| Messages that the game passes to itself offline, as if over a network: 16 to one receiver in one frame | 64. More people send more, and the disc's list ran over into the rooms' scripts |
| The doors each partner has tried on the way to another room: four lists behind the rooms' scripts | eight |
| News about a person goes to receiver 1 to 4, and 5 to 9 are the scenario, enemies, rooms and items | the fifth to eighth share the first four |
| A suspended game: three people | all; the others stand in a stretch of the same file that the discs leave empty (`port/play/suspended_people.c`) |
| The item page: the player and three | with more than three others in the room all stand there at once, in two rows of smaller boxes (`port/play/crowd_page_f1.c`). File 2 still has four boxes, and the row moves on (`item_page_people_f2.c`) |

**What stays with the first three:** the room's own script runs for the player and two partners. The others come along, fight, carry and help, but a riddle that asks who has
done something counts the first three only. More would have changed what the scenarios ask for.

**Joining in the middle:** `person_joins` in `port/play/person_joins.c` brings one more person into a scenario that is under way and answers who it is. No menu uses it yet.

**How it is written:** `port/more_players.tsv` lists each place in the game's C with its new text, and `port/larger.tsv` the tables that moved. The functions the new text
calls are in `port/play/more_players.c`. With four people or fewer every line does what the original does.

## A crowd

With CHEATS a room may hold 46 enemies of 64 different looks. The disc has room for 16 looks and for pictures of 512 KB; `port/more_players.tsv` and
`port/larger.tsv` give the first more room, `port/drawing/picture_memory.c` the second.
