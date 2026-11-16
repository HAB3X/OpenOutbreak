#!/usr/bin/env python3
"""Leon S. Kennedy as File 1's own character: the patch his character select needs, built from your Resident Evil 4 disc.

    re4_leon.py [OUT.patch [RE4_ISO]]   OUT defaults to the RE4 pack's leon-file1.patch, RE4_ISO to local.json's "re4"

The select offers him as a special character (src/leon.h): chosen, he plays as character type 0 in costume 1. File 1 lays
the patch after the English one when it's in the RE4 pack's folder (src/leon.h's Patch); a Studio build lays his members in its
own patch instead (they're cached beside it, cached_members). It's built by tools/bh_studio_build.py's compose: the files it
grows are moved to the end of the disc, so it carries the English patch's ranges in them too. It holds:
- his model, his jacket on, in costume 1's slots: P00_01.nbd (play) and EP00_01.nbd (scenes), grown past their sizes;
- his figure in the character select's ninth slot: select.tex's figure strip (picture 6, 512x256: nine 56x128 figures
  over their nine blue glows) has the special characters' white silhouette there; his figure and its glow take its place:
  RE4's own handgun stance (STANCE) with his handgun in his hand, seen from a little to his right;
- his portrait on the select's right side: select.tex's picture 27, from RE4's own art of him (PORTRAIT_ART);
- his name on the status screen: "LEON" in a free cell of cockpit.tex's name labels (src/leon.cpp points type 0's label
  there while he plays);
- his voice: his own RE4 lines (LINES) in pl00_vo.afs's empty files after Kevin's, played for Kevin's ad-libs;
- his RE4 motions (MOTIONS) added to the motion banks that hold the Kevin motions they stand for;
- LEON.TAG, a member of romdata.afs the game never reads: his marker (TAG).
Both .tex files are built over the English patch's (its button hints, a version for each kind of pad), so this patch's
have them too.
"""
import json
import struct
import sys
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw, ImageEnhance, ImageFilter

ROOT = Path(__file__).resolve().parent.parent.parent
sys.path.insert(0, str(ROOT / "tools"))
sys.path.insert(0, str(ROOT / "ps2-native-runtime" / "tools"))
import bh_archive as archive  # noqa: E402
import bh_motion  # noqa: E402
import bh_pictures  # noqa: E402
import bh_sld as sld  # noqa: E402
import outbreak_character  # noqa: E402
import preview  # noqa: E402
import re4_bin  # noqa: E402
import re4_costumes  # noqa: E402
import re4_effects  # noqa: E402
import re4_enemies  # noqa: E402
import re4_motion  # noqa: E402
import re4_player_motion  # noqa: E402
import re4_tpl  # noqa: E402
import tm2  # noqa: E402

LOOK = "leon"                  # (with his jacket: bigger than costume 1's slots, which the patch grows)
COSTUMES = ("P00_01.nbd", "EP00_01.nbd")
# A member of romdata.afs only his patch has (the game never reads it): File 1 knows by its name that a patch carries him
# (src/leon.cpp's Tag: a Studio build made with him)
TAG = ("romdata.afs", "LEON.TAG")
SELECT = "romdata.afs/select.tex"
STRIP, SLOT, FIGURE = 6, 8, (56, 128)   # the figure strip's picture, the special characters' slot, a figure's size
FEET, HEIGHT = 124, 118                 # where the others' feet are and how tall they stand (measured: 116-121)
# His portrait on the select's right side, where each character's is drawn from select.tex's pictures 7-14 (the portrait
# sprite's picture: the select's sprite 18, src/leon.cpp) and a special character has none: his, appended as select.tex's
# picture 27, from RE4's Mercenaries character select card of him (omk_t0.dat's EFF, texture 14: 256 x 128, on its side)
PORTRAITS, PORTRAIT_SIZE, TEX_ALIGN = 7, 256, 0x80
PORTRAIT_AT = 0x16A900          # where in select.tex his is (src/leon.cpp's HisTextureAt: the game's own table has the 27 others')
PORTRAIT_ART = ("omk_t0.dat", 0, 14)
# (upright: from just above his head, its full width, down to his shoulders: as large in his picture as the others are in theirs)
PORTRAIT_HEADROOM, PORTRAIT_HEIGHT = 2, 120
# His motions in place of Kevin's (type 0's): Kevin's motion id (the record's lower and upper body, measured in the bar: 100
# standing, 101 walking, 103 running, 107 stopping; with a gun 235 raising it, 234 aiming, 233 firing) -> RE4's (pack, entry):
# his empty-handed set (wep00.dat, whose archive numbers are its entries + 4: its table's idle 0x04, walk 0x05, run 0x07) and
# his handgun's (wep01.dat: the aim straight ahead 34, its shot 37, the raise 30). Each is baked once on his skeleton
# (re4_player_motion.for_character) and added at HIS_MOTIONS + its place in this table to every bank holding Kevin's id that's
# Kevin's own (pl00_*) or every character's (the guns' rf*, rm*, pc_*); src/leon.cpp plays his for Kevin's while he plays
PLAYER_BANKS = ("pl00_", "rf", "rm", "pc_")      # Kevin's banks and every character's (the guns'); not the enemies'
MOTIONS = {100: ("wep00.dat", 0), 107: ("wep00.dat", 0), 101: ("wep00.dat", 1), 103: ("wep00.dat", 3),
           235: ("wep01.dat", 30), 234: ("wep01.dat", 34), 233: ("wep01.dat", 37)}
# (table 6's 636-646: held by no bank he adds to, neither Kevin's, whose 600-627 are re4_player_motion's, nor the guns', whose
# table 6 runs 600-635 and 647-675; and named by none of the 12 action tables at 0x6F4B70's pointers, read in the bar)
HIS_MOTIONS = 636
# His voice for Kevin's ad-libs: his own lines from RE4 in NETBIO01.DAT's pl00_vo.afs (Kevin's lines, the game's voice
# partition 5: src/leon.cpp plays his for Kevin's while he plays), in its empty files from VOICE_FIRST on (607-996 are empty;
# the game knows the archive as 997 files: one past them isn't played), in LINES' order, ADX as Kevin's are (24 kHz mono,
# tools/bh_adx.py). A line is one of his in RE4's radio calls (commN_NN.adx: where he says it, in
# seconds, found by Whisper and his voice's pitch against Hunnigan's), or one of his own sounds (pl00.snd's block 1). Their
# order is src/leon.cpp's VoiceLine
VOICE_ARCHIVE = ("pl00_vo.afs", 997)
VOICE_FIRST = 607
VOICE_RATE, VOICE_PEAK = 24000, 30000       # (Kevin's: 24 kHz, peaks at nearly full scale)
LINES = (("got it", ("comm1_03b.adx", 18.0, 19.0)), ("understood", ("comm1_02.adx", 12.95, 13.6)),
         ("loud and clear", ("comm1_01.adx", 5.0, 7.0)), ("yeah", ("comm1_05.adx", 19.9, 20.9)),
         ("fill me in", ("comm1_05.adx", 3.8, 5.0)), ("interesting", ("comm1_05.adx", 33.0, 34.2)),
         ("great", ("comm1_11.adx", 11.0, 11.9)), ("got it, i'm on my way", ("comm1_10.adx", 13.0, 14.5)),
         ("just my luck", ("comm2_01.adx", 24.36, 25.56)), ("what are you talking about", ("comm3_03.adx", 10.96, 11.88)),
         ("story of my life", ("comm3_05.adx", 22.24, 24.04)), ("i'd rather not hear it", ("comm1_11.adx", 2.6, 4.4)),
         ("whatever that means", ("comm1_05.adx", 28.0, 29.8)), ("wait", 54), ("follow me", 55), ("ha", 16), ("ugh", 9))
# The status screen's name labels: cockpit.tex picture 0, a 48 x 16 cell each (the table at 0x6FE63C, src/leon.cpp). His in a
# free cell, made of the others' letters: (from u, to u, v) of L (ALYSSA's), E (KEVIN's), O (YOKO's), N (KEVIN's)
COCKPIT, NAMES = "romdata.afs/cockpit.tex", 0
NAME_CELL = (120, 132, 48, 16)
LETTERS = ((196, 205, 240), (186, 196, 144), (226, 236, 208), (211, 223, 144))
# his pose: the handgun's pack (wep01.dat, the weapon's motions on his skeleton) motion entry 7 at its first frame, the gun
# held up by his face, and the handgun (its entry 2, textured by its TPL 1) carried by his right hand (pl00's bone 10: the
# pack's own muzzle flash, entry 6, is skinned to bones 9 and 10 and stands where the gun's muzzle does)
STANCE = ("wep01.dat", 7, 0)
GUN = ("wep01", {"entry": 2, "texture": 1}, 10)
YAW = -30                                # degrees: turned a little, as the others stand
# the render is unlit (preview draws textures only): brightened and given contrast to stand with the others' lit figures
BRIGHTNESS, CONTRAST = 1.45, 1.2


def pack_patch():
    """where File 1 looks for the patch: the RE4 pack's folder (src/leon.cpp's Patch)"""
    import bh_enemy_brains

    return bh_enemy_brains.pack_folder() / "leon-file1.patch"


def costumes(packs, romdata):
    """{("romdata.afs", member): bytes}: his model in each costume 1 slot, the slot's own skeleton kept (any size: the patch
    grows the member)"""
    parts = re4_costumes.player_parts(packs, re4_costumes.PLAYER_LOOKS[LOOK])
    out = {}
    for name in COSTUMES:
        template = romdata[name].read()
        out[("romdata.afs", name)] = outbreak_character.build(template, re4_costumes.stood(parts, template),
                                                              skip_bones=re4_costumes.FACE_BONES[name])
    return out


def _triangles(strips):
    return [(s[i], s[i + 1], s[i + 2]) for s in strips for i in range(len(s) - 2)]


def figure(packs):
    """his figure: 56x128 RGBA, in his handgun stance, standing as the others do"""
    look = re4_costumes.PLAYER_LOOKS[LOOK]
    bones = re4_bin.read(packs.entries(f"{look['pack']}.dat")[look["models"][0]["entry"]])[0]
    pack, entry, frame = STANCE
    world = re4_motion.posed(bones, re4_motion.Motion(re4_player_motion.pack_motion(packs, entry, pack)), frame)
    # a vertex is skinned from where its bones rest: the skeleton's rest places summed (its bones have no rest turns)
    rest = []
    for i, bone in enumerate(bones):
        rest.append(np.array(bone[2], float) + (rest[bone[1]] if bone[1] >= 0 else 0))
    meshes = []
    for positions, _, uvs, strips, image, weights in re4_enemies.by_texture(packs, look["pack"], look["models"], with_weights=True):
        posed = []
        for p, w in zip(positions, weights):
            p, total, out = np.array(p, float), 0.0, np.zeros(3)
            for bone, weight in w:
                out += weight * (world[bone] @ np.array([*(p - rest[bone]), 1.0]))[:3]
                total += weight
            posed.append(tuple(out / total if total else p))
        meshes.append((posed, uvs, _triangles(strips), image))
    module, model, hand = GUN
    for positions, _, uvs, strips, image in re4_enemies.by_texture(packs, module, [model]):
        meshes.append(([tuple((world[hand] @ np.array([*p, 1.0]))[:3]) for p in positions], uvs, _triangles(strips), image))
    work = Path("/tmp") / "re4_leon_figure.png"
    preview.render(meshes, str(work), size=768, yaw_list=(YAW,))
    shot = Image.open(work).convert("RGBA")
    work.unlink()
    # the background is what's connected to the corner in its colour: a pixel of him in that colour stays his
    background = shot.getpixel((0, 0))
    # (copied: fromarray's image is the array's read-only memory, which floodfill leaves as it is)
    alpha = Image.fromarray(np.any(np.array(shot)[:, :, :3] != background[:3], axis=2).astype(np.uint8) * 255).copy()
    ImageDraw.floodfill(alpha, (0, 0), 128)
    alpha = alpha.point(lambda v: 0 if v == 128 else 255)
    shot = ImageEnhance.Contrast(ImageEnhance.Brightness(shot.convert("RGB")).enhance(BRIGHTNESS)).enhance(CONTRAST).convert("RGBA")
    shot.putalpha(alpha)
    shot = shot.crop(alpha.getbbox())
    scale = min(HEIGHT / shot.height, (FIGURE[0] - 2) / shot.width)     # (as tall as the others, within his slot's width)
    width, height = max(1, round(shot.width * scale)), max(1, round(shot.height * scale))
    shot = shot.resize((width, height), Image.LANCZOS)
    fig = Image.new("RGBA", FIGURE, (0, 0, 0, 0))
    fig.alpha_composite(shot, ((FIGURE[0] - width) // 2, FEET - height))
    return fig


def glow(fig, like):
    """his figure's glow in the colour of `like` (another figure's): its shape grown and blurred"""
    lit = [p for p in like.getdata() if p[3] > 200]
    colour = tuple(int(sum(p[i] for p in lit) / len(lit)) for i in range(3))
    shape = fig.getchannel("A").filter(ImageFilter.MaxFilter(5)).filter(ImageFilter.GaussianBlur(3))
    out = Image.new("RGBA", FIGURE, colour + (0,))
    out.putalpha(shape)
    return out


def with_figure(image, fig):
    """the figure strip `image` with his figure and its glow in the ninth slot"""
    shine = glow(fig, image.crop((0, FIGURE[1], FIGURE[0], 2 * FIGURE[1])))
    x = SLOT * FIGURE[0]
    image.paste(Image.new("RGBA", FIGURE, (0, 0, 0, 0)), (x, 0))
    image.paste(Image.new("RGBA", FIGURE, (0, 0, 0, 0)), (x, FIGURE[1]))
    image.alpha_composite(fig, (x, 0))
    image.alpha_composite(shine, (x, FIGURE[1]))
    return image


def portrait(packs):
    """his portrait for the select's right side: RE4's own picture of him (the Mercenaries' character select card, PORTRAIT_ART:
    stored on its side and mirrored), head to chest, in a picture the size of the others' (256 x 256), as they stand in theirs"""
    pack, entry, texture = PORTRAIT_ART
    tpl = re4_effects.eff(re4_player_motion.pack_entries(packs, pack)[entry][1])["textures"][texture]["tpl"]
    card = re4_tpl.image(tpl, re4_tpl.textures(tpl)[0]).convert("RGBA").rotate(270, expand=True).transpose(Image.FLIP_LEFT_RIGHT)
    top = card.getchannel("A").getbbox()[1]
    him = card.crop((0, max(0, top - PORTRAIT_HEADROOM), card.width, top - PORTRAIT_HEADROOM + PORTRAIT_HEIGHT))
    scale = PORTRAIT_SIZE / max(him.size)
    him = him.resize((round(him.width * scale), round(him.height * scale)), Image.LANCZOS)
    out = Image.new("RGBA", (PORTRAIT_SIZE, PORTRAIT_SIZE), (0, 0, 0, 0))
    out.alpha_composite(him, ((PORTRAIT_SIZE - him.width) // 2, PORTRAIT_SIZE - him.height))
    return out


def with_portrait(stream, picture):
    """[a TIM2 file]: Kevin's portrait's (PORTRAITS' first) repainted with `picture`, its own palette made of its colours"""
    files = tm2.files(stream)
    start, end = files[PORTRAITS][0], files[PORTRAITS + 1][0]
    return [tm2.restyle(bytes(stream[start:end]).rstrip(b"\0"), picture)]


def with_name(image):
    """the status screen's names picture `image` with LEON in its free cell (NAME_CELL), made of the others' letters"""
    letters = [image.crop((x0, y, x1, y + NAME_CELL[3])) for x0, x1, y in LETTERS]
    width = sum(letter.width for letter in letters)
    x, y, w, h = NAME_CELL
    if image.crop((x, y, x + w, y + h)).getchannel("A").getbbox() is not None:
        raise SystemExit(f"cockpit.tex: the cell {NAME_CELL} for his name isn't free")
    at = x + (w - width) // 2
    for letter in letters:
        image.alpha_composite(letter, (at, y))
        at += letter.width
    return image


def english_tex(arc, member, tim, edit, appended=None):
    """{("romdata.afs", member): {variant: bytes}}: the .tex `member` as the English patch builds it, each of its versions (a
    kind of pad each where its pictures have button hints; 0 alone where none), its picture `tim` changed by `edit` (an RGBA
    image to an RGBA image), and `appended(stream)`'s TIM2 files (bytes each) after its last; the versions padded to one size"""
    keys = bh_pictures.key_names("file1")
    edits = [p for p in bh_pictures.spec("file1") if p["file"] == member]
    container = bh_pictures.Container(arc, member)
    original = container.node.read()
    offset, raw, stream, packed = container.blob(0)
    files = tm2.files(stream)
    picture = files[tim][1][0]
    variants = (1, 2, 3) if any("key" in e for p in edits for e in p.get("edit", [])) else (0,)
    versions = {}
    for variant in variants:
        new = bytearray(stream)
        for p in edits:
            pic = files[p["tim"]][1][p.get("pic", 0)]
            edited, mask = bh_pictures.apply_edits(pic.image(), p.get("edit", []), variant, keys)
            new[pic.img_at:pic.img_at + pic.img_size] = pic.encoded(edited, mask)
        # (his change over the English one's, when it edits the same picture)
        shown = tm2.Picture(bytes(new), picture.start).image().convert("RGBA")
        new[picture.img_at:picture.img_at + picture.img_size] = picture.encoded(edit(shown))
        for added in (appended(stream) if appended else ()):
            new += bytes(-len(new) % TEX_ALIGN)                # (a .tex's TIM2 files start on its alignment, zeros between)
            if member == SELECT and len(new) != PORTRAIT_AT:
                raise SystemExit(f"select.tex: his portrait would be at {len(new):#x}, src/leon.cpp loads it from {PORTRAIT_AT:#x}")
            new += added
        data = sld.pack(bytes(new)) if packed else bytes(new)
        versions[variant] = original[:offset] + data + original[offset + len(raw):]
    longest = max(len(v) for v in versions.values())
    return {("romdata.afs", member.split("/")[-1]): {k: v + bytes(longest - len(v)) for k, v in versions.items()}}


def _resampled(x, rate):
    t = np.arange(0, len(x) / rate, 1 / VOICE_RATE)
    return np.interp(t, np.arange(len(x)) / rate, x)


def _trimmed(x, rate, quiet=0.06, margin=0.04):
    """`x` from just before its first loud part to just after its last (its quiet edges, the call's hiss, cut)"""
    frame = int(rate * 0.01)
    loud = [i for i in range(0, len(x) - frame, frame) if np.abs(x[i:i + frame]).max() > quiet * np.abs(x).max()]
    if not loud:
        raise ValueError("a line of his with nothing in it")
    pad = int(rate * margin)
    return x[max(0, loud[0] - pad):min(len(x), loud[-1] + frame + pad)]


def voice_line(packs, source):
    """int16 samples at VOICE_RATE of a line of his (LINES' source), as loud as Kevin's"""
    import bh_adx
    import re4_sound

    if isinstance(source, int):
        bank = next(node for n, node in packs.members if n == re4_sound.PLAYER_BANK and node.size).read()
        rate, pcm = re4_sound.render(bank, 1, source)
        x = np.asarray(pcm, float)
    else:
        name, start, end = source
        rate, pcm = bh_adx.decode(next(node for n, node in packs.members if n == name and node.size).read())
        x = pcm.astype(float).mean(0)[int(start * rate):int(end * rate)]
    x = _resampled(_trimmed(x, rate), rate)
    return np.clip(x * VOICE_PEAK / np.abs(x).max(), -32768, 32767).astype(np.int16)


def voice(packs, arc):
    """{(pl00_vo.afs, member): ADX bytes}: his lines in the archive's empty files from VOICE_FIRST"""
    import bh_adx

    archive_name, kevins = VOICE_ARCHIVE
    files = dict(arc.open("/NETBIO01.DAT").members())[archive_name].members()
    if len(files) != kevins or any(node.size for _, node in files[VOICE_FIRST:VOICE_FIRST + len(LINES)]):
        raise SystemExit(f"{archive_name} hasn't {kevins} files, empty from {VOICE_FIRST}: src/leon.cpp's lines of his would be wrong")
    return {(archive_name, f"m{VOICE_FIRST + i:04d}"): bh_adx.encode(voice_line(packs, source), VOICE_RATE)
            for i, (_, source) in enumerate(LINES)}


def his_ids():
    """{Kevin's motion id: his} (MOTIONS' sources each at their own id: the same source, the same id)"""
    sources = list(dict.fromkeys(MOTIONS.values()))
    return {kevin: HIS_MOTIONS + sources.index(source) for kevin, source in MOTIONS.items()}


def bank_motions(packs, romdata):
    """{bank member: {his motion id: (lower, upper) encoded}}: his motions for each bank that holds a Kevin id they stand for"""
    ids = his_ids()
    baked = {}
    for source, his in {source: ids[kevin] for kevin, source in MOTIONS.items()}.items():
        pack, entry = source
        baked[his] = tuple(m.encode() for m in re4_player_motion.for_character(packs, "leon", re4_player_motion.pack_motion(packs, entry, pack)))
    out = {}
    for name, node in romdata.items():
        low = name.lower()
        if not low.endswith(".bin") or not low.startswith(PLAYER_BANKS):
            continue
        try:
            held = {t * 100 + i // re4_player_motion.GROUP for t, i, _ in bh_motion.bank(node.read()) if t}
        except (ValueError, struct.error):
            continue                                    # (not a motion bank)
        wanted = {ids[kevin]: baked[ids[kevin]] for kevin in MOTIONS if kevin in held}
        if wanted:
            out[name] = wanted
    return out


def members(packs, arc):
    """({(pack, member): bytes or {variant: bytes}}: everything of his the patch lays (tools/bh_studio_build.py's compose),
    bank_motions(): his motions, which are in the first's banks too, for a build that lays banks of its own to add)"""
    romdata = dict(arc.open("/NETBIO00.DAT/romdata.afs").members())
    fig = figure(packs)
    motions = bank_motions(packs, romdata)
    banks = {("romdata.afs", name): re4_player_motion.with_motions(romdata[name].read(), added, name) for name, added in motions.items()}
    face = portrait(packs)
    return {**costumes(packs, romdata), **voice(packs, arc),
            **english_tex(arc, SELECT, STRIP, lambda image: with_figure(image, fig), lambda stream: with_portrait(stream, face)),
            **english_tex(arc, COCKPIT, NAMES, with_name), **banks, TAG: b"Leon S. Kennedy: tools/guest/re4_leon.py\n"}, motions


def cached_members(re4, fresh=False):
    """members() of the RE4 disc `re4`, kept in the RE4 pack's folder beside the patch (his figure takes a while to render): built
    when there are none yet, when they're older than this tool, or when `fresh`"""
    import pickle

    cache = pack_patch().with_suffix(".members")
    if not fresh and cache.exists() and cache.stat().st_mtime > Path(__file__).stat().st_mtime:
        with open(cache, "rb") as f:
            return pickle.load(f)
    built = members(re4_enemies.Packs(re4), archive.Archive("file1"))
    cache.parent.mkdir(parents=True, exist_ok=True)
    with open(cache, "wb") as f:
        pickle.dump(built, f)
    return built


def write(re4, out, english=ROOT / "build" / "english-file1.patch"):
    """the patch from the RE4 disc `re4` into `out`: his members, the English patch laid under them (its ranges in the files
    the patch moves are in the patch's moved files, since the game no longer reads their old places)"""
    import bh_studio_build

    if not Path(english).exists():
        raise SystemExit(f"no English patch at {english}: ./run.sh file1 --english builds it")
    Path(out).parent.mkdir(parents=True, exist_ok=True)
    report = bh_studio_build.compose("file1", {}, str(out), base_patches=[str(english)],
                                     members=cached_members(re4, fresh=True)[0])
    for line in report:
        print(line)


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
    print(f"Leon: {len(COSTUMES)} costume models, select.tex's figure and cockpit.tex's name -> {out}")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
