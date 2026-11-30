"""Starts a game on Windows from its folder (tools/make_windows.py puts this in english-patch/tools and Play.cmd runs it with the
folder's own Python): the Windows counterpart of the Mac app's tools/app_launcher.sh.

    python -I windows_play.py GAME [game options...]

The game finds the player's disc image (asking for it the first time) and checks it's this game's (--disc-check). The English
patch is built from that disc into the settings folder when there's none, the disc or the folder's builder changed, or
bindings.txt is newer than it (the patch's key caps show the keys bound). The character mods switched on (characters.txt) and
the edited rooms (rooms.patch) are laid over the disc as on the Mac. Then the game starts in English with the options given.
"""
import os
import subprocess
import sys
from pathlib import Path

BUILDER = Path(__file__).resolve().parent.parent  # english-patch/
FOLDER = BUILDER.parent  # the game's folder: the program, SDL3.dll, python/, english-patch/
PROGRAMS = {"file1": "biohazard-file1.exe", "file2": "biohazard-file2.exe"}


def tool_environment(game, disc, settings):
    """The patch tools' environment: the folder's runtime tools, this disc, the settings folder (bindings.txt's keys)."""
    return {**os.environ, "PS2_RUNTIME_DIR": str(BUILDER / "ps2-native-runtime"), f"{game.upper()}_DISC": disc,
            "BH_SETTINGS": str(settings), "PYTHONDONTWRITEBYTECODE": "1"}


# A tool run as its __main__ with its folder first on the path: isolated mode (-I) and the embeddable Python's ._pth file
# both leave the script's own folder off it, and the tools import each other
RUN_TOOL = ("import runpy, sys; sys.path.insert(0, sys.argv[1]); sys.argv = sys.argv[2:]; "
            "runpy.run_path(sys.argv[0], run_name='__main__')")


def run_tool(script, args, env, log):
    """One of the folder's patch tools, run with this Python; its output in `log`. True when it worked."""
    tools = BUILDER / "tools"
    with open(log, "w", encoding="utf-8") as out:
        result = subprocess.run([sys.executable, "-I", "-c", RUN_TOOL, str(tools), str(tools / script), *args], env=env,
                                stdout=out, stderr=subprocess.STDOUT)
    return result.returncode == 0


def last_lines(path, count):
    return "\n".join(Path(path).read_text(encoding="utf-8", errors="replace").splitlines()[-count:])


def english_patch(game, disc, settings):
    """The English patch's path, built first when it's due; None (said on the console) when it couldn't be made."""
    patch = settings / "english.patch"
    made_from = settings / "english.patch.made-from"
    wanted = f"{(BUILDER / 'VERSION').read_text(encoding='utf-8').strip()}\n{disc}\n"
    bindings = settings / "bindings.txt"
    due = (not patch.exists() or not made_from.exists() or made_from.read_text(encoding="utf-8") != wanted or
           (bindings.exists() and bindings.stat().st_mtime > patch.stat().st_mtime))
    if not due:
        return patch
    print("Making the English patch from your disc image. This takes about a minute, the first time and after your keys change.",
          flush=True)
    log = settings / "english-patch.log"
    new = settings / "english.patch.new"
    if not run_tool("bh_build_patch.py", [game, str(new)], tool_environment(game, disc, settings), log):
        new.unlink(missing_ok=True)
        print(f"The English patch couldn't be made:\n{last_lines(log, 3)}\n\nThe whole report is in {log}: please include it "
              "with a bug report.", file=sys.stderr)
        return None
    os.replace(new, patch)
    made_from.write_text(wanted, encoding="utf-8")
    return patch


def character_patch(game, disc, settings):
    """The character mods' patch, made again at each start when characters.txt switches any on; None when there are none or
    it couldn't be made (said, and the game starts without them)."""
    characters = settings / "characters.txt"
    if not characters.exists() or not any(line.strip() and not line.startswith("#")
                                          for line in characters.read_text(encoding="utf-8").splitlines()):
        return None
    patch = settings / "characters.patch"
    log = settings / "characters-patch.log"
    if run_tool("bh_character_patch.py", [game, str(characters), str(patch)], tool_environment(game, disc, settings), log):
        return patch
    print(f"The character mods couldn't be put in:\n{last_lines(log, 2)}\nThe game starts without them.", file=sys.stderr)
    return None


def main():
    if len(sys.argv) < 2 or sys.argv[1] not in PROGRAMS:
        sys.exit(f"usage: {Path(sys.argv[0]).name} file1|file2 [game options...]")
    game, options = sys.argv[1], sys.argv[2:]
    program = str(FOLDER / PROGRAMS[game])
    # The disc and the settings folder, a line each; a wrong disc or none chosen is said by the game itself
    found = subprocess.run([program, "--disc-check", *options], stdout=subprocess.PIPE, text=True)
    lines = found.stdout.splitlines()
    if found.returncode != 0 or len(lines) < 2:
        sys.exit(found.returncode or 1)
    disc, settings = lines[0], Path(lines[1])
    english = english_patch(game, disc, settings)
    if english is None:
        sys.exit(1)
    # laid in this order, as on the Mac: the English, the rooms edited with tools/bh_rdt_edit.py, the character mods
    rooms = settings / "rooms.patch"
    patches = [english, rooms if rooms.exists() else None, character_patch(game, disc, settings)]
    arguments = [program, "--disc", disc]
    for patch in patches:
        if patch is not None:
            arguments += ["--patch", str(patch)]
    sys.exit(subprocess.run(arguments + options).returncode)


main()
