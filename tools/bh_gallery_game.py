#!/usr/bin/env python3
"""Tries character models in the game itself: a headless, muted run of a game's first scenario with the cheat list's "Character model" set to a model id, a
picture of the player a few seconds into play, and whether the game lived.

    bh_gallery_game.py GAME OUTDIR ID [ID ...]      ID is the model id in hex as src/cheats.cpp's ModelLabels gives it (0003 is Conrad)

Each id gets a run of its own, with its own settings and memory card folder under OUTDIR/GAME-run/ (deleted after), the Cheats tab on and the model held
(the cheat writes the id into the player's record; the game loads N<id - 1>.NBD for it). Writes OUTDIR/GAME-game.json (id: lived, picture, last log
lines of a death) and the pictures OUTDIR/GAME-model-<id>.png. Runs through the shared game slot (tools run it as python3 .../slot.py -k game -n 1 -- ...)."""
import json
import os
import shutil
import subprocess
import sys
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tools"))
import ai_scenario as S  # noqa: E402
import bh_autoplay as auto  # noqa: E402
import bh_gallery  # noqa: E402

SETTLE = 8          # seconds of play before the picture


class Game(S.Run):
    """S.Run on a folder of its own, muted, with no patch (the Japanese game: only the model matters)"""

    def __init__(self, game, folder, extra=()):
        self.game, self.folder = game, folder
        self.fifo, self.log = folder / "c", folder / "game.log"
        self.fifo.unlink(missing_ok=True)
        disc = os.environ.get(f"{game.upper()}_DISC") or json.loads((ROOT / "local.json").read_text())[game]
        cmd = [str(ROOT / "build" / f"biohazard-{game}"), "--disc", disc, "--headless", "--mute", "--run-seconds", "6000", "--control", str(self.fifo),
               "--snapshots", str(folder / "shots"), "--memcards", str(folder / "card"), "--settings", str(folder / "card"), *extra]
        self.process = subprocess.Popen(cmd, stdout=open(self.log, "w"), stderr=subprocess.STDOUT, start_new_session=True)
        for _ in range(600):
            if self.fifo.exists():
                return
            time.sleep(0.1)
        raise RuntimeError("no control pipe")


def try_model(game, out, model_id):
    labels = bh_gallery.model_labels()
    label = f"{model_id:04x} {labels[model_id]}" if model_id in labels else None
    folder = out / f"{game}-run" / f"{model_id:04x}"
    shutil.rmtree(folder, ignore_errors=True)
    (folder / "card").mkdir(parents=True)
    (folder / "shots").mkdir()
    (folder / "card" / "graphics.txt").write_text("version = 2\n")
    lines = ["Gameplay: Cheats menu = On"]
    if label:
        lines.append(f"Cheats: Character model = {label}")
    (folder / "card" / "options.txt").write_text("\n".join(lines) + "\n")
    result = {"id": f"{model_id:04x}", "label": labels.get(model_id), "setting_written": bool(label)}
    run = Game(game, folder)
    try:
        info = auto.KNOWN[(game, 1 if game == "file1" else 40)]
        S.through_menus(run, auto.keys_for(info["menus"]))
        time.sleep(SETTLE)
        lived = run.process.poll() is None
        if lived:
            run.send("snap model")
            time.sleep(2)
            lived = run.process.poll() is None
        shots = sorted((folder / "shots").glob("*.png"))
        if shots:
            shutil.copy(shots[-1], out / f"{game}-model-{model_id:04x}.png")
            result["picture"] = f"{game}-model-{model_id:04x}.png"
        result["lived"] = lived
    except Exception as error:
        result["lived"] = run.process.poll() is None
        result["error"] = str(error)
    finally:
        text = run.log.read_text(errors="replace").splitlines()
        result["log_tail"] = [l for l in text if any(w in l.lower() for w in ("fatal", "unhandled", "crash", "abort", "error"))][-5:]
        run.quit()
        shutil.rmtree(folder, ignore_errors=True)
    return result


def main(argv):
    if len(argv) < 4:
        print(__doc__)
        return 2
    game, out = argv[1], Path(argv[2])
    out.mkdir(parents=True, exist_ok=True)
    path = out / f"{game}-game.json"
    results = json.loads(path.read_text()) if path.exists() else {}
    for text in argv[3:]:
        model_id = int(text, 16)
        results[f"{model_id:04x}"] = try_model(game, out, model_id)
        path.write_text(json.dumps(results, indent=1))
        print(game, results[f"{model_id:04x}"], flush=True)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
