# Lists of events that must run to their end

`tools/port.py test` plays each of these ([docs/TESTING_INPUT.md](../../docs/TESTING_INPUT.md) has the words). A list fails when a screen it waits for
does not come: when a click or a key did not do its work.

Two kinds of remark at the start ask for more: `# with --original` gives the program options, and `# says: the game reads: START` is something it must
say. Several of them must come in this order. `# needs an older save` has a save in the folder from the start; without it a list is a player's first day, and
the first save asks nothing. A `.controls` file is a player's changed controls; the program gets a copy.
A list fails too when the game is in English and draws a line that has none: the program says `no English for line` at each.

`file2/` has File 2's, played by `tools/port.py --game 2 test`. `saving/` and `words/` are played by tests of their own: `test_first_day` and `test_words` in `tools/port.py`.
