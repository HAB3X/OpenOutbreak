#!/usr/bin/env python3
"""Tries the game's own network code against our own lobby server on the loopback (never a real server).

    lobby_probe.py GAME [--keys "E,wait 3,Down ..."] [--seconds N] [--out DIR]

Starts build/lobby_server_main on a free loopback port, boots the game muted and headless to the title menu, opens NETWORK PLAY with the screens of ours
off (the game's own caution screen and setup run) and BH_LOBBY pointing the game's lobby connections at the server, then presses the given keys one after
another (a step is a key name, or "wait S", or "snap NAME") and prints the lines of the game's log about the network and the lobby.
Run through slot.py -k game -n 3, one game at a time."""
import argparse
import fcntl
import os
import re
import shutil
import socket
import subprocess
import sys
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tools"))
import ai_scenario  # noqa: E402


def free_port():
    with socket.socket() as s:
        s.bind(("127.0.0.1", 0))
        return s.getsockname()[1]


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("game", choices=["file1", "file2"])
    ap.add_argument("--keys", default="wait 6,snap n01")
    ap.add_argument("--out", default=None)
    a = ap.parse_args()
    os.makedirs("/private/tmp/claude-501/online", exist_ok=True)
    lock = open("/private/tmp/claude-501/online/run.lock", "w")
    fcntl.flock(lock, fcntl.LOCK_EX)
    out = Path(a.out or f"/private/tmp/claude-501/online/probe-{a.game}")
    shutil.rmtree(out, ignore_errors=True)
    (out / "card").mkdir(parents=True)
    (out / "shots").mkdir()
    port = free_port()
    server = subprocess.Popen([str(ROOT / "build" / "lobby_server_main"), str(port)], stdout=open(out / "lobby.log", "w"), stderr=subprocess.STDOUT)
    time.sleep(0.5)
    env = {"BH_ONLINE_SCREENS_OFF": "1", "BH_LOBBY": f"127.0.0.1:{port}:{free_port()}"}
    run = ai_scenario.Run(a.game, out, env, ["--mute", "--scale", "4"])
    try:
        ai_scenario.to_title_menu(run)
        for step in ["Down", "wait 1", "E", "wait 3"] + [s.strip() for s in a.keys.split(",")]:
            verb, _, arg = step.partition(" ")
            if verb == "wait":
                time.sleep(float(arg))
            elif verb == "snap":
                run.send(f"snap {arg}")
                time.sleep(2.0)
            else:
                run.key(step, 0.3)
    finally:
        run.quit()
        server.terminate()
    log = run.log.read_text(errors="replace")
    for line in log.splitlines():
        if re.search(r"lobby|AVE-TCP: conn|DNAS|network\]|online", line):
            print(line[:200])
    print("--- lobby server:", (out / "lobby.log").read_text().strip().splitlines()[-1:])
    print("pictures:", out / "shots")


if __name__ == "__main__":
    main()
