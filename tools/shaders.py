"""Turns each shader (drawing/shaders/, one GLSL text) into the forms the graphics systems take, as C data in shaders.h.

qsb does the work: Qt's shader tool, which holds the usual open converters (glslang and SPIRV-Cross). It can also make the DirectX
(--hlsl) and OpenGL (--glsl) forms that stage 7 needs."""
import os
import re
import sys
from pathlib import Path

from gamecode import ROOT, newer, run, write_if_changed

QSB = os.environ.get("QSB", "/opt/homebrew/bin/qsb")
METAL_VERSION, VULKAN_VERSION = 22, 100       # the numbers qsb knows them by: Metal 2.2 (macOS 10.15), and SPIR-V 1.0
FOLDER = ROOT / "drawing/shaders"


def text_lines(text):
    escaped = (line.replace("\\", "\\\\").replace('"', '\\"') for line in text.splitlines())
    return "\n".join(f'    "{line}\\n"' for line in escaped)


def words(data):
    numbers = [f"0x{int.from_bytes(data[i:i + 4], 'little'):08x}" for i in range(0, len(data), 4)]
    return "\n".join("    " + ", ".join(numbers[i:i + 10]) + "," for i in range(0, len(numbers), 10))


def form(pack, kind, version, out):
    run([QSB, "-x", f"{kind},{version}", "-o", out, pack])
    return out.read_bytes()


def metal_text(source, folder):
    pack = folder / f"{source.name}.qsb"
    run([QSB, "--msl", METAL_VERSION, "-o", pack, source])
    return form(pack, "msl", METAL_VERSION, folder / f"{source.name}.metal").decode()


# Where drawing/metal.m puts the blocks of data. The converter numbers them in the order of their first use, so a line moved in a shader can swap two of them.
VERTEX = {"mesh": ("Bones", "Constants"), "mesh_lamps": ("Bones", "Lamps", "Constants"), "mesh_seen_by_flash": ("Bones", "Lamps", "Constants")}
FRAGMENT = ("Constants", "Lamps")


def check_places(source, metal):
    places = [name for _, name in sorted((int(place), name) for name, place in re.findall(r"constant (\w+)& \w+ \[\[buffer\((\d+)\)\]\]", metal[metal.index("main0("):]))]
    wanted = VERTEX.get(source.stem, ()) if source.suffix == ".vert" else FRAGMENT[:len(places)] if source.stem.startswith("mesh") else places
    if places != list(wanted):
        sys.exit(f"shaders: Metal would have {source.name} take its blocks in the order {places}, but metal.m gives {list(wanted)}")


def check_textures(source, metal):
    """Textures are numbered in the order of their first use as well, but metal.m gives them by the numbers in the shader."""
    text = re.sub(r'#include "([\w.]+\.glsl)"', lambda piece: (FOLDER / piece[1]).read_text(), source.read_text())
    wanted = {name: int(number) for number, name in re.findall(r"layout\((?:set = 0, )?binding = (\d+)\) uniform sampler2D (\w+)", text)}
    for name, number in re.findall(r"(\w+) \[\[texture\((\d+)\)\]\]", metal[metal.index("main0("):]):
        if wanted.get(name, int(number)) != int(number):
            sys.exit(f"shaders: Metal would have {source.name} take {name} as texture {number}, but it is number {wanted[name]}: read them in that order")


def write_header(folder):
    """folder/shaders.h; each shader as shape_vert_metal (text) and shape_vert_vulkan (SPIR-V)."""
    header, sources = folder / "shaders.h", sorted(FOLDER.iterdir())
    others = (ROOT / "third_party/smaa").iterdir()
    if newer(header, *sources, *others, __file__):
        return header
    parts = ["// Written by tools/shaders.py from drawing/shaders/.", "#pragma once", "#include <stdint.h>", "#ifdef __APPLE__"]
    vulkan = []
    for source in sources:
        if source.suffix == ".glsl":          # a piece that the others take in
            continue
        name = source.name.replace(".", "_")
        pack = folder / f"{name}.qsb"
        run([QSB, "--msl", METAL_VERSION, "-o", pack, source])
        metal = form(pack, "msl", METAL_VERSION, folder / f"{name}.metal").decode()
        check_places(source, metal)
        check_textures(source, metal)
        parts.append(f"static const char {name}_metal[] =\n{text_lines(metal)};")
        vulkan.append(f"static const uint32_t {name}_vulkan[] = {{\n{words(form(pack, 'spirv', VULKAN_VERSION, folder / f'{name}.spirv'))}\n}};")
    write_if_changed(header, "\n".join([*parts, "#else", *vulkan, "#endif", ""]))
    header.touch()
    return header
