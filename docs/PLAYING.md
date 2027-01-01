# Playing

You need your own copy of Biohazard Outbreak as a disc image: one file with the whole disc. File 1 and File 2 each have their own.

## Start

1. Open OpenOutbreak.
   - **Mac:** take the app out of the ZIP. The first time macOS blocks it: open System Settings > Privacy & Security and choose Open Anyway.
   - **Windows:** take the whole folder out of the ZIP, then open `OpenOutbreak.exe`. If Windows warns you, choose More info, then Run anyway.
   - **Linux:** unpack the file and open `OpenOutbreak` in it. It needs glibc 2.35 or later.
   Windows and Linux also need a graphics driver with Vulkan, of any version.
2. Drop your disc image on the window, or choose **Browse…**. **Scan for Games** looks in Downloads, Documents, Desktop, Movies and Games; a Mac asks
   you before it lets a program look there.
3. Choose the **Game Language**: English, or 日本語 for the text of your disc. English is chosen already.
4. Choose **Play**. The disc is verified in the background, also on other pages and while you play. If you close OpenOutbreak
   before that is done, it goes on next time.

Next time it opens on the home screen.

## Which files work

| File | Works |
|---|---|
| Japanese File 1, SLPM-65428 | yes |
| Japanese File 2, SLPM-65692 | yes |
| American and European discs | not yet |
| Changed copies, such as fan translations | no: the English text is built in, so the original disc is all you need |

The image can be an `.iso`, `.img` or `.bin` file, or a `.cue` with its `.bin`. Your file is only read, never changed. Keep it where it is: the
game reads from it while you play. If you move it, choose it again.

## Keys

| | Keyboard | Mouse | Controller |
|---|---|---|---|
| Move | arrows, or Tab | point | direction buttons, left stick |
| Choose | Enter or Space | click | lower button |
| Change a setting | left and right | click ‹ or › | left and right |
| Back | Esc | click Back | right button |
| Original Mode of the chosen game, on the first page | O | click | upper button |
| Full screen | F11, or Alt and Enter | | |

The keys at the bottom of each page are buttons too. A double click counts as one click. The window can be as small as 800 by 600.
The keys of the game itself are in [CONTROLS.md](CONTROLS.md). With a controller, files are chosen in a list of our own.

## Playing with friends

In the game, choose **Network Play**. Everyone needs the same game, File 1 or File 2.

- **Host** opens a room. **Visibility** says who can come: **Local** for players in your home network, **Internet** for everyone who has the code, **Code Only**
  for a room that no list shows. With **Internet** the game asks your router to let players through, and to close again when you leave the room.
- **Join** shows the rooms in your home network under **LOCAL**. For a friend elsewhere choose **Code or IP** and type the code from their room, or the IP address shown there.
- If your router doesn't open the room, the game names two ports. Open them for TCP in your router's settings and give your friends your IP address in
  place of the code. Some providers block incoming players altogether; then somebody else has to host.
- The first time, your Mac or Windows may ask whether OpenOutbreak may accept connections or find devices in your network. Allow it, or nobody can join you.
- The code contains your internet address. Give it to people you trust.
- **Voice chat** is off until you turn it on under **Options**, **Sound**, **Voice Chat...**. Then hold B to talk. In play you hear the others from where their characters stand. In the
  room you can mute anybody. The first time, a Mac asks whether OpenOutbreak may use the microphone; say no and you can still listen.

## Playing on a fan server

Choose **Network Play**, **Join**, **SERVERS**, then **Add**. Type any name for the server, then the DNS number that it publishes, under **DNS or Address**. An
address or a host name works there too. Your computer's own DNS setting stays as it is. **Connect** asks for the ID and password that you have on that server.
Use a password that you use nowhere else. Once the server has taken them,
your computer keeps them in its own store for passwords (Keychain, Credential Manager, or the keyring of a Linux desktop), and **Sign Out** forgets them. Cmd+V or Ctrl+V pastes.

Many fan servers use a certificate of their own. The game then shows its fingerprint once and asks whether you trust it. If the server's owners publish the
fingerprint, compare the two first.

## What else there is

Custom difficulty and cheats: [CUSTOM.md](CUSTOM.md).

- **Original Mode** plays just like the disc, with its own text and graphics. The language can't be chosen then.
- **Saves.** Your save is backed up before and after you play, and before anything replaces it. When no backup can be made, you are asked before the
  game starts. **Back Up** makes a backup that is never thrown away; of the automatic ones, marked **Automatic**, the last 10 are kept. **Restore** and
  **PCSX2 Memory Card** ask before they replace your save. The memory card is a `.ps2` file, with saves of File 1, File 2 or both; when any part of a
  save on it is damaged, nothing is imported. PCSX2's cards that are folders can't be imported yet.
- **Mods.** Drop a texture pack on the window: a folder, or a ZIP, 7Z or RAR file. Your download stays as it is; what belongs to your discs is copied. Left and right turn a pack on and off,
  Enter opens its page, and dragging changes the order: where two change the same picture, the upper one counts. All profiles have the same packs. Original Mode uses none. On Linux, ZIP, 7Z
  and RAR files need `bsdtar`, which is in a package of that name or in `libarchive-tools`.
- **Profiles**, on the page Saves: one for each player, with saves, backups, settings and controls of its own for both games. The one in use is named on the first page too, where Enter goes on
  to the next. What you have already belongs to **Player 1**. A deleted profile is moved to the folder `Deleted Profiles`; to have it back, close OpenOutbreak and move its folder into `profiles`.
- **Updates.** When there is a newer version, a line on the first page says so. **Update** downloads it and starts the launcher again; saves, settings and mods stay. **Later** leaves it until
  the next start. **Check for Updates**, in Settings, turns the looking off. It asks GitHub for the list of versions, and sends nothing about you.
- **Settings** has the game's language, Appearance, Disc Images, a desktop shortcut and Troubleshooting. To have the game in Steam, make the shortcut, then
  choose Add a Game and Add a Non-Steam Game there.
- **Appearance** has larger text, high contrast and reduced motion. The last two follow your computer until you choose. **Background** is a painting from your disc, another at each
  start; or choose one, or the film. With the disc of File 2 there are 29, with only File 1 there are 18.
- **Disc Images** shows whether an image is verified, modified, unreadable or missing, and lets you choose another. The first page says so as well when
  something is wrong.

The rest of the settings are the game's: [SETTINGS.md](SETTINGS.md).

## If the game doesn't start

The launcher comes back and says what happened. **View Report** leads to the report. The page shows the short form; saved or copied it has the
game's log as well. It isn't sent to anyone.
**Troubleshooting**, in Settings, can run the game once in original mode and verify the disc again.

## Where your files are

In the folder `OpenOutbreak`: on a Mac in `~/Library/Application Support`, on Windows in `%APPDATA%`, on Linux in `~/.local/share`. `file1` holds `saves`, `backups`, `settings.txt`
and `controls.txt`, and `file2` the same for File 2. DATA CONVERT in the game needs the two side by side. Other profiles than the first have the same in `profiles`; `launcher.ini` remembers your disc and what you chose in Appearance.
