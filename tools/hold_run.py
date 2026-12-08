#!/usr/bin/env python3
"""Starts a game headless and muted (--audio-dump) and keeps it running, for keys to be sent to its control FIFO from outside (one
game slot for a whole session of looking around: echo "key E 0.3" > FOLDER/c). It ends when FOLDER/stop appears.

    hold_run.py GAME FOLDER [extra runtime options...]"""
import sys
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import ai_scenario as scenario  # noqa: E402

game, folder = sys.argv[1], Path(sys.argv[2])
folder.mkdir(parents=True, exist_ok=True)
(folder / "card").mkdir(exist_ok=True)
(folder / "stop").unlink(missing_ok=True)
run = scenario.Run(game, folder, {}, ["--audio-dump", str(folder / "audio.wav"), "--mute", "--scale", "4", *sys.argv[3:]])
print("ready", flush=True)
while not (folder / "stop").exists():
    time.sleep(2)
run.quit()
