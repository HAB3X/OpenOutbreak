#!/usr/bin/env python3
"""The Online screens, headless, against the mock directory server on the loopback (never a real server).

    online_screens.py GAME SCENARIO [--out DIR] [--name NAME] [--ps2-in-room]

GAME      file1 | file2
SCENARIO  a name from SCENARIOS below: the keys and pictures of one visit to the screens
--out     where the pictures and the game's log go (default /private/tmp/claude-501/online/GAME-SCENARIO)
--name    the username to start with (default none: the screens ask for one)

Starts tools/online_mock_server (build/online_mock_server --demo), writes the game's online.txt to list it, boots the game muted to the title
menu (tools/ai_scenario.py), opens NETWORK PLAY and plays the scenario's steps. A step is (verb, argument): key (the game's keys: E confirms,
Tab and Space go back, arrows move), wait (seconds), snap (a picture, scale 4), mouse (x, y over the picture, 0 to 1), click, wheel, expect
(a line the game's log must have), noexpect (a line it must not have). Exits 1 when an expectation fails."""
import argparse
import json
import os
import shutil
import subprocess
import sys
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tools"))
import ai_scenario  # noqa: E402

TITLE_NETWORK = [("key", "Down"), ("wait", 1), ("key", "E"), ("wait", 3)]

SCENARIOS = {
    # the first screen: the name is asked for, then the browser
    "browser": [("snap", "browser-no-name"), ("key", "Up"), ("key", "E"), ("wait", 1), ("snap", "name-entry"), ("key", "Tab"), ("wait", 1),
                ("snap", "browser-after-cancel")],
    "browser-list": [("wait", 2), ("snap", "browser-top"), ("key", "Down"), ("key", "Down"), ("key", "Down"), ("key", "Down"), ("key", "Down"),
                     ("key", "Down"), ("key", "Down"), ("key", "Down"), ("wait", 1), ("snap", "browser-room"), ("key", "Down"), ("wait", 1),
                     ("snap", "browser-room-2")],
}


def mock_server(out, ps2):
    """Starts the mock directory server on a free port; returns (process, port)"""
    exe = ROOT / "build" / "online_mock_server"
    process = subprocess.Popen([str(exe), "--port", "0", "--demo", *(["--ps2"] if ps2 else [])], stdout=subprocess.PIPE,
                               stderr=subprocess.STDOUT, text=True, start_new_session=True)
    line = process.stdout.readline()
    if not line.startswith("port "):
        raise RuntimeError(f"the mock server did not start: {line!r}")
    return process, int(line.split()[1])


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("game", choices=["file1", "file2"])
    ap.add_argument("scenario", choices=sorted(SCENARIOS))
    ap.add_argument("--out", default=None)
    ap.add_argument("--name", default="")
    ap.add_argument("--ps2-in-room", action="store_true")
    a = ap.parse_args()
    out = Path(a.out or f"/private/tmp/claude-501/online/{a.game}-{a.scenario}")
    shutil.rmtree(out, ignore_errors=True)
    (out / "card").mkdir(parents=True)
    server, port = mock_server(out, a.ps2_in_room)
    lines = [f"username={a.name}"] if a.name else []
    lines.append(f"server=Mock server|127.0.0.1|{port}")
    (out / "card" / "online.txt").write_text("\n".join(lines) + "\n")
    run = ai_scenario.Run(a.game, out, {}, ["--mute", "--scale", "4"])
    failed = []
    try:
        ai_scenario.to_title_menu(run)
        for verb, arg in [(v, x) for v, x in TITLE_NETWORK] + [(v, x) for v, x in SCENARIOS[a.scenario]]:
            if verb == "key":
                run.key(arg, 0.3)
            elif verb == "wait":
                time.sleep(float(arg))
            elif verb == "snap":
                run.send(f"snap {arg}")
                time.sleep(2.0)
            elif verb in ("expect", "noexpect"):
                log = run.log.read_text(errors="replace")
                if (arg in log) != (verb == "expect"):
                    failed.append(f"{verb} {arg!r}")
    finally:
        run.quit()
        server.terminate()
    if failed:
        print("FAILED:", *failed, sep="\n  ")
        return 1
    print("ok", out)
    return 0


if __name__ == "__main__":
    sys.exit(main())
