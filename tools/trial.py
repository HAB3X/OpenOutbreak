#!/usr/bin/env python3
"""The stage 0 trial: builds about 20 of the game's C files for 64-bit systems and compares them with the original.

    python3 -I tools/trial.py build [SYSTEM ...]     mac-arm64 mac-x86_64 linux-arm64 linux-x86_64 windows-x86_64, or all
    python3 -I tools/trial.py test [SYSTEM ...]      builds, then runs the comparison; default mac-arm64 and mac-x86_64;
                                                 with --set maths, our plain C for the vector-unit routines instead
    python3 -I tools/trial.py test mac-arm64 --play MEMORY     steps along the walls of a room as it was in play
    python3 -I tools/trial.py tables                 compares the C's tables of addresses with the disc's bytes

"""
import argparse
import os
import re
import struct
import subprocess
import sys
from pathlib import Path

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
import gamecode  # noqa: E402
import linux_vm  # noqa: E402
from gamecode import (BUILD, CLANG, DISC, DROPS_TINY, GAME, GAME_CODE, GAME_MACHINE, OLD_PORT, ROOT, SYSTEMS, decomp,  # noqa: E402
                      defined_functions, front_end, lowering_tool, names_list, newer, original_settings, run, symbols_of, write_if_changed)

# The lowering tool's settings that are compared for correctness and speed (docs/POINTERS.md)
VARIANTS = {"chosen": gamecode.LOWERING, "exact": ["--floats=full", "--wrap-addresses"], "full-floats": ["--floats=full"],
            "wrapped": ["--floats=range", "--wrap-addresses"], "plain": []}
# What is compared: the trial's game files, our plain C for the game's vector-unit routines, the game's jobs, or its
# sound code
SETS = {"trial": "tests/trial_files.tsv", "maths": "tests/maths_files.tsv",
        "jobs": "tests/jobs_files.tsv", "sounds": "tests/sound_files.tsv", "decimals": "tests/decimal_files.tsv"}
chosen_set = "trial"


def set_folder():
    return BUILD / "compare" / chosen_set


def trial_files():
    rows = [line.split("\t") for line in (ROOT / SETS[chosen_set]).read_text().splitlines()
            if line and not line.startswith("#")]
    return [(program, (ROOT if path.startswith(("port/", "tests/")) else decomp()) / path) for program, path, _ in rows]


def functions_in(front):
    return defined_functions(front)


def all_functions_in(front):
    """Also the ones private to the file, which clang folds into their callers and the original often does not."""
    whole = front.with_suffix(".all.bc")
    if not newer(whole, front):
        run([CLANG, *GAME_MACHINE, *GAME_CODE, "-O0", "-femit-all-decls", "-emit-llvm", "-c", front.with_suffix(".i"), "-o", whole])
    return defined_functions(whole, everything=True)


def inside_list(fronts):
    return write_if_changed(set_folder() / "inside.txt", "\n".join(sorted(n for f in fronts for n in functions_in(f))) + "\n")


def lowered_objects(system, variant, options):
    files = trial_files()
    # As on the disc: without the English lines and without ours in front of a function, which only the whole port has.
    fronts = [front_end(source, "-trial") for _, source in files]
    inside = inside_list(fronts)
    return [gamecode.lowered_object(system, program, front, set_folder() / system / variant, inside, options)
            for (program, _), front in zip(files, fronts)]


# ---- The original, for the test --------------------------------------------------------------------------------------------

HELPERS = ("_gp", "read_room_file", "Archive_ReadFile", "gOptions", "DIntr", "EIntr", "__muldi3", "sceGsResetGraph")
# Outside functions that both sides run in the original: vector maths (in vector-unit instructions, which this trial does not
# port), copying and text.
SHARED_FILES = ("src/engine/maths/engine_math.c", "src/engine/maths/geom.c", "src/engine/maths/engine_util.c", "src/engine/drawing/projection.c",
                "src/game/rooms/rooms_route_search.c")
SHARED = ("memcpy", "memset", "strlen", "strcpy", "strcat", "strcmp", "sprintf", "sqrtf", "flMemcpy", "flMemset", "plMemset",
          # the compiler's helpers for 8-byte decimals, and what the C library builds on them
          "dpadd", "dpsub", "dpmul", "dpdiv", "dpcmp", "litodp", "dptoli", "dptoul", "dptofp", "fptodp", "fabs", "atan",
          "__unpack_f", "__pack_f", "__make_fp", "__unpack_d", "__pack_d", "__make_dp", "_fpadd_parts", "__fpcmp_parts_d", "__muldi3")
PART_OF_ANOTHER = {"flPS2SinCosFastTail"}        # File 2: the second half of flPS2SinCosFast, which the translator makes one with the first
DEFINITION = re.compile(r"^(?!static|extern|typedef)[a-zA-Z][\w \*]*?\b(\w+)\([^;{}]*\)\s*\{", re.M)


def program_images():
    """Where the PS2 loads each part of the programs: address, offset in the file, size, file."""
    elf = DISC / GAME.boot_file
    data = elf.read_bytes()
    table, = struct.unpack_from("<I", data, 0x1C)
    count, = struct.unpack_from("<H", data, 0x2C)
    rows = []
    for i in range(count):
        kind, offset, address, _, size = struct.unpack_from("<5I", data, table + 32 * i)
        if kind == 1 and size:
            rows.append((address, offset, size, elf))
    for name in ("submain", "game", "single"):
        file, address = DISC / GAME.files[name][0], GAME.files[name][1]
        rows.append((address, 0, file.stat().st_size, file))
    text = "".join(f"{a:x} {o:x} {s:x} {f}\n" for a, o, s, f in rows)
    return write_if_changed(BUILD / "programs.txt", text)


def limits_list():
    """tests/limits.tsv with each name's address."""
    symbols, rows = names_list("game").read_text(), []
    symbols = dict(line.split("\t") for line in symbols.splitlines())
    for line in (ROOT / "tests/limits.tsv").read_text().splitlines():
        if line and not line.startswith("#"):
            name, size, low, high, _ = line.split("\t")
            rows.append(f"{symbols[name]} {size} {low} {high}\n")
    return write_if_changed(BUILD / "limits.txt", "".join(rows))


def program_at(address):
    a = int(address, 16)
    return next((name for name in ("single", "game", "submain") if a >= GAME.files[name][1]), "main")


def real_files():
    """The disc's own room files: walls, floors, room data and scripts of every scenario. They stay in build/."""
    folder = BUILD / "disc"
    listing = BUILD / "real.txt"
    if listing.exists():
        return listing
    os.environ.update(PS2_RUNTIME_DIR=str(OLD_PORT / "ps2-native-runtime"), **{f"FILE{GAME.number}_DISC": str(DISC / "disc.iso")})
    sys.path.insert(0, str(OLD_PORT / "tools"))
    import bh_archive  # noqa: E402  the old port's reader of the disc's archives
    archive = bh_archive.Archive(f"file{GAME.number}")
    folder.mkdir(exist_ok=True)
    rows = []
    for scenario in (f"r{number:03d}" for number in GAME.scenarios):
        for name, node in archive.open(f"/NETBIO00.DAT/{scenario}.afs").members():
            for pattern, kind in ((r"w\d+\.bin", "walls"), (r"g\d+\.bin", "floor"), (r"r\d+\.rdt", "room"), (r"r\d+\.evb", "script")):
                if re.fullmatch(pattern, name, re.I):
                    file = folder / f"{scenario}_{name}"
                    file.write_bytes(node.read())
                    rows.append(f"{kind} {file}\n")
    listing.write_text("".join(rows))
    return listing


def oracle_source():
    """The trial functions' original machine code, as the old port's translator writes it."""
    generated = BUILD / "oracle/gen"
    if not (generated / "table.c").exists():
        run([sys.executable, "-B", OLD_PORT / "ps2-native-runtime/recomp/recomp.py", original_settings(),
             DISC / GAME.boot_file, generated, "--disc", DISC / "disc.iso"])
    rows, unplaced = [], set()
    for program, source in trial_files():
        symbols = symbols_of(program)
        for name in all_functions_in(front_end(source, "-trial")):
            if name in symbols:
                rows.append(f"{program}\t{symbols[name]}\t{name}")
            elif re.fullmatch(r"func_[0-9A-F]{6,8}", name):
                rows.append(f"{program}\t{name[5:]}\t{name}")
            else:
                unplaced.add(name)
    if unplaced:
        print(f"not compared on their own, because no list has their address: {', '.join(sorted(unplaced))}")
    wanted = write_if_changed(set_folder() / "functions.tsv", "\n".join(sorted(set(rows))) + "\n")
    symbols, inside = symbols_of("main"), {row.split("\t")[1] for row in rows}
    names = [n for f in SHARED_FILES for n in DEFINITION.findall((decomp() / f).read_text())] + list(SHARED)
    shared = {symbols[n]: n for n in names if n in symbols and symbols[n] not in inside and n not in PART_OF_ANOTHER}
    shared = write_if_changed(set_folder() / "shared.tsv",
                              "".join(f"{program_at(a)}\t{a}\t{n}\n" for a, n in sorted(shared.items())))
    out, maker = set_folder() / "oracle.c", ROOT / "tests/make_oracle.py"
    if not newer(out, wanted, shared, maker):
        run([sys.executable, "-B", maker, generated, wanted, shared, gamecode.game_lists() / "functions.tsv", out])
    write_if_changed(BUILD / "helper_addresses.h",
                     "enum {\n" + "".join(f"    HELPER_{n} = 0x{symbols[n]},\n" for n in HELPERS) + "};\n")
    return out


def compare_program(system, variant, objects):
    """The test program for one system, and the command that starts it."""
    linux = system.startswith("linux")
    folder = set_folder() / system / variant
    include = ["-I", OLD_PORT / "ps2-native-runtime/runtime/include", "-I", BUILD]
    target = [*SYSTEMS[system], "-std=gnu11", "-D_GNU_SOURCE", "-ffp-contract=off"]
    made = []
    for source, options in ((oracle_source(), ["-O1", "-w", DROPS_TINY]),
                            (OLD_PORT / "ps2-native-runtime/runtime/src/mmi.c", ["-O1", "-w"]),
                            (ROOT / "tests/compare.c", ["-O2", "-Wall", "-Wno-unused-function"]),
                            (ROOT / "runtime/game_memory.c", ["-O2", "-Wall"])):
        out = folder.parent / f"{source.stem}.test.o"
        if not newer(out, source, ROOT / "runtime/game_memory.h", BUILD / "helper_addresses.h"):
            if linux:
                linux_vm.compile_c(system, source, out, [*options, "-ffp-contract=off"], include)
            else:
                run([CLANG, *target, *options, *include, "-c", source, "-o", out])
        made.append(out)
    if linux:
        return linux_vm.link(system, [*made, *objects], folder / "compare")
    program = folder / "compare"
    run([CLANG, *SYSTEMS[system], *made, *objects, "-o", program])
    return (["arch", "-x86_64"] if system == "mac-x86_64" else []) + [program]


def windows_program(variant, objects):
    """All the trial's files linked into one Windows program with the runtime and the speed test: shows that nothing is
    missing. This Mac has nothing that runs it."""
    folder = BUILD / "speed/windows-x86_64"
    speed("windows-x86_64", only=variant)
    program = folder / "trial.exe"
    run(["x86_64-w64-mingw32-gcc", folder / "driver.o", folder / "runtime.o", folder / "ordinary.o", folder / f"{variant}.o",
         *objects, "-o", program])
    print(f"windows-x86_64: linked {program}; not run")


# ---- The two smaller tests ----------------------------------------------------------------------------------------------------

def disc_bytes(images, address, size):
    for start, offset, length, file in images:
        if start <= address and address + size <= start + length:
            return file.read_bytes()[offset + address - start:][:size]
    return None


def check_tables():
    """Every named table with starting values in File 1's main, SUBMAIN, GAME and SINGLE source: are the bytes this method
    makes, addresses included, the disc's own? Returns how many were wrong."""
    images = []
    for line in program_images().read_text().splitlines():
        address, offset, size, file = line.split(" ", 3)
        images.append((int(address, 16), int(offset, 16), int(size, 16), Path(file)))
    tool = lowering_tool()
    same = different = addresses = texts = files = elsewhere = 0
    for program, folder in (("main", "src/engine"), ("submain", "src/engine"), ("game", "src/game"), ("game", "src/menus/in_game"),
                            ("game", "src/menus/inventory_map_and_files"), ("single", "src/offline_mode")):
        for source in sorted((decomp() / folder).rglob("*_tables_f1.c")) + sorted((decomp() / folder).rglob("*_table_data_f1.c")):
            tables, code = BUILD / "tables.txt", BUILD / "tables.bc"
            run([tool, "--names", names_list(program), "--triple", "arm64-apple-macosx13.0", "--tables", tables,
                 front_end(source), code])
            files += 1
            for line in tables.read_text().splitlines():
                address, name, data, moved = line.split("\t")
                data = bytearray.fromhex(data)
                original = disc_bytes(images, int(address, 16), len(data))
                # Quoted text has no name, so it has a new place in the port: its addresses are the only bytes that may differ.
                for at in map(int, moved.split(",")[:-1]):
                    texts += 1
                    if original:
                        data[at:at + 4] = original[at:at + 4]
                if original is None:
                    elsewhere += 1
                elif original == data:
                    same += 1
                    addresses += sum(0x100000 <= w < 0x2000000 for w in struct.unpack(f"<{len(data) // 4}I", data[:len(data) & ~3]))
                else:
                    different += 1
                    at = next(i for i in range(len(data)) if data[i] != original[i])
                    print(f"DIFFERS {source.name} {name}, byte {at}: disc {original[at & ~3:][:4].hex()}, ours {data[at & ~3:][:4].hex()}")
    print(f"tables: {same} the same as the disc ({addresses} words that look like addresses), {different} differ, "
          f"{texts} addresses of quoted text moved on purpose, "
          f"{elsewhere} not in these programs' files; {files} C files")
    return different


def speed(system, only=None):
    """Builds the speed test's variants and, unless `only` names one to build, runs them."""
    source = ROOT / "tests/speed_kernels.c"
    front = BUILD / "front/speed_kernels.bc"
    front.parent.mkdir(parents=True, exist_ok=True)
    run([CLANG, *GAME_MACHINE, *GAME_CODE, "-emit-llvm", "-c", source, "-o", front])
    folder = BUILD / "speed" / system
    folder.mkdir(parents=True, exist_ok=True)
    options = [*SYSTEMS[system], "-O2", "-ffp-contract=off", "-fno-strict-aliasing", "-fwrapv"]
    ordinary = folder / "ordinary.o"
    # The front end does not vectorise the game's code, so the ordinary build does not either: the pointers are the question.
    run([CLANG, *options, "-fno-vectorize", "-fno-slp-vectorize", "-c", source, "-o", ordinary])
    for source_file, out in ((ROOT / "tests/speed.c", "driver.o"), (ROOT / "runtime/game_memory.c", "runtime.o")):
        run([CLANG, *options, *gamecode.windows_headers(system), "-c", source_file, "-o", folder / out])
    for variant, settings in VARIANTS.items():
        if only and variant != only:
            continue
        code, program = folder / f"{variant}.bc", folder / f"speed-{variant}"
        run([lowering_tool(), "--names", names_list("main"), "--triple", SYSTEMS[system][0].split("=")[1], *settings, front, code])
        run([CLANG, *options, "-fno-vectorize", "-fno-slp-vectorize", code, "-c", "-o", code.with_suffix(".o")])
        if only:
            return
        run([CLANG, *options, folder / "driver.o", folder / "runtime.o", ordinary, code.with_suffix(".o"), "-o", program])
        print(f"{system}, {variant}:")
        print(run((["arch", "-x86_64"] if system == "mac-x86_64" else []) + [program]), end="")


DIFFERS = re.compile(r"DIFFERS (\w+) input (\d+):")


def report(command, judged):
    """Runs a comparison and shows its differences and totals. True when one differs that has no known cause."""
    lines = (ROOT / "tests/known_differences.tsv").read_text().splitlines()
    known = {tuple(line.split("\t")[:2]) for line in lines if line and not line.startswith("#")}
    result = subprocess.run(command, capture_output=True, text=True)
    unknown = 0
    for line in result.stdout.splitlines():
        found = DIFFERS.match(line)
        if found and judged and found.groups() in known:
            line = line.replace("DIFFERS", "KNOWN", 1)
        elif line.startswith("DIFFERS"):
            unknown += 1
        if judged or not line.startswith(("DIFFERS", "NO ANSWER")):
            print(line)
    print(result.stderr, end="")
    if result.returncode not in (0, 1):
        print(f"FAIL: the comparison stopped early ({result.returncode})")
        return True
    if judged:
        print(f"{'FAIL' if unknown else 'PASS'}: {unknown} differences without a known cause", flush=True)
    return judged and unknown > 0


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("what", choices=["build", "test", "tables", "speed"])
    parser.add_argument("systems", nargs="*")
    parser.add_argument("--variant", choices=VARIANTS, default="chosen", help="how the C is lowered (docs/POINTERS.md)")
    parser.add_argument("--set", choices=SETS, default="trial", help="what to compare")
    parser.add_argument("--inputs", default="200", help="inputs for each function and kind of memory")
    parser.add_argument("--play", metavar="MEMORY", help="only steps of our character in the memory that a script's order `memory` wrote")
    options = parser.parse_args()
    global chosen_set
    chosen_set = options.set
    failed = 0
    BUILD.mkdir(exist_ok=True)
    if options.what == "tables":
        sys.exit(check_tables() != 0)
    systems = list(SYSTEMS) if options.systems == ["all"] else options.systems or ["mac-arm64", "mac-x86_64"]
    for system in systems:
        if options.what == "speed":
            speed(system)
            continue
        variant = options.variant
        objects = lowered_objects(system, variant, VARIANTS[variant])
        print(f"{system}: {len(objects)} files")
        if options.what == "test":
            if system.startswith("windows"):
                windows_program(variant, objects)
                continue
            command = [*compare_program(system, variant, objects), program_images(), limits_list()]
            command += ["--inputs", options.inputs]
            kinds = (("the disc's own room files", ["--tame", "--inputs", "20", "--real", real_files()]),
                     ("made-up memory, numbers a PS2 can hold", ["--tame"]), ("made-up memory, any bits at all", []))
            if options.play:
                kinds = (("a moment of play", ["--play", options.play]),) * 2
            for kind, extra in kinds if chosen_set == "trial" and not options.play else kinds[1:]:
                print(f"-- {system}, {variant}, {kind}:", flush=True)
                # Any bits at all: shows what the two deliberate departures cost (docs/POINTERS.md), so it cannot fail.
                failed |= report([str(c) for c in command + extra], judged="any bits" not in kind)
    sys.exit(failed)


if __name__ == "__main__":
    main()
