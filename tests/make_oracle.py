#!/usr/bin/env python3
"""Picks the original machine code of the trial's functions out of the old port's translation, for tests/compare.c.

    make_oracle.py GENERATED_FOLDER FUNCTIONS SHARED ALL_FUNCTIONS OUT.c

FUNCTIONS has one line for each: program<TAB>hex address<TAB>name; ALL_FUNCTIONS is the decompilation's functions.tsv.
SHARED has the same form: functions outside the trial (vector maths, copying, text) that both sides run in the original, with
everything they call. The old port's translator (recomp.py) has written the
original's instructions out as C, one step for each instruction. Here each wanted function is copied as it stands. A call to
any other function goes to oracle_outside(), as the lowered C's calls do, so both sides see the same outside world. The output
is made from the game's code: it stays in build/.
"""
import re
import sys
from pathlib import Path

START = re.compile(r"^void ((?:f|[a-z]+)_([0-9a-f]{8}))\(Ps2Cpu\* c\)\n\{\n", re.M)
CALL = re.compile(r"\b((?:f|[a-z]+)_([0-9a-f]{8}))\(c\)")


def bodies(folder):
    found = {}
    for file in sorted(Path(folder).glob("code_*.c")):
        text = file.read_text()
        starts = list(START.finditer(text))
        for i, m in enumerate(starts):
            end = starts[i + 1].start() if i + 1 < len(starts) else len(text)
            found[m[1]] = text[m.start():end]
    return found


def main():
    folder, wanted_file, shared_file, starts_file, out = sys.argv[1:]
    code = bodies(folder)

    def read_list(file):
        found = {}
        for line in Path(file).read_text().splitlines():
            program, address, name = line.split("\t")
            key = ("f" if program == "main" else program) + "_" + address.lower().zfill(8)
            if key not in code:
                sys.exit(f"make_oracle: the translation has no function at {address} ({program}, {name})")
            found[key] = name
        return found

    wanted, shared = read_list(wanted_file), read_list(shared_file)
    # The translator splits a few functions at a place that is no function's start. Such a part belongs to its function.
    starts = {tuple(line.split("\t")[:2]) for line in Path(starts_file).read_text().splitlines()}
    queue = list(wanted)
    for key in queue:
        for m in CALL.finditer(code[key]):
            program = "main" if m[1].startswith("f_") else m[1][:-9]
            if (program, m[2].upper()) not in starts and m[1] not in wanted:
                wanted[m[1]] = "part"
                queue.append(m[1])
    called = {m[1] for key in wanted for m in CALL.finditer(code[key])} - set(wanted)
    # The shared functions and all they call are copied under names of their own, so a call between two of them is not taken for
    # a call from the trial to the outside.
    closure = list(shared)
    for key in closure:
        closure += {m[1] for m in CALL.finditer(code[key])} - set(closure)
    lines = ['#include "ps2/recomp.h"', "void oracle_outside(Ps2Cpu* c, u32 address);"]
    lines += [f"void {k}(Ps2Cpu* c);" for k in sorted(wanted)]
    lines += [f"static void {k}(Ps2Cpu* c) {{ oracle_outside(c, 0x{k[-8:]}u); }}" for k in sorted(called)]
    lines += [code[k] for k in wanted]
    lines += [f"static void s_{k}(Ps2Cpu* c);" for k in closure]
    lines += ["static " + CALL.sub(r"s_\1(c)", code[k].replace(f"{k}(Ps2Cpu* c)", f"s_{k}(Ps2Cpu* c)", 1)) for k in closure]
    lines += ["const struct { u32 address; Ps2Function code; } oracle_shared[] = {"]
    lines += [f"    {{0x{k[-8:]}u, s_{k}}}," for k in sorted(shared, key=lambda k: k[-8:])]
    lines += ["};", f"const u32 oracle_shared_count = {len(shared)};"]
    lines += ["const struct { u32 address; Ps2Function code; } oracle_functions[] = {"]
    lines += [f"    {{0x{k[-8:]}u, {k}}}," for k in sorted(wanted, key=lambda k: k[-8:])]
    lines += ["};", f"const u32 oracle_function_count = {len(wanted)};", ""]
    Path(out).write_text("\n".join(lines))


main()
