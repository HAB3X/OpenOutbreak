"""RE4 (PS2) BIN model reader: skeleton, and per part the vertex batches (VIF V4-16 triplets) laid out as triangle strips.

Two vertex layouts. A skinned model's part uploads a weight table and its triplets are position (+ weight set), normal + strip
flag, texture coordinate. A static one's (the rooms' scenery, SMD) uploads none, and its triplets are position + strip word,
texture coordinate, colour. Measured on the disc's 160 version 0x40 SMDs: 16076 of their 16380 models upload no weight table
(the other 304 read as skinned ones). In those, the position's 4th number is 0, 1 or -1: 0 comes in runs of two (2165193 of
them) at a strip's start, and the others alternate +1, -1 (3618464 times, never the same twice), +1 on every strip's first
triangle (575723 of 575723, 40 rooms). The texture coordinate is (u, v, 1, 0 or 1) in 1/256ths, as the skinned models'
are (most within one texture's width). The colour is RGBA, 128 full (10296219 of the alphas are 128). Both layouts' batches
start with a GIF tag of the GS registers ST, RGBAQ, XYZ2 and the vertex scale in its 4th word (1/16 for em10.dat's models,
0.25 most often for scenery)."""
import struct
from ps2_vif import vif_codes, dma_chain

def joint(bones, i):
    """bone i's place in the bind pose (millimetres): its rest offsets added up to the root (the bones carry no rest turn)"""
    x = y = z = 0.0
    while i != -1:
        _, parent, (dx, dy, dz) = bones[i]
        x, y, z, i = x + dx, y + dy, z + dz, parent
    return x, y, z


def read(b):
    """(bones, parts): the skeleton's bones (number, parent, rest offset) and each part's vertices, triangles, strips and
    each vertex's [(bone, weight)]. A vertex is (position, normal, (u, v, q), weight word); a static part's vertices have
    no normal (None), its weights list is empty and its 'colours' give each vertex's RGBA (128 full).

    A vertex's flag (the normal's 4th number) is the GS's ADC bit: no triangle ends on it. They come in pairs, the first two
    vertices of a new strip (em10.dat's models: every flagged run is two long, and with a strip's triangles turned by their
    place in it, 1359 of 1361 face the way their vertices' normals do; read as a strip restarted at each flagged vertex, a
    triangle was lost at every join and two in three faced away)"""
    njoint_end = struct.unpack_from('<I', b, 0x0C)[0]
    bones = []
    for i in range((njoint_end - 0x50) // 16):
        o = 0x50 + 16 * i
        bones.append((b[o], b[o + 1] if b[o + 1] != 255 else -1, struct.unpack_from('<3f', b, o + 4)))
    # the part records (16 bytes, the part's data offset in the last word) run from the bones' end to the first part's data
    first = struct.unpack_from('<I', b, njoint_end + 12)[0]
    offs = [struct.unpack_from('<I', b, njoint_end + 16 * k + 12)[0] for k in range((first - njoint_end) // 16)]
    parts = []
    for i, start in enumerate(offs):
        end = offs[i + 1] if i + 1 < len(offs) else len(b)
        verts, tris, strips, weights, scale, table, colours = [], [], [], [], 1.0, None, []
        # the part's header runs to the DMA chain, found by its first tag: a count, then the VIF words STCYCL 4/4 and an
        # UNPACK (every part of em10.dat's models starts so). Its 4th byte is the count of the bones its vertices hang on,
        # listed from its 5th (bytes 0-2 open)
        header = next((h for h in range(16, 128, 16) if start + h + 16 <= end and
                       struct.unpack_from('<I', b, start + h + 8)[0] == 0x01000404 and b[start + h + 15] & 0x60 == 0x60), None)
        if header is None:
            raise ValueError(f'part at {start:#x}: no DMA chain found after its header')
        part_bones = list(b[start + 4:start + 4 + b[start + 3]])
        for tid, qwc, vw, ps, pe in dma_chain(b, start + header, end):
            for c in vif_codes(b, vw, pe):
                if c[0] != 'UNPACK':
                    continue
                name, n, imm, off, size, cmd = c
                if cmd == 0x6c and (imm & 0x3ff) == 0:
                    # the batch's weight sets, two quadwords each: words (the VU address of each bone's matrix, 4 words a
                    # matrix, numbering the part's bone list; the 4th word the count), then the weights as floats
                    table = []
                    for k in range(0, n - 1, 2):
                        slots = struct.unpack_from('<4I', b, off + 16 * k)
                        amounts = struct.unpack_from('<3f', b, off + 16 * k + 16)
                        table.append([(part_bones[slots[m] // 4], amounts[m]) for m in range(slots[3])])
                elif cmd == 0x6c and (imm & 0x3ff) == 0x20:
                    scale = struct.unpack_from('<f', b, off + 12)[0]
                elif cmd == 0x6d and (imm & 0x3ff) == 0x21 and table is None:
                    # a static part (no weight table): a triangle ends on each vertex whose strip word isn't 0 (the GS's
                    # ADC bit is on the 0s), facing as the word's sign says, +1 as a skinned strip's first triangle
                    for j in range(0, n - 2, 3):
                        px, py, pz, word = struct.unpack_from('<4h', b, off + 8 * j)
                        u, v, q, _ = struct.unpack_from('<4h', b, off + 8 * (j + 1))
                        colours.append(struct.unpack_from('<4h', b, off + 8 * (j + 2)))
                        verts.append(((px * scale, py * scale, pz * scale), None, (u, v, q), 0))
                        k = len(verts) - 1
                        if word == 0 and (j == 0 or previous != 0) or not strips:
                            strips.append([])
                        strips[-1].append(k)
                        if word and j >= 6:
                            tris.append((k - 2, k - 1, k) if word > 0 else (k - 1, k - 2, k))
                        previous = word
                elif cmd == 0x6d and (imm & 0x3ff) == 0x21:
                    run, flagged = 0, False
                    for j in range(0, n - 2, 3):
                        px, py, pz, pw = struct.unpack_from('<4h', b, off + 8 * j)
                        nx, ny, nz, flag = struct.unpack_from('<4h', b, off + 8 * (j + 1))
                        u, v, q, _ = struct.unpack_from('<4h', b, off + 8 * (j + 2))
                        verts.append(((px * scale, py * scale, pz * scale), (nx / 127, ny / 127, nz / 127), (u, v, q), pw))
                        weights.append(table[pw // 2])        # pw: the weight set's quadword in the table
                        run = 1 if flag and not flagged else run + 1
                        flagged = bool(flag)
                        if run == 1 or not strips:
                            strips.append([])
                        strips[-1].append(len(verts) - 1)
                        if run >= 3:
                            a, bb, cc = len(verts) - 3, len(verts) - 2, len(verts) - 1
                            tris.append((a, bb, cc) if run % 2 else (bb, a, cc))
        # strips: each run of vertices in order (a flagged pair starts one), the strips as the game draws them
        parts.append({'offset': start, 'verts': verts, 'tris': tris, 'strips': [s for s in strips if len(s) >= 3],
                      'scale': scale, 'weights': weights, 'colours': colours})
    return bones, parts
