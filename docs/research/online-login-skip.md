# Getting the real game past DNAS and the browser to our own lobby, and the PS2 chores (2026-12-08)

**Done on 2026-12-09 (branch `online4`): `docs/research/online-original.md` says how, what was seen in real runs, and what stays open. What follows is the earlier plan and its guesses: the
hook it called "unwritten" is written, and it writes no guessed memory (it calls the game's own page-cell function).**

Written from the decompiled code (File 2, netwk overlay), the generated code, and the revived servers' portal pages (bioserver's `www/`, read only). Nothing here has been run in a game
yet: the lobby probe (`tools/lobby_probe.py`) is queued behind the game slots.

## What the original login does, in order

1. DNAS: the netwk overlay's state machine (File 2 0x591670, File 1 0x593740; its caller is at 0x58B534, returns 1 passed, -1 failed, 0 going). DONE under BH_LOBBY: answered "passed".
2. The KDDI browser (nethttp overlay) fetches the portal over HTTPS from www01.kddi-mmbb.jp: `CRS-top.jsp` redirects to `login.php` (the ID and password form); the login ends at
   `startsession.php`, which answers a page whose comment is `<CSV>"OK","SESSID","<start game url>","<exit game url>",</CSV>`; the game then fetches the start-game url,
   `enterareas.html`, whose comment is `<CSV>"OK","HOST:PORT","0","999","0ad601082008,SERVER NAME","<BODY>...<END>","  ",</CSV>`: the lobby's domain name and port (www01.kddi-mmbb.jp:8200 for
   File 2, 8300 for File 1), the connection limits and the server's name. The session id is the key the lobby's login query is answered with.
3. The lobby: the menu state function (File 2 0x549C70) fills a CNET_LOGIN (0x40 bytes: byte 0 = 1, the 10-character key at +2, a 16-character pass at +13, the patch buffer at +0x20), copying the key from
   0x867E41 and the pass from 0x867E30 in game memory, and calls cnLBS_LoginLobbyServer (0x555960) with the callback at 0x54D5A0. The key and the pass are put there by the browser step.

## What is known and what stops us

- Our lobby accepts any session, so the key's value does not matter (`Settings::acceptAnySession` is the lobby's default and the lobby decodes it with `DecodeSession`).
- The AVE `Open` redirect (BH_LOBBY) sends a connection to 8200, 8300, 8590 or 8690 to our servers, and the game's DNS is the loopback while BH_LOBBY is set, so no name is looked up off this machine.
- Not found: where the browser step stores the "HOST:PORT" it parsed, and which state the machine is in when it turns from the browser to the lobby menu (File 2 0x549B90 `lobby_menu_state_dispatch` is
  the switch). That is what a hook needs, and it can be read off a run: the probe's log (`AVE-TCP: connecting to ...`) and a memory dump at the point the game stops show it. The portal's pages cannot be
  served instead: the browser speaks HTTPS with the game's own SSL code, which needs an SSLv3 server (old OpenSSL), not something to build into the port.
- So the hook for `Browser_RunLobbyStep` (0x5621A0) is NOT written: it would write guessed memory. Next step once the probe has a slot: read where it stops, then write the hook that
  (1) writes SESSID and the lobby's HOST:PORT where the browser would have, (2) sets the state the browser sets on leaving, with a test of the function that writes the fields.

## The PS2 chores (item 202): what can be done now

`docs/research/ps2-chores.md` lists them. What can be answered without the player and without a real server is only what the game asks of the console, not of the server:
the memory card checks for the NET file and the network configuration (the configuration check is already answered: `netwk_card_has_netcnf`), and the connection list (already skipped, `src/network.cpp`).
The NET-file creation and format prompts, the connection-type menu and the DHCP waits need their function addresses from the netwk overlay, which are not traced; DNAS and the browser's login are the
PS2 servers' own and stay as the game has them (a PS2 server needs the real thing). So no "PS2 login: skip what can be skipped" row is added yet: a row that does nothing would mislead. When the
addresses are traced each hook goes behind the row (the original behaviour is the default), as the brief says.
