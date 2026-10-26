"""RE4 (PS2) TPL texture set: u32 0x1000, u32 count, u32 table offset; per texture 0x30 bytes: u16 width, u16 height,
u16 unk_0x04, u16 at +0x06 (2 or 3: the pixels are as uploaded to the GS and read back through its memory layout; 0 or 1:
plain pixels row by row, 4 bit ones the low nibble first; of 236 4 bit textures of the room objects and em10/em11, the
37 a size rule got wrong all look right so, and of their 19 8 bit ones, the 17 flagged 2 or 3 look right only so swizzled), ..., u32 pixels offset (+0x20), u32 palette offset (+0x24), u64 GS TEX0 (+0x28:
its PSM says the pixel format)"""
import struct
from PIL import Image

import gs_memory as gsmem

def textures(t):
    magic, count, table = struct.unpack_from('<3I', t, 0)
    out = []
    for k in range(count):
        e = table + 0x30 * k
        w, h = struct.unpack_from('<2H', t, e)
        pix, cl = struct.unpack_from('<2I', t, e + 0x20)
        tex0 = struct.unpack_from('<Q', t, e + 0x28)[0]
        out.append({'w': w, 'h': h, 'swizzled': struct.unpack_from('<H', t, e + 6)[0] >= 2, 'pix': pix, 'clut': cl, 'psm': (tex0 >> 20) & 0x3f, 'cpsm': (tex0 >> 51) & 0xf,
                    'csm': (tex0 >> 55) & 1, 'tex0': tex0})
    return out

def palette(raw, n):
    """a 16 colour palette is uploaded as a 16 x 2 block of 32 bit pixels with 8 colours a row (entries 8-15 from word 16);
    a 256 colour one in the GS's CSM1 order (each 32 entries' middle 16 swapped in pairs of 8)"""
    pal = []
    for j in range(n):
        s = (j & 7) + (j >> 3) * 16 if n == 16 else (j & ~0x18) | ((j & 0x08) << 1) | ((j & 0x10) >> 1)
        r, g, b, a = raw[4 * s:4 * s + 4]
        pal.append((r, g, b, min(255, a * 2)))
    return pal

def image(t, tex):
    w, h = tex['w'], tex['h']
    if tex['psm'] == 0x14:
        raw = t[tex['pix']:tex['pix'] + w * h // 2]
        idx = gsmem.unswizzle4(raw, w, h) if tex['swizzled'] else [(b >> 4 * s) & 15 for b in raw for s in (0, 1)]
        pal = palette(t[tex['clut']:tex['clut'] + 128], 16)
    else:
        raw = t[tex['pix']:tex['pix'] + w * h]
        idx = gsmem.unswizzle8(raw, w, h) if tex['swizzled'] else raw
        pal = palette(t[tex['clut']:tex['clut'] + 1024], 256)
    im = Image.new('RGBA', (w, h))
    im.putdata([pal[i] for i in idx])
    return im
