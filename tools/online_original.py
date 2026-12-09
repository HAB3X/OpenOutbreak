#!/usr/bin/env python3
"""The game's OWN online screens (Select Area, the area page, Room List, Rule, the waiting room...) driven by our lobby server, headless, on the loopback.

    online_original.py GAME SCENARIO [--out DIR] [--scale N] [--extras]

GAME      file1 | file2
SCENARIO  handover   our Network Play browser, an OpenOutbreak server chosen from it, then the game's own screens one after another (a picture of each)
                     up to the waiting room, with a scripted second player (build/lobby_peer) joining the room we made
          start      as handover, then the host presses Start with the second player in (File 2): pictures every ten seconds
          ps2        the PS2 server chosen from our browser: the game's own caution, connection type and manners screens, and none of our stand-ins (no portal answered, no lobby
                     of ours); it stops before the manners' Next, where the game would connect to the real PS2 servers
--out     where the pictures and the game's log go (default /private/tmp/claude-501/online-original/GAME-SCENARIO)
--scale   the pictures' scale (4 for the review pictures, 2 for a quick look)
--extras  the lobby server adds OpenOutbreak's rows to the Rule screen (a rule set, AI partners)

Starts build/online_mock_server (the room directory our browser lists), build/lobby_server_main (the lobby the game's own screens log into) and the game muted and
headless to its title menu (tools/ai_scenario.py), writes online.txt so the browser lists the mock server with its lobby port, then plays the scenario's steps.
A step is (verb, arguments): send (a line of the runtime's control: peek ADDRESS WORDS), key (the game's keys: E confirms, Tab and Space go back), wait, until (a line of the game's log, within seconds), snap (a picture),
mouse (X Y over the picture, 0 to 1) and click, type (letters on the Mac's keyboard, for the soft keyboard: the first is lost while it switches to Latin), tap (a key
event: Return, twice to leave the keyboard), peer (starts the second player), expect and noexpect (a line the log must or must not have). Exits 1 when an expectation fails. Run through slot.py: python3 .../slot.py -k game -n 3 -- python3 tools/online_original.py file2 handover"""
import argparse
import os
import shutil
import socket
import subprocess
import sys
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tools"))
import ai_scenario  # noqa: E402
import online_screens as screens  # noqa: E402

BUILD = ROOT / os.environ.get("BH_BUILD", "build")
TITLE_NETWORK = screens.TITLE_NETWORK
LOBBY_UP = "pointer: Network Play's lobby"


def free_port():
    with socket.socket() as s:
        s.bind(("127.0.0.1", 0))
        return s.getsockname()[1]


# NETWORK PLAY opens a popup, HOST first; JOIN (Down, E) is the page of servers. Its rows from the top, with a name set: Join by address, Refresh, Help, Playing as, Show,
# the header (no stop), the PS2 server, then the saved servers: the mock server is the first. So the PS2 server is five Downs from the top, the mock server six
PS2_DOWNS, MOCK_DOWNS = 5, 6
POPUP_JOIN = [("key", "Down"), ("wait", 1), ("key", "E"), ("wait", 3)]


def to_server(game):
    """From the popup to the mock server's row, then E: the hand-over"""
    return POPUP_JOIN + [("key", "Down")] * MOCK_DOWNS + [("wait", 1), ("snap", "01-browser-server-chosen"), ("key", "E"),
                                                           ("until", "online: on to the game's network setup with Mock server", 60)]


# The screens after the hand-over (File 2): SELECT CAPCOM ID, its confirmation, the message of the day, SELECT AREA, the area's page, ROOM LIST, RULE
def file2_screens(extras, member_list=True):
    steps = [("until", LOBBY_UP, 400), ("wait", 4), ("snap", "02-select-capcom-id"), ("key", "E"), ("wait", 8), ("snap", "03-this-id"), ("key", "E"), ("wait", 8),
             ("snap", "04-message-of-the-day"), ("key", "E"), ("wait", 8), ("snap", "05-select-area"), ("key", "E"), ("wait", 8), ("snap", "06-area-page"),
             ("key", "E"), ("wait", 8), ("snap", "07-room-list"), ("key", "E"), ("wait", 8), ("snap", "08-rule"), ("key", "E"), ("wait", 5),
             ("type", "xRoom1"), ("wait", 1), ("tap", "Return"), ("wait", 2), ("tap", "Return"), ("wait", 4), ("snap", "09-rule-title-typed")]
    steps += [("key", "Down")] * (7 + (2 if extras else 0))
    steps += [("wait", 2), ("snap", "10-rule-done"), ("key", "E"), ("wait", 12), ("snap", "11-waiting-room"), ("peer", "Mark"), ("wait", 10),
              ("snap", "12-waiting-room-with-a-second-player"), ("expect", "lobby (port"), ("expect", "got  6503"),
              ("key", "O"), ("wait", 2), ("snap", "12b-waiting-room-address-shown"),
              # it hides again by itself; a click on its row (the mouse over the picture, 0 to 1) shows it too
              ("wait", 10), ("snap", "12c-address-hidden-again"), ("mouse", 0.47, 0.69), ("wait", 1), ("click",), ("wait", 2), ("snap", "12d-address-shown-by-a-click"),
              ("wait", 10)]
    if member_list:
        steps += [("key", "Right"), ("key", "Right"), ("wait", 1), ("snap", "13-member-data-button"), ("key", "E"), ("wait", 8), ("snap", "14-member-list")]
    return steps


# File 1: the same first three screens, then its menu (NEW GAME, LOAD GAME, PERSONAL RANK, DATABASE). File 1 has no ROOM LIST for the host: NEW GAME is how a room is
# made (the game picks the area and the room by itself, asks the lobby for a slot, makes it with the character and the scenario chosen), and the room's waiting place is
# the scenario's first scene (the J's Bar) in the game's world. LOAD GAME needs main data from a cleared scenario, which a fresh card does not have, so a joining
# player's way (its SELECT SERVER and room list) is not reached
def file1_screens():
    return [("until", LOBBY_UP, 400), ("wait", 4), ("snap", "02-select-capcom-id"), ("key", "E"), ("wait", 8), ("snap", "03-this-id"), ("key", "E"), ("wait", 8),
            ("snap", "04-message-of-the-day"), ("key", "E"), ("wait", 10), ("snap", "05-main-data-menu"), ("expect", "lobby (port"), ("expect", "got  6131"),
            ("key", "E"), ("wait", 10), ("snap", "06-character-select"), ("key", "E"), ("until", "sent 6509", 300), ("wait", 20), ("snap", "07-the-room-the-game-made"),
            ("expect", "sent 6407"), ("expect", "got  6407"), ("peer", "Mark"), ("wait", 20), ("snap", "08-a-second-player-joined"), ("expect", "got  6503")]


def scenario(game, extras, name):
    steps = TITLE_NETWORK + [("wait", 3)] + to_server(game) + (file2_screens(extras, name != "start") if game == "file2" else file1_screens())
    if name == "start":
        # the host presses Start (the first button, left of the cursor) with the second player in: what the game does then, every 10 seconds
        steps += [("key", "Left"), ("wait", 1), ("snap", "20-start-chosen"), ("key", "E"), ("wait", 10), ("snap", "21-start-1"), ("wait", 10), ("snap", "22-start-2"),
                  ("wait", 20), ("snap", "23-start-3"), ("wait", 30), ("snap", "24-start-4"), ("wait", 30), ("snap", "25-start-5")]
    return steps


def play(run, steps, game, lobby_port, out, peers, failed, events=None):
    """Plays a scenario's steps on one game (`events`: named threading.Events for the sync and waitsync steps of a run with two games)"""
    for verb, *args in steps:
        if verb == "key":
            run.key(args[0], 0.3)
        elif verb == "wait":
            time.sleep(float(args[0]))
        elif verb == "snap":
            run.send(f"snap {args[0]}")
            time.sleep(2.5)
        elif verb == "type":
            for ch in args[0]:
                run.send("tap " + ("Space" if ch == " " else ch.upper()))
                time.sleep(0.7)
        elif verb == "mouse":
            run.send(f"mouse {args[0]} {args[1]}")
            time.sleep(0.5)
        elif verb == "click":
            run.send("tap mouse_left")
            time.sleep(0.8)
        elif verb == "tap":
            run.send(f"down {args[0]}")
            time.sleep(0.4)
            run.send(f"up {args[0]}")
            time.sleep(0.5)
        elif verb == "until":
            end = time.time() + float(args[1])
            while time.time() < end and args[0] not in run.log.read_text(errors="replace"):
                time.sleep(1)
            if args[0] not in run.log.read_text(errors="replace"):
                failed.append(f"never saw {args[0]!r}")
        elif verb == "peer":
            peers.append(subprocess.Popen([str(BUILD / "lobby_peer"), str(lobby_port), args[0], "--room", "0" if game == "file1" else "1", "--seconds", "300"] +
                                          ["--chat", "Ready when you are"], stdout=open(out / f"peer-{args[0]}.log", "w"), stderr=subprocess.STDOUT, start_new_session=True))
        elif verb == "send":
            run.send(args[0])   # a line of the runtime's control (peek, poke, ram...)
            time.sleep(1.0)
        elif verb == "sync":
            events[args[0]].set()
        elif verb == "waitsync":
            if not events[args[0]].wait(float(args[1])):
                failed.append(f"never reached {args[0]!r}")
        elif verb in ("expect", "noexpect"):
            log = run.log.read_text(errors="replace")
            if (args[0] in log) != (verb == "expect"):
                failed.append(f"{verb} {args[0]!r}")


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("game", choices=["file1", "file2"])
    ap.add_argument("scenario", choices=["handover", "start", "ps2"])
    ap.add_argument("--out", default=None)
    ap.add_argument("--scale", default="2")
    ap.add_argument("--extras", action="store_true")
    a = ap.parse_args()
    os.makedirs("/private/tmp/claude-501/online", exist_ok=True)
    out = Path(a.out or f"/private/tmp/claude-501/online-original/{a.game}-{a.scenario}")
    shutil.rmtree(out, ignore_errors=True)
    (out / "card").mkdir(parents=True)
    (out / "shots").mkdir()
    directory_port, lobby_port, game_port = free_port(), free_port(), free_port()
    (out / "card" / "online.txt").write_text(f"username=Kevin\nserver=Mock server|127.0.0.1|{directory_port}|0|0|{lobby_port}|{game_port}\n")
    server = screens.mock_server(False, False, directory_port)
    lobby = subprocess.Popen([str(BUILD / "lobby_server_main"), str(lobby_port), "--game-port", str(game_port)] + (["--file1"] if a.game == "file1" else []) + (["--extras"] if a.extras else []),
                             stdout=open(out / "lobby.log", "w"), stderr=subprocess.STDOUT, start_new_session=True)
    peers = []
    run = ai_scenario.Run(a.game, out, {}, ["--mute", "--scale", a.scale])
    failed = []
    try:
        ai_scenario.to_title_menu(run)
        steps = scenario(a.game, a.extras, a.scenario) if a.scenario != "ps2" else TITLE_NETWORK + [("wait", 3)] + POPUP_JOIN + [("key", "Down")] * PS2_DOWNS + [
            ("wait", 1), ("snap", "p01-ps2-server-chosen"), ("key", "E"), ("until", "online: on to the game's network setup with obsrv.org", 60), ("wait", 10),
            ("snap", "p02-games-own-caution"), ("key", "E"), ("wait", 30), ("snap", "p03-connection-type"), ("key", "E"), ("wait", 8), ("snap", "p04-manners"),
            # (the run stops here: the manners' Next is where the game connects to the PS2 servers, and nothing is sent off this machine)
            ("noexpect", "the portal's pages answered"), ("noexpect", "answered as a login that succeeded"), ("noexpect", "AVE-TCP: connecting to")]
        play(run, steps, a.game, lobby_port, out, peers, failed)
    finally:
        run.quit()
        for process in peers + [lobby, server]:
            process.terminate()
    if failed:
        print("FAILED:", *failed, sep="\n  ")
        return 1
    print("ok", out)
    return 0


if __name__ == "__main__":
    sys.exit(main())
