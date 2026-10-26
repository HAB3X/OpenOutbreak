"""RE4 (PS2) BIN model reader: skeleton, and per part the vertex batches (VIF V4-16 triplets: position, normal + strip flag,
texture coordinate) laid out as triangle strips"""
import struct
from ps2_vif import vif_codes, dma_chain

def read(b):
    """the same, strips restarted where the flag is set on a vertex (it and the next start a new strip)"""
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
        verts, tris, scale = [], [], 1.0
        # the part's header (bytes whose meaning is open: bone numbers among them) runs to the DMA chain, found by its first
        # tag: a count, then the VIF words STCYCL 4/4 and an UNPACK (every part of em10.dat's models starts so)
        header = next((h for h in range(16, 128, 16) if start + h + 16 <= end and
                       struct.unpack_from('<I', b, start + h + 8)[0] == 0x01000404 and b[start + h + 15] & 0x60 == 0x60), None)
        if header is None:
            raise ValueError(f'part at {start:#x}: no DMA chain found after its header')
        palette = list(b[start:start + header])
        for tid, qwc, vw, ps, pe in dma_chain(b, start + header, end):
            for c in vif_codes(b, vw, pe):
                if c[0] != 'UNPACK':
                    continue
                name, n, imm, off, size, cmd = c
                if cmd == 0x6c and (imm & 0x3ff) == 0x20:
                    scale = struct.unpack_from('<f', b, off + 12)[0]
                elif cmd == 0x6d and (imm & 0x3ff) == 0x21:
                    run = 0
                    for j in range(0, n - 2, 3):
                        px, py, pz, pw = struct.unpack_from('<4h', b, off + 8 * j)
                        nx, ny, nz, flag = struct.unpack_from('<4h', b, off + 8 * (j + 1))
                        u, v, q, _ = struct.unpack_from('<4h', b, off + 8 * (j + 2))
                        verts.append(((px * scale, py * scale, pz * scale), (nx / 127, ny / 127, nz / 127), (u, v, q), pw))
                        run = 1 if flag else run + 1
                        if run >= 3:
                            a, bb, cc = len(verts) - 3, len(verts) - 2, len(verts) - 1
                            tris.append((a, bb, cc) if run % 2 else (bb, a, cc))
        parts.append({'offset': start, 'verts': verts, 'tris': tris, 'scale': scale, 'palette': palette})
    return bones, parts
