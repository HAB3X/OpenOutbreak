"""Where the game keeps things in its memory, for our side's C: game_addresses.h, one for each game.

Our C writes ADDRESS_gPlayers for the address of a name of the game, SIZE_Character for a record's size, and OFFSET_Character__ctrl__cur for how far into
the record its ctrl.cur is. Addresses come from the decompilation's lists, the others from its headers, as the game's own C sees them.
"""
import re

import gamecode
from gamecode import BUILD, CLANG, GAME_MACHINE, ROOT, decomp, run, write_if_changed

HEADERS = ("character.h", "enemy.h", "item.h", "game.h", "scene.h")
FOLDER = BUILD / "port"


def write():
    text = "".join(source.read_text() for source in [*sorted(ROOT.glob("platform/*.c")), *sorted(ROOT.glob("drawing/*.c")), ROOT / "tests/original/main.cpp"])
    symbols = gamecode.symbols_of("main")
    if gamecode.GAME.number == 1:                # a name such as D_0023BA98 is the address there; File 2's lists say where its own twin is
        symbols = {name: name[2:] for name in re.findall(r"\bADDRESS_(D_[0-9A-F]+)\b", text)} | symbols
    values = {f"ADDRESS_{name}": int(symbols[name], 16) for name in sorted(set(re.findall(r"\bADDRESS_(\w+)", text)))}
    asked = {name: f"sizeof({record})" for name, record in re.findall(r"\b(SIZE_(\w+))", text)}
    asked |= {name: f"__builtin_offsetof({record}, {member.replace('__', '.')})" for name, record, member in re.findall(r"\b(OFFSET_([A-Za-z0-9]+)__(\w+))", text)}
    source = write_if_changed(FOLDER / "places.c", "".join(f'#include "{header}"\n' for header in HEADERS) +
                              "".join(f"const unsigned {name} = {asked[name]};\n" for name in sorted(asked)))
    code = run([CLANG, *GAME_MACHINE, "-Iinclude", "-I.", f"-D{gamecode.GAME.version}", "-S", "-emit-llvm", source, "-o", "-"], cwd=decomp())
    values |= {name: int(value) for name, value in re.findall(r"^@(\w+) = .*constant i32 (\d+)", code, re.M) if name in asked}
    return write_if_changed(FOLDER / "game_addresses.h", "enum {\n" + "".join(f"    {name} = 0x{value:X},\n" for name, value in values.items()) + "};\n")
