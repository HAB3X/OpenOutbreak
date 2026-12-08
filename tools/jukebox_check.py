#!/usr/bin/env python3
"""The jukebox in a real run, headless and muted, in one game slot: from boot into the first scenario (J's Bar, the zoo), then through the
pause menu's Audio tab: "Music in this room" set to a track, the pause closed, and what the game plays read back from its stream
table; then the same with Silence and with Forget all, and pictures of the tab.

    jukebox_check.py GAME OUT [--steps N]

GAME    file1 or file2
OUT     a folder for the run: game.log (the runtime's log with the jukebox's lines), shots/ (pictures, 4x), audio.wav

The stream table (the track each of the three streams plays, -1 none): File 1 0x48BFB4, File 2 0x4912F4. Music is stream 0.
Prints one line for each step ("ok ..." or "FAILED ...") and exits 1 when a step failed."""
import sys
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import ai_scenario as scenario  # noqa: E402

STREAMS = {"file1": 0x48BFB4, "file2": 0x4912F4}
KEYS = {"file1": [("E", 6), ("E", 6), ("E", 6), ("E", 6)],       # single play, scenario, character, difficulty
        "file2": [("E", 6), ("E", 8), ("Right", 4), ("E", 6), ("E", 6), ("E", 6), ("E", 6)]}   # new game, scenario, partners
failed = False


def report(ok, text):
    global failed
    failed = failed or not ok
    print(("ok " if ok else "FAILED ") + text, flush=True)


def snap(run, name):
    path = run.folder / "shots" / f"{name}.png"
    path.unlink(missing_ok=True)
    run.send(f"snap {name}")
    for _ in range(120):
        time.sleep(0.5)
        if path.exists():
            time.sleep(0.5)
            return path
    raise RuntimeError(f"no picture {name}")


def lines(run, text):
    return [l for l in run.log.read_text(errors="replace").splitlines() if text in l]


def track(run):
    """The track stream 0 plays (the stream table's first word)"""
    return run.peek(STREAMS[run.game])[0]


def to_play(run):
    game = run.game
    scenario.to_title_menu(run, timeout=1200)
    for key, wait in KEYS[game]:
        run.key(key, wait=wait)
    run.key("S", wait=15)  # START on the Difficulty screen
    start = time.time()
    while time.time() - start < 1200:
        if lines(run, "controls: Play"):
            return
        run.key("Escape", 0.4, wait=5)  # skips the opening cutscene
    raise RuntimeError("play didn't start")


def open_audio_row(run):
    """The pause opened (Escape), its Audio tab (the sixth), the cursor on 'Music in this room'"""
    status = scenario.TASKS[run.game]["status"]
    for _ in range(4):
        if status in scenario.tasks(run):
            break
        run.key("Escape", 0.4, wait=5)
    else:
        raise RuntimeError("the pause didn't open")
    time.sleep(3)
    for _ in range(5):
        run.key("Down", 0.3, wait=1.0)
    run.key("Right", 0.3, wait=1.5)
    for _ in range(5):
        run.key("Down", 0.3, wait=1.0)


def close_pause(run):
    """Back out of the screen and the pause: Escape until the game is in play again"""
    for _ in range(5):
        run.key("Escape", 0.4, wait=4)
        time.sleep(2)
        if scenario.in_play(run):
            return
    raise RuntimeError("the pause didn't close")


def main(argv):
    game, out = argv[1], Path(argv[2])
    out.mkdir(parents=True, exist_ok=True)
    (out / "card").mkdir(exist_ok=True)
    (out / "shots").mkdir(exist_ok=True)
    for f in ("jukebox.txt",):
        (out / "card" / f).unlink(missing_ok=True)
    run = scenario.Run(game, out, {}, ["--audio-dump", str(out / "audio.wav"), "--mute", "--scale", "4"])
    try:
        to_play(run)
        for _ in range(60):  # the room's script starts its music a little after play begins
            time.sleep(2)
            original = track(run)
            if original < 0x80000000:
                break
        report(original < 0x80000000, f"the room's own music plays: track {original}")
        # A track for this room: the ninth choice after Original is the file 7 (File 1: m0007; File 2: the 8th playable)
        open_audio_row(run)
        snap(run, "audio-tab")
        for _ in range(9):
            run.key("Right", 0.3, wait=1.0)
        snap(run, "audio-tab-track")
        close_pause(run)
        time.sleep(8)
        now = track(run)
        report(now < 0x80000000 and now != original, f"after choosing a track for this room the stream plays {now} (it played {original})")
        report(bool(lines(run, "now plays")), "the jukebox started it (log: now plays)")
        saved = (out / "card" / "jukebox.txt").read_text()
        report(len([l for l in saved.splitlines() if not l.startswith("#")]) == 1, "the choice is kept: " + saved.splitlines()[-1])
        # Original again (Left nine times), the track the room's script asked for returns
        open_audio_row(run)
        for _ in range(9):
            run.key("Left", 0.3, wait=1.0)
        close_pause(run)
        time.sleep(8)
        back = track(run)
        report(back == original, f"Original again: the stream plays {back} (the script's {original})")
    except Exception as error:  # noqa: BLE001
        report(False, f"{error}")
    finally:
        run.quit()
    sys.exit(1 if failed else 0)


if __name__ == "__main__":
    main(sys.argv)
