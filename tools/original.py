"""The original game as the yardstick: its own machine code runs the same start-up on the old port's runtime (tests/original), with no
window and no sound, and its memory is compared with the port's at the same moments.

A moment is a condition on the game's own records (steps_save_memory in platform/steps.c has the form), because the two do not take
the same number of screen refreshes to load a file.
"""
import bisect
import hashlib
import os
import re
import subprocess
import sys
from functools import cache

import gamecode
import places
from gamecode import BUILD, DISC, GAME, OLD_PORT, ROOT, decomp, newer, run

FOLDER = BUILD / "yard"
RUNTIME = ("ps2-native-runtime", "src")        # what tests/original/ takes from the old port
MOMENTS = {
    "first logo": "2F85D8=400701",                   # tcb_w[0]: the start-up job in its step 7, 64 frames to go
    "splash screen": "90D1C0=10000,90D1C8=50",           # the title's record: its first part, 80 frames to go
    "title screen": "90D1C0=30200,90D1C8=384",       # the title's record: PRESS START shown, 900 frames to go
}
AREAS = GAME.memory
REFRESHES = 1500
# The functions that tests/original/ steps in front of: sound_log.cpp notes the first ones, main.cpp gives the
# script's presses, movie_clock.cpp can take the movies' place
STEPPED_IN = (
    "ADXT_EntryAfs", "ADXT_StartSeamless", "ADXT_StartAfs", "ADXT_Stop", "ADXT_Pause", "ADXT_SetWaitPlayStart", "ADXT_SetOutVol", "ADXT_SetOutputMono",
    "run_system_frame_step", "scePad2Read",
    "mwPlyEntryAfs", "mwPlySetLpFlg", "mwPlyStartSeamless", "mwPlyReleaseSeamless", "mwPlyStartAfs", "mwPlyStartAfsLp", "mwPlyGetCurFrm",
    "mwPlyRelCurFrm", "mwPlyGetPlyInf", "mwSfdStop", "mwSfdGetStat", "mwSfdGetTime", "mwSfdPause",
)


def stepped_in():
    """{name: address} of those functions in this game."""
    addresses = {name: address for address, program, name in gamecode.all_functions() if program == "main"}
    return {name: addresses[name] for name in STEPPED_IN}


def settings_with_log():
    """The translator's settings, with our log in front of the functions above."""
    plain = gamecode.original_settings()
    lines = "".join(f'"0x{address:x}" = "log_{name}"\n' for name, address in stepped_in().items())
    return gamecode.write_if_changed(FOLDER / "original.toml", plain.read_text().replace("[overrides]\n", f"[overrides]\n{lines}", 1))


def names_header():
    """The translator calls a function by its address: original_NAME in our C++ is that."""
    return gamecode.write_if_changed(places.FOLDER / "original_names.h", "".join(f"#define original_{name} f_{address:08x}\n"
                                                                                 for name, address in stepped_in().items()))


def program():
    made = BUILD / "original/original"
    settings = settings_with_log()
    if not newer(made, settings, names_header(), places.write(), *sources()):
        environment = {**os.environ, "PYTHONDONTWRITEBYTECODE": "1"}
        run(["cmake", "-S", ROOT / "tests/original", "-B", BUILD / "original", "-G", "Ninja", "-DCMAKE_BUILD_TYPE=Release",
             "-DCMAKE_PREFIX_PATH=/opt/homebrew", f"-DOLD_PORT={OLD_PORT}", f"-DCONFIG={settings}",
             f"-DDISC={(DISC / 'disc.iso').resolve()}", f"-DBOOT_FILE={GAME.boot_file}", f"-DBOOT_FILE_SIZE={(DISC / GAME.boot_file).stat().st_size}",
             f"-DGAME_FOLDER={places.FOLDER}", "-DPS2_MOVIE_DAV1D=OFF"], env=environment)
        run(["ninja", "-C", BUILD / "original", "-j4", "original"], env=environment)
    return made


def sources():
    """What the program is made from. platform/script* are in it, so it obeys the same scripts as the port."""
    return [*(file for file in (ROOT / "tests/original").iterdir() if file.suffix != ".tsv"), *(ROOT / "platform").glob("script*.[ch]")]


REMARK = re.compile(r"""("(?:\\.|[^"\\])*"|'(?:\\.|[^'\\])*')|//[^\n]*|/\*.*?\*/""", re.S)        # quoted text first, so that nothing in it counts as one


def without_remarks(file):
    """Its words, each run of blanks made one."""
    text = file.read_text()
    text = REMARK.sub(lambda m: m[1] or " ", text) if file.suffix in (".c", ".cpp", ".h") else re.sub(r"(?m)#.*$", "", text)
    return " ".join(text.split())


@cache
def identity():
    """The same for two programs that are made from the same: whatever this checkout is called, and whenever it was made. What is for the other game only, and
    remarks, do not count. tests/original/same_as.tsv has programs that were shown to be the same though they are written differently."""
    made_from = hashlib.sha256()
    code = {file.name: without_remarks(file) for file in sorted(sources(), key=lambda file: file.name)}
    for name, text in code.items():
        made_from.update(name.encode() + text.encode())
    used = set(re.findall(r"\w+", " ".join(code.values())))
    for header in (places.write(), names_header()):
        made_from.update("".join(line for line in header.read_text().splitlines(True) if used & set(re.findall(r"\w+", line))).encode())
    made_from.update(settings_with_log().read_bytes())
    for question in (["rev-parse", *(f"HEAD:{part}" for part in RUNTIME)], ["diff", "HEAD", "--", *RUNTIME]):
        made_from.update(run(["git", "-C", OLD_PORT, *question]).encode())
    rows = [line.split("\t") for line in (ROOT / "tests/original/same_as.tsv").read_text().splitlines() if line and not line.startswith("#")]
    return {new: old for new, old, _ in rows}.get(made_from.hexdigest(), made_from.hexdigest())


class EndedBadly(SystemExit):
    """The original stopped before the end of its script. What it had said by then still shows where the two runs parted."""
    def __init__(self, code, said):
        super().__init__(f"original: it ended with {code}\n{said[-2000:]}")
        self.said = said


def play(refreshes, options=(), cards=FOLDER / "cards", real_time=False, **settings):
    """Runs the original; what the runtime's replay part is asked for comes in environment variables. As a rule it runs as fast as it can
    and the same way every time, but movies then start late. In real time everything takes as long as it should."""
    for folder in (FOLDER / "settings", cards):
        folder.mkdir(parents=True, exist_ok=True)
    (FOLDER / "nothing-pressed").touch()
    command = [program(), "--disc", DISC / "disc.iso", "--headless", "--mute", "--gs", "software", "--settings", FOLDER / "settings",
               "--memcards", cards, "--run-vblanks", str(refreshes)]
    command += options if real_time else ["--replay", FOLDER / "nothing-pressed", *options]
    # Its own log goes to the error stream.
    result = subprocess.run([str(c) for c in command], capture_output=True, text=True, errors="replace",
                            env={**os.environ, "ORIGINAL_PAINTS": "all", **settings})
    if result.returncode:
        raise EndedBadly(result.returncode, result.stdout + result.stderr)
    return result.stdout + result.stderr


def find_moments(moments=MOMENTS, refreshes=REFRESHES):
    """The refresh at which each condition first holds."""
    words = sorted({int(part.split("=")[0], 16) for condition in moments.values() for part in condition.split(",")})
    log = play(refreshes, PS2_REPLAY_PEEK="1," + ",".join(f"{a:X}:1" for a in words))
    found = {}
    for refresh, rest in re.findall(r"peek (\d+):(.*)", log):
        values = {int(a, 16): int(v, 16) for a, v in re.findall(r"([0-9a-f]+): ([0-9a-f]{8})", rest)}
        for name, condition in moments.items():
            if name not in found and all(values[int(a, 16)] == int(v, 16) for a, v in (p.split("=") for p in condition.split(","))):
                found[name] = int(refresh)
    missing = set(moments) - set(found)
    if missing:
        sys.exit(f"original: it never came to: {', '.join(missing)}")
    return found


def memory_files(folder, names):
    return {name: folder / f"{name.replace(' ', '-')}.bin" for name in names}


def original_memory():
    files = memory_files(FOLDER, MOMENTS)
    if not newer(files["title screen"], program(), __file__):
        for name, refresh in find_moments().items():
            play(refresh, PS2_REPLAY_DUMP=f"{refresh}:{files[name]}")
    return files


def names_by_address():
    names = {}
    for program_name in ("demo", "submain", "main"):
        for file in gamecode.symbol_files(program_name):
            for name, address in gamecode.SYMBOL.findall(file.read_text()):
                if not name.startswith(("D_", "func_")) or int(address, 16) not in names:
                    names[int(address, 16)] = name
    return names


def reasons():
    """tests/memory_differences.tsv, or File 2's: (first address, end, moment or "all") of the places that may differ."""
    rows = [line.split("\t") for line in (ROOT / "tests" / ("memory_differences.tsv" if GAME.number == 1 else "memory_differences_file2.tsv")).read_text().splitlines()
            if line and not line.startswith("#")]
    return [(int(start, 16), int(end, 16), moment) for start, end, moment, _ in rows]


def differences(theirs, ours):
    """Every word that differs: address, original, ours."""
    for start, end in AREAS:
        if theirs[start:end] == ours[start:end]:
            continue
        a, b = memoryview(theirs[start:end]).cast("I"), memoryview(ours[start:end]).cast("I")
        for i in range(len(a)):
            if a[i] != b[i]:
                yield start + 4 * i, a[i], b[i]


def compare(port_files, original_files, verbose=False):
    """Compares the memory at every moment. Answers (moments that agree, moments that do not)."""
    names = names_by_address()
    addresses, known = sorted(names), reasons()
    good = bad = 0
    for name, file in original_files.items():
        theirs, ours = file.read_bytes(), port_files[name].read_bytes()
        unknown, excused = [], 0
        for address, a, b in differences(theirs, ours):
            if any(start <= address < end and moment in ("all", name) for start, end, moment in known):
                excused += 1
            else:
                unknown.append((address, a, b))
        total = sum(end - start for start, end in AREAS) // 4
        used = sum(sum(1 for word in memoryview(theirs[start:end]).cast("I") if word) for start, end in AREAS)
        print(f"{'FAIL' if unknown else 'PASS'}: memory at the {name}: {total - excused - len(unknown)} of {total} words the same ({used} are not 0), "
              f"{excused} differ for a known reason, {len(unknown)} for none")
        for address, a, b in unknown[:None if verbose else 12]:
            near = addresses[bisect.bisect_right(addresses, address) - 1]
            print(f"  {address:08X} {names[near]}+{address - near:X}: original {a:08X}, ours {b:08X}")
        good, bad = good + (not unknown), bad + bool(unknown)
    return good, bad
