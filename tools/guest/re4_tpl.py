"""RE4 (PS2) TPL texture set: u32 0x1000, u32 count, u32 table offset; per texture 0x30 bytes: u16 width, u16 height,
..., u32 pixels offset (+0x20), u32 palette offset (+0x24), u64 GS TEX0 (+0x28: its PSM says the pixel format)"""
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
        out.append({'w': w, 'h': h, 'pix': pix, 'clut': cl, 'psm': (tex0 >> 20) & 0x3f, 'cpsm': (tex0 >> 51) & 0xf,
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
        idx = gsmem.unswizzle4(t[tex['pix']:tex['pix'] + w * h // 2], w, h)
        pal = palette(t[tex['clut']:tex['clut'] + 128], 16)
    else:
        idx = t[tex['pix']:tex['pix'] + w * h]
        pal = palette(t[tex['clut']:tex['clut'] + 1024], 256)
    im = Image.new('RGBA', (w, h))
    im.putdata([pal[i] for i in idx])
    return im
