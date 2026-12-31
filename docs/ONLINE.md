# Online play

Rooms of our own, for two to four players with the same game. [PLAYING.md](PLAYING.md#playing-with-friends) says how to host and join.

- **The host's program keeps the room.** No account and no server of ours is needed. A room's code is the host's address in eight letters.
- **Two TCP ports** have to be open on the host's side, 8690 and 8694 by default. The game asks the router for them with NAT-PMP or UPnP and gives them back when the room closes.
- **The match** runs in step with the original game's own messages between players. The host's rules hold for everybody.
- **What comes from others is checked** before the game sees it: sizes, senders, and how much one player may send.
- **Voice chat** goes along the room's own line, only while the key is held, and only when the player has turned it on.
- **Servers for the PS2 version** can be entered by DNS or address, and OBSRV is in the list from the start. Their rooms show in our own room list. There, everything that would
  give an edge over PS2 players is off: auto aim, quick shot, third and first person, Unlock Everything.
