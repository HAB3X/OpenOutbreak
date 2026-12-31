#!/usr/bin/env python3
"""Builds the launcher (docs/LAUNCHER.md) for this Mac, tests it, and plays it by a list of events without a window. `tools/port.py launcher` opens it.

    python3 -I tools/launcher.py build               the launcher alone; it needs CMake, Ninja, Qt 6.12 and SDL3
    python3 -I tools/launcher.py test [app]          its tests, and every list in launcher/tests/lists with the player's discs; app: the lists
                                                     by the finished app
    python3 -I tools/launcher.py events LIST [OPTION ...]    plays a list: docs/TESTING_LAUNCHER.md
    python3 -I tools/launcher.py app                 build/OpenOutbreak.app: launcher, game, Qt and SDL3 in one, for Apple chips
    python3 -I tools/launcher.py downloads [SYSTEM ...]      what players download, for mac, windows-x86_64, linux-x86_64 and linux-arm64, or one of
                                                     them, each checked, with SHA256SUMS.txt: tools/downloads.py
    python3 -I tools/launcher.py start [SYSTEM ...]  starts the finished downloads, each on its system: Rosetta, the Linux machine, Wine in it
    python3 -I tools/launcher.py testers FOLDER      a folder for a blind tester: the app, files to try, and what to read
"""
import os
import re
import shutil
import subprocess
import sys
from pathlib import Path

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
import downloads  # noqa: E402
import linux_vm  # noqa: E402
import launcher_words  # noqa: E402
import mac_app  # noqa: E402
import tester_mods  # noqa: E402
import pictures as screens  # noqa: E402
from gamecode import BUILD, DISC, ROOT, run  # noqa: E402

OUT = BUILD / "launcher"
PROGRAM = OUT / "outbreak-launcher"
GAME = BUILD / "port/mac-arm64/outbreak"
GAME_2 = GAME.with_name("outbreak2")
LISTS = ROOT / "launcher/tests/lists"
DISC_2 = Path(os.environ.get("OUTBREAK_DISC_2", DISC.parent / "SLPM_656.92"))
CARDS = Path.home() / "Developer/outbreak-original-answers"       # memory cards that the original has saved on; other work goes on there and changes them
CARD = BUILD / "card.ps2"                                         # so the first sound one is copied, and stays
MOST_SECONDS = 300
IN_README = ("qtbase", "qtdeclarative", "glib")          # launcher/licences/README.txt names their licences
APP = BUILD / "OpenOutbreak.app"
# The game a list starts: a second of it, without a window or sound
SHORT_GAME = ["--", "--no-window", "--no-sound", "--fast", "--steps", "60"]


def build():
    if not (OUT / "build.ninja").exists():
        run(["cmake", "-S", ROOT / "launcher", "-B", OUT, "-G", "Ninja", "-DCMAKE_BUILD_TYPE=Release", "-DCMAKE_PREFIX_PATH=/opt/homebrew"])
    run(["cmake", "--build", OUT])


def keep_card():
    """A memory card with a save of File 1, or the one that OUTBREAK_PS2_CARD names."""
    given = [Path(os.environ["OUTBREAK_PS2_CARD"])] if "OUTBREAK_PS2_CARD" in os.environ else sorted(CARDS.glob("*/cards/port0.ps2"))
    for card in [] if CARD.exists() else given:
        content = card.read_bytes()
        if content.startswith(b"Sony PS2 Memory Card Format") and b"BISLPM-65428NETBIO" in content:
            CARD.write_bytes(content)
            return


def copy(source, target):
    """A copy that shares the disk's space with the first until one of them changes."""
    run(["cp", "-c", source, target])


def materials(folder):
    """What a list can drop on the window, under short names: the player's discs, a memory card, and files that are wrong in some way."""
    folder.mkdir(parents=True, exist_ok=True)
    links = {"file1.iso": DISC / "disc.iso", "file2.iso": DISC_2 / "disc.iso"}
    for name, target in links.items():
        (folder / name).unlink(missing_ok=True)
        if target.exists():
            (folder / name).symlink_to(target.resolve())
    run([OUT / "make_discs", folder])
    keep_card()
    if CARD.exists():
        copy(CARD, folder / "card.ps2")
    (folder / "a folder/Program.app").mkdir(parents=True, exist_ok=True)
    if CARD.exists():                                                # a page of the save with one letter changed
        card = bytearray(CARD.read_bytes())
        place = card.index(b"PS2D") + 100
        card[place] ^= 4
        (folder / "spoiled.ps2").write_bytes(card)
        run([OUT / "make_cards", CARD, folder])
    if (DISC / "disc.iso").exists():
        mods = folder / "mods"
        run([OUT / "make_mods", (DISC / "disc.iso").resolve(), (DISC_2 / "disc.iso").resolve(), mods])
        for kind in ("zip", "7z"):
            run(["/usr/bin/tar", "-a", "-c", "-f", mods / f"Made Pack.{kind}", "-C", mods, "Made Pack"])
        whole = (mods / "Made Pack.zip").read_bytes()
        (mods / "cut-off.zip").write_bytes(whole[:len(whole) // 2])
        (mods / "Pack.rar.download").mkdir(exist_ok=True)             # as Safari keeps a file that is still on its way


def play(name, folder, *options, program=PROGRAM, again=False):
    """Plays a list as a player's first day, or goes on where the last one ended. Answers the program's exit status and what it said."""
    if not again:
        for locked in folder.glob("data/file*/backups"):
            locked.chmod(0o755)
        shutil.rmtree(folder, ignore_errors=True)
        materials(folder)
    shutil.copy(name, folder / "list.txt")
    for made in ("desktop", "pictures"):
        (folder / made).mkdir(exist_ok=True)
    game = [] if program != PROGRAM or "--game" in options else ["--game", GAME, "--game2", GAME_2]        # an app has its own
    command = [program, "--events", folder / "list.txt", "--data", folder / "data", "--desktop", folder / "desktop",
               "--pictures", folder / "pictures", *game, *([] if "--search" in options else ["--search", folder]), *options,
               *([] if "--" in options else SHORT_GAME)]
    result = subprocess.run([str(c) for c in command], capture_output=True, text=True, errors="replace", timeout=MOST_SECONDS,
                            env={**os.environ, "HOME": str(folder)})
    return result.returncode, result.stdout + result.stderr


def second_day(name, first, change, second, *options, program):
    """A first day, then something happens to the player's files, then the next start of the launcher."""
    folder, lists = BUILD / "launcher-events" / f"next-{name.replace(' ', '-')}", BUILD / "launcher-events/lists"
    lists.mkdir(parents=True, exist_ok=True)
    (lists / "one.txt").write_text(first)
    (lists / "two.txt").write_text(second)
    status, said = play(lists / "one.txt", folder, *options, program=program)
    if status == 0:
        change(folder)
        status, said = play(lists / "two.txt", folder, *options, program=program, again=True)
    wrong = launcher_words.spoken(said)
    print(f"{'FAIL' if status or wrong else 'PASS'}: the next day: {name}" + (f"\n{wrong}{said[-500:]}" if status or wrong else ""))
    return status == 0 and not wrong


def test_second_days(program):
    """Findings that need two starts, or a game that fails."""
    added = "drop file1.iso\nuntil checking\n"
    settings = "calm\nmouse at Settings\nclick\nuntil settings\ncalm\n"
    fails = BUILD / "launcher-events/fails.sh"
    fails.parent.mkdir(parents=True, exist_ok=True)
    fails.write_text("#!/bin/sh\necho a line of the log; exit 1\n")
    fails.chmod(0o755)

    def disc_goes(folder):
        (folder / "file1.iso").rename(folder / "elsewhere.iso")

    def disc_is_modified(folder):
        store = folder / "data/launcher.ini"
        store.write_text(store.read_text().replace("result=whole", "result=different"))

    def backups_are_locked(folder):
        (folder / "data/file1/backups").mkdir(exist_ok=True)
        (folder / "data/file1/backups").chmod(0o555)

    def nothing_is_left_of_mods(folder):
        left = [path for path in (folder / "data/mods").glob("*")]
        if left:
            print(f"left behind: {left}")
            shutil.rmtree(folder / "data")                # so that the second day fails

    def save_is_new(folder):
        file = next((folder / "data/file1/saves").rglob("BISLPM*/BISLPM*"))
        os.utime(file)

    return all([
        second_day("the disc has gone", added + "expect Verified\n", disc_goes,
                   "until home\nexpect Disc Image Missing\nexpect Browse…, File 1, button\n" + settings + "mouse at Troubleshooting\nclick\nuntil troubleshooting\ncalm\n"
                   "mouse at Verify Disc Image\nclick\nuntil disc images\nexpect File 1: Disc Image Missing\ntell all\n", program=program),
        second_day("a modified disc", added + "expect Verified\n", disc_is_modified, "until home\nexpect Disc Image Modified\nexpect Play, File 1, button\n", program=program),
        second_day("a check that was cut short", added, lambda folder: None,
                   "until home\n" + settings + "mouse at Disc Images\nclick\nuntil disc images\nexpect File 1: Verif\ntell all\nexpect File 1: Verified\n", program=program),
        second_day("the date in the question", added + "drop card.ps2\nuntil saves\n", save_is_new,
                   "until home\ndrop card.ps2\nuntil replace\nexpect Your save from\ntell all\n", program=program),
        second_day("a game that fails on a bad disc", added + "expect Verified\n", disc_is_modified,
                   "until home\nkey tap Enter\nuntil stopped\nexpect The disc image is damaged.\nexpect Browse…, button\ntell all\nkey tap Right\nkey tap Right\nfocus View Report\n"
                   "key tap Enter\nuntil troubleshooting\nkey tap Escape\nuntil stopped\nkey tap Escape\nuntil home\n", "--game", fails, program=program),
        second_day("no backup before the game", added + "drop card.ps2\nuntil saves\n", backups_are_locked,
                   "until home\nkey tap Enter\nuntil unsafe\nexpect Couldn’t Create Backup\nfocus Cancel\ntell all\nkey tap Enter\nuntil home\nkey tap Enter\nuntil unsafe\n"
                   "key tap Left\nfocus Play Anyway\nkey tap Enter\nuntil game\nuntil home\n", program=program),
        second_day("a mod that was cut off", "drop file1.iso\nuntil checking\nkey tap Escape\nuntil home\ndrop mods/Made Pack.zip\nuntil mods\nclose\nuntil closing\n"
                   "expect Still Adding Mods\nfocus Wait\nkey tap Enter\nuntil mods\nclose\nuntil closing\nkey tap Left\nfocus Close Anyway\nkey tap Enter\n",
                   nothing_is_left_of_mods, "until home\nexpect Made Pack: Not Added. Add it again.\ntell all\ncalm\nmouse at Mods\nclick\nuntil mods\nexpect No Mods\n", program=program),
        second_day("a game that fails", added + "key tap Enter\nuntil stopped\nexpect File 1 Couldn’t Start\nnot code\ntell all\ncalm\nmouse at View Report\nclick\n"
                   "until troubleshooting\nfocus Save Report\nnot a line of the log\nnot code\nkey tap Enter\nexpect Report Saved to Desktop\n",
                   lambda folder: None, "until home\n", "--game", fails, program=program),
    ])


def test_play_at_once(program):
    """What a desktop shortcut runs: the named game starts with no page before it, and the launcher ends with it. A game writes its controls.txt when there
    is none, so that file tells which of the two ran."""
    folder, lists = BUILD / "launcher-events/play-at-once", BUILD / "launcher-events/lists"
    lists.mkdir(parents=True, exist_ok=True)
    (lists / "both.txt").write_text("drop file1.iso\nuntil checking\nexpect Verified\nkey tap Escape\nuntil home\ndrop file2.iso\nuntil checking\nexpect Verified\n")
    good = play(lists / "both.txt", folder, program=program)[0] == 0
    games = ["--game", GAME, "--game2", GAME_2] if program == PROGRAM else []
    for number in (1, 2):
        for file in folder.glob("data/file*/controls.txt"):
            file.unlink()
        status = subprocess.run([str(c) for c in (program, "--play", f"file{number}", "--data", folder / "data", *games, *SHORT_GAME)], capture_output=True,
                                timeout=MOST_SECONDS, env={**os.environ, "HOME": str(folder), "QT_QPA_PLATFORM": "offscreen", "QT_QUICK_BACKEND": "software"}).returncode
        ran = [path.parent.name for path in folder.glob("data/file*/controls.txt")]
        good &= status == 0 and ran == [f"file{number}"]
        print(f"{'PASS' if status == 0 and ran == [f'file{number}'] else 'FAIL'}: --play file{number}: exit {status}, ran {ran}")
    return good


def test_recomplauncher(program):
    """RecompLauncher starts ours with the options of recomplauncher.json: a first time without a window, then once for each game. All that is kept goes to its folder."""
    folder = BUILD / "launcher-events/recomplauncher"
    shutil.rmtree(folder, ignore_errors=True)
    materials(folder)
    odd = folder / "Mes disques \u30d0\u30a4\u30aa"                       # a space, an accent's neighbour and other letters
    odd.mkdir()
    discs = {}
    for number in (1, 2):
        discs[number] = odd / f"file {number}.iso"
        discs[number].symlink_to((folder / f"file{number}.iso").resolve())
    games = ["--game", GAME, "--game2", GAME_2] if program == PROGRAM else []

    def start(*options, screen="offscreen"):
        made = subprocess.run([str(c) for c in (program, *options)], capture_output=True, text=True, timeout=MOST_SECONDS, cwd=odd,
                              env={**os.environ, "HOME": str(folder), "RECOMPLAUNCHER": "1", "RECOMPLAUNCHER_DATA": str(folder / "kept here"), "QT_QPA_PLATFORM": screen, "QT_QUICK_BACKEND": "software"})
        return made.returncode, made.stdout

    results = {
        "--prepare with both discs": start("--prepare", f"--file1={discs[1]}", f"--file2={discs[2]}") ==
        (0, "progress 0.00 Checking the disc image of File 1\nprogress 0.50 Checking the disc image of File 2\nprogress 1.00 Ready to play\n"),
        "--prepare with one, by a short path": start("--prepare", "--file1=", f"--file2={discs[2].name}")[0] == 0,
        "--prepare with the wrong disc": start("--prepare", f"--file1={discs[2]}")[1].endswith("wrong-input file1 This is the disc of File 2.\n"),
        "--prepare with no disc": start("--prepare")[0] == 2,
    }
    for number in (1, 2):
        status, _ = start("--play", f"--file{number}={discs[number]}", *games, *SHORT_GAME)
        results[f"--play --file{number}="] = status == 0 and (folder / f"kept here/file{number}/controls.txt").exists()
    results["everything is in its folder"] = not list(folder.rglob("OpenOutbreak"))
    for what, good in results.items():
        print(f"{'PASS' if good else 'FAIL'}: RecompLauncher: {what}")
    return all(results.values())


def test_calm_film(number, image):
    """The parts of a disc's film that the launcher shows (film.cpp) hold none of its disturbances. In those a picture jumps from the last by 7 and
    more of 255 on average; in the calm parts it differs by 5 or so, which is the film's grain and the slow camera."""
    import disc_image
    import numpy as np
    with open(image, "rb") as disc:
        film = next(disc_image.read(disc, file) for file in disc_image.files(disc) if file.name.endswith("PS2select.sfd"))
    grey = subprocess.run(["ffmpeg", "-v", "error", "-i", "-", "-f", "rawvideo", "-pix_fmt", "gray", "-"], input=film, capture_output=True).stdout
    pictures = np.frombuffer(grey, np.uint8).reshape(-1, 416, 512).astype(np.int16)
    jumps = [np.abs(b - a).mean() for a, b in zip(pictures, pictures[1:])]
    table = re.search(rf"views{number} = \{{(.*?)\}}\}}", (ROOT / "launcher/src/film.cpp").read_text())[1]
    views = [(int(first), int(last)) for first, last in re.findall(r"\{(\d+), (\d+)", table)]
    worst = max(max(jumps[first:last]) for first, last in views)
    good = len(views) == 4 and worst < 6 < max(jumps)
    print(f"{'PASS' if good else 'FAIL'}: the calm parts of File {number}'s film: at most {worst:.1f} from picture to picture, {max(jumps):.1f} in all of it")
    return good


def test_languages(program):
    """Each choice on the check screen starts the game in that language, and is there again in the next start of the launcher."""
    pictures, good = {}, True
    for language, key, word in (("english", "Left", "English"), ("japanese", "Right", "日本語")):
        folder = BUILD / "launcher-events" / f"game-{language}"
        lists, seen = BUILD / "launcher-events/lists", BUILD / "launcher-events/in-game" / language
        for made in (lists, seen):
            made.mkdir(parents=True, exist_ok=True)
        (seen / "scenarios.ppm").unlink(missing_ok=True)
        (lists / "choose.txt").write_text(f"drop file1.iso\nuntil checking\nkey tap Up\nkey tap {key}\nkey tap Down\nkey tap Enter\nuntil game\nuntil home\n")
        (lists / "next.txt").write_text(f"until home\nkey tap Down\nkey tap Down\nkey tap Down\nkey tap Right\nkey tap Right\nkey tap Enter\nuntil settings\nexpect Game Language: {word}\n")
        game = ["--", "--fast", "--fixed-clock", "--setting", "look", "original", "--events", LISTS / "in-game/scenarios.events", "--pictures", seen]
        first, said = play(lists / "choose.txt", folder, *game, program=program)
        second, said_next = play(lists / "next.txt", folder, program=program, again=True)
        kept = (folder / "data/file1/settings.txt").read_text() if first == 0 else ""
        made = seen / "scenarios.ppm"
        fine = first == 0 and second == 0 and re.search(rf"^language = {language}$", kept, re.M) and made.exists()
        good &= bool(fine)
        print(f"{'PASS' if fine else 'FAIL'}: the game in {language}" + ("" if fine else f"\n{said[-600:]}{said_next[-600:]}"))
        if made.exists():
            pictures[language] = made.read_bytes()
            screens.write_png(made.with_suffix(".png"), *screens.read_ppm(made))
    different = len(set(pictures.values())) == 2
    print(f"{'PASS' if different else 'FAIL'}: the two show different words")
    return good and different


def test(program):
    build()
    environment = {**os.environ, "OUTBREAK_IMAGE": str(DISC / "disc.iso"), "OUTBREAK_IMAGE_2": str(DISC_2 / "disc.iso"), "OUTBREAK_PS2_CARD": str(CARD)}
    environment = {name: value for name, value in environment.items() if not name.startswith("OUTBREAK_") or Path(value).exists()}
    result = subprocess.run([OUT / "launcher_test"], capture_output=True, text=True, env=environment)
    print("".join(f"{line}\n" for line in result.stdout.splitlines() if line.startswith(("FAIL", "SKIP", "Totals", "   "))), end="")
    failed = result.returncode != 0
    for title, wrong in (("words in the source that are not approved", launcher_words.in_source()), ("sentences too long", launcher_words.too_long())):
        print(f"{'FAIL' if wrong else 'PASS'}: {title}: {len(wrong)}", *wrong[:20], sep="\n    ")
        failed |= bool(wrong)
    failed |= not test_languages(program)
    failed |= not test_second_days(program)
    failed |= not test_play_at_once(program)
    failed |= not test_recomplauncher(program)
    for number, folder in ((1, DISC), (2, DISC_2)):
        if (folder / "disc.iso").exists():
            failed |= not test_calm_film(number, folder / "disc.iso")
    # The lists for mods only when the program has them
    folders = ["", "findings", "findings-8", *(["findings-10", "mods"] if "LAUNCHER_MODS:BOOL=ON" in (OUT / "CMakeCache.txt").read_text() else [])]
    for name in [file for folder in folders for file in sorted((LISTS / folder).glob("*.txt"))]:
        status, text = play(name, BUILD / "launcher-events" / name.stem, program=program)
        remarks = [line for line in text.splitlines() if "qrc:" in line or "QML" in line]
        remarks += [f"not approved: {words}" for words in launcher_words.spoken(text)]
        good = status == 0 and not remarks
        print(f"{'PASS' if good else 'FAIL'}: {name.stem}")
        if not good:
            print("\n".join(remarks[:5] + text.splitlines()[-6:]))
        failed |= not good
    return failed


def licences(folder, taken):
    """The licence of everything in the app. Libraries from Homebrew carry theirs in their own folder."""
    folder.mkdir()
    for file in (ROOT / "launcher/licences").glob("*.txt"):
        shutil.copy2(file, folder)
    for font in (ROOT / "launcher/fonts").glob("OFL-*.txt"):
        shutil.copy2(font, folder)
    shutil.copy2(ROOT / "third_party/smaa/LICENSE.txt", folder / "SMAA.txt")
    missing = []
    for package in sorted({Path(*library.parts[:library.parts.index("Cellar") + 3]) for library in taken.values()}):
        name = package.parent.name
        texts = [file for file in package.iterdir() if file.is_file() and file.name.upper().startswith(("LICEN", "COPYING", "COPYRIGHT"))]
        for text in texts:
            shutil.copy2(text, folder / f"{name}-{text.name}")
        if not texts and name not in IN_README:
            missing.append(name)
    return missing


def app():
    build()
    if not GAME.exists() or not GAME_2.exists():
        sys.exit("launcher: a game is not built: python3 -I tools/port.py build, and with --game 2")
    icon, version = BUILD / "OpenOutbreak.icns", downloads.version()
    downloads.make_icns(icon)
    taken = mac_app.make(APP, [PROGRAM, OUT / "swap", GAME, GAME_2], {"CFBundleName": "OpenOutbreak", "CFBundleIdentifier": "openoutbreak.launcher",
                                                "CFBundleShortVersionString": version, "CFBundleVersion": version}, icon)
    missing = licences(APP / "Contents/Resources/licenses", taken)
    mac_app.seal(APP)
    size = sum(f.stat().st_size for f in APP.rglob("*") if f.is_file() and not f.is_symlink())
    print(f"{APP}: {size / 1e6:.0f} MB, {len(taken)} libraries")
    if missing:
        print("no licence text for: " + ", ".join(missing))


def starters(system, folder):
    """How this Mac starts a program of a system: [(name, words before the program, how it is given a path)]."""
    if system == "mac":
        return [(chips, ["arch", f"-{code}"], str) for chips, code in (("Apple chip", "arm64"), ("Intel, in Rosetta", "x86_64"))]
    here = [*linux_vm.SHELL, "env", f"HOME={folder}"]
    if system.startswith("windows"):                         # Wine's own files must not be in a folder that the Mac shares
        prefix = Path(linux_vm.vm(["sh", "-c", "echo $HOME"]).strip()) / "openoutbreak-wine"
        return [("Wine", [*here, f"WINEPREFIX={prefix}", "WINEDEBUG=-all", "WINEDLLOVERRIDES=mscoree,mshtml=", "xvfb-run", "-a", "wine"], lambda path: "Z:" + str(path).replace("/", "\\"))]
    return [("the Linux machine" + (", in Rosetta" if system.endswith("x86_64") else ""), here, str)]


def start_downloads(systems):
    """Unpacks each finished download, as a player does, and starts it on its system: the first page, a disc for each game, and a second of each game. No window opens
    on this Mac. In the Linux machine the first page is also drawn in a window, on a screen that nobody sees."""
    good = True
    for system in systems or downloads.NAMES:
        folder = BUILD / f"launcher-events/on {system} \u30d0\u30a4\u30aa \u00e9"
        shutil.rmtree(folder, ignore_errors=True)
        materials(folder)
        downloads.unpack(downloads.archive_of(system), folder / "app")
        shutil.copy2(LISTS / "first-start.events", folder / "list.txt")
        name = {"mac": "outbreak-launcher", "windows-x86_64": "OpenOutbreak.exe"}.get(system, "OpenOutbreak")
        program = next(path for path in (folder / "app").rglob(name) if path.is_file())
        for where, before, path in starters(system, folder):
            shutil.rmtree(folder / "data", ignore_errors=True)
            (folder / "pictures").mkdir(exist_ok=True)
            options = [word if word.startswith("--") else path(folder / word) for word in ("--events", "list.txt", "--data", "data", "--desktop", "data", "--pictures", "pictures", "--search", "mods")]
            made = subprocess.run([str(c) for c in (*before, program, *options, *SHORT_GAME)], capture_output=True, text=True, errors="replace", timeout=900)
            ran = sorted(file.parent.name for file in folder.glob("data/file*/controls.txt"))
            fine = made.returncode == 0 and ran == ["file1", "file2"]
            print(f"{'PASS' if fine else 'FAIL'}: {system} on {where}: exit {made.returncode}, ran {ran}" + ("" if fine else f"\n{(made.stdout + made.stderr)[-1500:]}"), flush=True)
            if system != "mac":
                before = before if "xvfb-run" in before else [*before, "xvfb-run", "-a"]
                shown = subprocess.run([str(c) for c in (*before, program, "--time", "--data", path(folder / "data"))], capture_output=True, text=True, errors="replace", timeout=300)
                fine &= shown.returncode == 0
                print(f"{'PASS' if shown.returncode == 0 else 'FAIL'}: {system}: a window on a screen nobody sees: {(shown.stdout + shown.stderr).strip()[-300:]}", flush=True)
            good &= fine
    return good


def testers(folder):
    """All that a blind tester gets: the app, files to drop on it, the player's page, what to try and how to write a list. No code and no lists of ours."""
    if folder.exists():
        sys.exit(f"launcher: {folder} is there already")
    folder.mkdir(parents=True)
    run(["cp", "-Rc", APP, folder])                    # shares the disk's space with the first copy
    materials(folder / "files")
    shutil.rmtree(folder / "files/mods")              # those of our own lists
    (folder / "files/mods").mkdir()
    tester_mods.make(folder / "files/mods")
    for name, given in (("play.sh", "play"), ("bar.txt", "bar.txt"), ("tasks_mods.md", "TASKS.md")):
        shutil.copy2(ROOT / "launcher/tests" / name, folder / given)
    for page in ("PLAYING.md", "TESTING_LAUNCHER.md"):
        shutil.copy2(ROOT / "docs" / page, folder)
    print(folder)


def main():
    what, rest = (sys.argv[1] if len(sys.argv) > 1 else ""), sys.argv[2:]
    if what == "build":
        build()
    elif what == "test":
        sys.exit(test(APP / "Contents/MacOS/outbreak-launcher" if rest == ["app"] else PROGRAM))
    elif what == "events" and rest:
        name = Path(rest[0]).resolve()
        status, text = play(name, BUILD / "launcher-events" / name.stem, *rest[1:])
        print(text, end="")
        sys.exit(status)
    elif what == "testers" and rest:
        testers(Path(rest[0]).resolve())
    elif what == "downloads":
        build()                                        # the icon is drawn by one of its programs
        sys.exit(not downloads.main(rest))
    elif what == "start":
        sys.exit(not start_downloads(rest))
    elif what == "app":
        app()
    else:
        sys.exit(__doc__)


if __name__ == "__main__":
    main()
