#!/usr/bin/env python3
"""Leon S. Kennedy as File 1's own character: the patch his character select needs, built from your Resident Evil 4 disc.

    re4_leon.py [OUT.patch [RE4_ISO]]   OUT defaults to the RE4 pack's leon-file1.patch, RE4_ISO to local.json's "re4"

The select offers him as a special character (src/leon.h): chosen, he plays as character type 0 in costume 1. File 1 lays
the patch after the English one when it's in the RE4 pack's folder (src/leon.h's Patch; the Studio's build writes it there
when it's missing). It holds:
- his model in costume 1's slots: P00_01.nbd (play) and EP00_01.nbd (scenes), re4_costumes.py's "leon-nojacket";
- his figure in the character select's ninth slot: select.tex's figure strip (picture 6, 512x256: nine 56x128 figures
  over their nine blue glows) has the special characters' white silhouette there; his figure, posed with his arms down,
  and its glow take its place. The select.tex the English patch builds is the base (its button hints, a version for each
  kind of pad), so this patch's select.tex has them too.
"""
import json
import math
import sys
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw, ImageFilter

ROOT = Path(__file__).resolve().parent.parent.parent
sys.path.insert(0, str(ROOT / "tools"))
sys.path.insert(0, str(ROOT / "ps2-native-runtime" / "tools"))
import bh_archive as archive  # noqa: E402
import bh_pictures  # noqa: E402
import bh_sld as sld  # noqa: E402
import outbreak_character  # noqa: E402
import preview  # noqa: E402
import re4_bin  # noqa: E402
import re4_costumes  # noqa: E402
import re4_enemies  # noqa: E402
import tm2  # noqa: E402
from bh_patchfile import write_patch  # noqa: E402

LOOK = "leon-nojacket"
COSTUMES = ("P00_01.nbd", "EP00_01.nbd")
SELECT = "romdata.afs/select.tex"
STRIP, SLOT, FIGURE = 6, 8, (56, 128)   # the figure strip's picture, the special characters' slot, a figure's size
FEET, HEIGHT = 124, 118                 # where the others' feet are and how tall they stand (measured: 116-121)
# his arms from RE4's T pose lowered about the shoulders (pl00.dat's upper arms, bones 7 and 13)
ARMS = ((7, -1), (13, 1))
ARM_DROP = math.radians(72)


def pack_patch():
    """where File 1 looks for the patch: the RE4 pack's folder (src/leon.cpp's Patch)"""
    import bh_enemy_brains

    return bh_enemy_brains.pack_folder() / "leon-file1.patch"


def costumes(packs, romdata):
    """[(disc offset, bytes, 0)]: his model over each costume 1 slot, the slot's own skeleton kept"""
    parts = re4_costumes.player_parts(packs, re4_costumes.PLAYER_LOOKS[LOOK])
    out = []
    for name in COSTUMES:
        node = romdata[name]
        template = node.read()
        data = outbreak_character.build(template, re4_costumes.stood(parts, template),
                                        skip_bones=re4_costumes.FACE_BONES[name])
        if len(data) > node.size:
            raise SystemExit(f"{name}: his model is {len(data)} bytes, the slot {node.size}")
        out.append((node.offset, data, 0))
    return out


def figure(packs):
    """his figure: 56x128 RGBA, his arms lowered, standing as the others do"""
    look = re4_costumes.PLAYER_LOOKS[LOOK]
    bones = re4_bin.read(packs.entries(f"{look['pack']}.dat")[look["models"][0]["entry"]])[0]
    parent = [b[1] for b in bones]

    def chain(root):
        out, grown = {root}, True
        while grown:
            grown = False
            for i, p in enumerate(parent):
                if p in out and i not in out:
                    out.add(i)
                    grown = True
        return out

    arms = []
    for upper, side in ARMS:
        c, s = math.cos(side * -ARM_DROP), math.sin(side * -ARM_DROP)
        arms.append((chain(upper), np.array(re4_bin.joint(bones, upper), float),
                     np.array([[c, -s, 0.0], [s, c, 0.0], [0.0, 0.0, 1.0]])))
    meshes = []
    for positions, _, uvs, strips, image, weights in re4_enemies.by_texture(packs, look["pack"], look["models"], with_weights=True):
        posed = []
        for p, w in zip(positions, weights):
            p, total, out = np.array(p, float), 0.0, np.zeros(3)
            for bone, weight in w:
                q = next((j + r @ (p - j) for bones_of, j, r in arms if bone in bones_of), p)
                out += weight * q
                total += weight
            posed.append(tuple(out / total if total else p))
        meshes.append((posed, uvs, [(s[i], s[i + 1], s[i + 2]) for s in strips for i in range(len(s) - 2)], image))
    work = Path("/tmp") / "re4_leon_figure.png"
    preview.render(meshes, str(work), size=768, yaw_list=(0,))
    shot = Image.open(work).convert("RGBA")
    work.unlink()
    # the background is what's connected to the corner in its colour: a pixel of him in that colour stays his
    background = shot.getpixel((0, 0))
    # (copied: fromarray's image is the array's read-only memory, which floodfill leaves as it is)
    alpha = Image.fromarray(np.any(np.array(shot)[:, :, :3] != background[:3], axis=2).astype(np.uint8) * 255).copy()
    ImageDraw.floodfill(alpha, (0, 0), 128)
    alpha = alpha.point(lambda v: 0 if v == 128 else 255)
    shot.putalpha(alpha)
    shot = shot.crop(alpha.getbbox())
    width = max(1, round(shot.width * HEIGHT / shot.height))
    shot = shot.resize((width, HEIGHT), Image.LANCZOS)
    fig = Image.new("RGBA", FIGURE, (0, 0, 0, 0))
    fig.alpha_composite(shot, ((FIGURE[0] - width) // 2, FEET - HEIGHT))
    return fig


def glow(fig, like):
    """his figure's glow in the colour of `like` (another figure's): its shape grown and blurred"""
    lit = [p for p in like.getdata() if p[3] > 200]
    colour = tuple(int(sum(p[i] for p in lit) / len(lit)) for i in range(3))
    shape = fig.getchannel("A").filter(ImageFilter.MaxFilter(5)).filter(ImageFilter.GaussianBlur(3))
    out = Image.new("RGBA", FIGURE, colour + (0,))
    out.putalpha(shape)
    return out


def select_patches(arc, fig):
    """[(disc offset, bytes, variant)]: select.tex as the English patch builds it, each of its versions, his figure and glow
    in the strip's ninth slot"""
    keys = bh_pictures.key_names("file1")
    edits = [p for p in bh_pictures.spec("file1") if p["file"] == SELECT]
    container = bh_pictures.Container(arc, SELECT)
    offset, raw, stream, packed = container.blob(0)
    files = tm2.files(stream)
    strip = files[STRIP][1][0]
    variants = (1, 2, 3) if any("key" in e for p in edits for e in p.get("edit", [])) else (0,)
    image = strip.image().convert("RGBA")
    shine = glow(fig, image.crop((0, FIGURE[1], FIGURE[0], 2 * FIGURE[1])))
    x = SLOT * FIGURE[0]
    image.paste(Image.new("RGBA", FIGURE, (0, 0, 0, 0)), (x, 0))
    image.paste(Image.new("RGBA", FIGURE, (0, 0, 0, 0)), (x, FIGURE[1]))
    image.alpha_composite(fig, (x, 0))
    image.alpha_composite(shine, (x, FIGURE[1]))
    out = []
    for variant in variants:
        new = bytearray(stream)
        for p in edits:
            pic = files[p["tim"]][1][p.get("pic", 0)]
            edited, mask = bh_pictures.apply_edits(pic.image(), p.get("edit", []), variant, keys)
            new[pic.img_at:pic.img_at + pic.img_size] = pic.encoded(edited, mask)
        new[strip.img_at:strip.img_at + strip.img_size] = strip.encoded(image)
        data = sld.pack(bytes(new)) if packed else bytes(new)
        if packed and len(data) > len(raw):
            data = sld.pack_smallest(bytes(new))
        if len(data) > len(raw):
            raise SystemExit(f"select.tex: {len(data)} bytes compressed, its room {len(raw)}")
        out.append((container.node.offset + offset, data + bytes(len(raw) - len(data)), variant))
    return out


def write(re4, out):
    """the patch from the RE4 disc `re4` into `out`"""
    packs = re4_enemies.Packs(re4)
    arc = archive.Archive("file1")
    romdata = dict(arc.open("/NETBIO00.DAT/romdata.afs").members())
    Path(out).parent.mkdir(parents=True, exist_ok=True)
    write_patch(str(out), costumes(packs, romdata) + select_patches(arc, figure(packs)))


def main(argv):
    if len(argv) > 1 and argv[1] in ("-h", "--help"):
        print(__doc__)
        return 0
    out = Path(argv[1]) if len(argv) > 1 else pack_patch()
    local = json.loads((ROOT / "local.json").read_text()) if (ROOT / "local.json").exists() else {}
    re4 = argv[2] if len(argv) > 2 else local.get("re4")
    if not re4:
        raise SystemExit("no Resident Evil 4 disc: give its path, or put it in local.json as \"re4\"")
    write(re4, out)
    print(f"Leon: {len(COSTUMES)} costume models and select.tex's figure -> {out}")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
