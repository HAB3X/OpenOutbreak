#!/usr/bin/env python3
"""Builds the port: the game's programs main, SUBMAIN, DEMO, GAME and SINGLE, and our PC side, as one program.

    python3 -I tools/port.py build [SYSTEM ...]     mac-arm64 mac-x86_64 linux-arm64 linux-x86_64 windows-x86_64, or all; default
                                                    mac-arm64
    python3 -I tools/port.py test [SYSTEM ...]      builds, runs every test and counts them; default mac-arm64 and mac-x86_64. The
                                                    two Linux systems run in a virtual machine (linux_vm.py)
    python3 -I tools/port.py long [MINUTES [SEED]]  the first scenario with made-up presses (tools/long_run.py); 30 minutes of the game, seed 1
    python3 -I tools/port.py unset [SCRIPT ...]     only the search for values that are read before they are set (docs/UNSET.md)
    python3 -I tools/port.py scenario [NAME]        only the comparison of the first scenario with the original (tools/played.py)
    python3 -I tools/port.py smooth                 only the tests of the pictures between two steps, with the long scripts too (docs/SMOOTH.md)
    python3 -I tools/port.py play SCRIPT            has a script play the port without a window (tests/scripts/README.md)
    python3 -I tools/port.py keys                   writes docs/KEYS.md, what every key does on every screen,
                                                    and the list of all lines at the end of docs/CONTROLS.md
    python3 -I tools/port.py events FILE [OPTION ...]   plays a list of keys, mouse and window events, without a window
                                                    (docs/TESTING_INPUT.md)
    python3 -I tools/port.py run [OPTION ...]       builds for this Mac and starts it with the player's disc
    python3 -I tools/port.py ready                  builds only when something has changed since the last time
    python3 -I tools/port.py launcher [OPTION ...]  builds both games and the launcher and opens the launcher; saves and mods are in saves/

All of it is for File 1. With --game 2 anywhere in the command it is for File 2 (tools/games.py, docs/FILE2.md).
"""
import itertools
import os
import re
import shutil
import statistics
import struct
import subprocess
import sys
import time
from pathlib import Path

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
import english  # noqa: E402
import english_pictures  # noqa: E402
import calls  # noqa: E402
import gamecode  # noqa: E402
import graphics_programs  # noqa: E402
import linux_vm  # noqa: E402
import long_run  # noqa: E402
import movies  # noqa: E402
import pictures  # noqa: E402
import places  # noqa: E402
import played  # noqa: E402
import shaders  # noqa: E402
import sounds  # noqa: E402
import sounds_played  # noqa: E402
import two_players  # noqa: E402
import unset  # noqa: E402
from gamecode import (BUILD, CLANG, DISC, FOR_BOTH, GAME, ROOT, SYSTEMS, all_functions, decomp, defined_functions, front_end, newer, port_rows,  # noqa: E402
                      run, write_if_changed)

OUT = BUILD / "port"
WARNINGS = ["-Wall", "-Wextra", "-Wshadow", "-Wstrict-prototypes", "-Werror",
            "-D__USE_MINGW_ANSI_STDIO=1",     # on Windows: printf as the C standard has it
            "-D__USE_MINGW_SETJMP_NON_SEH"]   # on Windows: longjmp goes straight back. The game's functions leave no word there on how to go through them
OUR_CODE = ["-std=gnu11", "-O2", "-g", *WARNINGS]
APPLE_CODE = ["-fobjc-arc"]                    # Metal is reached through Apple's own C
SDL_HEADERS = Path(os.environ.get("SDL_HEADERS", "/opt/homebrew/include"))
VULKAN_HEADERS = Path(os.environ.get("VULKAN_HEADERS", Path.home() / "Developer/openoutbreak-work/vulkan/third_party/vulkan-headers/include"))
FRAMEWORKS = [part for name in ("Metal", "QuartzCore", "CoreGraphics", "Foundation", "Security") for part in ("-framework", name)]
# Which of the game's programs the C in port/ belongs to, where it is not main
PORT_PROGRAMS = {"geometry": "submain", "movies": "submain", "title_pictures": "demo", "menu_pictures": "game", "card_questions": "main", "speech": "game",
                 "network_screens": "netwk"}
CHECKED = ["-fsanitize=address,undefined", "-fno-omit-frame-pointer"]


def listed(table):
    """The first column of one of port/'s lists."""
    return [row[0] for row in port_rows(table)]


def game_files():
    """(program, file) for all C that is compiled as the game's: the decompilation's list says which file is whose."""
    if GAME.leaves_out:
        gamecode.homes()
    files = [(program, file) for program, file, _ in gamecode.original_sources()]
    other = f"_f{3 - GAME.number}.c"               # our C is marked as the decompilation's is where only one game has it
    files += [(PORT_PROGRAMS.get(file.stem, program), file) for program, folder in
              (("demo", "menus"), ("game", "play"), ("main", "maths"), ("main", "library"), ("main", "drawing"), ("main", "text"), ("main", "online"))
              for file in sorted((ROOT / "port" / folder).glob("*.c")) if not file.name.endswith(other) and f"{folder}/{file.name}" not in GAME.without]
    return files


def our_sources(system):
    """Our side's C. Each graphics system's file is only for the systems that have it."""
    elsewhere = "drawing/vulkan*.c" if system.startswith("mac") else "drawing/metal.m"
    patterns = ("platform/*.c", "input/*.c", "drawing/*.[cm]", "sound/*.c", "pages/*.c", "network/*.c")
    files = [file for pattern in patterns for file in sorted(ROOT.glob(pattern)) if file not in ROOT.glob(elsewhere)
             and str(file.relative_to(ROOT)) not in GAME.without_natives]
    return files + [ROOT / "runtime/game_memory.c"]


def other_headers(system):
    """SDL's, and for Windows Khronos's."""
    vulkan = ["-idirafter", VULKAN_HEADERS] if system.startswith("windows") else []
    return [*vulkan, "-idirafter", SDL_HEADERS]


def compile_ours(system, source, folder, options):
    made = folder / f"{source.stem}.o"
    folders = ("platform", "input", "drawing", "sound", "pages", "network", "runtime", "port/drawing", "port/menus", "port/play")
    headers = [*(file for folder in folders for file in (ROOT / folder).glob("*.h")),
               OUT / "game_addresses.h", OUT / "shaders.h", __file__]
    if not newer(made, source, *headers):
        include = [f"-I{ROOT}/platform", f"-I{OUT}"]
        if source.suffix == ".m":
            options = [*options, *APPLE_CODE]
        if system.startswith("linux"):
            linux_vm.compile_c(system, source, made, [*OUR_CODE, *options], include,
                               {"sdl": [SDL_HEADERS / "SDL3"], "vulkan": [VULKAN_HEADERS / "vulkan", VULKAN_HEADERS / "vk_video"]})
        else:
            run([CLANG, *SYSTEMS[system], *OUR_CODE, *options, *include, *other_headers(system), *gamecode.windows_headers(system), "-c", source, "-o", made])
    return made


def native_names(objects):
    return sorted({name.lstrip("_")[2:] if name.startswith("_g_") else name[2:] for file in objects for name in defined_functions(file)
                   if name.startswith(("_g_", "g_"))})


def english_words():
    """The English lines and pictures as C."""
    return [english.write_c(OUT), english_pictures.write_c(OUT)]


def write_lists(natives, folder=OUT):
    """lists.c: the game's functions by address, ours among them, and the start-up steps."""
    functions = all_functions()
    known = {name: address for address, _, name in functions}
    known |= {name: int(gamecode.symbols_of("main")[name], 16) for name, *_ in port_rows("names.tsv") if name not in known}
    lines = ['#include "port.h"', "const GameName game_names[] = {"]
    lines += [f'    {{0x{address:08X}, "{program}", "{name}"}},' for address, program, name in functions]
    lines += ["};", "const uint32_t game_name_count = COUNT(game_names);"]
    ours = [name for name in natives if name in known]
    lines += [f"void g_{name}(void);" for name in ours]
    lines += ["const NativeFunction native_functions[] = {"]
    lines += [f'    {{"{name}", 0x{known[name]:08X}, (void *)g_{name}}},' for name in ours]
    lines += ["};", "const uint32_t native_function_count = COUNT(native_functions);", "const char *const step_functions[] = {"]
    lines += [f'    "{name}",' for name in listed("steps.txt")]
    lines += ["};", "const uint32_t step_count = COUNT(step_functions);"]
    other = gamecode.games.GAMES[3 - GAME.number]
    lines += [f'const char *const game_boot_file = "{GAME.boot_file}", *const other_boot_file = "{other.boot_file}", *const other_program = "{other.program}",',
              f'    *const game_drivers_file = "{GAME.drivers}", *const game_letters_file = "{GAME.letters}";']
    lines += [f"const int game_number = {GAME.number};"]
    lines += [f"const int game_scenarios[] = {{{', '.join(map(str, GAME.scenarios))}}};", "const uint32_t game_scenario_count = COUNT(game_scenarios);"]
    lines += ["const ProgramPlace program_places[] = {"]
    lines += [f'    {{"{name}", 0x{address:08X}}},' for name, (_, address) in GAME.files.items()]
    lines += ["};", "const uint32_t program_place_count = COUNT(program_places);", "const PicturePlace picture_places[] = {"]
    lines += [f'    {{"{file}", {number}, {here}}},' for file, number, here in port_rows("pictures.tsv")]
    lines += ["    {0}", "};", "const uint32_t picture_place_count = COUNT(picture_places) - 1;", ""]
    return write_if_changed(folder / "lists.c", "\n".join(lines))


def check_names(files, fronts):
    """Our own C in port/ may use a name that is File 1's address of something, D_006FFB70. For File 2 port/names.tsv must say what that is there."""
    if GAME.number == 1:
        return
    known, ours = gamecode.symbols_of("game"), [front for (_, file), front in zip(files, fronts) if file.is_relative_to(ROOT / "port")]
    asked = {name for front in ours for name in re.findall(r"\b(?:D|func|jtbl)_[0-9A-Fa-f]{6,8}$", run([gamecode.LLVM / "bin/llvm-nm", "-u", front]), re.M)}
    if unknown := sorted(asked - set(known) - set(gamecode.names_here().values())):
        sys.exit(f"port: names of File 1's in port/ that port/names.tsv does not have for {GAME.boot_file}: {', '.join(unknown)}")


def write_not_answered(files, fronts, natives):
    """port/not_answered.tsv: what the game's five offline programs call that is neither here nor answered. Calling one stops the program."""
    program_of = {name: program for _, program, name in reversed(all_functions())}
    here = {name for front in fronts for name in defined_functions(front)} | set(natives)
    answered = set(re.findall(r'^    \{"(\w+)", ', (ROOT / "platform/answers.c").read_text(), re.M))
    at_address = {address: name for address, _, name in reversed(all_functions())}
    callers = {}
    for (_, file), front in zip(files, fronts):
        for line in run([gamecode.LLVM / "bin/llvm-nm", "--undefined-only", front]).splitlines():
            name = line.split()[-1]
            number = re.fullmatch(r"func_([0-9A-Fa-f]{6,8})", name)
            if number and name not in program_of:       # the decompilation calls some by their address alone
                name = at_address.get(int(number[1], 16), name)
            if name in program_of and name not in here | answered:
                callers.setdefault(name, []).append(file.name)
    rows = [f"{program_of[name]}\t{name}\t{', '.join(sorted(set(callers[name])))}\n" for name in sorted(callers, key=lambda n: (program_of[n], n))]
    write_if_changed(ROOT / "port" / ("not_answered.tsv" if GAME.number == 1 else "not_answered_file2.tsv"), "# Written by tools/port.py: functions the linked C can call that have no code and no answer yet. Calling "
                     "one stops the\n# program with its name. Those of the online programs wait for them; those of main are "
                     "Sony's and CRI's.\n# program\tfunction\tcalled in\n" + "".join(rows))
    return len(rows)


def build(system, checked=False, watched=False):
    """The port for one system; checked: our side with clang's checks; watched: the game's side with the watch of docs/UNSET.md."""
    options = CHECKED if checked else []
    folder = OUT / (system + ("-checked" if checked else "-watched" if watched else ""))
    folder.mkdir(parents=True, exist_ok=True)
    places.write()
    shaders.write_header(OUT)
    watch = [ROOT / "runtime/unset_watch.c"] if watched else []
    objects = gamecode.in_parallel(lambda source: compile_ours(system, source, folder, options), our_sources(system) + watch)
    natives = native_names(objects)
    objects.append(compile_ours(system, write_lists(natives), folder, options))
    objects += [compile_ours(system, source, folder, options) for source in english_words()]

    gamecode.refuse_borrowed_names()
    gamecode.lowering_tool()
    files = game_files()
    fronts = gamecode.in_parallel(lambda item: front_end(item[1], watched=watched), files)
    owner, twice = {}, set()
    for (program, file), front in zip(files, fronts):
        for name in defined_functions(front):
            if name in natives or name in owner and {program, owner[name][0]} != set(GAME.same_place):
                sys.exit(f"port: {name} is in {file} and in {owner.get(name, ['platform/'])[-1]}")
            if name in owner:
                twice.add(name)
            owner[name] = program, file
    check_names(files, fronts)
    inside = write_if_changed(OUT / "inside.txt", "\n".join(sorted({*owner, *natives} - twice)) + "\n")
    all_programs = (*GAME.programs, *GAME.only_ours)
    own_names = {program: [part for name in sorted(twice) for part in ("--own-name", name)] if program in GAME.same_place else [] for program in all_programs}
    for program in all_programs:
        gamecode.names_list(program)
    objects_of = gamecode.object_lists(files, fronts)
    announce = [word for option, name in (("--announce", "steps.txt"), ("--given", "things.txt"))
                for word in (option, write_if_changed(OUT / name, "\n".join(listed(name)) + "\n"))] + (["--watch-unset"] if watched else [])
    objects += gamecode.in_parallel(
        lambda item: gamecode.lowered_object(system, item[0][0], item[1], (folder if watched else OUT / system) / "game", inside,
                                             [*gamecode.LOWERING, *announce, *own_names[item[0][0]], "--program", item[0][0]], objects_of[item[0][0]]), list(zip(files, fronts)))
    programs = FOR_BOTH / "port" / folder.name           # both games' programs stand side by side (platform/main.c)
    programs.mkdir(parents=True, exist_ok=True)
    command = link(system, objects, programs, GAME.program, options)
    left = write_not_answered(files, fronts, natives)
    print(f"{system}{', with checks' if checked else ', watched' if watched else ''}: {len(files)} of the game's files, {len(owner)} functions, and {len(natives)} of "
          f"ours; {left} it can call have no answer yet", flush=True)
    return command


def link(system, objects, folder, name, options=()):
    """Links a program and answers the command that starts it. The Windows one runs in Wine, in the Linux machine."""
    if system.startswith("linux"):
        return linux_vm.link(system, objects, folder / name)
    program = folder / name
    if system.startswith("windows"):
        about, words = folder / "windows.res.o", folder / "windows.rc"
        write_if_changed(words, f'1 24 "{(ROOT / "platform/windows.manifest").as_posix()}"\n')
        run(["x86_64-w64-mingw32-windres", words, about])
        # The stack is as large as a Mac's. A report's "the program + 1234" is read with x86_64-w64-mingw32-addr2line -f -e PROGRAM.exe 0x140001234.
        run(["x86_64-w64-mingw32-gcc", *objects, about, "-static", "-mwindows", "-Wl,--stack,8388608", "-lws2_32", "-liphlpapi", "-lsecur32", "-lcrypt32", "-o", program.with_suffix(".exe")])
        return linux_vm.in_wine(program.with_suffix(".exe"))
    run([CLANG, *SYSTEMS[system], *options, *objects, *FRAMEWORKS, "-o", program])
    return ["arch", "-x86_64", program] if system == "mac-x86_64" else [program]


# ---- Tests ----------------------------------------------------------------------------------------------------------------------

STEPS = 3100                 # of the game, 30 a second: past the title, the first demonstration movie and the title again
MESHES_WITHOUT_PROGRAM = 1   # E14.NBD, an enemy whose settings fit no program: it is not drawn
PLAYER = ROOT / "saves"             # what the launcher keeps: file1/saves, settings.txt and controls.txt of file1, mods
SCRIPT_STEPS = 20000         # at most; a run ends with its script
SCENARIO_STEPS = 100000
MINUTES_BY_CHANCE = 3        # of the game, with made-up presses; `long` plays more
passed, failed = 0, 0


def count(good, what):
    global passed, failed
    passed, failed = passed + good, failed + (not good)
    print(f"{'PASS' if good else 'FAIL'}: {what}", flush=True)


def test_ours(system, what, sources, title, arguments=()):
    """tests/WHAT_test.c with these files of our own side, without the game's code."""
    folder = OUT / f"{system}-{what}-test"
    folder.mkdir(parents=True, exist_ok=True)
    options = CHECKED if system.startswith("mac") else []
    sources = [*sources, ROOT / f"tests/{what}_test.c"]
    places.write()
    shaders.write_header(OUT)
    command = link(system, [compile_ours(system, s, folder, options) for s in sources], folder, f"{what}-test", options)
    result = subprocess.run([str(c) for c in [*command, *arguments]], capture_output=True, text=True, errors="replace")
    print(result.stdout, end="")
    count(result.returncode == 0, f"{system}: {title}")


def test_lobby(system):
    """tests/lobby_test.c twice, as host and guest, at a server of ours on this computer."""
    what, folder = "lobby", OUT / f"{system}-lobby-test"
    folder.mkdir(parents=True, exist_ok=True)
    sources = [*(s for s in sorted((ROOT / "network").glob("*.c")) if s.stem != "game_calls"), ROOT / "tests/lobby_test.c"]
    places.write()
    command = link(system, [compile_ours(system, s, folder, CHECKED) for s in sources], folder, f"{what}-test", CHECKED)
    for game in (1, 2):
        good, found = two_players.check_lobby(command, game)
        count(good, f"{system}: login and lobby of a server of File {game}, a foreign certificate and wrong passwords:\n{found}")


def test_full_speed(system):
    """tests/full_speed_test.c: a PC that keeps up is not taken for a slow one."""
    test_ours(system, "full_speed", [ROOT / "platform/full_speed.c"], "the count of a thread's work is finer than a picture")


def test_kept_login(system):
    """tests/kept_login_test.c: a login in the computer's own store for passwords."""
    test_ours(system, "kept_login", [ROOT / "platform/kept_login.c"], "a login is kept by the computer, and forgotten")


def drawing_files(*names):
    return [ROOT / f"drawing/{name}.c" for name in names]


def test_sound_device(system):
    """tests/sound_device_test.c, with SDL's stand-in for a device: nothing is heard."""
    needed = [*sorted((ROOT / "sound").glob("*.c")), ROOT / "platform/sdl.c", ROOT / "platform/library.c", ROOT / "platform/sound_devices.c", ROOT / "platform/sound_settings.c"]
    # It runs in real time: on a Mac that is busy with other things the device can find too little.
    test_ours(system, "sound_device", needed, f"the way to the sound device, with a load of {os.getloadavg()[0]:.0f} on {os.cpu_count()} processors")


ENGLISH_PARTS = [f"drawing/{name}.c" for name in ("decode", "disc_pictures", "english_pictures", "lettering", "picture_settings", "prompt_letters", "prompt_signs")] + \
                [f"platform/{name}.c" for name in ("card_folder", "disc", "disc_names", "english", "japanese", "line_key", "prompt", "settings")] + ["runtime/game_memory.c"]


def test_english_tables():
    """The tables and pictures of english/ by themselves and beside the player's disc."""
    faults = english.check_tables() + english_pictures.faults()
    count(not faults, "the English tables: the disc has every letter, every line fits, no word of the console" + "".join(f"\n  {f}" for f in faults[:20]))
    faults, total, done, left = english.check_against_disc()
    faults += english_pictures.check_against_disc()
    count(not faults, f"the English beside the disc: {done} of {total} lines have it with all their codes, {left} need none" +
          "".join(f"\n  {f}" for f in faults[:20]))


def test_english_words(system):
    """The tables, and tests/english_signs_test.c."""
    test_english_tables()
    test_ours(system, "english_signs", [*(ROOT / part for part in ENGLISH_PARTS), *sorted((ROOT / "input").glob("*.c")), *english_words()],
              "every English sign fits its place, with every key", [(DISC / "disc.iso").resolve()])


def states(result):
    return re.findall(r"\bstate (\S+ (?:game|character|enemy|item)\b.*)", result.stdout)


def test_english_scripts(system, command):
    """The same scripts in English: they come to their end, nothing Japanese is drawn, and the game's state is the same as in Japanese."""
    for script in pictures.scripts():
        result, files = play(command, system, script, "--no-window")
        missing = sorted(set(re.findall(r"no English .*", result.stdout)))
        count(bool(files) and not missing, f"{system}: {script.stem} in English: " + ("it did not come to its end" if not files else
              f"{len(files)} pictures, nothing without English" if not missing else "\n  ".join(["", *missing[:20]])))
        if states(result):
            in_japanese, _ = play(command, system, script, "--no-window", "--language", "japanese")
            count(states(in_japanese) == states(result), f"{system}: {script.stem}: {len(states(result))} lines of the game's state are the same in "
                                                         "English and in Japanese")


FRAMES_SINCE_START = "set 23BBA4"        # what a script with a leech man lines up (tests/scenario/README.md)


def with_start_as_on_disc(script, folder):
    """Outside --original the start is a few program frames shorter. Here the count of them gets the disc's number, or the leech man would be heard at
    other steps and the script's way through the scenario would not fit."""
    changed = folder / script.name
    changed.write_text(script.read_text().replace("state first-step\n", f"state first-step\n{FRAMES_SINCE_START}&FFFF=431\n", 1))
    return changed


def test_english_scenarios(command):
    """The played scenarios in English: nothing Japanese is drawn, and the game's state is the same as in Japanese, so it knows nothing of the
    lines that stay longer (port/text/lingering.c)."""
    for script in played.scripts():
        results = {}
        for language in ("english", "japanese"):
            folder = BUILD / "scenario" / language / script.stem
            shutil.rmtree(folder / "card", ignore_errors=True)          # a save from last time would bring other questions
            folder.mkdir(parents=True, exist_ok=True)
            to_play = with_start_as_on_disc(script, folder) if FRAMES_SINCE_START in script.read_text() else script
            results[language] = start(command, SCENARIO_STEPS, "--no-window", *ORIGINAL_LOOK, "--language", language, "--script", to_play,
                                      "--pictures", folder, "--card", folder / "card")
        missing = sorted(set(re.findall(r"no English .*", results["english"].stdout)))
        count(not missing, f"mac-arm64: scenario {script.stem} in English: " + ("\n  ".join(missing[:20]) or "nothing without English"))
        lines = states(results["english"])
        ended = all(result.returncode == 0 for result in results.values())
        count(ended and bool(lines) and lines == states(results["japanese"]),
              f"mac-arm64: scenario {script.stem}: {len(lines)} lines of the game's state are the same in English and in Japanese" +
              ("" if ended else ", but it did not come to its end" + "".join(f"\n  {language} ended with {result.returncode}: {result.stderr[-300:]}"
                                                                             for language, result in results.items() if result.returncode)))


KEYS, CONTROLS = ROOT / "docs/KEYS.md", ROOT / "docs/CONTROLS.md"
LINES_OF_FILE = "## Every line of the file\n\n"          # what follows it in CONTROLS.md is written by the program


def keys_table():
    """tests/keys_table.c: which key does what on each screen, as text, and what is wrong with it."""
    folder = OUT / "keys-table"
    folder.mkdir(parents=True, exist_ok=True)
    sources = [*sorted((ROOT / "input").glob("*.c")), ROOT / "tests/keys_table.c"]
    command = link("mac-arm64", [compile_ours("mac-arm64", s, folder, CHECKED) for s in sources], folder, "keys-table", CHECKED)
    result = subprocess.run([str(c) for c in command], capture_output=True, text=True)
    lines = subprocess.run([str(c) for c in command] + ["controls"], capture_output=True, text=True, check=True)
    return result.stdout, result.stderr, CONTROLS.read_text().split(LINES_OF_FILE)[0] + LINES_OF_FILE + lines.stdout


def test_keys():
    text, wrong, controls = keys_table()
    count(CONTROLS.read_text() == controls, "docs/CONTROLS.md has every line that controls.txt can have")
    count(not wrong, "no key does two things on one screen, and everything has a key and a button" + (f"\n{wrong}" if wrong else ""))
    count(KEYS.exists() and KEYS.read_text() == text, "docs/KEYS.md shows the keys as they are")


def movie_program(system, checked=False):
    """tests/movies_test.c with our decoder."""
    folder, options = OUT / f"{system}-movies-test{'-checked' if checked else ''}", CHECKED if checked else []
    folder.mkdir(parents=True, exist_ok=True)
    sources = [*sorted((ROOT / "platform").glob("mpeg_*.c")), ROOT / "platform/movie_file.c", ROOT / "tests/movies_test.c"]
    return link(system, [compile_ours(system, s, folder, options) for s in sources], folder, "movies-test", options)


def test_movies(system):
    """tools/movies.py: our movie decoder on movies of the player's disc, on damaged ones, and against the original's."""
    program = movie_program(system)
    good, text, speed = movies.decode(program, movies.write_list("short", movies.on_disc(movies.SHORT)))
    count(good, f"{system}: {text}")
    if system == "mac-arm64":
        rows, _, text, _ = movies.measured(program, [film for film in movies.find() if film.name in movies.MEASURED])
        faults = movies.faults_of_table() + [f"{row} is not in tests/films.tsv" for row in rows if row not in movies.table()]
        count(len(rows) == len(movies.MEASURED) and not faults, f"{system}: which films have black of their own, {len(rows)} measured again" + "".join(f"\n  {f}" for f in faults))
        count(speed >= movies.LEAST_SPEED, f"{system}: movies at {speed / 30:.0f} times their speed or more")
        good, text, _ = movies.decode(movie_program(system, checked=True), "--damaged", movies.damaged_copies())
        count(good, f"{system}: {movies.DAMAGED} damaged movies, with address and undefined-behaviour checks{'' if good else ': ' + text}")
        for good, text in movies.against_original(program):
            count(good, f"{system}: {text}")


def sound_program(system, checked=False):
    """tests/sounds_test.c with our decoders."""
    folder, options = OUT / f"{system}-sounds-test{'-checked' if checked else ''}", CHECKED if checked else []
    folder.mkdir(parents=True, exist_ok=True)
    sources = [*sorted((ROOT / "sound").glob("*.c")), ROOT / "tests/sounds_test.c"]
    return link(system, [compile_ours(system, s, folder, options) for s in sources], folder, "sounds-test", options)


def test_sounds(system):
    """tools/sounds.py: our sound decoders on every sound of the player's disc, on damaged ones, and beside ffmpeg."""
    found = sounds.find()
    good, text = sounds.run_test(sound_program(system), sounds.write_list("all", found))
    count(good, f"{system}: {text}")
    if system == "mac-arm64":
        damaged = sounds.write_list("damaged", sounds.named(found, sounds.DAMAGED))
        good, text = sounds.run_test(sound_program(system, checked=True), "--damaged", sounds.ROUNDS, damaged)
        count(good, f"{system}: {sounds.ROUNDS} damaged copies of {len(sounds.DAMAGED)} sounds, with address and undefined-behaviour checks"
                    f"{'' if good else ': ' + text}")
        for good, text in sounds.against_ffmpeg(sound_program(system), found):
            count(good, f"{system}: {text}")


def test_movie_pace(command):
    """In the game itself: one picture a step, past the place where the title's second movie follows its first (picture 345)."""
    pictures, place = (1, 345, 700), movies.RECORD + 0x20
    asked = [part for n in pictures for part in ("--save-memory", f"{place:X}={n:X}", OUT / "movie-pace.bin")]
    result = start(command, 1400, "--no-window", *asked)
    steps = [int(n) for n in re.findall(r"\[ *(\d+)\] the game's memory is in", result.stdout)]
    count([n - steps[0] for n in steps] == [n - pictures[0] for n in pictures],
          f"mac-arm64: the title's movies show pictures {pictures} at game steps {steps}")


def test_original_code(system, what, title, *extra):
    """tools/trial.py: the same functions in the original's code, input by input."""
    result = subprocess.run([sys.executable, "-I", ROOT / "tools/trial.py", "--game", str(GAME.number), "test", system, "--set", what, *extra], capture_output=True, text=True)
    totals = [line for line in result.stdout.splitlines() if line.startswith(("functions:", "inputs:"))][:2]
    print("".join(f"  {line}\n" for line in totals), end="")
    count(result.returncode == 0, f"{system}: {title}")


AS_ON_DISC = ("--original",)       # what is compared with the original
# What a comparison with the original asks for: the game itself starts with the look Clean. The program refuses a script that names no look.
ORIGINAL_LOOK = ("--setting", "look", "original")


def start(command, steps, *extra):
    """Runs the port with the player's disc and the same clock every time, as fast as it goes."""
    return subprocess.run([str(c) for c in [*command, "--disc", (DISC / "disc.iso").resolve(), "--fast", "--fixed-clock", "--steps", steps,
                                            *extra]], capture_output=True, text=True, errors="replace")


def test_walls(system, command):
    """tests/memory/walls.txt, then tools/trial.py: steps along a wall's corner in the memory of play, beside the original's code."""
    folder = BUILD / "walls"
    folder.mkdir(exist_ok=True)
    memory = folder / "walls.bin"
    memory.unlink(missing_ok=True)
    start(command, SCENARIO_STEPS, "--no-window", *AS_ON_DISC, "--card", folder / "card", "--script", ROOT / "tests/memory/walls.txt", "--pictures", folder)
    test_original_code(system, "trial", "steps round a wall's corner against the original", "--inputs", "5000", "--play", memory)
    memory.unlink(missing_ok=True)


def test_start(system, command, title, extra=()):
    """The start-up order, from the console's start to the title and round again."""
    result = start(command, STEPS, "--no-window", *AS_ON_DISC, *extra)
    ended = re.search(r"ended after (\d+) game steps and (\d+) screen refreshes", result.stdout)
    # The game asks for two refreshes a step; loading before the first step and at the title takes some more.
    speed = ended and int(ended[1]) == STEPS and 0 <= int(ended[2]) - 2 * STEPS <= 60
    good = result.returncode == 0 and bool(speed) and "NOT REACHED" not in result.stdout
    count(good, f"{system}: {title}: {ended[0] if ended else 'did not end by itself'}")
    if not good:
        print((result.stdout[-1500:] + result.stderr[-3000:]))


def test_against_original(command):
    import original
    files = original.memory_files(OUT / "memory", original.MOMENTS)
    (OUT / "memory").mkdir(exist_ok=True)
    asked = [part for name, condition in original.MOMENTS.items() for part in ("--save-memory", condition, files[name])]
    for file in files.values():
        file.unlink(missing_ok=True)
    test_start("mac-arm64", command, "start-up with its memory saved", asked)
    global passed, failed
    good, bad = original.compare(files, original.original_memory())
    passed, failed = passed + good, failed + bad


def test_graphics_programs():
    """Every model on the disc asks for a program that is in port/graphics_programs.tsv, and every one listed is asked for."""
    found = graphics_programs.used(graphics_programs.scan())
    without = sum(found.pop(graphics_programs.NONE, {}).values())
    asked = {program: graphics_programs.users(kinds) for program, kinds in found.items()}
    wanted = graphics_programs.listed()
    count(asked == wanted and without == MESHES_WITHOUT_PROGRAM,
          f"the disc's models ask for the {len(wanted)} graphics programs listed; {without} mesh has none")


def test_meshes():
    """tools/meshes.py: our versions of the graphics programs against the original's, with a part of the disc's meshes."""
    import meshes
    for part, good, text in meshes.compare(meshes.SHORT_PARTS):
        count(good, f"mac-arm64: graphics programs with part {part + 1} of {meshes.PARTS} of the disc's meshes{'' if good else chr(10) + text}")


def test_sounds_played(system, command):
    """tools/sounds_played.py: what the game asks of its sounds and what is heard, beside the original."""
    for run in sounds_played.RUNS:
        log, sound = sounds_played.port_files(system, run)
        result = start(command, run.steps, "--no-window", *AS_ON_DISC, "--sound-log", log, "--sound-file", sound)
        if result.returncode and "ended after" not in result.stdout:
            count(False, f"{system}: the run {run.name} did not end\n{result.stdout[-1500:]}{result.stderr[-3000:]}")
            continue
        for good, text in sounds_played.compare(run, log, sound):
            count(good, f"{system}: {text}")


def play(command, system, script, *extra):
    """Has a script play the port. Answers the run, and {name: file} of its pictures, or None when something went wrong."""
    folder, files = pictures.port_files(system, script)
    result = start(command, SCRIPT_STEPS, *ORIGINAL_LOOK, "--script", script, "--pictures", folder, "--card", folder / "card",
                   "--sound-log", folder / "sound.log", "--sound-file", folder / "sound.wav", *extra)
    ended = "script: finished" in result.stdout and all(file.exists() for file in files.values())
    return result, files if ended else None


EVENT_STEPS = 60000          # at most, for a list of events


def play_events(command, file, folder, *extra, card=None, look=ORIGINAL_LOOK):
    """Plays a list of events. Answers the program's exit status, what it said that a tester needs, and the pictures as PNG."""
    folder.mkdir(parents=True, exist_ok=True)
    for old in [*folder.glob("*.ppm"), *folder.glob("*.png")]:
        old.unlink()
    if not card:                                                    # each list is a player's first day
        card = folder / "saves/card1"
        shutil.rmtree(folder / "saves", ignore_errors=True)
    result = start(command, EVENT_STEPS, *look, "--events", file, "--pictures", folder, "--card", card, *extra)
    made = sorted(folder.glob("*.ppm"), key=lambda path: path.stat().st_mtime_ns)
    for picture in made:
        pictures.write_png(picture.with_suffix(".png"), *pictures.read_ppm(picture))
        picture.unlink()
    lines = [line for line in result.stdout.splitlines() if line.startswith("step ") or " controls " in line]
    if result.returncode:
        lines += (result.stdout.splitlines()[-1:] + result.stderr.splitlines())[-8:]
    return result.returncode, "\n".join(lines), [picture.with_suffix(".png") for picture in made]


def in_order(parts, text):
    """The first of the parts that does not come in the text behind those before it, or None."""
    at = 0
    for part in parts:
        at = text.find(part, at) + len(part)
        if at < len(part):
            return part
    return None


def test_calls():
    """tools/calls.py: no call of the game's C leaves out an argument that matters, or takes an answer that nobody gives."""
    fronts = [front_end(file) for _, file in game_files()]
    found = calls.left_out(fronts)
    count(not found, "every call in the game's C gives what the function takes" + "".join(f"\n  {line}" for line in found))
    found = calls.lost_answers(fronts)
    count(not found, "no call in the game's C takes an answer that the function does not give" + "".join(f"\n  {line}" for line in found))


def test_unset(scripts):
    """tools/unset.py: nothing in the game's C is read before it is set, but where it is known to do no harm."""
    count(*unset.find(build("mac-arm64", watched=True), scripts, SCENARIO_STEPS))


def test_scenario(command, only="", patient=True):
    """tools/played.py: the first scenario, played by the port and the original with the same presses. Without patience the long scripts are
    compared only when the original's answers are there already."""
    global passed, failed
    for script in played.scripts():
        if only not in script.stem:
            continue
        folder = played.FOLDER / "mac-arm64" / script.stem
        folder.mkdir(parents=True, exist_ok=True)
        pictures.empty(folder)
        card = folder / "card"
        result = start(command, SCENARIO_STEPS, "--no-window", "--original", "--script", script, "--pictures", folder, "--card", card)
        if "script: finished" not in result.stdout:
            moments = re.findall(r"state (\S+) game", result.stdout)
            count(False, f"mac-arm64: scenario {script.stem} stopped after '{moments[-1] if moments else 'nothing'}'\n{result.stderr[-2000:]}")
            continue
        undecided = sorted(set(re.findall(r"no width decided for (.*)", result.stdout + result.stderr)))
        count(not undecided, f"scenario {script.stem}: for every view it shows, somebody has decided how wide it may be" + "".join(f"\n  not {view}" for view in undecided))
        if not patient and script.stem in played.LONG and not played.has_answers(script, played.movie_lengths(result.stdout)):
            count(True, f"scenario {script.stem} came to its end; NOT COMPARED with the original: tools/port.py scenario {script.stem} does that")
            continue
        count(*played.compare(script, result.stdout))
        if names := pictures.names(script):
            original_folder = played.ANSWERS / script.stem
            good, bad = pictures.compare({name: folder / f"{name}.ppm" for name in names}, {name: original_folder / f"{name}-buffer.png" for name in names},
                                           "the original")
            passed, failed = passed + good, failed + bad
        if card.exists():
            count(*played.compare_cards(script, card))


def test_system_names():
    """A name that is no system is refused at once, before anything is built."""
    result = subprocess.run([sys.executable, "-I", ROOT / "tools/port.py", "test", "mac-arm64", "--help"], capture_output=True, text=True, timeout=60)
    count(result.returncode == 1 and not result.stdout and "There is no system --help. There are: mac-arm64" in result.stderr,
          "a system that does not exist is refused with the list of those that do")


def test_wide_cameras():
    """Every row of wide_cameras.h for a scenario of this game is for a camera that is on its disc, and no camera has two."""
    import rooms
    rows = re.findall(r"^    \{(\d+), (\d+), (\d+), (\d+), ", (ROOT / "port" / "drawing" / "wide_cameras.h").read_text(), re.MULTILINE)
    rows = [row for row in (tuple(map(int, row)) for row in rows) if row[0] in rooms.SCENARIOS]
    there = {(scenario, room.room, room.variant, n) for scenario in rooms.SCENARIOS for room in rooms.rooms(scenario) for n in range(len(room.cameras))}
    at_doors = {row for row in rows if row[3] == 255}                # a door view has no camera of the room
    cameras = set(rows) - at_doors
    count(cameras and len(rows) == len(set(rows)) and cameras <= there and {row[:3] for row in at_doors} <= {row[:3] for row in there},
          f"wide cameras: {len(cameras)} decided of {len(there)}, and {len(at_doors)} at doors")


def test_opened_parts(system, command):
    """What a wide picture shows more of a room leaves no trace in the game: with every part of the rooms drawn, all of its memory is as it is without."""
    import rooms
    wanted = {3: 0, 6: 5, 10: 1, 11: 11}                                        # cameras with a wall, a barrel or a door in front of them, by their rooms
    script = OUT / "opened-parts.txt"
    script.write_text(rooms.start(1) + "".join(
        rooms.enter_with(room, wanted[room.room], rooms.name_of(room)) + f"steps 60\nmemory {rooms.name_of(room)}\n"
        for room in rooms.rooms(1) if room.cameras and room.room in wanted and room.variant == 0) + "steps 3\n")
    made = []
    for more in ((), ("--every-part", "--setting", "shape", "16:9")):
        folder = OUT / "opened-parts" / ("every-part" if more else "listed")
        shutil.rmtree(folder, ignore_errors=True)
        folder.mkdir(parents=True)
        result = start(command, 20000, "--no-window", *ORIGINAL_LOOK, *more, "--script", script, "--pictures", folder, "--card", folder / "card")
        if "script: finished" not in result.stdout:
            count(False, f"{system}: the rooms with every part did not come to their end\n" + (result.stdout + result.stderr)[-1500:])
            return
        made.append({kind: {file.name: file.read_bytes() for file in sorted(folder.glob(f"*.{kind}"))} for kind in ("bin", "ppm")})
    listed, opened = made
    other = sum(a != b for name in listed["bin"] for a, b in zip(memoryview(listed["bin"][name]).cast("I"), memoryview(opened["bin"][name]).cast("I")))
    hidden = [sum(a != b for a, b in zip(listed["ppm"][name], opened["ppm"][name])) / len(listed["ppm"][name]) for name in listed["ppm"]]
    count(other == 0 and len(hidden) == len(wanted) == len(listed["bin"]) and min(hidden) > 0.1,
          f"{system}: {len(wanted)} rooms with every part drawn: {100 * min(hidden):.0f} to {100 * max(hidden):.0f}% of the pictures differ, and {other} words of "
          "the game's memory")


def test_smooth(command, patient=True):
    """At 60 and 120 pictures a second the game's state is what it is at 30, and pictures between two steps begin and end where they should
    (docs/SMOOTH.md). Without patience the long scripts are left out: each is played three times."""
    for script in played.scripts():
        if not patient and script.stem in played.LONG:
            continue
        states = {}
        for rate in ("30", "60", "120"):
            folder = OUT / "smooth" / f"{script.stem}-{rate}"
            shutil.rmtree(folder, ignore_errors=True)
            folder.mkdir(parents=True)
            result = start(command, SCENARIO_STEPS, "--no-window", "--setting", "look", "clean", "--setting", "frame_rate", rate, "--script", script,
                           "--pictures", folder, "--card", folder / "card", *(["--check-between"] if rate == "60" else []))
            states[rate] = played.states(result.stdout) if "script: finished" in result.stdout else []
            if rate == "60":
                count(result.returncode == 0, f"mac-arm64: {script.stem}: pictures between begin and end where they should"
                      + ("" if result.returncode == 0 else "\n" + result.stdout[result.stdout.rfind("pictures between:"):][:3000] + result.stderr[-1500:]))
        for rate in ("60", "120"):
            count(bool(states["30"]) and states[rate] == states["30"],
                  f"mac-arm64: {script.stem}: the game's state at {rate} pictures a second is that at 30, {len(states[rate])} lines")


def light_of_patches(file, across=64, down=56):
    """How bright each of so many patches of a picture is, whatever its size."""
    width, height, dots = pictures.read_ppm(file)
    sums, counts = [0] * (across * down), [0] * (across * down)
    for y in range(height):
        row, line = y * down // height * across, dots[3 * y * width:3 * (y + 1) * width]
        for x in range(width):
            patch = row + x * across // width
            sums[patch] += line[3 * x] + line[3 * x + 1] + line[3 * x + 2]
            counts[patch] += 3
    return [light / dots for light, dots in zip(sums, counts)]


def test_wires(system, command):
    """The wires in front of the neon sign on the roof, and the fence behind them, are as strong in Clean as in the original look. With smaller copies of their
    textures they were nearly gone, and these patches 7 to 9 apart."""
    import rooms
    roof = next(room for room in rooms.rooms(1) if (room.room, room.variant) == (14, 0))
    first, last = roof.cameras[2].corners[0], roof.cameras[2].corners[2]        # a camera that goes along with the character
    script = OUT / "wires.txt"
    script.write_text(rooms.start(1) + rooms.go_in(roof) + "".join(
        rooms.hold(roof, 2, 20, tuple(a + (b - a) * way for a, b in zip(first, last))) + f"picture {name}\n" for name, way in (("near", 0.45), ("far", 0.75))))
    light = {}
    for look, options in (("original", ORIGINAL_LOOK), ("msaa4", ("--setting", "look", "clean")), ("off", ("--setting", "look", "clean", "--setting", "edges", "off"))):
        folder = OUT / "wires" / look
        shutil.rmtree(folder, ignore_errors=True)
        folder.mkdir(parents=True)
        result = start(command, 5000, "--no-window", *options, "--size", "1024x768", "--script", script, "--pictures", folder, "--card", folder / "card")
        if "script: finished" not in result.stdout:
            count(False, f"{system}: the roof in the look {look} did not come to its end\n" + (result.stdout + result.stderr)[-1500:])
            return
        light[look] = {name: light_of_patches(folder / f"{name}.ppm") for name in ("near", "far")}
    for look in ("msaa4", "off"):
        apart = {name: statistics.mean(sorted(abs(a - b) for a, b in zip(light[look][name], light["original"][name]))[-60:]) for name in light[look]}
        count(max(apart.values()) < 3, f"{system}: wires and fences on the roof, edges {look}: the 60 patches that differ most from the original look are "
              + " and ".join(f"{value:.1f}" for value in apart.values()) + " of 255 apart")


def flat_picture(red, green, blue):
    """A file as in a texture pack: 256 by 256 dots of one colour, packed as DXT5, with every smaller copy."""
    colour = struct.pack("<H", red >> 3 << 11 | green >> 2 << 5 | blue >> 3)
    head = b"DDS " + struct.pack("<18I", 124, 0, 256, 256, 0, 0, 9, *[0] * 11) + struct.pack("<2I", 32, 4) + b"DXT5"
    blocks = sum(max(1, (256 >> n) // 4) ** 2 for n in range(9))
    return head.ljust(128, b"\0") + (b"\xFF\xFF" + bytes(6) + colour * 2 + bytes(4)) * blocks


def test_mods(system, command):
    """A mod's picture stands in the wine cellar where a shelf's bottles are, and in original mode it does not."""
    import rooms
    BOTTLES = "14e0858f425605ef-bfc26b4aae0ca9c-00005dd3"           # r001_611.sld, by the name that drawing/texture_name.c gives it
    CAMERA = 4
    folder = OUT / "mods"
    shutil.rmtree(folder, ignore_errors=True)
    folder.mkdir(parents=True)
    for name in ("disc", "mod", "original"):
        (folder / name).mkdir()
    (folder / "red.dds").write_bytes(flat_picture(248, 0, 0))
    (folder / "mods.txt").write_text(f"texture\t{BOTTLES}\t{folder / 'red.dds'}\n")
    cellar = next(room for room in rooms.rooms(1) if rooms.name_of(room) == "r1100")
    script = folder / "script.txt"
    script.write_text(rooms.start(1) + rooms.enter_with(cellar, CAMERA, "cellar"))
    red = {}
    for name, options in (("disc", ()), ("mod", ("--mods", folder / "mods.txt")), ("original", ("--original", "--mods", folder / "mods.txt"))):
        look = () if name == "original" else ("--setting", "look", "clean")
        result = start(command, 5000, "--no-window", *look, *options, "--script", script, "--pictures", folder / name, "--card", folder / "card")
        if "script: finished" not in result.stdout:
            count(False, f"{system}: the cellar for mods ({name}) did not come to its end\n" + (result.stdout + result.stderr)[-1500:])
            return
        width, height, dots = pictures.read_ppm(folder / name / "cellar.ppm")
        red[name] = sum(r > 20 and r > 4 * g and r > 4 * b for r, g, b in zip(dots[::3], dots[1::3], dots[2::3]))
    count(red["mod"] > 1000 and max(red["disc"], red["original"]) < red["mod"] / 20,
          f"{system}: a mod's picture: {red['mod']} dots of its colour, {red['disc']} without the mod, {red['original']} in original mode")


def without_shadow(character, is_short):
    """A character's file as most mods have it: without the section for the shadow, and with a list too short to name one."""
    sections = [struct.unpack_from("<4s3I", character, 16 * i) for i in range(3)]
    head, body = b"", b""
    first = 0x40 if is_short else 0x80
    for mark, start, size, number in sections:
        head += struct.pack("<4s3I", mark, first + len(body), size, number)
        body += character[start:start + size].ljust(-(-size // 64) * 64, b"\0")
    return head.ljust(first, b"\0") + body


def test_mod_characters(system, command):
    """Kevin's own file without its shadow, given back as a mod: the game lends the disc's shadow, and the picture is the disc's."""
    import rooms
    import disc_image
    folder = OUT / "mod-characters"
    shutil.rmtree(folder, ignore_errors=True)
    with open(DISC / "disc.iso", "rb") as image:
        kevin = {name: disc_image.read(image, file) for file in disc_image.files(image) if (name := file.name.rsplit("/", 1)[-1].upper()) in ("P00_00.NBD", "P00_01.NBD")}
    store = next(room for room in rooms.rooms(1) if rooms.name_of(room) == "r1200")
    folder.mkdir(parents=True)
    script = folder / "script.txt"
    script.write_text(rooms.start(1) + rooms.enter_with(store, 0, "store"))
    seen = {}
    for name, is_short in (("disc", None), ("without a shadow", False), ("with a short list", True)):
        (folder / name).mkdir()
        options = []
        if is_short is not None:
            for file, character in kevin.items():
                (folder / name / file).write_bytes(without_shadow(character, is_short))
            (folder / name / "mods.txt").write_text("".join(f"character\t{file}\t{folder / name / file}\n" for file in kevin))
            options = ["--mods", folder / name / "mods.txt"]
        result = start(command, 5000, "--no-window", "--setting", "look", "clean", *options, "--script", script, "--pictures", folder / name, "--card", folder / "card")
        if "script: finished" not in result.stdout:
            count(False, f"{system}: Kevin as a mod ({name}) did not come to the end\n" + (result.stdout + result.stderr)[-1500:])
            return
        seen[name] = pictures.read_ppm(folder / name / "store.ppm")[2]
    # The card itself draws a few dots 1 or 2 of 255 lighter or darker from run to run, the disc's too
    differing = {name: sum(abs(a - b) > 2 for a, b in zip(seen[name], seen["disc"])) for name in seen if name != "disc"}
    count(not any(differing.values()), f"{system}: a character of a mod has the disc's shadow: " + ", ".join(f"{name}: {number} colours differ" for name, number in differing.items()))


def test_events(command):
    older_save = test_first_day(command)
    test_event_lists(command, ROOT / "tests/events", older_save)
    test_screen_adjust(BUILD / "events/tests/screen-adjust")
    test_wide_menus(BUILD / "events/tests/wide-menus")
    test_wide_play(BUILD / "events/tests/wide-play")
    test_list_of_keys(BUILD / "events/tests/controls-page")
    test_our_options(command)
    test_display_sizes(command)
    test_original_mode(command)
    test_words(command)
    test_save_questions(command, older_save)


def test_event_lists(command, folder, older_save=None):
    """tests/events/README.md says what a list can ask for."""
    for file in sorted(folder.glob("*.txt")):
        made = BUILD / "events/tests" / file.stem
        remarks = [line[2:] for line in file.read_text().splitlines() if line.startswith("# ")]
        options = [word for line in remarks if line.startswith("with ") for word in line.split()[1:]]
        for i, word in enumerate(options):
            if word.endswith(".controls"):                          # the program may write into it
                made.mkdir(parents=True, exist_ok=True)
                options[i] = shutil.copy(folder / word, made / "controls.txt")
        card = None
        if "needs an older save" in remarks:
            card = made / "saves/card1"
            shutil.rmtree(card, ignore_errors=True)
            shutil.copytree(older_save, card)
        status, text, _ = play_events(command, file, made, *options, card=card)
        missing = in_order([line[6:] for line in remarks if line.startswith("says: ")], text)
        japanese = re.findall(r"no English for line .*", text)              # drawn while the game is in English
        fault = text[-1200:] if status else f"it does not say: {missing}" if missing else "\n".join(japanese[:5])
        count(not fault, f"mac-arm64: events, {file.stem}" + ("\n" + fault if fault else ""))


def patches(file, size=12):
    """Of a picture in 16:9 in a window of 4:3: how bright each patch is, by its row and column, and which columns lie beside the game's own part or
    at its edge, where the menus' black frame has its sides in 4:3."""
    width, height, dots = pictures.read_png(file)
    down = width * 9 // 16
    top, frame, beside = (height - down) // 2, down * 16 // 448 + 2, (width - down * 4 // 3) // 2
    light = {}
    for y in range(top + 2, top + down - 2 - size, size):
        for x in range(2, width - 2 - size, size):
            light[y, x] = sum(sum(dots[3 * (row * width + x):3 * (row * width + x + size)]) for row in range(y, y + size)) / (3 * size * size)
    return light, {x for _, x in light if x < beside + frame or x + size > width - beside - frame}


def test_wide_menus(made):
    """What the menus lay over the room reaches both sides: there it changes the light as much as in the middle. The room goes on behind a menu, so only
    patches count that are the same before and after, and of each column of them the middle one, because somebody may walk by."""
    before, beside = patches(made / "before.png")
    after, _ = patches(made / "after.png")
    still = [at for at in before if before[at] > 12 and abs(before[at] - after[at]) < 1]
    for menu in ("inventory", "map", "pause"):
        light, _ = patches(made / f"{menu}.png")
        changed = {x: statistics.median(light[y, x] / before[y, x] for y, x in column) for x, column in
                   itertools.groupby(sorted(still, key=lambda at: at[1]), key=lambda at: at[1])}
        usual = statistics.median(part for x, part in changed.items() if x not in beside)
        wrong = {x: round(changed.get(x, 0), 2) for x in sorted(beside) if not abs(changed.get(x, 0) - usual) < 0.25 * usual}
        count(not wrong, f"mac-arm64: {menu} in 16:9: beside the middle the room is tinted as in it, {usual:.2f} times as light" + (f"; not at {wrong}" if wrong else ""))


def test_wide_play(made):
    """As a player gets it, without a word of help from the test: no black beside the game's own part."""
    for name in ("bar", "walked"):
        width, height, dots = pictures.read_png(made / f"{name}.png")
        beside = (width - height * 4 // 3) // 2
        black = [x for x in (*range(beside), *range(width - beside, width)) if not any(max(dots[3 * (y * width + x):3 * (y * width + x) + 3]) > 8 for y in range(0, height, 4))]
        count(beside > 0 and len(black) < beside // 10, f"mac-arm64: {name}, played from the menus in {width}x{height}: {len(black)} of {2 * beside} columns beside 4:3 are black")


def ready_program():
    """The program for this Mac, for the commands that open it. A build goes over every file for a minute even when nothing has changed, so it is left out
    when nothing that goes into it is newer than the start of the last one that succeeded. Tests always build."""
    sources = ("drawing", "english", "input", "pages", "platform", "port", "runtime", "sound", "third_party", "tools")
    program, stamp = FOR_BOTH / "port/mac-arm64" / GAME.program, OUT / "mac-arm64/outbreak.began"
    newest = max(path.stat().st_mtime for name in sources for path in ((ROOT / name), *(ROOT / name).rglob("*")))       # folders too: a file may have gone
    if program.exists() and stamp.exists() and stamp.stat().st_mtime > newest:
        return [program]
    began = time.time()
    command = build("mac-arm64")
    stamp.touch()
    os.utime(stamp, (began, began))
    return command


def players_files():
    """The player's folder for this game, the same for `run` and `launcher`. Saves from before there was a launcher are copied into it once."""
    folder, older = PLAYER / f"file{GAME.number}", PLAYER / "card1"
    if GAME.number == 1 and older.is_dir() and not folder.exists():
        shutil.copytree(older, folder / "saves")
        for name in ("controls.txt", "settings.txt"):
            if (PLAYER / name).exists():
                shutil.copy2(PLAYER / name, folder)
    folder.mkdir(parents=True, exist_ok=True)
    return folder


def saves_in(folder):
    return {path.name: path.read_bytes() for path in folder.rglob("*") if path.is_file()}


def test_first_day(command):
    """A first save where there is no folder yet; then two folders that take none: the player is told, and an older save stays as it was.
    Answers the folder with the first save."""
    made = BUILD / "events/first-day"
    subprocess.run(["chmod", "-R", "u+w", made], stderr=subprocess.DEVNULL)
    shutil.rmtree(made, ignore_errors=True)
    new, locked, kept = made / "Spiele für игры/saves/card 1", made / "locked", made / "kept"
    change = (ROOT / "tests/events/saving/change-an-option.txt").read_text()

    def fault(name, card, ending):
        made.mkdir(parents=True, exist_ok=True)
        (made / f"{name}.txt").write_text(change + ending)
        status, text, _ = play_events(command, made / f"{name}.txt", made / name, card=card)
        return "\n" + text[-800:] if status else ""

    wrong = fault("no-folder", new, "until memory card: saved\n")
    saved = saves_in(new) if new.is_dir() else {}
    count(not wrong and any(saved.values()), f"mac-arm64: the first save makes its folder, whatever letters are in the path{wrong}")
    if not saved:
        sys.exit("port: the other lists need the first save")
    shutil.copytree(new, kept)
    locked.mkdir()
    subprocess.run(["chmod", "-R", "a-w", locked, kept], check=True)
    wrong = fault("no-folder-possible", locked / "saves/card1", "until memory card: not formatted\nwait 20\npicture message\n")
    count(not wrong, f"mac-arm64: the player is told that the folder for the saves cannot be made{wrong}")
    wrong = fault("no-writing", kept, "until memory card: overwrite?\nwait 30\nkey tap Left\nwait 5\nkey tap Enter\n"
                  "until memory card: not saved\nwait 20\npicture message\n")
    count(not wrong and saves_in(kept) == saved, f"mac-arm64: the player is told that the game is not saved, and the older save stays{wrong}")
    subprocess.run(["chmod", "-R", "u+w", locked, kept], check=True)
    return new


# Where the rows of words stand in the pictures of tests/events/words, in the menus' lines
ROWS_OF_WORDS = {"options-saving": (400, 440), "records-kinds": (400, 440), "records-page": (400, 440),
                 "collection-grid": (400, 446), "scenarios": (395, 440), "characters": (395, 440), "map": (395, 440), "results": (390, 425),
                 "results-details": (390, 425)}


EXIT_BUTTON = [437, 398]                       # of the results: a plate, not words


def places_off_the_words(said, folder, room):
    """The places for clicks in those rows whose letters begin or end more than `room` dots inside them, or go on outside."""
    letter, near, button, middle, places, found, tried = 110, 5, 1, 6, [], [], 0          # middle: the lines above and below may have other words
    for line in said.splitlines():
        if place := re.search(r"place -?\d+ (-?\d+) (-?\d+) (\d+) (\d+) kind (\d+)", line):
            places.append([int(number) for number in place.groups()])
        elif (shown := re.search(r"> picture (\S+)", line)) and shown[1] not in ROWS_OF_WORDS:
            places = []
        elif shown:
            across, down, dots = pictures.read_png(folder / f"{shown[1]}.png")
            top, bottom = ROWS_OF_WORDS[shown[1]]
            row = [p for p in places if p[4] == button and top <= p[1] <= bottom and p[2] < 300 and p[:2] != EXIT_BUTTON]

            def is_written(x, y, height):
                """Whether one of the picture's columns has a dot as bright as a letter; x in the menus' 640."""
                column, lines = round(x * across / 640), range((y + middle) * down // 448, (y + height - middle) * down // 448)
                return 0 <= column < across and any(min(dots[(line * across + column) * 3:][:3]) > letter for line in lines)

            for x, y, width, height, _ in row:
                tried += 1
                beside = [other for other in row if other[0] != x and (abs(other[0] + other[2] - x) < near or abs(x + width - other[0]) < near)]
                written = [i for i in range(width) if is_written(x + i, y, height)]
                outside = shown[1] != "characters" and not beside and any(is_written(x + i, y, height) for i in (-4, -3, -2, width + 2, width + 3, width + 4))
                if not written or (not beside and (written[0] > room or width - written[-1] > room)) or outside:
                    found.append(f"{shown[1]}: {x} {y}, {width} by {height}")
            places = []
    return found, tried


def test_words(command):
    """A click counts on the words of a screen's bottom row and not beside them, in both languages and every look of the prompts."""
    for language, look, room in (("english", "brackets", 10), ("english", "keys", 10), ("english", "round", 10), ("japanese", "brackets", 24)):
        # The disc's pictures have empty dots behind their words, and they stay the same in every look
        for file in sorted((ROOT / "tests/events/words").glob("*.txt")):
            made = BUILD / f"events/words/{language}-{look}-{file.stem}"
            status, said, _ = play_events(command, file, made, "--language", language, "--prompts", look)
            wrong, tried = places_off_the_words(said, made, room)
            count(not status and tried and not wrong, f"mac-arm64: {language}, {look}, {file.stem}: a click counts on the words, {tried} places" +
                  "".join(f"\n  not over its letters: {w}" for w in wrong) + ("\n" + said[-800:] if status else ""))


# The save screens' questions that a player has to answer: CARD_MSG_ in the game's mcjob.h. "Format?" and "create?" are not among them, the port
# answers those (port/menus/card_questions.c).
SAVE_QUESTIONS = (0x13, 0x18, 0x1C, 0x1D, 0x21, 0x22, 0x28, 0x35, 0x36, 0x37, 0x38, 0x39)


def test_save_questions(command, older_save):
    """No question of the save system is ever open with nothing on the screen: all of them, and those of a damaged save and of one that fails."""
    folder = BUILD / "events/save-questions"
    subprocess.run(["chmod", "-R", "u+w", folder], stderr=subprocess.DEVNULL)
    shutil.rmtree(folder, ignore_errors=True)
    folder.mkdir(parents=True)
    change = (ROOT / "tests/events/saving/change-an-option.txt").read_text()
    seen = "wait 20\ndrawn 40 60 560 340\npicture question-{0}\n"

    def asks(name, text, card, language, questions=1):
        (folder / f"{name}.txt").write_text(text)
        status, said, _ = play_events(command, folder / f"{name}.txt", folder / f"{name}-{language}", "--language", language, card=card)
        shown = len(re.findall(r"drawn: \d", said))
        count(not status and shown == questions, f"mac-arm64: {language}: the save questions can be seen: {name}" +
              (f"\n  {shown} of {questions}\n{said[-600:]}" if status or shown != questions else ""))

    for language in ("english", "japanese"):
        every = "".join(f"save question {number}\n" + seen.format(number) for number in SAVE_QUESTIONS)
        asks("every one", change + "until memory card: saved\n" + every, folder / f"card-{language}", language, len(SAVE_QUESTIONS))
        asks("auto save on the first day", (ROOT / "tests/events/saving/auto-save.txt").read_text() + seen.format("saved"), folder / f"auto-{language}", language)
        for fault, asked, spoil in (("cut", "cannot be read", lambda data: data[:1000]), ("empty", "cannot be read", lambda data: b""),
                                    ("one byte", "damaged", lambda data: data[:5000] + bytes([data[5000] ^ 1]) + data[5001:])):
            card = folder / f"{fault}-{language}"
            shutil.copytree(older_save, card)
            save = max((path for path in card.rglob("*") if path.is_file()), key=lambda path: path.stat().st_size)
            save.write_bytes(spoil(save.read_bytes()))
            before = saves_in(card)
            asks(f"damaged, {fault}", f"wait 200\nstill memory card: {asked}\n" + seen.format("damaged") + "key tap Left\nwait 5\nkey tap Enter\nwait 700\n"
                 "key tap Enter\nuntil main menu\n", card, language)
            count(saves_in(card) == before, f"mac-arm64: {language}: a damaged save stays as it was: {fault}")
        locked = folder / f"locked-{language}"
        shutil.copytree(older_save, locked)
        subprocess.run(["chmod", "-R", "a-w", locked], check=True)
        asks("after a save that failed", change + "until memory card: overwrite?\nwait 30\nkey tap Left\nwait 5\nkey tap Enter\nuntil memory card: not saved\n" +
             seen.format("not-saved") + "key tap Enter\nuntil memory card: leave unsaved?\n" + seen.format("leave"), locked, language, 2)
        subprocess.run(["chmod", "-R", "u+w", locked], check=True)


def test_list_of_keys(made):
    """Our page CONTROLS: the TYPE changes it for a controller, not for the keyboard."""
    left, top, right, bottom = 220, 150, 470, 610                   # the keys of its left column, in the picture's 960 dots
    words = 120                                                     # as bright as this is white writing; what is behind flickers
    lists = []
    for name in ("keys-type-a", "keys-type-b", "controller-type-b"):
        width, _, dots = pictures.read_png(made / f"{name}.png")
        lists.append([min(dots[(y * width + x) * 3:(y * width + x) * 3 + 3]) > words for y in range(top, bottom) for x in range(left, right)])
    different = [sum(a != b for a, b in zip(lists[0], other)) for other in lists[1:]]
    writing = sum(lists[0])
    count(different[0] < writing / 20 and different[1] > writing / 4, "mac-arm64: the page CONTROLS shows the same keys whatever the controller's TYPE")


def test_our_options(command):
    """tests/events/pages/every-row.txt changes every row of OPTIONS: at once, in the files of the settings and the controls, and after a restart."""
    folder = BUILD / "events/pages"
    shutil.rmtree(folder, ignore_errors=True)
    folder.mkdir(parents=True)
    settings, controls = folder / "settings.txt", folder / "controls.txt"
    settings.write_text("# mine\nlook = clean\n")
    files = ["--settings", settings, "--controls", controls]
    status, text, _ = play_events(command, ROOT / "tests/events/pages/every-row.txt", folder / "first", *files, look=())
    said = re.findall(r"the game's options: (.*)", text)
    count(not status and said == ["brightness 128, music 7, effects 7, mono 0, vibration 1, layout 0", "brightness 84, music 4, effects 5, mono 1, vibration 0, layout 1"],
          f"mac-arm64: our OPTIONS changes the game's own options: {said}" + (text[-1200:] if status else ""))
    if status:
        return
    kept = dict(re.findall(r"^(\w+) = (\S+)$", settings.read_text(), re.M))
    wanted = {"window": "windowed", "shape": "4:3", "frame_rate": "120", "vsync": "off", "films": "original",
              "resolution": "1280x960", "textures": "original", "edges": "msaa2", "shadows": "soft", "prompts": "keys", "language": "japanese",
              "camera": "third_person", "camera_field_of_view": "62", "camera_distance": "170", "camera_height": "164", "camera_shoulder": "left", "camera_crosshair": "dot",
              "lighting": "enhanced", "dynamic_lights": "low",
              "look": "clean"}
    count(all(kept.get(name) == value for name, value in wanted.items()) and "# mine" in settings.read_text(), f"mac-arm64: and keeps the others in the settings: {kept}")
    keys = dict(re.findall(r"^([\w.]+) = ?(.*)$", controls.read_text(), re.M))
    switches = [f"{name}.switch" for name in ("run", "ready", "ready_ahead", "call_partner")]
    count([keys[name] for name in switches] == ["on"] * 4, "mac-arm64: Run, Aim and Partner Call are kept as switches")
    mouse = ("mouse_speed", "mouse_raw", "mouse_acceleration", "aim_at_pointer", "aim_mark")
    confirm = "controller_right_button_chooses"
    count((keys["ready_ahead"], keys["reload"], *(keys[name] for name in mouse), keys[confirm]) == ("R", "Q", "158", "off", "on", "on", "both", "on"),
          f"mac-arm64: a key that was taken changes places: ready_ahead = {keys['ready_ahead']}, reload = {keys['reload']}; "
          f"and the page MOUSE is kept: { {name: keys[name] for name in mouse} }")

    def light(name):
        _, height, dots = pictures.read_png(folder / "first" / f"{name}.png")
        below = dots[len(dots) * 2 // 3:len(dots) * 5 // 6]                      # the room under the window of the page
        return sum(below) / len(below)
    count(light("darker") < light("before") * 0.95, f"mac-arm64: the room behind is darker at once: {light('before'):.1f}, then {light('darker'):.1f}")
    again = folder / "again.txt"
    again.write_text("wait 700\nsettings\n")
    _, text, _ = play_events(command, again, folder / "second", *files, look=())
    count(re.findall(r"the game's options: (.*)", text) == said[1:], "mac-arm64: after a restart, without a saved game, the game's own options are as they were left")
    count(dict(re.findall(r"^(\w+) = (\S+)$", settings.read_text(), re.M)) == kept and "#!" not in settings.read_text() + controls.read_text(),
          "mac-arm64: the program reads both files again without a complaint")


    reset = folder / "reset"
    reset.mkdir()
    (reset / "settings.txt").write_text("look = clean\n")
    files = ["--settings", reset / "settings.txt", "--controls", reset / "controls.txt"]
    status, text, _ = play_events(command, ROOT / "tests/events/pages/reset.txt", reset / "played", *files, look=())
    kept = dict(re.findall(r"^(\w+) = (\S+)$", (reset / "settings.txt").read_text(), re.M))
    first = {"shape": "window", "frame_rate": "60", "vsync": "on", "films": "fill",
             "resolution": "native", "textures": "sharp", "edges": "msaa4", "shadows": "sharp", "lighting": "original", "dynamic_lights": "off", "prompts": "brackets", "skip_intro": "off", "music_volume": "7",
             "effects_volume": "7", "sound_output": "stereo", "vibration": "on", "controller_layout": "a", "brightness": "128", "camera": "original", "camera_field_of_view": "60"}
    keys = dict(re.findall(r"^([\w.]+) = ?(.*)$", (reset / "controls.txt").read_text(), re.M))
    reset_mouse = [keys[name] for name in (*mouse, confirm)]
    count(not status and [keys[name] for name in switches] == ["off"] * 4, "mac-arm64: Reset makes Run, Aim and Partner Call last as long as the key again")
    count(not status and all(kept.get(name) == value for name, value in first.items()) and reset_mouse == ["100", "on", "off", "off", "crosshair", "off"],
          f"mac-arm64: Reset puts each category back: {kept}, mouse = {reset_mouse}" + (text[-1200:] if status else ""))
    custom, again = ((reset / "played" / f"{name}.png") for name in ("custom", "custom-again"))
    words = [preset_word(file) for file in (custom, again, reset / "played/original.png", reset / "played/modern.png")] if not status else [[], [], [], []]
    apart = [sum(a != b for a, b in zip(words[0], other)) for other in words[1:]]
    count(not status and apart[0] < sum(words[0]) / 20 and min(apart[1:]) > sum(words[0]) / 4,             # the room behind flickers
          "mac-arm64: Preset shows Custom for the player's own, and gives it back after a look at another")


def test_display_sizes(command):
    """tests/events/pages/sizes.txt: each Aspect Ratio and Resolution of OPTIONS gives the window that size, and one that is typed is kept."""
    folder = BUILD / "events/sizes"
    settings = folder / "settings.txt"
    shutil.rmtree(folder, ignore_errors=True)
    folder.mkdir(parents=True)
    settings.write_text("look = clean\n")
    status, text, _ = play_events(command, ROOT / "tests/events/pages/sizes.txt", folder, "--settings", settings, "--controls", folder / "controls.txt", look=())
    wanted = {"auto": (960, 720), "4x3": (960, 720), "16x9": (1280, 720), "16x10": (1152, 720), "21x9": (1680, 720), "720": (1280, 720), "1080": (1920, 1080),
              "1080-as-4x3": (1280, 960), "custom": (1280, 720), "own": (1234, 777), "own-still": (1234, 777), "least": (640, 480)}
    sizes = {name: pictures.read_png(folder / f"{name}.png")[:2] for name in wanted if (folder / f"{name}.png").exists()}
    count(not status and sizes == wanted, f"mac-arm64: Aspect Ratio and Resolution: {sizes}" + (text[-900:] if status else ""))
    count("\nresolution = 640x480\n" in settings.read_text() and "\nshape = 16:9\n" in settings.read_text(), "mac-arm64: and the settings keep them")


def test_original_mode(command):
    """The setting skip_intro, and original_mode there and back: each way the program ends to start again."""
    folder = BUILD / "events/original-mode"
    shutil.rmtree(folder, ignore_errors=True)
    folder.mkdir(parents=True)
    settings = folder / "settings.txt"
    settings.write_text("look = clean\nskip_intro = on\n")
    for name, kept in (("into-original", "on"), ("out-of-original", "off")):
        status, text, _ = play_events(command, ROOT / "tests/events" / GAME.tests / f"pages/{name}.txt", folder / name, "--settings", settings, "--controls", folder / "controls.txt", look=())
        good = not status and "the player closed the program" in text and f"\noriginal_mode = {kept}\n" in settings.read_text()
        count(good, f"mac-arm64: {name}" + ("" if good else "\n" + text[-900:]))


def preset_word(file):
    """The word beside Preset in our OPTIONS, as which dots of it are nearly white."""
    width, height, dots = pictures.read_png(file)
    place = lambda x, y: (y * height // 448, x * width // 640)
    (top, left), (bottom, right) = place(370, 80), place(470, 106)
    return [min(dots[3 * (y * width + x):3 * (y * width + x) + 3]) > 150 for y in range(top, bottom) for x in range(left, right)]


def test_screen_adjust(made):
    """The setting's 10 steps to the right are 7 dots of the game's 640, as the PS2's display circuit counts them, and what is left is black."""
    moved = 7 * 960 // 640
    sizes = [pictures.read_png(made / f"{name}.png") for name in ("before", "right")]
    (width, height, before), (_, _, right) = sizes
    row = 40 * width * 3                                            # the title of the page, which does not change
    good = right[row:row + moved * 3] == bytes(moved * 3) and right[row + moved * 3:row + width * 3] == before[row:row + (width - moved) * 3]
    count(good, "mac-arm64: SCREEN ADJUST moves the picture")


def test_script(system, command, script):
    """A script's pictures and sounds without a window, against the original's and, on Linux, against Metal's too."""
    global passed, failed
    result, files = play(command, system, script, "--no-window", *AS_ON_DISC)
    if not files:
        count(False, f"{system}: {script.name} did not come to its end\n" + "\n".join(result.stdout.split("\nended after")[0].splitlines()[-3:]) + "\n".join(l for l in result.stdout.splitlines() if "script:" in l)[-300:] +
              result.stderr[-3000:])
        return result
    sets = [("the original", pictures.original_pictures(script))]
    metal = {name: pictures.FOLDER / "mac-arm64" / script.stem / file.name for name, file in files.items()}
    if system.startswith("linux") and all(file.exists() for file in metal.values()):
        sets.append(("Metal", metal))
    for title, others in sets:
        good, bad = pictures.compare(files, others, title)
        passed, failed = passed + good, failed + bad
    for good, text in sounds_played.compare_script(pictures.FOLDER / system / script.stem, pictures.FOLDER / "original" / script.stem):
        count(good, f"{system}: {text}")
    return result


def test_forgotten_look(system, command):
    """A test that does not say which look it wants gets no pictures of the wrong one: it fails at once."""
    result = start(command, 10, "--no-window", "--script", pictures.SCRIPTS / "start-up.txt")
    count(result.returncode == 2 and "must say which look" in result.stderr, f"{system}: a script without a look is refused")


BAND, LEAST_LIGHT = 8, 0.9      # rows of the original's picture; how much of their light ours has to have


def light_of_bands(picture):
    """How bright a picture is in each band of its height, from the top."""
    width, height, dots = picture
    ends = [i * height // (448 // BAND) for i in range(448 // BAND + 1)]
    return [sum(dots[3 * width * a:3 * width * b]) / (width * (b - a)) for a, b in zip(ends, ends[1:])]


def test_shadow_before_camera(command):
    """A shadow that reaches past the picture darkens a larger picture no more than the original's."""
    script = pictures.SCRIPTS / "shadow-before-camera.txt"
    folder = BUILD / "shadow-before-camera"
    folder.mkdir(parents=True, exist_ok=True)
    pictures.empty(folder)
    start(command, SCRIPT_STEPS, "--setting", "look", "clean", "--size", "960x720", "--script", script, "--pictures", folder, "--card", folder / "card")
    for name, original in pictures.original_pictures(script).items():
        ours = folder / f"{name}.ppm"
        least = min(a / max(b, 1) for a, b in zip(light_of_bands(pictures.read_ppm(ours)), light_of_bands(pictures.read_png(original)))) if ours.exists() else 0
        count(least >= LEAST_LIGHT, f"mac-arm64: {script.stem}, {name}: in 960 by 720 every part of the height has the original's light, {least:.2f} at least")


def script_of_a_shot(orders):
    """The bar up to a shot of the handgun, from tests/scenario/bar.txt without its pictures and states; then `orders` in place of the shot."""
    lines = (ROOT / "tests/scenario/bar.txt").read_text().splitlines()
    way = lines[:lines.index("press circle", lines.index("state handgun"))]
    script = OUT / "light/shot.txt"
    script.parent.mkdir(parents=True, exist_ok=True)
    script.write_text("\n".join([line for line in way if not line.startswith(("state", "picture", "memory"))] + orders) + "\n")
    return script


def test_light(system, command):
    """docs/LIGHT.md. The light of a shot, step by step: the first two steps have the flash, the fourth nothing of it any more. With everything off the picture is the old
    one dot for dot, though it was on before; and the game's memory is the same with all of it and with none."""
    script = script_of_a_shot(["setting lighting enhanced", "setting dynamic_lights high", "steps 1", "{off}", "press circle 1", "picture first", "picture second", "steps 1",
                               "picture after", "memory all", "steps 3"])
    text, made = script.read_text(), {}
    off = "setting lighting original\nsetting dynamic_lights off"
    for name, change in (("never", lambda t: "\n".join(line for line in t.splitlines() if "light" not in line and line != "{off}")), ("off", lambda t: t.replace("{off}", off)),
                         ("low", lambda t: t.replace("{off}", "setting dynamic_lights low")), ("high", lambda t: t.replace("{off}", "")),
                         ("dark", lambda t: t.replace("{off}", ""))):
        script.write_text(change(text) + "\n")
        folder = OUT / "light" / name
        shutil.rmtree(folder, ignore_errors=True)
        folder.mkdir(parents=True)
        result = start(command, SCRIPT_STEPS, "--no-window", *ORIGINAL_LOOK, "--size", "640x480", "--script", script, "--pictures", folder, "--card", folder / "card",
                       *(["--dark-flashes"] if name == "dark" else []))
        if "script: finished" not in result.stdout:
            count(False, f"{system}: the shot with its light {name} did not come to its end\n" + (result.stdout + result.stderr)[-1500:])
            return
        made[name] = {file.name: file.read_bytes() for file in folder.glob("*.*")}
    names = ("first.ppm", "second.ppm", "after.ppm")
    count(all(made["off"][name] == made["never"][name] for name in names), f"{system}: with every light setting off the picture is the old one, dot for dot")
    darker = [sum(a > b for a, b in zip(made["dark"][name][-640 * 480 * 3:], made[way][name][-640 * 480 * 3:])) for way in ("low", "high") for name in names[:2]]
    count(not any(darker), f"{system}: a flash makes no dot darker than it is in the same step without its light: {darker} numbers of 921,600 are")
    count(all(made[way]["all.bin"] == made["never"]["all.bin"] for way in ("off", "low", "high")), f"{system}: light leaves the game's memory as it is, all 32 MB of it")
    light = {way: [sum(made[way][name][-640 * 480 * 3:]) / (640 * 480 * 3) for name in names] for way in made}
    count(light["never"][0] > light["low"][0] > light["high"][0] > 1.5 * light["high"][2], f"{system}: a shot lights the room, less than in the original as a whole, and least "
          "where shadows fall: " + ", ".join(f"{way} {values[0]:.1f}" for way, values in light.items()) + f"; {light['high'][2]:.1f} afterwards")
    apart = sum(abs(a - b) > 40 for a, b in zip(made["high"]["after.ppm"][-640 * 480 * 3:], made["never"]["after.ppm"][-640 * 480 * 3:]))
    count(apart < 600, f"{system}: when the flash is over nothing of it stays: {apart} of 921,600 numbers are more than 40 apart, by the bodies' own light")


def test_pictures(system, command):
    test_forgotten_look(system, command)
    checker = linux_vm.can_check_vulkan(system)
    if checker:
        command = linux_vm.with_settings(command, **linux_vm.VULKAN_CHECKER)
    runs = [test_script(system, command, script) for script in pictures.scripts()]
    if checker:
        runs.append(start(linux_vm.with_settings(command, SDL_VIDEODRIVER="offscreen"), 120))
        count("ended after 120 game steps" in runs[-1].stdout, f"{system}: a window that no screen shows")
        messages = [line for r in runs for line in (r.stdout + r.stderr).splitlines() if "VUID" in line or "SYNC-HAZARD" in line]
        count(not messages, f"{system}: Vulkan's own checker has nothing to say" + "".join(f"\n  {m[:300]}" for m in messages[:5]))


def test_parts(system):
    """What of our side can be tested without the game."""
    test_ours(system, "platform", [s for s in our_sources(system) if s.stem not in ("main", "way_out", "faults")] + [*english_words(), ROOT / "tests/movie_player_test.c"],
              "our own side alone")
    test_ours(system, "drawing", drawing_files("blend", "decode", "films", "growing", "movie_colours", "pack_picture", "packed_picture", "packed_to_card", "pairs", "picture_settings", "picture_watch", "seeing", "shapes",
                                               "smaller_copies", "texture_name", "texture_parts"), "the renderer's sums alone")
    test_ours(system, "ways", [ROOT / "drawing/ways.c"], "the way from one step to the next")
    test_ours(system, "between", drawing_files("films", "flat_between", "growing", "pairs", "shapes", "ways"), "what is known again between two steps")
    test_ours(system, "moves", [ROOT / "runtime/game_memory.c", *drawing_files(
        "growing", "lamps", "mesh_between", "mesh_cut", "mesh_list", "mesh_place", "mesh_programs", "pairs", "picture_settings", "shadow_between", "shadows",
        "shapes", "things", "ways")], "bodies and shadows between two steps")
    test_ours(system, "lamps", [ROOT / "runtime/game_memory.c", *drawing_files("lamps", "picture_settings")], "which lamps are on a body")
    test_ours(system, "pace", [ROOT / "platform/pace.c"], "when which picture is shown")
    test_ours(system, "input", sorted((ROOT / "input").glob("*.c")), "keys, mouse and controllers alone")
    test_ours(system, "sound", sorted((ROOT / "sound").glob("*.c")), "the sound's parts alone")
    test_ours(system, "network", [s for s in sorted((ROOT / "network").glob("*.c")) if s.stem != "game_calls"], "the network's parts, on this computer only",
              [ROOT / "tests/match/packets.txt"])


def test(systems):
    test_graphics_programs()
    test_calls()
    if "mac-arm64" in systems:
        test_keys()
        test_meshes()
    test_wide_cameras()
    test_system_names()
    for system in systems:
        command = build(system)
        test_parts(system)
        if system.startswith("windows"):
            continue
        if system == "mac-arm64":
            good, found = two_players.check()
            count(good, f"{system}: two players in one match:\n{found}")
            good, found = two_players.check_pages()
            count(good, f"{system}: HOST and JOIN by the pages alone:\n{found}")
            test_full_speed(system)
            test_lobby(system)
            test_kept_login(system)
            good, found = two_players.check_scenarios()
            count(good, f"{system}: the other scenarios begin for two players:\n{found}")
            good, found = two_players.check_server()
            count(good, f"{system}: a match through a server that speaks the Japanese way:\n{found}")
            good, found = two_players.check_dns()
            count(good, f"{system}: a server is added by its DNS number:\n{found}")
            good, found = two_players.check_trust()
            count(good, f"{system}: a server that vouches for itself:\n{found}")
            good, found = two_players.check_way_out()
            count(good, f"{system}: a step of the game that cannot go on is left in a match:\n{found}")
        if system == "mac-arm64":        # the only one with SDL here
            test_sound_device(system)
        if system == "mac-arm64":
            test_english_words(system)
        test_sounds(system)
        test_movies(system)
        test_original_code(system, "maths", "vector maths against the original")
        test_original_code(system, "decimals", "8-byte decimals and the C library's maths against the original", "--inputs", "5000")
        test_original_code(system, "jobs", "the game's jobs against the original")
        test_original_code(system, "sounds", "the game's own sound code against the original")
        command = build(system)          # for Linux: the tests before this one cleared the machine
        test_start(system, command, "start-up")
        test_sounds_played(system, command)
        test_pictures(system, command)
        test_light(system, command)
        if system == "mac-arm64":
            test_shadow_before_camera(command)
            test_english_scripts(system, command)
            test_english_scenarios(command)
            test_events(command)
            test_opened_parts(system, command)
            test_wires(system, command)
            test_mods(system, command)
            test_mod_characters(system, command)
            test_movie_pace(command)
            test_walls(system, command)
            test_unset([ROOT / "tests/scenario/bar.txt"])
            test_scenario(command, patient=False)
            test_smooth(command, patient=False)
            checked = build(system, checked=True)
            test_start(system, checked, "start-up with address and undefined-behaviour checks in our side")
            count(*long_run.run(checked, MINUTES_BY_CHANCE, seed=1))
            test_against_original(command)
    print("Not in this test: the long scripts at 60 and 120 pictures a second. Before a join that touches drawing, the clock or the settings, run\n"
          "tools/port.py smooth as well.")
    print(f"{passed} passed, {failed} failed")
    return failed


def test_file_2(systems):
    """What there is for File 2 so far: its start-up, its first menus and the first room of its first scenario, against the original."""
    import original
    global passed, failed
    test_calls()
    test_wide_cameras()
    test_english_tables()
    for system in systems:
        command = build(system)
        test_original_code(system, "maths", "vector maths against the original")
        test_pictures(system, command)
        for script in pictures.scripts():
            moments = [words[1] for words in map(str.split, script.read_text().splitlines()) if words[:1] == ["memory"]]
            ours, theirs = ({name: pictures.FOLDER / whose / script.stem / f"{name}.bin" for name in moments} for whose in (system, "original"))
            if all(file.exists() for file in ours.values()):
                good, bad = original.compare(ours, theirs)
                passed, failed = passed + good, failed + bad
        if system == "mac-arm64":
            test_scenario(command)
            test_event_lists(command, ROOT / "tests/events" / GAME.tests)
            good, found = two_players.check_file_2()
            count(good, f"{system}: players of File 2 in one match:\n{found}")
            good, found = two_players.check_server()
            count(good, f"{system}: a match of File 2 through a server that speaks the Japanese way:\n{found}")
            good, found = two_players.check_dns()
            count(good, f"{system}: a server is added by its DNS number, in File 2:\n{found}")
            good, found = two_players.check_other_game()
            count(good, f"{system}: a room of one game is closed to the other's players:\n{found}")
            test_original_mode(command)
    print(f"{passed} passed, {failed} failed")
    return failed


def chosen_systems(names, otherwise):
    """The systems named on the command line; ends with the list of them when there is no such name."""
    if names == ["all"]:
        return list(SYSTEMS)
    if unknown := [name for name in names if name not in SYSTEMS]:
        sys.exit(f"There is no system {', '.join(unknown)}. There are: {', '.join(SYSTEMS)}, or all.")
    return names or otherwise


def main():
    what, rest = (sys.argv[1] if len(sys.argv) > 1 else ""), sys.argv[2:]
    if what == "build":
        for system in chosen_systems(rest, ["mac-arm64"]):
            build(system)
    elif what == "test":
        sys.exit((test if GAME.number == 1 else test_file_2)(chosen_systems(rest, ["mac-arm64", "mac-x86_64"])) != 0)
    elif what == "play":
        result, files = play(build("mac-arm64"), "mac-arm64", Path(rest[0]).resolve(), "--no-window", *rest[1:])
        print(result.stdout[-3000:] + result.stderr[-3000:])
        for file in (files or {}).values():
            pictures.write_png(file.with_suffix(".png"), *pictures.read_ppm(file))
            print(file.with_suffix(".png"))
        sys.exit(not files)
    elif what == "scenario":
        test_scenario(build("mac-arm64"), *rest[:1])
        sys.exit(failed != 0)
    elif what == "unset":
        test_unset(rest or played.scripts())
        sys.exit(failed != 0)
    elif what == "smooth":
        test_smooth(build("mac-arm64"))
        sys.exit(failed != 0)
    elif what == "long":
        numbers = [int(n) for n in rest] + [30, 1][len(rest):]
        count(*long_run.run(build("mac-arm64", checked=True), *numbers))
        sys.exit(failed != 0)
    elif what == "keys":
        text, wrong, controls = keys_table()
        KEYS.write_text(text)
        CONTROLS.write_text(controls)
        sys.exit(wrong or 0)
    elif what == "events":
        file = Path(rest[0]).resolve()
        status, text, made = play_events(build("mac-arm64"), file, BUILD / "events" / file.stem, *rest[1:])
        print(text, *made, sep="\n")
        sys.exit(status)
    elif what == "run":
        card = Path(os.environ.get("OUTBREAK_CARD", players_files() / "saves"))
        sys.exit(subprocess.run([*ready_program(), "--disc", DISC / "disc.iso", "--card", card,
                                 "--controls", card.parent / "controls.txt", "--settings", card.parent / "settings.txt", *rest]).returncode)
    elif what == "launcher":
        import launcher
        players_files()
        [game] = ready_program()
        # File 2's program is built by this tool started for File 2: a tool knows one game at a time
        run([sys.executable, "-I", ROOT / "tools/port.py", "--game", "2", "ready"])
        launcher.build()
        sys.exit(subprocess.run([launcher.PROGRAM, "--game", game, "--game2", game.with_name("outbreak2"), "--data", PLAYER, *rest]).returncode)
    elif what == "ready":
        ready_program()
    else:
        sys.exit(__doc__)


if __name__ == "__main__":
    main()
