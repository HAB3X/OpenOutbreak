#!/usr/bin/env python3
"""Resident Evil 4's effect packs (the EFF entries of the disc's packs: em10.dat's first, core.dat's, the weapons' and rooms'),
read as the decomp's EspDataLoad reads them (eff_sys.cpp), for the runtime's RE4 effects player (packs/re4).

    re4_effects.py RE4_ISO PACK.dat [SET]     a pack's effect data: its textures, effect sets (and one set's records), models
    re4_effects.py RE4_ISO --write FOLDER PACK.dat ...     the packs' effects written into the RE4 pack's effects folder

An EFF (eff_sys.cpp's ESP_EFF_HEADER, version 0xB, offsets from its start): u32 0xB, then where the id tables of its textures,
effect sets (est), room effects (sst), paths and effect models (efm) are, then where their data tables are (0 for none). An id
table is u32 n and n 8 byte entries (u16 id, u16, u32); a data table u32 n and n u32 offsets from the table. A texture is a TPL
and its pattern animation (cAnm). An effect model (EffEfmEnt) is u32 and the offsets of its model BIN, its TPL, its motion
table (0 none) and one more, from the entry.

An effect set (cEspSeqHead, 0x30 bytes: u16 its record count, u16 flags at +8, u8 the parts it's put on at +0xA, the default
place (+0xC) and turn in degrees (+0x18), u8 version 0x10 at +0x24) is followed by its records of 0x12C bytes each (cEspSeqTbl;
the decomp's GameCube size, the PS2's the same: em10.dat's 162 sets are each 0x30 + n x 0x12C, rounded up to 16). A record
(RECORD's fields, named as cEspSeqTbl's) puts one sprite (Kind 0: an esp of type Id, espNN.cpp) or one generator (Kind 1: an
espgen of type Espgen_id, espgenNN.cpp) out when the set's own clock reaches its Set_time (espgen10.cpp).
"""
import struct
import sys

MAGIC = 0xB
SET_HEAD = 0x30
RECORD = 0x12C

# cEspSeqTbl (include/esp.h): (name, struct format, offset)
RECORD_FIELDS = [
    ("Be_flg", "B", 0x00), ("Id", "B", 0x01), ("Tex_id", "B", 0x02), ("Type", "B", 0x03), ("Set_time", "H", 0x04),
    ("Parent_no", "B", 0x06), ("Parts_no", "B", 0x07), ("Tool_flg", "I", 0x08),
    ("Pos", "3f", 0x0C), ("R_pos", "3f", 0x18), ("Speed", "3f", 0x24), ("D_speed", "f", 0x30), ("R_speed", "3f", 0x34),
    ("Speed_plus", "3f", 0x40), ("R_speed_plus", "3f", 0x4C), ("Ang", "3f", 0x58), ("R_ang", "3f", 0x64),
    ("Ang_plus", "3f", 0x70), ("R_ang_plus", "3f", 0x7C), ("Size_base_x", "f", 0x88), ("Size_base_y", "f", 0x8C),
    ("R_size_base", "f", 0x90), ("Size_plus", "f", 0x94), ("D_size_plus", "f", 0x98), ("Col_start", "4B", 0x9C),
    ("Col_d", "4f", 0xA0), ("Col_max_cnt", "H", 0xB0), ("Col_start_cnt", "H", 0xB2), ("Pos_start_cnt", "H", 0xB4),
    ("Size_start_cnt", "H", 0xB6), ("Life_max", "H", 0xB8), ("Life_time", "H", 0xBA), ("Ptn_no", "B", 0xBC),
    ("Anm_rate", "b", 0xBD), ("Anm_cnt", "H", 0xBE), ("Release_time", "B", 0xC0), ("Groupe_no", "B", 0xC1),
    ("Blend_type", "B", 0xC2), ("Shimmer_type", "B", 0xC3), ("Shimmer_pow", "B", 0xC4), ("MaskTex_id", "B", 0xC5),
    ("Del_far", "B", 0xC6), ("Del_near", "B", 0xC7), ("Work8", "4B", 0xC8), ("Work32", "3I", 0xCC),
    ("Vec0", "3f", 0xD8), ("Vec1", "3f", 0xE4), ("Vec2", "3f", 0xF0), ("WorkSp8", "4B", 0xFC),
    ("Espgen_work8_4", "4B", 0x104), ("Kind", "B", 0x108), ("Espgen_id", "B", 0x109), ("Espgen_type", "B", 0x10A),
    ("Espgen_flg", "B", 0x10B), ("Espgen_work8", "4b", 0x10C), ("Espgen_work16", "4h", 0x110),
    ("Espgen_vec0", "3f", 0x118), ("Espgen_work8_2", "4b", 0x124), ("Espgen_work8_3", "4B", 0x128),
]


def record(data, at):
    """a cEspSeqTbl at `at` as {field: value} (several-value fields as tuples)"""
    out = {}
    for name, fmt, offset in RECORD_FIELDS:
        values = struct.unpack_from("<" + fmt, data, at + offset)
        out[name] = values if len(values) > 1 else values[0]
    return out


def _ids(data, at):
    if at == 0:
        return []
    return [struct.unpack_from("<H", data, at + 4 + 8 * i)[0] for i in range(struct.unpack_from("<I", data, at)[0])]


def _offsets(data, at):
    if at == 0:
        return []
    return [at + o for o in struct.unpack_from(f"<{struct.unpack_from('<I', data, at)[0]}I", data, at + 4)]


def effect_set(data, at):
    """a cEspSeqHead at `at`: {"flags", "parts", "pos", "rot", "version", "records": [record]}"""
    count, flags, parts = struct.unpack_from("<H6xHB", data, at)
    version = data[at + 0x24]
    if version != 0x10:
        raise ValueError(f"an effect set at {at:#x} of version {version:#x}, not 0x10")
    return {"flags": flags, "parts": parts, "pos": struct.unpack_from("<3f", data, at + 0xC),
            "rot": struct.unpack_from("<3f", data, at + 0x18), "version": version,
            "records": [record(data, at + SET_HEAD + RECORD * i) for i in range(count)]}


def eff(data):
    """an EFF's {"textures": {id: (tpl bytes, anm at)}, "sets": {id: effect_set}, "models": {id: {"model", "tpl", "mot"}}}"""
    head = struct.unpack_from("<12I", data, 0)
    if head[0] != MAGIC:
        raise ValueError(f"not an RE4 effect file (version {head[0]:#x}, not 0xB)")
    tex_ids, set_ids, _, _, model_ids = (_ids(data, a) for a in head[1:6])
    tpls, anms, sets, _, _, models = (_offsets(data, a) for a in head[6:12])
    out = {"textures": {}, "sets": {}, "models": {}}
    ends = sorted(set(tpls + anms + sets + models + [len(data)] + [a for a in head[1:12] if a]))
    piece = lambda at: data[at:next(e for e in ends if e > at)]
    for i, tid in enumerate(tex_ids):
        out["textures"][tid] = {"tpl": piece(tpls[i]), "anm": piece(anms[i])}
    for i, sid in enumerate(set_ids):
        out["sets"][sid] = effect_set(data, sets[i])
    for i, mid in enumerate(model_ids):
        e = models[i]
        _, model, tpl, mot, extra = struct.unpack_from("<5I", data, e)
        out["models"][mid] = {"at": e, "model": e + model, "tpl": e + tpl, "mot": e + mot if mot else None,
                              "extra": e + extra if extra else None}
    return out


# What the RE4 pack's effects folder holds for a pack NAME.dat (write_pack), read by packs/re4/re4_effects.cpp:
# - NAME.eff: the pack's EFF as it is on the disc;
# - NAME.tex: its textures decoded: "RE4T", u32 count, then each texture: u16 its id, u16 its patterns (one picture each: the
#   cAnm's Frames, the TPL's descriptors), then each pattern: u16 width, u16 height, its palette (256 RGBA, 1024 bytes) and width x
#   height 8-bit indices (the GS's PSMT8 with a 32-bit palette: what the runtime uploads; a picture quantised to 256 colours,
#   alpha with it);
# - NAME.efm: its effect models: "RE4M", u32 count, then each: u16 its id, u16 its bones (each i16 parent, u16 0, 3 floats its
#   rest place from its parent, millimetres), u16 its textures (each as a texture's pattern: 8-bit with its palette), u32 its triangles (each u8
#   its bone, u8 its texture, u16 0, then three corners of 3 floats place on the bone, millimetres, and 2 floats uv)
TEXTURES_MAGIC, MODELS_MAGIC = b"RE4T", b"RE4M"
# The packs whose effects the runtime plays: the Ganado's (EFF_EM10), the common ones (EFF_CORE, whose textures em10's use too)
# and the Plaga's (EFF_EM25)
PLAYED_PACKS = ("em10.dat", "Core.dat", "em25.dat", "em36.dat")


def _indexed(image):
    """u16 width, u16 height, 256 RGBA palette entries and the 8-bit indices of a picture (quantised to 256 colours with its alpha)"""
    from PIL import Image

    image = image.convert("RGBA")
    q = image.quantize(256, method=Image.Quantize.FASTOCTREE)
    palette = q.getpalette("RGBA")[:1024]
    palette += [0] * (1024 - len(palette))
    return struct.pack("<HH", *image.size) + bytes(palette) + q.tobytes()


def textures_file(e):
    """the NAME.tex bytes of an eff()"""
    import re4_tpl

    out = bytearray(TEXTURES_MAGIC + struct.pack("<I", len(e["textures"])))
    for tid, t in sorted(e["textures"].items()):
        frames = struct.unpack_from("<H", t["anm"], 8)[0]
        pictures = [re4_tpl.image(t["tpl"], k) for k in re4_tpl.textures(t["tpl"])]
        if len(pictures) != frames:
            raise ValueError(f"texture {tid:#x}: {len(pictures)} pictures for {frames} patterns (espTexRegist wants them equal)")
        out += struct.pack("<HH", tid, frames) + b"".join(_indexed(p) for p in pictures)
    return bytes(out)


def models_file(data, e):
    """the NAME.efm bytes of an eff() of the EFF `data`: its effect models (models_bytes)"""
    starts = sorted({m[k] for m in e["models"].values() for k in ("model", "tpl", "mot", "extra") if m[k]} | {len(data)})
    # a TPL is read by its own offsets, so it runs to the EFF's end: another model's "extra" can fall inside one (em36's model
    # 0x9C's TPL holds model 5's), and cut there its last palette was lost
    return models_bytes([(mid, data[m["model"]:next(x for x in starts if x > m["model"])], data[m["tpl"]:])
                         for mid, m in sorted(e["models"].items())])


def models_bytes(models, rigid=False, bind_space=False):
    """a .efm file's bytes of [(id, model BIN, its TPL)]: each BIN (re4_bin) as rigid triangles on its bones (a vertex on its
    heaviest bone; the vertices are the bone's own, at its rest place), its TPL's pictures, a part's texture its part record's
    second byte as re4_objects.model reads it. `rigid`: each model one bone at its origin, every triangle on it (a model whose
    vertices are all in its own frame, as the Ganados' weapons' are: the bucket's second bone's at their place in the bucket).
    `bind_space`: the BIN's vertices are in the model's bind pose (a skinned body's, as em25's Plaga): each is written on its
    bone, moved by that bone's bind place, so a runtime posing the bones (src/re4_effects_game.h's ShowPosed) draws it"""
    import re4_bin
    import re4_tpl

    out = bytearray(MODELS_MAGIC + struct.pack("<I", len(models)))
    for mid, b, tpl in models:
        bones, parts = re4_bin.read(b)[:2]
        if rigid:
            bones = [(0, -1, (0.0, 0.0, 0.0))]
        binds = [re4_bin.joint(bones, i) for i in range(len(bones))] if bind_space else None
        pictures = [re4_tpl.image(tpl, k) for k in re4_tpl.textures(tpl)]
        records = struct.unpack_from("<I", b, 0x0C)[0]
        tris = []
        for i, part in enumerate(parts):
            texture = b[records + 16 * i + 1]
            if part["verts"] and texture >= len(pictures):
                raise ValueError(f"model {mid}: part {i} names texture {texture} of {len(pictures)}")
            heaviest = [max(w, key=lambda bw: bw[1])[0] if w else 0 for w in part["weights"]] if part["weights"] else [0] * len(part["verts"])
            for t in part["tris"]:
                bone = 0 if rigid else heaviest[t[0]]
                at = (lambda v: tuple(c - j for c, j in zip(v, binds[bone]))) if bind_space else (lambda v: v)
                corners = b"".join(struct.pack("<5f", *at(part["verts"][k][0]), part["verts"][k][2][0] / 256, part["verts"][k][2][1] / 256)
                                   for k in t)
                tris.append(struct.pack("<BBH", bone, texture, 0) + corners)
        out += struct.pack("<HH", mid, len(bones)) + b"".join(struct.pack("<hH3f", parent, 0, *rest) for _, parent, rest in bones)
        out += struct.pack("<H", len(pictures)) + b"".join(_indexed(p) for p in pictures)
        out += struct.pack("<I", len(tris)) + b"".join(tris)
    return bytes(out)


def write_pack(packs, folder, pack_names):
    """the packs' effects written into the RE4 pack's effects folder (folder/effects/NAME.eff, .tex, .efm)"""
    from pathlib import Path

    out = Path(folder) / "effects"
    out.mkdir(parents=True, exist_ok=True)
    for pack in pack_names:
        data = pack_eff(packs, pack)
        e = eff(data)
        name = pack[:-4]
        (out / f"{name}.eff").write_bytes(data)
        (out / f"{name}.tex").write_bytes(textures_file(e))
        (out / f"{name}.efm").write_bytes(models_file(data, e))


def pack_eff(packs, pack):
    """the EFF of a pack of the disc (its entry tagged EFF)"""
    import re4_objects

    data = next(node for n, node in packs.members if n == pack and node.size).read()
    return next(b for tag, b in re4_objects.pack_entries(data) if tag == "EFF")


def main(argv):
    from re4_enemies import Packs

    if len(argv) >= 5 and argv[2] == "--write":
        write_pack(Packs(argv[1]), argv[3], argv[4:])
        print(f"{', '.join(argv[4:])}: effects written to {argv[3]}/effects")
        return 0
    if len(argv) not in (3, 4):
        print(__doc__)
        return 1

    e = eff(pack_eff(Packs(argv[1]), argv[2]))
    print(f"{argv[2]}: {len(e['textures'])} textures {sorted(e['textures'])}, {len(e['sets'])} effect sets, models {sorted(e['models'])}")
    if len(argv) == 4:
        s = e["sets"][int(argv[3], 0)]
        print({k: v for k, v in s.items() if k != "records"})
        for r in s["records"]:
            print(r)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
