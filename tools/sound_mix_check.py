#!/usr/bin/env python3
"""Checks that each sound row changes only its own class of sound, by measuring the sound the game makes.

    sound_mix_check.py GAME --script FILE [--blanks N] [--build DIR] [--baseline-binary FILE] [--out DIR]

Every run is headless and muted, in lockstep (the game's time is its vertical blanks, so the same input gives the same sound every
run), with --audio-dump (the whole mix as a WAV file) and PS2_AUDIO_LEVELS=1 (the runtime logs each second the peak and level of what
each of its buses made: music, effects, voice, menu, movies, weapons, enemies, ambience). The settings go in a fresh settings folder's
options.txt ("Sound: Row = N").

The runs: the defaults; each of Music level, Voice volume and Effects level at 0 and at 5 (level 5 is a quarter of the gain, a square
law). With --baseline-binary one more run of a game built before the
rows were added, in the defaults. What is checked:
  - the defaults' WAV is the baseline's, sample for sample over the seconds both runs made (a run's end is a few blanks either way);
  - at 0 the buses of the row's class are silent, at 5 each second's level there is a quarter of the defaults' (within 4 %, where
    that level is above 200: below it the samples' rounding shows); every other bus has, second by second, the level it had in the
    defaults.
    One exception: while a movie plays the runtime sends the game's streams to the movies bus by the host's clock (cri_psm.cpp
    MixTap), so the music and movies buses are compared from two seconds after the last movie second of the defaults' run.
The game's slot is taken by the caller (mkdir ~/Developer/openoutbreak-work/game.lock)."""
import argparse
import hashlib
import math
import os
import re
import struct
import subprocess
import sys
import wave

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DISCS = {"file1": os.environ.get("FILE1_DISC", os.path.expanduser("~/Downloads/Bio Hazard Outbreak - File 1.iso")),
         "file2": os.environ.get("FILE2_DISC", os.path.expanduser(
             "~/Downloads/Biohazard Outbreak File 2 original/Biohazard - Outbreak - File 2 (Japan).iso"))}
BUSES = ["music", "effects", "voice", "menu", "movies", "weapons", "enemies", "ambience"]
# Each row's class: the buses it must silence at level 0 (src/sound_mix.cpp)
CLASSES = {
    "Music level": {"music"},
    "Voice volume": {"voice"},
    "Effects level": {"effects", "menu", "weapons", "enemies", "ambience"},
}


def run(game, binary, out, script, blanks, settings):
    os.makedirs(os.path.join(out, "settings"), exist_ok=True)
    with open(os.path.join(out, "settings", "options.txt"), "w") as f:
        f.write("".join(f"Sound: {name} = {value}\n" for name, value in settings.items()))
    wav = os.path.join(out, "mix.wav")
    if os.path.exists(wav):
        os.remove(wav)
    log = os.path.join(out, "log.txt")
    command = [binary, "--disc", DISCS[game], "--headless", "--mute", "--scale", "1", "--settings", os.path.join(out, "settings"),
               "--memcards", os.path.join(out, "cards"), "--replay", script, "--run-vblanks", str(blanks), "--audio-dump", wav]
    env = dict(os.environ, PS2_AUDIO_LEVELS="1", SDL_VIDEODRIVER="dummy", SDL_AUDIODRIVER="dummy",
               HOME=os.path.join(out, "home"))
    os.makedirs(env["HOME"], exist_ok=True)
    with open(log, "w") as f:
        result = subprocess.run(command, stdout=f, stderr=subprocess.STDOUT, env=env)
    text = open(log, errors="replace").read()
    levels = {b: [] for b in BUSES}
    for bus, peak, level in re.findall(r"audio: (\w+) peak (\d+) level (\d+)", text):
        levels[bus].append((int(peak), int(level)))
    with wave.open(wav) as w:
        seconds = w.getnframes() / w.getframerate()
        pcm = w.readframes(w.getnframes())
    digest = hashlib.sha256(pcm).hexdigest()
    forced = re.search(r"lockstep, (\d+) blanks made without", text)
    return {"exit": result.returncode, "levels": levels, "sha": digest, "seconds": seconds,
            "forced": int(forced.group(1)) if forced else None, "log": log, "wav": wav, "pcm": pcm}


def summary(levels):
    """Per bus: the seconds it sounded, its loudest peak and the mean level over those seconds."""
    rows = {}
    for bus, seconds in levels.items():
        loud = [lv for _, lv in seconds if lv > 0]
        rows[bus] = (len(loud), max((p for p, _ in seconds), default=0), sum(loud) / len(loud) if loud else 0.0)
    return rows


def show(name, r):
    print(f"-- {name}: {r['seconds']:.1f} s of sound, wav sha256 {r['sha'][:16]}, forced blanks {r['forced']}")
    for bus, (n, peak, mean) in summary(r["levels"]).items():
        print(f"   {bus:9} sounding {n:4} s  loudest peak {peak:6}  mean level {mean:8.1f}")


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("game", choices=["file1", "file2"])
    ap.add_argument("--script", required=True)
    ap.add_argument("--blanks", type=int, default=7500)
    ap.add_argument("--build", default=os.path.join(ROOT, "build"))
    ap.add_argument("--baseline-binary")
    ap.add_argument("--out", default=os.path.join(ROOT, "build", "sound-check"))
    ap.add_argument("--only", help="comma list of runs to make (default, 'Music level 0', 'Music level 5', ...)")
    args = ap.parse_args()
    binary = os.path.join(args.build, f"biohazard-{args.game}")
    plan = {"default": {}}
    for row in CLASSES:
        plan[f"{row} 0"] = {row: 0}
        plan[f"{row} 5"] = {row: 5}
    if args.only:
        plan = {k: v for k, v in plan.items() if k in args.only.split(",")}
    results = {}
    if args.baseline_binary:
        results["baseline"] = run(args.game, args.baseline_binary, os.path.join(args.out, args.game, "baseline"), args.script,
                                  args.blanks, {})
    for name, settings in plan.items():
        results[name] = run(args.game, binary, os.path.join(args.out, args.game, name.replace(" ", "_")), args.script, args.blanks,
                            settings)
    failed = []
    for name, r in results.items():
        if r["exit"] != 0:
            failed.append(f"{name}: the run exited {r['exit']} (see {r['log']})")
        show(name, r)
    base = results.get("default")
    if "baseline" in results and base:
        a, b = results["baseline"]["pcm"], base["pcm"]
        n = min(len(a), len(b))
        same = a[:n] == b[:n] and n > 0 and abs(len(a) - len(b)) < 48000 * 4
        print(f"\nthe defaults' mix is the baseline build's, sample for sample over {n / 4 / 48000:.1f} s: {same}")
        if not same:
            failed.append("the defaults' WAV differs from the baseline build's")
    if base:
        want = summary(base["levels"])
        for run_name, run_result in results.items():
            if run_name in ("default", "baseline"):
                continue
            row, value = run_name.rsplit(" ", 1)
            silenced = CLASSES[row]
            lv = run_result["levels"]
            movie_seconds = [i for i, (_, level) in enumerate(base["levels"]["movies"]) if level > 0]
            from_second = (movie_seconds[-1] + 3) if movie_seconds else 0
            quiet = value == "0"
            print(f"\n{row} = {value}: expected {'silent' if quiet else 'a quarter of the level'} on {sorted(silenced)}, "
                  f"everything else as in the defaults")
            for bus in BUSES:
                if bus in silenced and quiet:
                    ok = all(level == 0 for _, level in lv[bus])
                    note = f"was sounding {want[bus][0]} s, now {sum(1 for _, x in lv[bus] if x)} s"
                elif bus in silenced:
                    pairs = [(new, old) for (_, new), (_, old) in zip(lv[bus], base["levels"][bus]) if old > 200]
                    ratios = [new / old for new, old in pairs]
                    # (a bus with nothing to measure in this stretch is not a failure: the class check below says if none had any)
                    ok = all(abs(r - 0.25) <= 0.25 * 0.04 for r in ratios)
                    note = (f"{len(ratios)} seconds above level 200, ratio to the defaults {min(ratios):.3f}-{max(ratios):.3f}"
                            if ratios else "not measured: no second above level 200")
                else:
                    start = from_second if bus in ("music", "movies") else 0
                    count = min(len(lv[bus]), len(base["levels"][bus]))
                    ok = lv[bus][start:count] == base["levels"][bus][start:count]
                    note = (f"seconds {start}-{count - 1}: {sum(1 for _, x in lv[bus][start:count] if x)} sounding, "
                            f"the same as the defaults second by second")
                print(f"   {'ok  ' if ok else 'FAIL'} {bus:9} {note}")
                if not ok:
                    failed.append(f"{run_name}: bus {bus}")
            if not any(want[b][0] for b in silenced):
                print(f"   (no sound on these buses in this stretch: nothing shown for {row})")
                failed.append(f"{run_name}: its buses made no sound in the defaults, so nothing was measured")
    print("\nRESULT:", "FAILED" if failed else "all checks passed")
    for f in failed:
        print("  -", f)
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
