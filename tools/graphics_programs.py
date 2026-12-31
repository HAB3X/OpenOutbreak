#!/usr/bin/env python3
"""Which of the game's graphics programs its models ask for: counted over every model on the player's disc.

    python3 -I tools/graphics_programs.py            the count, by kind of model
    python3 -I tools/graphics_programs.py files N    the files that ask for program N (hexadecimal, as in port/graphics_programs.tsv)

The game picks a program once, as a mesh is loaded, from its drawing settings and its form (Vu1_SelectProgram). A mesh without settings of
its own is loaded under those the game had last: the loader's, or those of the mesh before it. No code picks a program in any other way
(docs/ROOMS.md).
"""
import re
import sys
from collections import Counter, namedtuple
from pathlib import Path

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
import model_files  # noqa: E402
from gamecode import DISC, ROOT, decomp  # noqa: E402

# Bits of the game's settings (flSystemRenderState)
MATERIAL, CULL, VIEW, SCROLL, FOG, FADE = 2, 0x20, 0x80, 0x4000, 0x8000, 0x20000
LIT = 0x800                        # one direction light and two point lights
CHARACTER = MATERIAL | LIT | FOG | FADE | SCROLL

Kind = namedtuple("Kind", "title loader names section settings")
# What the game loads from each bundle, the function that does, and the settings it does that under (charload.c, enemyload.c,
# nbd_loading.c). None: whatever the load before left. An effect's file in romdata.afs is a copy of a scenario's.
KINDS = (
    Kind("rooms", "load_room_nbd_bundle", r"r\d{7}", 1, None),
    Kind("room effects", "load_room_nbd_bundle", r"r\d{7}", 3, FADE),
    Kind("items", "load_room_object_model", r"objs\d\d", 1, CHARACTER | CULL),
    Kind("effects", "load_scenario_effects", r"ef\d\d", 1, MATERIAL | SCROLL),
    Kind("cutscene effects", "Msg_LoadSceneEffects", r"def\d\d", 1, MATERIAL | SCROLL),
    Kind("cutscene objects", "load_slot_small_model", r"obj\d\d_\d\d_\w_\d+", 1, MATERIAL | LIT | FOG | VIEW),
    Kind("characters", "load_actor_nbd_textures_and_model", r"[eh]?p\d\d(_\d\d)?", 1, CHARACTER),
    Kind("what characters hold", "load_actor_nbd_textures_and_model", r"hp\d\d", 5, CHARACTER),
    Kind("other people", "load_slot_character_model", r"h?n_?\d+", 1, CHARACTER),
    Kind("enemies", "load_thing_slot_model", r"h?e\d\d(_\d\d)?", 1, CHARACTER),
    Kind("what others hold", "load_held_item_model_file", r"h[nep]_?\d+(_\d\d)?_n", 1, CHARACTER),
)
NOT_LOADED = ("de01.amo",)         # a loose model file: the game reads those only when its archives are off
NONE = "none"
NOBODY = "nobody"


def kind_of(model):
    name = model.file.name.lower().split("/")[-1]
    if name in NOT_LOADED:
        return None
    found = [kind for kind in KINDS if kind.section == model.section and re.fullmatch(kind.names, name.split(".")[0])]
    if len(found) != 1:
        sys.exit(f"graphics_programs: {model.file.name}, section {model.section}, fits {len(found)} kinds of model")
    return found[0]


def settings_word(values):
    """A mesh's own settings as the game's word, by the tables write_part_render_commands uses."""
    material, shine, cull, view, light, _, scroll, fog, fade, shader = values[1:11]
    word = (0, MATERIAL)[material] | (0, CULL, 2 * CULL, 3 * CULL)[cull] | (0, VIEW)[view] | light << 8
    word |= (0, SCROLL)[scroll] | (FOG, 0)[fog] | (FADE, 0)[fade]
    if material:
        word |= shine << 2
    return word | (shader << 24 if shader in (5, 6) else 0)


def choices():
    """{(settings, form of mesh): program}, read from the game's own choice."""
    text = (decomp() / "src/engine/models_and_animation/vu1_headers.c").read_text()
    body = text[text.index("void Vu1_SelectProgram("):text.index("#undef PICK")]
    found, settings, forms = {}, None, []
    for line in body[body.index("switch (renderKey)"):].splitlines():
        if case := re.match(r"\s*case (0x[0-9A-F]+):", line):
            settings, forms = int(case[1], 16), []
        elif form := re.match(r"\s*case MESH_KEY_(\w+?)(_MATS)?:", line):
            forms.append(form[1])
        elif number := re.search(r"micro_code_no = (\w+);", line):
            found.update({(settings, form): int(number[1], 0) for form in forms})
            forms = []
    return found


def form_of(part):
    return "SKINNED" if part.bends else "RIGID" if part.textured else "PLAIN"


def programs_of(model, kind, choice):
    """(mesh number, program or NONE) of each mesh of a model."""
    settings = kind.settings
    for number, part in enumerate(model_files.parts(model.data)):
        if part.settings:
            settings = settings_word(part.settings)
        elif settings is None:
            sys.exit(f"graphics_programs: mesh {number} of {model.file.name} has no settings, and nothing before it says which")
        yield number, choice.get((settings, form_of(part)), NONE)


def scan(path=DISC / "disc.iso"):
    """[(model, kind, [(mesh, program)])] for every model the game loads."""
    choice = choices()
    with open(path, "rb") as image:
        return [(model, kind, list(programs_of(model, kind, choice))) for model in model_files.models(image) if (kind := kind_of(model))]


def listed():
    """port/graphics_programs.tsv: {program: the kinds of model that ask for it}, without the two that nothing asks for"""
    rows = [line.split("\t") for line in (ROOT / "port/graphics_programs.tsv").read_text().splitlines() if line and not line.startswith("#")]
    return {int(number, 16): users for number, _, users in rows if users != NOBODY}


def users(kinds):
    """The last column of the list: kinds of model, most meshes first, each with the function that loads it."""
    loaders = {kind.title: kind.loader for kind in KINDS}
    return ", ".join(f"{title} ({loaders[title]})" for title, _ in kinds.most_common())


def used(found):
    """{program: the kinds of model that ask for it, the most frequent first}"""
    counts = {}
    for _, kind, programs in found:
        for _, program in programs:
            counts.setdefault(program, Counter())[kind.title] += 1
    return counts


def main():
    found = scan()
    if sys.argv[1:2] == ["files"] and len(sys.argv) == 3:
        wanted = int(sys.argv[2], 16)
        for model, _, programs in found:
            meshes = [str(number) for number, program in programs if program == wanted]
            if meshes:
                print(f"{model.file.name}\tsection {model.section}\tmeshes {' '.join(meshes)}")
        return
    if sys.argv[1:]:
        sys.exit(__doc__)
    for program, kinds in sorted(used(found).items(), key=str):
        print(f"{program if program == NONE else f'{program:02X}'}\t{', '.join(f'{title} {n}' for title, n in kinds.most_common())}")
    print(f"{len(found)} models, {sum(len(programs) for *_, programs in found)} meshes")


if __name__ == "__main__":
    main()
