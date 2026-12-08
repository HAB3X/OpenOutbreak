#!/usr/bin/env python3
"""Checks the player's mix by measuring the sound the game makes (headless and muted, so nothing is heard).

    sound_check.py GAME [--voice N] [--menu N] [--seconds S] [--out DIR] [--say]

Runs GAME (file1 or file2) from boot into its first scenario (J's Bar, the zoo) with PS2_AUDIO_LEVELS=1, which makes the runtime log each
second the peak and level of what each bus (music, effects, voice, menu) made. --voice and --menu set the Audio tab's "Voice volume" and
"Menu sounds" (0 to 10) for the run. The summary is each bus's loudest peak and its mean level over the seconds it made sound, so two
runs (the game runs the same for the same input) show what a setting changed. --say turns on "Read menus aloud" and "Read text aloud"
and lists what the voice would have said (the log's "speech:" lines)."""
import argparse
import re
import statistics
import sys
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import ai_scenario as S  # noqa: E402

ROOT = Path(__file__).resolve().parent.parent


def main():
    p = argparse.ArgumentParser()
    p.add_argument("game", choices=["file1", "file2"])
    p.add_argument("--voice", type=int)
    p.add_argument("--menu", type=int)
    p.add_argument("--seconds", type=float, default=40)
    p.add_argument("--out", type=Path)
    p.add_argument("--say", action="store_true")
    p.add_argument("--cues", action="store_true", help="turn on the door and pickup cues (far range) and list what they played")
    a = p.parse_args()
    out = a.out or Path(f"/private/tmp/claude-501/sound/{a.game}-{int(time.time())}")
    out.mkdir(parents=True, exist_ok=True)
    # The runtime reads the choices from the settings folder's options.txt ("tab: name = choice")
    settings = []
    for name, value in (("Voice volume", a.voice), ("Menu sounds", a.menu)):
        if value is not None:
            settings.append(f"Sound: {name} = {value}")
    if a.say:
        settings += ["Sound: Read menus aloud = On", "Sound: Read text aloud = On"]
    if a.cues:
        settings += ["Sound: Door cues = On", "Sound: Pickup cues = On", "Sound: Cue range = Far"]
    (out / "card").mkdir(exist_ok=True)
    (out / "card" / "options.txt").write_text("\n".join(settings) + "\n")
    args = ["--mute"]
    run = S.Run(a.game, out, {"PS2_AUDIO_LEVELS": "1"}, args)
    try:
        (S.to_bar if a.game == "file1" else S.to_zoo)(run)
        time.sleep(a.seconds)
    finally:
        run.quit()
    log = (out / "game.log").read_text(errors="replace")
    levels = {}
    for bus, peak, level in re.findall(r"audio: (\w+) peak (\d+) level (\d+)", log):
        levels.setdefault(bus, []).append((int(peak), int(level)))
    for bus in ("music", "effects", "voice", "menu", "movies", "weapons", "enemies", "ambience"):
        rows = levels.get(bus, [])
        loud = [lv for _, lv in rows if lv > 0]
        print(f"{bus:8} seconds {len(rows):3}  sounding {len(loud):3}  loudest peak {max((pk for pk, _ in rows), default=0):6}  "
              f"mean level {statistics.mean(loud) if loud else 0:8.1f}")
    if a.cues:
        for line in re.findall(r"cues: (.*)", log):
            print("cue:", line)
    if a.say:
        for line in re.findall(r"speech: (.*)", log):
            print("said:", line)
    print("log:", out / "game.log")


main()
