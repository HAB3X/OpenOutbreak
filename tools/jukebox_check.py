#!/usr/bin/env python3
"""Checks of the jukebox and of the music under cutscenes, headless and muted (the runtime makes the samples at the clock's pace and
--audio-dump writes them), through tools/ai_scenario.py's Run.

    jukebox_check.py GAME ROOMCHOICE OUT [--seconds S]

GAME         file1 (J's Bar, Kevin) or file2 (the zoo)
ROOMCHOICE   the jukebox's "Music in every room" label to set before the start ("Original" for none)
OUT          a folder for the run (settings, the audio dump, the log)

It writes OUT/audio.wav and OUT/game.log, and prints the jukebox lines the game logged, then the dump's loudness every second (RMS of
each channel in 16 bit units): a track that plays is a steady number, silence is near 0."""
import array
import math
import os
import shutil
import sys
import time
import wave
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import ai_scenario as scenario  # noqa: E402


def loudness(path, step=1.0):
    """[(second, left RMS, right RMS)] of a 16 bit stereo WAV"""
    with wave.open(str(path)) as w:
        rate, frames = w.getframerate(), w.getnframes()
        data = array.array("h")
        data.frombytes(w.readframes(frames))
    out, size = [], int(rate * step)
    for start in range(0, frames - size + 1, size):
        left = data[start * 2:(start + size) * 2:2]
        right = data[start * 2 + 1:(start + size) * 2:2]
        rms = lambda s: math.sqrt(sum(v * v for v in s) / max(1, len(s)))
        out.append((start / rate, rms(left), rms(right)))
    return out


def main(argv):
    game, choice, out = argv[1], argv[2], Path(argv[3])
    seconds = float(argv[argv.index("--seconds") + 1]) if "--seconds" in argv else 20.0
    shutil.rmtree(out, ignore_errors=True)
    (out / "card").mkdir(parents=True)
    if choice != "Original":
        (out / "card" / "jukebox.txt").write_text(f"0 0 {choice}\n")  # the every-room choice: a track's name in bgm.afs
    run = scenario.Run(game, out, {}, ["--audio-dump", str(out / "audio.wav"), "--mute"])
    try:
        # ai_scenario's to_bar and to_zoo give up on a loaded machine (the scenario's load took over five minutes with a dozen games
        # running): the same keys, then a patient wait
        keys = ([("E", 3), ("E", 4), ("E", 3), ("E", 3), ("E", 3), ("E", 10)] if game == "file1" else
                [("E", 4), ("E", 6), ("Right", 3), ("E", 4), ("E", 4), ("E", 4), ("E", 3), ("Up", 1), ("E", 10)])
        scenario.to_title_menu(run, timeout=900)
        for key, wait in keys:
            run.key(key, wait=wait)
        scenario.wait_for_play(run, timeout=1500)
        time.sleep(seconds)
    finally:
        run.quit()
    for line in (out / "game.log").read_text(errors="replace").splitlines():
        if line.startswith("jukebox:"):
            print(line)
    for second, left, right in loudness(out / "audio.wav"):
        print(f"{second:6.0f}s  L {left:7.0f}  R {right:7.0f}")


if __name__ == "__main__":
    main(sys.argv)
