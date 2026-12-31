#!/usr/bin/env python3
"""The tests of our versions of the graphics programs (drawing/mesh_programs.c), with meshes of the player's disc.

    python3 -I tools/meshes.py           a part of the meshes; tools/port.py test runs this
    python3 -I tools/meshes.py all       every mesh, in parts; about a minute

The game's own C draws each mesh, with a camera, lights and bones of the test's choosing. What it would send to the PS2 goes to the original
graphics programs, run by the old port's vector processor, and to ours. Every corner that comes out is compared. Then the shader does the same corners
on the graphics card, without a window, and is compared with ours (tests/shader_test.m).
"""
import os
import subprocess
import sys
from pathlib import Path

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
import gamecode  # noqa: E402
import graphics_programs  # noqa: E402
import port  # noqa: E402
import shaders  # noqa: E402
from gamecode import BUILD, CLANG, DISC, OLD_PORT, ROOT, newer, run, write_if_changed  # noqa: E402

FOLDER = BUILD / "meshes"
SYSTEM = "mac-arm64"
# Files of the game that this test compiles with other functions left out than the port does: tests/meshes/ takes the queue's place, and the
# program that shows what the original sends has the engine's own mesh calls.
TEST_QUEUE = {"src/engine/drawing/dmaq.c": ["DmaQueue_AddChain", "flPS2DmaAddQueue"]}
ORIGINAL_MESHES = {**TEST_QUEUE, "src/engine/models_and_animation/mesh_packets.c": [], "src/engine/drawing/ingame.c": ["Shadow_DrawQueued", "open_shadow_packet", "Shadow_LayBufferOverScreen", "draw_drop_shadow", "Shadow_DrawStripVolume"]}
OUR_MESHES = ("port/drawing/meshes.c", "port/drawing/room.c")
PARTS = 16                         # of all meshes
SHORT_PARTS = (0, 1, 5)             # the ones the short test takes; between them they have all thirteen programs


def original_programs():
    made = BUILD / "original_programs/original_programs"
    if not newer(made, *(ROOT / "tests/original_programs").iterdir()):
        run(["cmake", "-S", ROOT / "tests/original_programs", "-B", made.parent, "-G", "Ninja", "-DCMAKE_BUILD_TYPE=Release",
             f"-DOLD_PORT={OLD_PORT}"])
        run(["ninja", "-C", made.parent, "-j4"])
    return made


def drawing_program(name, own):
    """The port with its drawing lists handed to tests/meshes/. `own`: the game's files that differ from the port's, by path."""
    folder = FOLDER / name
    own_code, port_code = folder / "code", port.OUT / SYSTEM / "game"
    own_code.mkdir(parents=True, exist_ok=True)
    ours = [port.compile_ours(SYSTEM, source, folder, []) for source in [*port.our_sources(SYSTEM), *port.english_words(), ROOT / "tests/meshes/meshes_test.c"]]
    natives = port.native_names(ours)
    ours.append(port.compile_ours(SYSTEM, port.write_lists(natives, folder), folder, []))
    objects = [("main", gamecode.front_end(ROOT / "tests/meshes/draw_mesh.c"), own_code)]     # (program, LLVM code, folder for its machine code)
    for program, file in port.game_files():
        path = str(file.relative_to(gamecode.decomp() if file.is_relative_to(gamecode.decomp()) else ROOT))
        if path in own:
            objects.append((program, gamecode.front_end(file, f"-{name}", own[path]), own_code))
        elif path not in OUR_MESHES or own is not ORIGINAL_MESHES:
            objects.append((program, gamecode.front_end(file), port_code))
    inside = {name for _, front, _ in objects for name in gamecode.defined_functions(front)} | set(natives)
    lists = {own_code: write_if_changed(folder / "inside.txt", "\n".join(sorted(inside)) + "\n"), port_code: port.OUT / "inside.txt"}
    options = [*gamecode.LOWERING, "--announce", port.OUT / "steps.txt", "--program"]
    made = gamecode.in_parallel(
        lambda item: gamecode.lowered_object(SYSTEM, item[0], item[1], item[2], lists[item[2]], [*options, item[0]]), objects)
    return port.link(SYSTEM, [*ours, *made], folder, name)


def comparing_program():
    program = FOLDER / "programs-test"
    sources = [ROOT / "tests/programs_test.c", ROOT / "drawing/mesh_programs.c", ROOT / "drawing/mesh_cut.c"]
    if not newer(program, *sources, *(ROOT / "drawing").glob("*.h")):
        run([CLANG, *port.OUR_CODE, "-ffp-contract=off", "-frounding-math", *sources, "-o", program])
    return program


def shader_program():
    """The comparison of the shader with our C, on this Mac's graphics card."""
    program, text = FOLDER / "shader-test", FOLDER / "corners.comp.metal"
    sources = [ROOT / "tests/shader_test.m", ROOT / "drawing/mesh_programs.c", ROOT / "drawing/mesh_cut.c"]
    shaders_read = [ROOT / "tests/shaders/corners.comp", *(ROOT / "drawing/shaders").glob("*.glsl")]
    if not newer(text, *shaders_read, shaders.__file__):
        shaders.metal_text(shaders_read[0], FOLDER)
        text.touch()
    if not newer(program, *sources, *(ROOT / "drawing").glob("*.h")):
        run([CLANG, *port.OUR_CODE, *port.APPLE_CODE, *sources, *port.FRAMEWORKS, "-o", program])
    return program, text


def model_lines():
    """The models as tests/meshes/meshes_test.c reads them. One that the disc holds twice counts once."""
    lines, seen = [], set()
    for model, kind, programs in graphics_programs.scan():
        if model.data not in seen and programs:
            seen.add(model.data)
            lines.append(f"{model.start} {len(model.data)} {kind.settings or 0:x} 0 {programs[-1][0] + 1}\n")
    return lines


def compare(parts):
    """For each of these parts of all meshes: its number, whether ours are the same as the original's, and the totals."""
    FOLDER.mkdir(parents=True, exist_ok=True)
    port.build(SYSTEM)
    sending, listing = drawing_program("original", ORIGINAL_MESHES), drawing_program("ours", TEST_QUEUE)
    original, judge, lines = original_programs(), comparing_program(), model_lines()
    shader_judge = shader_program()
    disc = (DISC / "disc.iso").resolve()
    chosen, sent, came, ours = (FOLDER / name for name in ("models.txt", "sent.bin", "came.bin", "ours.bin"))
    for part in parts:
        chosen.write_text("".join(lines[part::PARTS]))
        for program, file in ((sending, sent), (listing, ours)):
            run([*program, "--disc", disc, "--fast", "--fixed-clock", "--no-window"],
                env={**os.environ, "MESHES_LIST": str(chosen), "MESHES_OUT": str(file), "MESHES_DISC": str(disc)})
        run([original, sent, came])
        result = subprocess.run([str(judge), str(sent), str(came), str(ours)], capture_output=True, text=True)
        shader = subprocess.run([str(shader_judge[0]), str(shader_judge[1]), str(ours)], capture_output=True, text=True)
        for file in (sent, came, ours):
            file.unlink()
        yield part, result.returncode == 0 and shader.returncode == 0, (result.stdout + result.stderr + shader.stdout + shader.stderr).strip()


def main():
    if sys.argv[1:] not in ([], ["all"]):
        sys.exit(__doc__)
    good = True
    for part, fine, text in compare(range(PARTS) if sys.argv[1:] else SHORT_PARTS):
        print(f"part {part + 1} of {PARTS}: {'the same' if fine else 'DIFFERENT'}\n{text}", flush=True)
        good &= fine
    sys.exit(not good)


if __name__ == "__main__":
    main()
