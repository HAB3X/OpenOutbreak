# What to try: Mods

You are a player who has some mods and wants them in the game. You know what is written in [PLAYING.md](PLAYING.md) and nothing else. [TESTING_LAUNCHER.md](TESTING_LAUNCHER.md)
says how you press keys, move the mouse and drop files; no window opens. Read both first.

Your disc is `files/file1.iso`. Your mods are in `files/mods`. Some of them are fine, some are not; find out what you are told.

| In `files/mods` | You got it as |
|---|---|
| `Red Tiles.zip`, `Blue Tiles.7z`, `Green Floor` (a folder) | texture packs for the bar |
| `Yellow Tiles.zip` | a texture pack whose archive is damaged |
| `Grey Tiles.zip.crdownload`, `White Tiles.zip.download` | downloads that are not finished |
| `Holiday.zip` | something else altogether |
| `Guest.nbd`, `Stranger.nbd`, `Evening Guest.zip` | characters |
| `Visitor.nbd` | a character with a fault inside |

## Do these, each in more than one way

1. Add a mod by dropping it on the window: on the page Mods, on other pages, two one after the other, one while another is still being added.
2. Add one with **Browse…**.
3. Add each of the wrong ones. Is it clear what is wrong and what you can do? Is anything left behind?
4. Turn a mod off and on. Change the order, with the keys and by dragging. Rename one. Remove one, and change your mind once.
5. Add the same mod twice.
6. Add a character. Whom does it replace? Give it to Kevin, in Outfit 1, and to somebody else.
7. **See whether it is all true in the game.** `./play my-list.txt see bar.txt` starts the game when your list chooses Play, walks into the bar as Kevin in Outfit 1, and keeps pictures of the
   game in `pictures/my-list/game`. Look at the bar first without any mod. Then: which of two packs that change the same place is seen? What after you change the order, turn one off, remove it?
   Is the character there? What does Original Mode do?
8. Close the launcher and come back (`again`): is everything as you left it?
9. Do the same with a controller, with large text (200%) and in a window of 800 by 600.

Try to break it: quick keys, double clicks, a mod dropped while a question is up, going back while something is being added, an odd name.

## Write down

`FINDINGS.md`, in this folder. For each finding: what you did (the list's name), what you expected and why, what happened, the picture, how bad it is (serious, annoying, small), and
whether it happened again. Then the words you would change, what you liked, and what you did not try. Do not guess how the program is made, and do not look inside the app.
