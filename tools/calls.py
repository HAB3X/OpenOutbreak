"""Calls in the game's C that give a function fewer arguments than it takes, or take an answer from one that gives none.

The original's machine code gets away with it: the function finds what happened to be left in the processor's register. A PC finds
something else, and nothing stops. The C shows such a call where a file declares the function without its arguments. port/corrections.tsv
gives each one what the original's register holds there; this finds any that is left. Many calls go through a table of functions on the disc:
there every function of the table is looked at.

An answer is lost where the C calls a function `void` that hands on another's answer, while a file elsewhere asks for it.
"""
import bisect
import itertools
import re
import struct

import gamecode
import trial
from gamecode import run

# Calls and answers that do no harm: (caller, function called), and why
HARMLESS = {
    ("Game_UpdateFrame", "Script_Update"): "the argument is handed on to Script_UpdateDelayedFlags, which does not use it",
    ("Msg_PlayQueued", "Msg_ShowNext"): "it does not use the argument",
    ("Tex_CreateFromTim2", "plTIM2GetMipmapTextureNum"): "it does not use the second argument",
    ("Tex_CreateFromTim2", "plTIM2SetPaletteContextFromImage"): "it does not use the third argument",
    ("Session_RunFrameStart", "func_00821D60"): "online only: the function of another program at the same address is meant",
    ("HddInstall_RunPage", "abort_hdd_install"): "only with a hard disk, which the port has not",
    ("Enemy60_RunHiddenAction", "Licker_StartFall"): "not of its table, which has two steps; the next table has no name to end it",
    ("DrawCb_ResetAndRun", "Timer_Draw"): "it does not use the argument",
    # File 2
    ("Actor_RunDash", "Enemy32_CheckWallAhead"): "it does not use the one left out",
    ("Char_RunHurtStep", "Char_StepStruckOnly"): "it does not use the second argument",
    ("Char_RunHurtStep", "f2_func_0059F8D0"): "it does not use the second argument",
    ("Char_StartReaction", "Npc_StartAction1AtSelectedStep"): "it is only in the table for reactions 13 and 14, for which it sets the argument itself",
    ("Player_Step", "Npc_StartAction1AtSelectedStep"): "not of its table; the next table has no name to end it",
    ("GamePhase_ChangeRoom", "Sound_PlayHealthStateF2"): "it does not use the second argument and sets the third itself",
    ("Item_UsePickedSlot", "Char_IsBusyForItem"): "it does not use the second argument",
    ("Weapon_RollBonus", "roll_eight_chances"): "it does not use the one left out",
    ("func_00566DA0", "RoomItem_SendRemove"): "it uses the first argument only",
    ("Boot_RunStep", "Boot_SequenceStep"): "its own caller asks for no answer",
    ("Effect_ReleaseMovieF2", "release_effect_movie"): "no caller asks for an answer",
}


def outer_parts(text):
    """Splits at the commas that are in no brackets."""
    parts, depth, part = [], 0, ""
    for letter in text:
        depth += (letter in "([{<") - (letter in ")]}>")
        if letter == "," and depth == 0:
            parts.append(part)
            part = ""
        else:
            part += letter
    return [p for p in [*parts, part] if p.strip()]


DEFINED = re.compile(r"^define (.*?)@(\w+)\((.*?)\)(?: local_unnamed_addr| #| \{)", re.M)
CALLED = re.compile(r"call .*?@(\w+)\((.*)\)")
CALLED_BY_ADDRESS = re.compile(r"call [^@(]*?(%[\w.]+)\((.*)\)")
ANSWERED = re.compile(r"^\s+(%[\w.]+) = (?:\w+ )?call [^@\n]*@(\w+)\(", re.M)
BODY = re.compile(r"^define [^\n]*?@(\w+)\([^\n]*\{\n(.*?)^\}", re.M | re.S)
SET = re.compile(r"\s+(%[\w.]+) = (.*)")
LOADED = re.compile(r"load ptr, ptr (%[\w.]+|@\w+)")
PLACE = re.compile(r"getelementptr [^@%]*ptr (%[\w.]+|@\w+)")
LONGEST_TABLE = 4096             # bytes, where no later name ends it


class Tables:
    """The tables of functions in the game's programs, as the disc has them."""

    def __init__(self, functions):
        self.places = {name: int(address, 16) for name, address in (line.split("\t") for line in gamecode.names_list("game").read_text().splitlines())}
        self.functions = {self.places[name]: name for name in functions if name in self.places}
        self.starts = sorted(set(self.places.values()))
        self.images = [line.split(" ", 3) for line in trial.program_images().read_text().splitlines()]
        self.images = [(int(a, 16), int(o, 16), int(s, 16), open(f, "rb").read()) for a, o, s, f in self.images]

    def words(self, start):
        """The numbers from there to the next thing that has a name."""
        after = bisect.bisect_right(self.starts, start)
        end = self.starts[after] if after < len(self.starts) else start + LONGEST_TABLE
        for address, offset, size, data in self.images:
            if address <= start < address + size:
                count = (min(end, start + LONGEST_TABLE, address + size) - start) // 4
                return struct.unpack_from(f"<{count}I", data, offset + start - address)
        return ()

    def reached(self, name, depth):
        """The functions that `depth` steps from pointer to pointer lead to, from the table of this name."""
        starts = {self.places[name]} if name in self.places else set()
        for _ in range(depth - 1):
            starts = {word for start in starts for word in self.words(start) if word and word not in self.functions}
        return {self.functions[word] for start in starts for word in self.words(start) if word in self.functions}


def table_of(value, set_to):
    """(the named table a function's address was read from, over how many pointers), or None."""
    depth = 0
    while value in set_to or value.startswith("@"):
        if value.startswith("@"):
            return (value[1:], depth) if depth else None
        if found := LOADED.search(set_to[value]):
            depth += 1
        elif not (found := PLACE.search(set_to[value])):
            return None
        value = found[1]
    return None


def as_written(front):
    """The file as LLVM code before clang improves it. Afterwards an argument that is left out can no longer be told where the called function is in the
    same file: clang has put an empty one in its place."""
    return run([gamecode.CLANG, *gamecode.GAME_MACHINE, *gamecode.GAME_CODE, "-Xclang", "-disable-llvm-passes", "-S", "-emit-llvm", front.with_suffix(".i"),
                "-o", "-"])


def left_out(fronts):
    """["CALLER in FILE gives FUNCTION 1 of its 2 arguments"] over the compiled files."""
    texts = gamecode.in_parallel(lambda front: (front.stem, run([gamecode.LLVM / "bin/llvm-dis", "-o", "-", front])), fronts)
    written = gamecode.in_parallel(lambda front: (front.stem, as_written(front)), fronts)
    shared, own = {}, {}
    for file, text in texts:
        for how, name, arguments in DEFINED.findall(text):
            count = len([a for a in outer_parts(arguments) if "..." not in a])
            if "internal" in how.split():
                own[file, name] = count
            else:
                shared[name] = count
    found, tables = [], Tables(shared)
    # The tables show only in the improved code, where an address is read straight from its place.
    for (file, text), looks_at_tables in [*zip(texts, itertools.repeat(True)), *zip(written, itertools.repeat(False))]:
        caller, set_to = "", {}
        for line in text.splitlines():
            if line.startswith("define "):
                caller, set_to = DEFINED.match(line)[2] if DEFINED.match(line) else caller, {}
            if assigned := SET.match(line):
                set_to[assigned[1]] = assigned[2]
            if " call " not in line:
                continue
            called = []
            if looks_at_tables and (by_address := CALLED_BY_ADDRESS.search(line)):
                given, table = len(outer_parts(by_address[2])), table_of(by_address[1], set_to)
                called = tables.reached(*table) if table else []
            elif call := CALLED.search(line):
                given, called = len(outer_parts(call[2])), [call[1]]
            for name in called:
                takes = own.get((file, name), shared.get(name, 0))
                if given < takes and (caller, name) not in HARMLESS:
                    found.append(f"{caller} in {file.split('__')[-1]}.c gives {name} {given} of its {takes} arguments")
    return sorted(set(found))


def lost_answers(fronts):
    """["CALLER in FILE takes an answer from FUNCTION, which gives none"] over the compiled files."""
    texts = gamecode.in_parallel(lambda front: (front.stem, run([gamecode.LLVM / "bin/llvm-dis", "-o", "-", front])), fronts)
    silent = {name for _, text in texts for how, name, _ in DEFINED.findall(text) if how.split()[-1] == "void" and "internal" not in how.split()}
    found = set()
    for file, text in texts:
        for caller, body in BODY.findall(text):
            for answer, name in ANSWERED.findall(body):
                if name in silent and (caller, name) not in HARMLESS and len(re.findall(re.escape(answer) + r"(?![\w.])", body)) > 1:
                    found.add(f"{caller} in {file.split('__')[-1]}.c takes an answer from {name}, which gives none")
    return sorted(found)
