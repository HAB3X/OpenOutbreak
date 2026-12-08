#!/usr/bin/env python3
"""Pictures of the window at a chosen shape, headless and muted, for the Display tab's review folders.

    display_shots.py GAME OUT [--aspect N] [--hud N] [--window WxH] [--scale N] [--scene bar|zoo|title] [--wait S] [--name NAME]

GAME    file1 or file2
OUT     the folder the picture goes in (made if missing)
--aspect   graphics.txt's widescreen: 0 4:3, 1 16:9, 2 21:9, 3 32:9, 4 the window's own (default 1)
--hud      graphics.txt's hud_placement: 0 centred, 1 at the edges (default 0)
--window   the hidden window's size in points (default 1280x720)
--scale    the GPU's resolution (graphics.txt's scale, 0 Auto; default 4)
--scene    where the picture is taken: bar (File 1's J's Bar in play), zoo (File 2's zoo in play), title (the title menu)
--wait     seconds of the clock to wait after play starts (default 8)
--name     the picture's name (default <game>-<aspect>-<hud>)
--options  lines for options.txt, ";" between them (Display: Frame rate = 60)
--variants "label:aspect=2,hud=1;label2:aspect=3": pictures of each, the settings changed live between (display command)
--keys      keys pressed one by one in play after the variants (Escape,Down,...), a picture of the window after each
--prekeys   keys pressed in play before the pictures (to get past an opening talk to where the HUD shows)
--renderer metal (default), hardware (OpenGL) or software
--steps    a folder for a picture of the window after each menu key (to see where the keys lead)

One game run through ai_scenario's Run; the runtime takes the pictures with its `window` control command in a hidden window."""
import json
import shutil
import sys
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tools"))
import ai_scenario as scenario  # noqa: E402


def graphics(aspect, hud, window, scale, renderer="metal"):
    return (f"renderer = {renderer}\nscale = {scale}\nwidescreen = {aspect}\nhud_placement = {hud}\nwindow = {window}\nversion = 2\n")


# (the Difficulty screen comes up after the character select: START, Tab, plays with its settings)
KEYS = {"file1": [("E", 3), ("E", 4), ("E", 3), ("E", 5), ("Tab", 10)],
        "file2": [("E", 4), ("E", 6), ("Right", 3), ("E", 4), ("E", 4), ("E", 4), ("E", 5), ("Tab", 10)]}


def to_play(run, steps=None):
    """The title menu, the menus' keys (once: a loaded machine takes minutes to load a scenario), then until play has begun;
    steps: a folder for a picture of the window after each key"""
    scenario.to_title_menu(run)
    for number, (key, wait) in enumerate(KEYS[run.game]):
        run.key(key, wait=wait)
        if steps is not None:
            run.send(f"window step{number}")
            time.sleep(2)
            shutil.copy(run.folder / "shots" / f"step{number}.png", Path(steps) / f"{run.game}-step{number}-{key}.png")
    t = scenario.TASKS[run.game]
    for _ in range(300):
        if t["game"] in scenario.tasks(run):
            break
        time.sleep(2)
    scenario.wait_for_play(run, timeout=420)


def take(game, out, aspect=1, hud=0, window="1280x720", scale=4, scene="bar", wait=8.0, name=None, steps=None, options="",
         variants=None, keys=None, prekeys=None, renderer="metal"):
    out = Path(out)
    out.mkdir(parents=True, exist_ok=True)
    name = name or f"{game}-{aspect}-{hud}-{scene}"
    folder = Path("/private/tmp/claude-501/display") / f"{game}-{name}"
    shutil.rmtree(folder, ignore_errors=True)
    (folder / "card").mkdir(parents=True)
    (folder / "shots").mkdir()
    (folder / "card" / "options.txt").write_text("pause_in_background = 0\n" + options)
    (folder / "card" / "graphics.txt").write_text(graphics(aspect, hud, window, scale, renderer))
    run = scenario.Run(game, folder, {"PS2_HIDDEN_WINDOW": window}, ("--mute", "--ui", "999999:x"))
    try:
        if scene == "title":
            scenario.to_title_menu(run)
        else:
            to_play(run, steps)
        time.sleep(wait)
        for key in prekeys or []:
            run.key(key, wait=1.5)
        pictures = []
        # variants: (name, [(setting, value)...]) set live through the control FIFO's display command, a picture of each
        for label, settings in variants or [(name, [])]:
            for setting, value in settings:
                run.send(f"display {setting} {value}")
            time.sleep(4)
            run.send(f"window {label}")
            picture = folder / "shots" / f"{label}.png"
            for _ in range(200):
                if picture.exists():
                    time.sleep(0.5)
                    break
                time.sleep(0.3)
            else:
                raise RuntimeError(f"no picture {picture}")
            shutil.copy(picture, out / f"{label}.png")
            pictures.append(out / f"{label}.png")
        # keys: pressed one by one in play (the pause and its Display tab), a picture of the window after each
        for number, key in enumerate(keys or []):
            run.key(key, wait=1.5)
            label = f"{name}-key{number}-{key.replace('+', '_')}"
            run.send(f"window {label}")
            picture = folder / "shots" / f"{label}.png"
            for _ in range(200):
                if picture.exists():
                    time.sleep(0.5)
                    break
                time.sleep(0.3)
            else:
                raise RuntimeError(f"no picture {picture}")
            shutil.copy(picture, out / f"{label}.png")
            pictures.append(out / f"{label}.png")
        # the run's log (its frame counts a second show the frame rate), kept beside the pictures
        shutil.copy(folder / "game.log", out / f"{name}.log")
        shutil.rmtree(folder, ignore_errors=True)
        return pictures
    finally:
        run.quit()


def main():
    args = sys.argv[1:]
    if len(args) < 2 or args[0] not in ("file1", "file2"):
        sys.exit(__doc__)
    opt = {args[i]: args[i + 1] for i in range(2, len(args) - 1, 2)}
    variants = None
    if "--variants" in opt:
        # "label:aspect=2,hud=0;label2:aspect=3"
        variants = [(item.split(":")[0], [tuple(pair.split("=")) for pair in item.split(":")[1].split(",") if pair])
                    for item in opt["--variants"].split(";")]
    path = take(args[0], args[1], int(opt.get("--aspect", 1)), int(opt.get("--hud", 0)), opt.get("--window", "1280x720"),
                int(opt.get("--scale", 4)), opt.get("--scene", "bar" if args[0] == "file1" else "zoo"), float(opt.get("--wait", 8)),
                opt.get("--name"), opt.get("--steps"), opt.get("--options", "").replace(";", "\n") + ("\n" if opt.get("--options") else ""), variants,
                opt["--keys"].split(",") if "--keys" in opt else None, opt["--prekeys"].split(",") if "--prekeys" in opt else None,
                opt.get("--renderer", "metal"))
    print(path)


if __name__ == "__main__":
    main()
