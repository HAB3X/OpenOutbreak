# Inventory size: how the games keep items, and how the size is changed

The Difficulty tab's "Inventory" group (src/inventory_size.cpp) sets the number of item slots of the player and of each partner,
2 to 8, in single play. The game's own size (4; Yoko 8) is the default and the first choice, and leaves the game's own code alone.

## What the games do (File 1; File 2 in brackets)

- A character's record has four item slots (+0xC84 [+0xC94]: bytes, each an index into the item table at 0x3967D0 [0x397B40]),
  then 0x20 bytes from +0xC88 [+0xC98]: the first is the character's own item (Cindy's herb case, Yoko's backpack; most characters have none),
  the rest are what is carried inside it: Yoko's four (+0xC89..+0xC8C), Cindy's three pouches of nine (herbs, +0xC89, +0xC92,
  +0xC9B). The character's kind is at +0xB98 [+0xBB0]: 6 Yoko, 7 Cindy.
- An item of a class flagged 0x20000 (the class table's first word) fills two of the four slots. The game's room count
  (Char_GetItemRoom, File 1 0x5C1C50 [0x5C65B0]) is four less what the slots hold, two for each big item.
- Picking an item up when there is room (File 1 0x5C4400's path at 0x5C44EC) puts it in the first free of the four (Char_AddItem,
  0x5C1A60 [0x5C63C0]). With none free the pick-up prompt lets the player choose a slot; Yoko's extra cells go through Char_AddExtraItem
  (0x5C1AC0 [0x5C6420]) and a room count of the extra four (0x5C1CD0 [0x5C6630]). The partners' AI asks the same functions
  (SINGLE.BIN: classify_item_capacity_or_combine takes the item when the room is enough; its replacement planning assumes
  "kind 6 has 8, the rest 4").
- The status screen keeps a count of cells for each player at its records' +0x3109 + player (the pointer to the records is at File 1
  0x23BFBC [0x24B22C]) and builds the cells in func_006AD960 [0x6BD3C0]: kind 6 sets the count to 8 and takes cells 0-3 from the four
  slots and cells 4-7 from the backpack's four (+0xC89..); every other kind sets 4. func_006AE0F0 [0x6BDB50] refills the cells the
  same way; the cursor, the drawing and the item actions work on the count. Three more places of the input handlers
  (func_006AFBE0 and func_006B0A40 [0x6BF640, 0x6C0520]) read the kind to allow Yoko's extra-cell actions.
- Saving: the character select's copy of a character (submain charsel.c) holds the four slots and the whole 0x20 bytes, so what is in
  the extra cells is kept the way Yoko's backpack is.

## What the size does

- **Fewer than four:** Char_GetItemRoom returns the slots less what is carried (never below 0); items already carried stay, and
  their cells stay on the status screen (the cell count is the larger of the size and the highest cell holding an item).
- **More than four (5 to 8):** the extra cells of Yoko's path are used for any character but Cindy (her extras are herb pouches, so
  her size stays at four or less). Room is the four's plus the free extras up to the size; Char_AddItem puts an item in the first
  free of the four, else of the extras; the status screen's functions run with the character's kind taken for Yoko's while they run
  (the kind byte put back after), and the cell count is set to the size afterwards.
- **Yoko:** her own 8 is the game's own; a smaller size cuts her extras.
- **Online:** nothing changes: every override calls the game's own function unless the play mode byte (File 1 0x3065C2 [0x3137D2]) is 0,
  single play. The host's rule for everyone comes with the lobby rules.
- **The partners' AI** reads the room through the same count (src/partner_ai_world.cpp), so its pick-ups, sharing and replacement
  checks see the size chosen. Its replacement planning ("kind 6 has 8") still assumes the game's own sizes.
