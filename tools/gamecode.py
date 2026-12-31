"""From the decompiled C to one object file per source, for any of the systems: what the trial and the port share.

The steps are in docs/POINTERS.md. Everything made goes to build/, and File 2's to build/file2/, which git ignores: it holds code and data made
from the player's own disc. Paths come from the environment when the defaults below are not right (OUTBREAK_DECOMP, OUTBREAK_DISC,
OLD_PORT, LLVM, OUTBREAK_ANSWERS).
"""
import json
import math
import os
import re
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor
from fractions import Fraction
from functools import cache
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import games  # noqa: E402

ROOT = Path(__file__).resolve().parent.parent
GAME = games.chosen()
FOR_BOTH = ROOT / "build"                                         # what is the same for both games
BUILD = FOR_BOTH if GAME.number == 1 else FOR_BOTH / GAME.program
HOME = Path.home()
DECOMP_REPOSITORY = Path(os.environ.get("OUTBREAK_DECOMP", HOME / "Developer/outbreak-decomp/repos/Outbreak-decomp"))
DISC = Path(os.environ.get("OUTBREAK_DISC", HOME / GAME.disc))
OLD_PORT = Path(os.environ.get("OLD_PORT", HOME / "Documents/biohazard-outbreak-mac"))
LLVM = Path(os.environ.get("LLVM", "/opt/homebrew/opt/llvm"))
CLANG = LLVM / "bin/clang"
WORKERS = 6

# clang's settings for each system. The game's C and ours are compiled by the same clang everywhere.
SYSTEMS = {
    "mac-arm64": ["--target=arm64-apple-macosx13.0"],
    "mac-x86_64": ["--target=x86_64-apple-macosx13.0"],
    "linux-arm64": ["--target=aarch64-linux-gnu"],
    "linux-x86_64": ["--target=x86_64-linux-gnu"],
    "windows-x86_64": ["--target=x86_64-w64-mingw32"],
}
# A 64-bit MIPS with 4-byte pointers (its "n32" rules): the closest machine to the PS2 that clang knows. The settings after
# it stop clang from using rules the original compiler did not have.
GAME_MACHINE = ["--target=mips64el-linux-gnuabin32", "-std=gnu89", "-fsigned-char", "-fms-extensions", "-w",
                "-Umips", "-Ulinux", "-Uunix"]     # clang's own short names, which the game uses for its variables
# Tells clang that the processor drops tiny decimals (game_float_mode), so it never tests one as if it were a whole number.
DROPS_TINY = "-fdenormal-fp-math=preserve-sign"
GAME_CODE = ["-O2", DROPS_TINY, "-ffreestanding", "-fno-builtin", "-fno-math-errno", "-fno-vectorize", "-fno-slp-vectorize", "-ffp-contract=off",
             "-frounding-math", "-Xclang", "-fexperimental-strict-floating-point",      # makeSumsPlain in lower.cpp says why
             "-fno-strict-aliasing", "-fwrapv", "-fno-delete-null-pointer-checks", "-fno-strict-return",
             "-ftrivial-auto-var-init=zero", "-Wno-error=incompatible-pointer-types", "-Wno-error=int-conversion",
             "-Wno-error=incompatible-function-pointer-types", "-Wno-error=return-type"]
# For the watch on values that are read before they are set (docs/UNSET.md): nothing optimised, so every local has its place in memory.
WATCHED_CODE = ["-O1", "-Xclang", "-disable-llvm-passes", "-gline-tables-only",
                *(option for option in GAME_CODE if option not in ("-O2", "-ftrivial-auto-var-init=zero"))]
LOWERING = ["--floats=range"]     # the lowering tool's settings; docs/POINTERS.md compares the others
# Joining several decimals into one step is off: clang then adds -0 to numbers that were only copied, and the processor turns
# the tiny ones (whole numbers read as decimals, often) into 0.
MACHINE_CODE = ["-O2", "-ffp-contract=off", "-fno-vectorize", "-fno-slp-vectorize"]
LONG = re.compile(r"""("(?:\\.|[^"\\])*"|'(?:\\.|[^'\\])*')|\blong(?:\s+long)?\b""")   # quoted text stays as it is
# A wait made of empty instructions, in the two ways the game's C writes it
# The compiler the libraries were made with cuts a constant such as 0.7853981633974482 off after its 53rd binary digit (the 24th for 4 bytes)
# instead of taking the nearest: 19 of 19 constants of the arc tangent are so on the disc.
CUTS_CONSTANTS = "// cc: ee-gcc"
QUOTED_OR_DECIMAL = re.compile(r"""("(?:\\.|[^"\\])*"|'(?:\\.|[^'\\])*')|(?<![\w.])(\d+\.\d*(?:[eE][-+]?\d+)?|\.\d+(?:[eE][-+]?\d+)?|\d+[eE][-+]?\d+)([fF]?)(?![\w.])""")
SMALL_DECIMALS = re.compile(r"^\s*(?:static )?const float\b[^;]*;", re.M)      # the constants in it have 4 bytes, whatever their form
PAUSE = re.compile(r'''\basm\s*\{(?:\s|nop)*\}|__asm__ volatile\s*\("(?:\s|nop|\\n)*"\);''')
# How the original compiler finds a printf-like function's extra arguments; clang has its own way.
EXTRA_ARGUMENTS = re.compile(r"\(char \*\)__builtin_next_arg\((\w+)\) - \(__builtin_args_info\(2\) >= 8 \? 0 : "
                             r"\(8 - __builtin_args_info\(2\)\) \* 8\)")
FUNCTION = re.compile(r"^[^\s#;{}][^\n;{}]*\)\s*\{\n.*?^\}", re.M | re.S)
LINE_ROOM = re.compile(r"^(\s+(?:char|u8|unsigned char) \w+)\[(?:0x)?\w+\];", re.M)
ENGLISH_ROOM = 1024               # bytes for a line that a function puts together: more than the longest page of a file has
SPRINTF = "sprintf(char *, const char *, ...);"
INTERRUPTS_ON = '__asm__ volatile("sync.l; ei")'     # the end of an interrupt handler: a PC has no such interrupts
LARGER_TABLES, LARGER_TABLES_END = 0x0A000000, 0x0A100000       # GAME_LARGER_TABLES in runtime/game_memory.h
ADDRESS_NAME = re.compile(r"(?:D|func|jtbl)_([0-9A-F]{6,8})$")
SYMBOL = re.compile(r"^\s*(\w+)\s*=\s*0x([0-9A-Fa-f]+)\s*;", re.M)
# The game's programs. Some share memory, so one name can have two addresses: a program's own list wins, then the later here.
PROGRAMS = [name for name in ("insdnas", "nethttp", "netdnas", "netaq", "netwk", "demo", "single", "game", "submain", "main")
            if name == "main" or name in GAME.files]
# The start of a function in preprocessed C, up to its opening brace. In the oldest form the arguments' kinds stand before that, a line each.
NO_STATEMENT = r"(?!\s*(?:if|while|for|switch|else|return|do)\b)"
ARGUMENTS = r"\s*\([^;{}]*\)(?P<kinds>(?:\s*\n[ \t]*[A-Za-z_][^;{}()\n]*;)*)\s*\{"
FUNCTION_START = re.compile(rf"^(?![#\s}}]){NO_STATEMENT}[^\n;{{}}=]*?\b(\w+){ARGUMENTS}", re.M)


def run(command, **options):
    result = subprocess.run([str(c) for c in command], capture_output=True, text=True, **options)
    if result.returncode:
        sys.exit(f"failed: {' '.join(map(str, command))}\n{(result.stdout + result.stderr)[-3000:]}")
    return result.stdout


def in_parallel(work, items):
    """work(item) for every item, several at a time; the first failure stops the build."""
    with ThreadPoolExecutor(WORKERS) as pool:
        return list(pool.map(work, items))


def newer(target, *sources):
    return target.exists() and all(target.stat().st_mtime >= Path(s).stat().st_mtime for s in sources)


def write_if_changed(path, text):
    if not path.exists() or path.read_text() != text:
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(text)
    return path


def decomp():
    """The decompilation as it stood at the commit in port/decomp_commit.txt, unpacked into build/. The repository itself
    moves on while the port is built, and is never written to."""
    commit = (ROOT / "port/decomp_commit.txt").read_text().split()[0]
    folder, mark = FOR_BOTH / "decomp", FOR_BOTH / "decomp/.commit"
    if not mark.exists() or mark.read_text() != commit:
        subprocess.run(["rm", "-rf", folder], check=True)
        folder.mkdir(parents=True)
        archive = subprocess.Popen(["git", "-C", DECOMP_REPOSITORY, "archive", commit, "config", "include", "libraries", "src",
                                    "tools/folders.py"], stdout=subprocess.PIPE)
        subprocess.run(["tar", "-x", "-C", folder], stdin=archive.stdout, check=True)
        if archive.wait():
            sys.exit(f"gamecode: git could not give the decompilation's commit {commit}")
        mark.write_text(commit)
    return folder


def game_lists():
    """The folder of the decompilation's lists for this game."""
    return decomp() / "config" / GAME.boot_file


@cache
def all_functions():
    """(address, program, name) of every function in the original, by address."""
    rows = [line.split("\t") for line in (game_lists() / "functions.tsv").read_text().splitlines()[1:]]
    return sorted((int(row[1], 16), row[0], row[3]) for row in rows)


def symbol_files(program):
    names = GAME.main_names if program == "main" else [name.format(program) for name in GAME.other_names]
    return [file for file in (game_lists() / name for name in names) if file.exists()]


@cache
def unlisted_tables():
    """The tables of functions that no list has. The decompilation names each by its address: jtbl_23A96C."""
    text = "\n".join(file.read_text(errors="replace") for file in (decomp() / "include").rglob("*.h"))
    text += "\n".join(file.read_text(errors="replace") for file in (decomp() / "src").rglob("*.c"))
    return {name: name.split("_")[1] for name in re.findall(r"\bjtbl_[0-9A-F]{6,8}\b", text)}


@cache
def memory_of(program):
    """The addresses a program takes: from its start to that of the next program after its last function."""
    if program == "main":
        return range(0)
    start = GAME.files[program][1]
    last = max((address for address, owner, _ in all_functions() if owner == program), default=start)
    return range(start, min((address for _, address in GAME.files.values() if address > last), default=1 << 32))


def takes_the_place_of(other, program):
    """Whether the two programs are never in memory together."""
    ours, theirs = memory_of(program), memory_of(other)
    return other != program and max(ours.start, theirs.start) < min(ours.stop, theirs.stop)


@cache
def symbols_of(program):
    """Each name's address as this program sees it, in hexadecimal."""
    names = dict(unlisted_tables())
    for other in [p for p in PROGRAMS if p != program] + [program]:
        # A name that is an address is that address here, whatever has the name in a program that takes this one's place.
        gone = memory_of(other) if takes_the_place_of(other, program) else range(0)
        for file in symbol_files(other):
            for name, address in SYMBOL.findall(file.read_text()):
                its_own = ADDRESS_NAME.match(name)
                names[name] = its_own[1].zfill(8) if its_own and int(address, 16) in gone else address
    # The C leaves the zeros at the front of some of these names out. In a list a name that is an address can have another one: File 1's for File 2.
    names.update({f"{kind}_{number}": address for name, address in list(names.items()) for kind, number in re.findall(r"^(D|func|jtbl)_00(\w{6})$", name)
                  if int(number, 16) != int(address, 16)} if GAME.leaves_out else {})
    names.update({name: names.get(here, here.split("_")[-1]) for name, here in names_here().items()})
    names.update({name: f"{address:08X}" for name, address in larger_tables().items()})
    return names


def names_list(program):
    """The same as a file for the lowering tool: name<TAB>address."""
    return write_if_changed(BUILD / f"names-{program}.tsv", "".join(f"{n}\t{a}\n" for n, a in symbols_of(program).items()))


def refuse_borrowed_names():
    """A private variable of ours with the name of one of the game's would get that one's place in memory, and the two would write over each other."""
    theirs = {name for path in (decomp() / "config").glob("*/*symbol_addrs*.txt")
              for name in re.findall(r"^(\w+) = 0x", path.read_text(errors="replace"), re.M)}
    for path in sorted((ROOT / "port").rglob("*.c")):
        text = re.sub(r'/\*.*?\*/|"(?:\\.|[^"\\])*"', "", path.read_text(), flags=re.S)
        for line in re.findall(r"^static (?!inline)([^;{(]*)[;{]", text, re.M):
            for name in re.findall(r"(\w+)\s*(?:\[[^]]*\]\s*)*(?=,|=|$)", line.strip()):
                if name in theirs:
                    sys.exit(f"gamecode: {path.relative_to(ROOT)} calls a variable {name}, as the game calls one of its own: give it another name")


def lowering_tool():
    tool, source = FOR_BOTH / "tools/lower", ROOT / "tools/lower/lower.cpp"
    if not newer(tool, source):
        tool.parent.mkdir(parents=True, exist_ok=True)
        flags = run([LLVM / "bin/llvm-config", "--cxxflags", "--ldflags", "--libs"]).split()
        run([LLVM / "bin/clang++", "-O1", *flags, "-std=c++20", source, "-o", tool])
    return tool


def port_rows(table, game=GAME.number):
    """The rows of one of port/'s lists that hold for this game. One that begins with [1] or [2] is for that game alone."""
    rows = []
    for line in (ROOT / "port" / table).read_text().splitlines():
        only = re.match(r"\[([12])\] ", line)
        if line and not line.startswith("#") and (not only or int(only[1]) == game):
            rows.append(line[only.end() if only else 0:].split("\t"))
    return rows


@cache
def names_here():
    """port/names.tsv: {the name our C uses: this game's name}"""
    return {name: here for name, here, _ in port_rows("names.tsv")}


def functions_by_file(table):
    """One of port/'s lists of functions, by source file: replaced.tsv or shared_functions.tsv."""
    found = {}
    for file, *names in port_rows(table):
        names = [names_here().get(name, name) for name in names[:1]]
        found.setdefault(file_here(file, *names), []).extend(names)
    return found


# ---- What a game with files of its own needs (Game.leaves_out) ----------------------------------------------------------------------

@cache
def original_sources():
    """(program, file, whose) for all C of the decompilation that the port compiles; whose: "both" games' or this one's (its suffix)."""
    sys.path.insert(0, str(decomp() / "tools"))
    import folders
    files = [(program, file, whose) for program in GAME.programs for whose in (GAME.suffix, "both") for file in folders.sources(whose, program)
             if file.is_relative_to(decomp() / "src")]
    return files + [("main", decomp() / name, folders.owner(decomp() / name)) for name, *_ in port_rows("library_files.tsv")]


def preprocessed(source):
    """A C file, the game's or port/'s, with its headers read in and its version switches settled."""
    renamed = [f"-D{part}{name}={part}{here}" for name, here in names_here().items() for part in ("", "game_")] if source.is_relative_to(ROOT / "port") else []
    return run([CLANG, *GAME_MACHINE, "-nostdinc", f"-I{ROOT}/port/headers", "-Iinclude", "-I.", f"-I{ROOT}", f"-D{GAME.version}", "-DGAME_SIDE", *renamed,
                "-E", source], cwd=decomp())


@cache
def homes():
    """{function: its source files, one for each program that has it} for this game: its own file first, else the file of both games, unless
    the decompilation's build leaves the function out of that. Reads every file once, so it is asked for before several files are compiled at a time."""
    kept = BUILD / "homes.json"
    if newer(kept, __file__, FOR_BOTH / "decomp/.commit"):
        return json.loads(kept.read_text())
    listed = {(program, name) for _, program, name in all_functions()}
    skipped = {(program, line.split("#")[0].strip()) for program in GAME.programs for file in [game_lists() / f"{program}.shared_skip.txt"]
               if file.exists() for line in file.read_text().splitlines()}
    found, own = {}, {}
    sources = original_sources()
    for (program, file, whose), text in zip(sources, in_parallel(preprocessed, [file for _, file, _ in sources])):
        for name in (start[1] for start in FUNCTION_START.finditer(text)):
            if (program, name) in listed and (whose != "both" or (program, name) not in skipped):
                (found if whose == "both" else own)[program, name] = str(file.relative_to(decomp()))
    files = {}
    for (_, name), file in (found | own).items():
        files.setdefault(name, []).append(file)
    write_if_changed(kept, json.dumps(files))
    return files


def file_here(file, name=""):
    """The lists of port/ say where File 1 has a function. File 2 can have it in another file."""
    if not GAME.leaves_out or not name:
        return file
    here = homes().get(name, [])
    if file in here or not here and not file.endswith("_f1.c"):
        return file
    if len(here) != 1:
        sys.exit(f"gamecode: {name}, which a list in port/ has in {file}, is in {len(here)} files for {GAME.boot_file}: mark the row [1]")
    return here[0]


@cache
def only_other_games():
    """What our C in port/ has in place of, or in front of, functions that only the other game has."""
    def names(game):
        return {row[1] for table in ("replaced.tsv", "wrapped.tsv") for row in port_rows(table, game)}
    return names(3 - GAME.number) - names(GAME.number)


def left_out(text, path):
    """The functions of a file of both games that this game's original does not have from there, and ours for functions it does not have."""
    if path.endswith(f"_{GAME.suffix}.c"):
        return []
    if path.startswith("port/"):
        return [m[1] for m in FUNCTION_START.finditer(text) if m[1] in only_other_games()]
    if not GAME.leaves_out:
        return []
    starts = [m for m in FUNCTION_START.finditer(text) if not re.search(r"\b(?:static|inline)\b", m[0].split("(")[0])]
    listed = {name for _, _, name in all_functions()}
    # A library's function can have another name in its C than in the lists, so there only one that is known to be elsewhere goes.
    return [m[1] for m in starts if path not in homes().get(m[1], []) and (m[1] in listed or path.startswith("src/"))]


@cache
def corrections(table):
    """port/corrections.tsv or more_players.tsv: {source file: [(text there, right text)]}"""
    found = {}
    for file, wrong, right, _ in port_rows(table):
        found.setdefault(file, []).append((wrong.replace("\\n", "\n"), right.replace("\\n", "\n")))
    return found


@cache
def larger_tables():
    """port/larger.tsv: {name: its address}. The tables stand one after the other in the runtime's room for them."""
    places, following, inside = {}, LARGER_TABLES, []
    for name, size, *_ in port_rows("larger.tsv"):
        if size.startswith("="):
            inside.append((name, *size[1:].split("+")))
        elif size != "-":
            places[name] = following
            following += (int(size, 16) + 63) // 64 * 64
    if following > LARGER_TABLES_END:
        sys.exit("gamecode: port/larger.tsv asks for more than runtime/game_memory.h has for it")
    return places | {name: places[table] + int(further, 16) for name, table, further in inside}


@cache
def larger_texts():
    """port/larger.tsv: [(how the C declares a table, how it is declared now)]"""
    return [(there.replace("\\n", "\n"), now.replace("\\n", "\n")) for _, _, there, now, _ in port_rows("larger.tsv") if there]


@cache
def more_players_header():
    """What port/more_players.tsv's texts use, on one line, for the front of a file whose headers are read in already."""
    text = re.sub(r"/\*.*?\*/", "", (ROOT / "port/play/more_players.h").read_text(), flags=re.S)
    return " ".join(line for line in text.splitlines() if line and not line.startswith("#")) + "\n"


def corrected(text, source):
    for table in ("corrections.tsv", "more_players.tsv"):
        changes = corrections(table).get(source, [])
        for wrong, right in changes:
            if wrong not in text:
                sys.exit(f"gamecode: port/{table} corrects {source}, which does not have: {wrong}")
            text = text.replace(wrong, right)
        if changes and table == "more_players.tsv":
            text = more_players_header() + text
    for there, now in larger_texts():
        text = text.replace(there, now)
    return text


def with_printf_form(text):
    """Some files use sprintf without saying that it takes any number of arguments. The PS2 passes those like any others; a PC does not."""
    text = re.sub(r"\bsprintf\s*\(\s*\)\s*;", SPRINTF, text)
    declared = re.search(r"\bsprintf\s*\([^;{}]*\.\.\.\s*\)", text)
    return text if declared or not re.search(r"\bsprintf\s*\(", text) else f"int {SPRINTF}\n{text}"


def without_body(text, name, source):
    """The source with one function's body cut out: what is left declares it. The number of lines stays the same."""
    start = definition(text, name)
    if not start:
        sys.exit(f"gamecode: port/replaced.tsv names {name}, which {source} does not define")
    depth, end = 1, start.end()
    while depth:
        depth += {"{": 1, "}": -1}.get(text[end], 0)
        end += 1
    head = re.sub(r"\b(?:static|inline|asm|register)\b", "", start[0][:-1])
    if start["kinds"].strip():
        head = head[:head.index(name) + len(name)] + "()"
    return text[:start.start()] + head.rstrip() + ";" + "\n" * text[start.end():end].count("\n") + text[end:]


def behind_ours(text, name, source):
    """The source with one function renamed game_NAME: ours has the name, and every call goes to ours."""
    start = definition(text, name)
    if not start:
        sys.exit(f"gamecode: port/wrapped.tsv names {name}, which {source} does not define")
    head = re.sub(r"\b(?:static|inline)\b", "", start[0][:-1]).strip()
    return f"{text[:start.start()]}{head}; {re.sub(rf'\b{name}\b', f'game_{name}', head)} {{{text[start.end():]}"


def english_functions():
    """port/text_files.tsv: {source file: the functions that take English lines there}. The file calls them; it is not the one that has them."""
    return {file: ["strlen", "strcpy", "strcat", "sprintf", *more] for file, *more in port_rows("text_files.tsv")}


def with_english_lines(text, functions):
    """The source of port/text_files.tsv with the text functions exchanged for ours, which know the English lines, and with room for longer
    lines in each function."""
    text = re.sub(rf"\b({'|'.join(functions)})(?=\s*\()", r"line_\1", text)
    return FUNCTION.sub(lambda body: LINE_ROOM.sub(rf"\1[{ENGLISH_ROOM}];", body[0]), text)


def without_private_mark(text, name, source):
    """The source with one function open to other files, wherever it is declared or defined."""
    text, found = re.subn(rf"^static\b(?=[^\n;{{}}()]*\b{name}\s*\()", "", text, flags=re.M)
    if not found:
        sys.exit(f"gamecode: port/shared_functions.tsv names {name}, which is not private to {source}")
    return text


def cut_off(constant, digits):
    """A decimal constant as the libraries' compiler made it, with so many binary digits."""
    value = Fraction(constant)
    if value == 0:
        return "0.0"
    step = Fraction(2) ** (math.frexp(float(constant))[1] - digits)
    return float(value // step * step).hex()


def with_cut_constants(text):
    def cut(text, digits):
        return QUOTED_OR_DECIMAL.sub(lambda m: m[1] or cut_off(m[2], 24 if m[3] else digits) + m[3], text)
    small = SMALL_DECIMALS.sub(lambda m: cut(m[0], 24), text)        # hexadecimal now, so the next line leaves them
    return "".join(line if line.startswith("#") else cut(line, 53) for line in small.splitlines(True))


def step_names():
    """port/steps.txt and things.txt: the functions the port follows as they start."""
    return [row[0] for name in ("steps.txt", "things.txt") for row in port_rows(name)]


def definition(text, name):
    """Where a function's body starts, in preprocessed C: a match that ends with its opening brace, or None."""
    return re.search(rf"^(?!#){NO_STATEMENT}[^\n;{{}}]*\b{name}{ARGUMENTS}", text, re.M)


def kept_whole(text, name):
    """Stops clang from folding a function into its caller, where it could no longer be seen to start."""
    start = definition(text, name)
    return text[:start.start()] + "__attribute__((noinline)) " + text[start.start():] if start else text


def front_end(source, variant="", replaced=None, watched=False):
    """One C file, the game's or port/'s, as LLVM code for a machine with 4-byte pointers. A test may name a variant of its own that
    replaces other functions than port/replaced.tsv does. Watched: the game's files only, ours keep the usual code."""
    folder = decomp()
    path = source.relative_to(folder if source.is_relative_to(folder) else ROOT)
    out = BUILD / "front" / str(path.with_suffix(".bc")).replace("/", "__")
    watched = watched and source.is_relative_to(folder)
    out = out.with_stem(out.stem + variant + ("-watched" if watched else ""))
    replaced = functions_by_file("replaced.tsv").get(str(path), []) if replaced is None else replaced
    headers = [*(ROOT / "port").rglob("*.h"), *(ROOT / "platform").glob("*.h"), *(ROOT / "input").glob("*.h")]           # those that our C on the game's side reads
    shared = functions_by_file("shared_functions.tsv").get(str(path), [])
    wrapped = [] if variant else functions_by_file("wrapped.tsv").get(str(path), [])
    english = [] if variant else english_functions().get(str(path), [])
    recipe = write_if_changed(out.with_suffix(".recipe"), f"replaced: {' '.join(replaced)}\nshared: {' '.join(shared)}\n"
                              f"wrapped: {' '.join(wrapped)}\nenglish: {' '.join(english)}\n")
    if newer(out, source, __file__, recipe, ROOT / "port/steps.txt", ROOT / "port/things.txt", ROOT / "port/corrections.tsv",
             ROOT / "port/more_players.tsv", ROOT / "port/larger.tsv", *headers):
        return out
    text = with_printf_form(corrected(preprocessed(source), str(path)))
    for name in left_out(text, str(path)):
        if name not in replaced:
            text = without_body(text, name, path)
    for name in replaced:
        text = without_body(text, name, path)
    for name in shared:
        text = without_private_mark(text, name, path)
    for name in wrapped:
        text = behind_ours(text, name, path)
    if english:
        text = with_english_lines(text, english)
    for name in step_names():
        text = kept_whole(text, name)
    text = PAUSE.sub("{}", text)
    text = text.replace(INTERRUPTS_ON, "")
    text = EXTRA_ARGUMENTS.sub(r"({ __builtin_va_list extra; __builtin_va_start(extra, \1); (char *)extra; })", text)
    # The original compiler's long has 8 bytes. No machine clang knows has that beside 4-byte pointers.
    text = "".join(line if line.startswith("#") else LONG.sub(lambda m: m[1] or "long long", line) for line in text.splitlines(True))
    if source.read_text(errors="replace").startswith(CUTS_CONSTANTS):
        text = with_cut_constants(text)
    single = out.with_suffix(".i")
    single.write_text(text)
    run([CLANG, *GAME_MACHINE, *(WATCHED_CODE if watched else GAME_CODE), "-emit-llvm", "-c", single, "-o", out])
    return out


def original_settings():
    """The old port's translator's settings for the original program, without that port's own changes to the game (its hooks)."""
    text = re.sub(r'(?m)^(overrides = .*|"0x[0-9a-f]+" = ".*)$', "", (OLD_PORT / GAME.old_port_settings).read_text())
    return write_if_changed(BUILD / "oracle/original.toml", text)


def windows_headers(system):
    if not system.startswith("windows"):
        return []
    return ["-isystem", Path(run(["x86_64-w64-mingw32-gcc", "-print-sysroot"]).strip()) / "x86_64-w64-mingw32/include"]


def defined_functions(file, everything=False):
    """The functions a compiled file holds; with everything, also those private to it."""
    options = [] if everything else ["--extern-only"]
    lines = run([LLVM / "bin/llvm-nm", "--defined-only", *options, file]).splitlines()
    return [line.split()[-1] for line in lines if line.split()[-2] in ("Tt" if everything else "T")]


def object_lists(files, fronts):
    """Where the objects of the game's data begin, a list for each program: what it finds in memory beside its own. The lowering tool's --objects."""
    own = {program: set() for program in {p for p, _ in files}}
    for (program, _), front in zip(files, fronts):
        addresses = symbols_of(program)
        for line in run([LLVM / "bin/llvm-nm", "--defined-only", "--extern-only", front]).splitlines():
            kind, name = line.split()[-2:]
            address = addresses.get(name) or (name[2:] if re.fullmatch(r"D_[0-9A-F]{8}", name) else None)
            if kind not in "TW" and address:
                own[program].add(int(address, 16))
    lists = {}
    for program in own:
        seen = {"main", "submain", program} | ({"game"} if program in ("single", "netaq") else set())
        lists[program] = write_if_changed(BUILD / f"objects-{program}.txt",
                                          "".join(f"{a:08X}\n" for a in sorted(set().union(*(own.get(p, set()) for p in seen)))))
    return lists


def lowered_object(system, program, front, folder, inside, options=LOWERING, objects=None):
    """Machine code for one system, from what front_end made."""
    tool, names = lowering_tool(), names_list(program)
    folder.mkdir(parents=True, exist_ok=True)
    code, made = folder / f"{front.stem}.bc", folder / f"{front.stem}.o"
    if objects:
        options = [*options, "--objects", objects]
    if not newer(made, front, tool, names, inside, *([objects] if objects else [])):
        triple = SYSTEMS[system][0].split("=")[1]
        run([tool, "--names", names, "--inside", inside, "--triple", triple, *options, front, code])
        run([CLANG, *SYSTEMS[system], *MACHINE_CODE, "-c", code, "-o", made])
    return made
