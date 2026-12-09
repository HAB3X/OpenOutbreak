#!/usr/bin/env python3
"""Two REAL games (a host and a joiner), headless and muted, through the games' OWN online screens against our lobby server, on this machine only.

    online_two_original.py GAME [--out DIR] [--scale N] [--extras] [--stop-at WHERE]

GAME  file1 | file2
Starts build/lobby_server_main (the lobby and the game server) and two games. Each runs in its own folder (memory card, settings, pictures, log) and goes
to the games' own network flow with the environment's BH_ONLINE_SCREENS_OFF and BH_LOBBY (test-only switches: our screens off, the lobby's address given),
the host through SELECT CAPCOM ID, the message of the day, SELECT AREA, the area page and the ROOM LIST to the RULE screen and the waiting room, the joiner
through the same screens to the ROOM LIST and into the host's room. The host then presses Start. The logs say what each side saw; pictures are taken at each
step. Run through slot.py: python3 .../slot.py -k game -n 3 -- python3 tools/online_two_original.py file2"""
import argparse
import os
import shutil
import signal
import subprocess
import sys
import threading
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tools"))
import ai_scenario  # noqa: E402
import online_original as original  # noqa: E402
import online_screens as screens  # noqa: E402

BUILD = original.BUILD
LOBBY_UP = original.LOBBY_UP


# How long the pictures go on after the host's Start (seconds, every 15): the opening movie takes about 105 of them, so the default shows a little play; --after-start gives more
AFTER_START = 120


def after_start(prefix):
    """The steps after the host's Start: a picture every 15 seconds for AFTER_START seconds"""
    steps = []
    for n in range(1, AFTER_START // 15 + 1):
        steps += [("wait", 15), ("snap", f"{prefix}-3{n:02d}-after-start")]
    return steps


def through_screens(prefix):
    """The screens both players go through, the pictures named by `prefix`"""
    return [("until", LOBBY_UP, 400), ("wait", 4), ("snap", f"{prefix}-02-select-capcom-id"), ("key", "E"), ("wait", 8), ("snap", f"{prefix}-03-this-id"), ("key", "E"), ("wait", 8),
            ("snap", f"{prefix}-04-message-of-the-day"), ("key", "E"), ("wait", 8), ("snap", f"{prefix}-05-select-area"), ("key", "E"), ("wait", 8),
            ("snap", f"{prefix}-06-area-page"), ("key", "E"), ("wait", 8), ("snap", f"{prefix}-07-room-list")]


# NETWORK PLAY on the title is the row after the first (Down, then E); with a name set the popup comes up at once: HOST (E) shows the HOST page, whose rows are Host on,
# Playing as, Address and Host, so Down three times and E; the game's own screens go on from there
UI_HOST = [("wait", 2), ("snap", "host-u01-popup"), ("key", "E"), ("wait", 2), ("snap", "host-u02-host-page"), ("key", "Down"), ("key", "Down"), ("key", "Down"), ("wait", 1),
           ("snap", "host-u03-custom-settings-chosen"), ("key", "E"), ("wait", 1), ("key", "Down"), ("key", "Right"), ("key", "Right"), ("key", "Down"), ("key", "Right"), ("wait", 1),
           ("snap", "host-u04-custom-settings-open"), ("key", "Up"), ("key", "Up"), ("key", "E"), ("wait", 1), ("snap", "host-u05-custom-settings-folded"),
           ("key", "Down"), ("wait", 1), ("snap", "host-u06-host-chosen"), ("key", "E"), ("until", "online: on to the game's network setup with This computer", 60), ("sync", "lobby-up")]
# JOIN is the popup's second row; on the JOIN page the PS2 server is the sixth row down and the saved server (the host's address) the one after it
UI_JOIN = [("waitsync", "lobby-up", 600), ("wait", 2), ("snap", "join-u01-popup"), ("key", "Down"), ("wait", 1), ("snap", "join-u02-join-chosen"), ("key", "E"), ("wait", 3),
           ("snap", "join-u03-join-page")] + [("key", "Down")] * 6 + [("wait", 1), ("snap", "join-u04-server-chosen"), ("key", "E"),
           ("until", "online: on to the game's network setup with", 60)]


# File 1: SELECT CAPCOM ID, its confirmation and the message of the day, then the main menu (NEW GAME first); NEW GAME and the character select's OK make the
# room the game picks (East Town, room 0), which the game waits in as the J's Bar scene; its game starts by itself when its wait is over (the lobby's --wait-seconds)
def file1_through(prefix):
    return [("until", LOBBY_UP, 400), ("wait", 4), ("snap", f"{prefix}-02-select-capcom-id"), ("key", "E"), ("wait", 8), ("snap", f"{prefix}-03-this-id"), ("key", "E"), ("wait", 8),
            ("snap", f"{prefix}-04-message-of-the-day"), ("key", "E"), ("wait", 10), ("snap", f"{prefix}-05-main-menu")]


def file1_host_steps(ui):
    steps = (UI_HOST if ui else []) + file1_through("host") + [("key", "E"), ("wait", 10), ("snap", "host-06-character-select"), ("key", "E"), ("until", "sent 6509", 300),
                                                              ("wait", 20), ("snap", "host-07-the-room"), ("sync", "room-made"), ("waitsync", "joined", 600), ("sync", "started")]
    return steps + after_start("host")


def file1_joiner_steps(ui):
    steps = (UI_JOIN if ui else []) + file1_through("join") + [("waitsync", "room-made", 600), ("key", "E"), ("wait", 10), ("snap", "join-06-character-select"), ("key", "E"),
                                                              ("until", "sent 6509", 300), ("wait", 20), ("snap", "join-07-the-room"), ("sync", "joined")]
    return steps + after_start("join")


def host_steps(extras, ui):
    steps = (UI_HOST if ui else []) + through_screens("host") + [("key", "E"), ("wait", 8), ("snap", "host-08-rule"), ("key", "E"), ("wait", 5), ("type", "xRoom1"), ("wait", 1), ("tap", "Return"), ("wait", 2),
                                       ("tap", "Return"), ("wait", 4)]
    # With our additions the Rule screen has the rule set row (the sixth): Right four times is "custom", the host's own settings (the HOST page's Custom settings).
    # The cursor skips a row the room cannot change, as the game's own Rule screen always did: the lobby fixes the two additions (red names, no cursor stop) while a player who
    # is not "ours" is in the room, and a game with no control connection (this driver without --ui: our screens are off) is not "ours". So the Done button is three presses
    # of Down from the sixth row here and four through the HOST page's own lobby (rule set and AI partners are rows then): not a fault of the rows' order
    steps += [("key", "Down")] * 5 + [("key", "Right")] * 4 + [("wait", 1), ("snap", "host-09-rule-set-custom")] + [("key", "Down"), ("wait", 1)] * (4 if ui else 3) if extras else [("key", "Down")] * 7
    steps += [("wait", 2), ("snap", "host-10-rule-done"), ("key", "E"), ("wait", 12), ("snap", "host-11-waiting-room"), ("sync", "room-made"), ("waitsync", "joined", 400), ("wait", 40),
              ("snap", "host-12-waiting-room-with-the-joiner"), ("key", "Left"), ("wait", 1), ("snap", "host-20-start-chosen"), ("key", "E"), ("sync", "started")]
    return steps + after_start("host")


def joiner_steps(ui, ready=False):
    steps = (UI_JOIN if ui else []) + through_screens("join") + [("waitsync", "room-made", 600), ("wait", 6), ("snap", "join-07b-room-list-with-the-room"), ("key", "E"), ("wait", 8), ("snap", "join-08-the-room-members-and-the-character"),
                                       ("key", "E"), ("wait", 3), ("snap", "join-09-character-chosen"), ("key", "Down"), ("wait", 2), ("snap", "join-10-enter-chosen"), ("key", "E"),
                                       ("wait", 6), ("snap", "join-11a-after-enter"), ("key", "E"), ("wait", 6), ("snap", "join-11b-enter-again"), ("key", "Down"), ("wait", 2), ("key", "E"),
                                       ("wait", 6), ("snap", "join-11c"), ("sync", "joined")] + ([("wait", 5), ("type", "g"), ("wait", 3), ("snap", "join-12-ready-marked")] if ready else []) + [("waitsync", "started", 400)]
    return steps + after_start("join")


def throttle(run, percent, stop):
    """Runs `run`'s game PERCENT of the time: its process (only) is stopped and continued in turn, 0.25 s a period, until `stop` is set"""
    period = 0.25
    pid = run.process.pid
    while not stop.is_set():
        os.kill(pid, signal.SIGSTOP)
        time.sleep(period * (100 - percent) / 100)
        os.kill(pid, signal.SIGCONT)
        time.sleep(period * percent / 100)
    os.kill(pid, signal.SIGCONT)


def main():
    global AFTER_START
    ap = argparse.ArgumentParser()
    ap.add_argument("game", choices=["file1", "file2"])
    ap.add_argument("--out", default=None)
    ap.add_argument("--scale", default="2")
    ap.add_argument("--extras", action="store_true")
    ap.add_argument("--ui", action="store_true")
    ap.add_argument("--ready", action="store_true", help="the joiner presses the ready mark's key (G) in the waiting room: the host's panel counts it")
    ap.add_argument("--host-options", default="", help="lines for the host's options.txt (settings the game reads), separated by |")
    ap.add_argument("--join-options", default="", help="the same for the joiner")
    ap.add_argument("--wait-seconds", default="0", help="the lobby starts a File 1 game this many seconds after it is made (0: the room's own wait limit)")
    ap.add_argument("--throttle", default="", help="NAME:PERCENT, e.g. join:50: from the host's Start on, that game runs only PERCENT of the time (the process is stopped and "
                    "continued in turn, 0.25 s a period), which is what a game on a busy Mac does: its play is slow, its network goes on")
    ap.add_argument("--load", default="", help="COUNT:SECONDS: from the host's Start on, COUNT busy loops (at the games' own priority) run for SECONDS, as other jobs "
                    "do on a busy Mac")
    ap.add_argument("--after-start", type=int, default=AFTER_START, help="seconds of pictures after the host's Start (default 120: the movie, then a little play)")
    ap.add_argument("--freeze", default="", help="NAME:DELAY:SECONDS, e.g. join:10:60: DELAY seconds after the host's Start that game is stopped for SECONDS (a game starved of the Mac's time)")
    ap.add_argument("--verbose", action="store_true", help="the lobby says what it learns (the players' character records)")
    a = ap.parse_args()
    AFTER_START = a.after_start
    out = Path(a.out or f"/private/tmp/claude-501/online-two/{a.game}")
    shutil.rmtree(out, ignore_errors=True)
    lobby_port, game_port = original.free_port(), original.free_port()
    folders = {name: out / name for name in ("host", "join")}
    for folder in folders.values():
        (folder / "card").mkdir(parents=True)
        (folder / "shots").mkdir()
    (folders["host"] / "card" / "options.txt").write_text(a.host_options.replace("|", "\n") + "\n")
    (folders["join"] / "card" / "options.txt").write_text(a.join_options.replace("|", "\n") + "\n")
    lobby = None
    env = {}
    if not a.ui:
        lobby = subprocess.Popen([os.environ.get("BH_LOBBY_EXE", str(BUILD / "lobby_server_main")), str(lobby_port), "--game-port", str(game_port)] + (["--file1"] if a.game == "file1" else []) + (["--extras"] if a.extras else []) + (["--verbose"] if a.verbose else []) + ["--wait-seconds", a.wait_seconds],
                                 stdout=open(out / "lobby.log", "w"), stderr=subprocess.STDOUT, start_new_session=True)
        env = {"BH_ONLINE_SCREENS_OFF": "1", "BH_LOBBY": f"127.0.0.1:{lobby_port}:{game_port}"}
    else:
        lobby_ports = "8200|8590" if a.game == "file2" else "8300|8690"
        (folders["host"] / "card" / "online.txt").write_text("username=Kevin\n")
        (folders["join"] / "card" / "online.txt").write_text(f"username=Mark\nserver=Host|127.0.0.1|8700|0|1|{lobby_ports}\n")
    runs, failed, events = {}, [], {name: threading.Event() for name in ("lobby-up", "room-made", "joined", "started")}

    def player(name, steps):
        try:
            run = ai_scenario.Run(a.game, folders[name], env, ["--mute", "--scale", a.scale])
            runs[name] = run
            ai_scenario.to_title_menu(run)
            original.play(run, screens.TITLE_NETWORK + [("wait", 3)] + steps, a.game, lobby_port, folders[name], [], failed, events)
        except Exception as error:  # a game that did not come up: said, and the other is let go of
            failed.append(f"{name}: {error}")
            for event in events.values():
                event.set()

    steps = (file1_host_steps(a.ui), file1_joiner_steps(a.ui)) if a.game == "file1" else (host_steps(a.extras, a.ui), joiner_steps(a.ui, a.ready))
    threads = [threading.Thread(target=player, args=("host", steps[0])), threading.Thread(target=player, args=("join", steps[1]))]
    slowed = threading.Event()
    if a.throttle:
        who, percent = a.throttle.split(":")

        def slow_after_start():
            if events["started"].wait(3600) and who in runs:
                throttle(runs[who], int(percent), slowed)

        threads.append(threading.Thread(target=slow_after_start))
    if a.load:
        count, seconds = a.load.split(":")

        def load_after_start():
            if not events["started"].wait(3600):
                return
            hogs = [subprocess.Popen([sys.executable, "-c", "while True: pass"]) for _ in range(int(count))]
            time.sleep(float(seconds))
            for hog in hogs:
                hog.kill()
                hog.wait()

        threads.append(threading.Thread(target=load_after_start))
    if a.freeze:
        who, delay, seconds = a.freeze.split(":")

        def freeze_after_start():
            if events["started"].wait(3600) and who in runs:
                time.sleep(float(delay))
                os.kill(runs[who].process.pid, signal.SIGSTOP)
                time.sleep(float(seconds))
                os.kill(runs[who].process.pid, signal.SIGCONT)

        threads.append(threading.Thread(target=freeze_after_start))
    try:
        for thread in threads:
            thread.start()
        for thread in threads[:2]:
            thread.join()
        slowed.set()
        for thread in threads[2:]:
            thread.join()
    finally:
        for run in runs.values():
            run.quit()
        if lobby is not None:
            lobby.terminate()
    if failed:
        print("FAILED:", *failed, sep="\n  ")
        return 1
    print("ok", out)
    return 0


if __name__ == "__main__":
    sys.exit(main())
