"""The GS's local memory addressing, from the runtime's hw/gs/gsmemory.cpp (the GS User's Manual's page, block and column
arrangements): enough to read a 4 or 8 bit texture that a game uploads as 32 bit pixels"""

def block32(bx, by):
    return (bx & 1) | (by & 1) << 1 | (bx & 2) << 1 | (by & 2) << 2 | (bx & 4) << 2

def block16(bx, by):
    return (by & 1) | (bx & 1) << 1 | (by & 2) << 1 | (bx & 2) << 2 | (by & 4) << 2

def column32(x, y):
    return (x & 1) | (y & 1) << 1 | (x & 6) << 1 | (y & 6) << 3

def _column4():
    table = [[0] * 32 for _ in range(16)]
    for y in range(16):
        column, row = y >> 2, y & 3
        for x in range(32):
            group, i = x >> 3, x & 7
            j = i ^ 4 if ((row >> 1) ^ (column & 1)) else i
            table[y][x] = column * 128 + (row & 1) * 16 + group * 2 + (j & 1) * 8 + (j >> 1) * 32 + (row >> 1)
    return table

COLUMN4 = _column4()

COLUMN8 = [
    [0, 4, 16, 20, 32, 36, 48, 52, 2, 6, 18, 22, 34, 38, 50, 54],
    [8, 12, 24, 28, 40, 44, 56, 60, 10, 14, 26, 30, 42, 46, 58, 62],
    [33, 37, 49, 53, 1, 5, 17, 21, 35, 39, 51, 55, 3, 7, 19, 23],
    [41, 45, 57, 61, 9, 13, 25, 29, 43, 47, 59, 63, 11, 15, 27, 31],
    [96, 100, 112, 116, 64, 68, 80, 84, 98, 102, 114, 118, 66, 70, 82, 86],
    [104, 108, 120, 124, 72, 76, 88, 92, 106, 110, 122, 126, 74, 78, 90, 94],
    [65, 69, 81, 85, 97, 101, 113, 117, 67, 71, 83, 87, 99, 103, 115, 119],
    [73, 77, 89, 93, 105, 109, 121, 125, 75, 79, 91, 95, 107, 111, 123, 127],
    [128, 132, 144, 148, 160, 164, 176, 180, 130, 134, 146, 150, 162, 166, 178, 182],
    [136, 140, 152, 156, 168, 172, 184, 188, 138, 142, 154, 158, 170, 174, 186, 190],
    [161, 165, 177, 181, 129, 133, 145, 149, 163, 167, 179, 183, 131, 135, 147, 151],
    [169, 173, 185, 189, 137, 141, 153, 157, 171, 175, 187, 191, 139, 143, 155, 159],
    [224, 228, 240, 244, 192, 196, 208, 212, 226, 230, 242, 246, 194, 198, 210, 214],
    [232, 236, 248, 252, 200, 204, 216, 220, 234, 238, 250, 254, 202, 206, 218, 222],
    [193, 197, 209, 213, 225, 229, 241, 245, 195, 199, 211, 215, 227, 231, 243, 247],
    [201, 205, 217, 221, 233, 237, 249, 253, 203, 207, 219, 223, 235, 239, 251, 255],
]

def address32(x, y, bw):
    """word address of a 32 bit pixel (bw in 64 pixel units)"""
    page = (y >> 5) * bw + (x >> 6)
    return (page * 32 + block32((x >> 3) & 7, (y >> 3) & 3)) << 6 | column32(x & 7, y & 7)

def address4(x, y, bw):
    """nibble address of a 4 bit pixel"""
    page = (y >> 7) * (bw >> 1) + (x >> 7)
    return (page * 32 + block16((x >> 5) & 3, (y >> 4) & 7)) << 9 | COLUMN4[y & 15][x & 31]

def address8(x, y, bw):
    """byte address of an 8 bit pixel"""
    page = (y >> 6) * (bw >> 1) + (x >> 7)
    return (page * 32 + block32((x >> 4) & 7, (y >> 4) & 3)) << 8 | COLUMN8[y & 15][x & 15]

def _uploaded(data, w32, h32):
    """GS memory holding `data` as uploaded as w32 x h32 32 bit pixels"""
    bw32 = max((w32 + 63) // 64, 1)
    vm = bytearray(max(len(data), 1) * 4 + 65536)
    for y in range(h32):
        for x in range(w32):
            src = (y * w32 + x) * 4
            a = address32(x, y, bw32) * 4
            vm[a:a + 4] = data[src:src + 4]
    return vm


def unswizzle4(data, w, h):
    """a w x h 4 bit texture's indices from its bytes as uploaded as 32 bit pixels ((w / 2) x (h / 4))"""
    vm = _uploaded(data, max(w // 2, 1), max(h // 4, 1))
    bw4 = max(w // 64, 2)
    out = []
    for y in range(h):
        for x in range(w):
            n = address4(x, y, bw4)
            byte = vm[n >> 1]
            out.append((byte >> 4) if n & 1 else (byte & 15))
    return out


def unswizzle8(data, w, h):
    """a w x h 8 bit texture's indices from its bytes as uploaded as 32 bit pixels ((w / 2) x (h / 2))"""
    vm = _uploaded(data, max(w // 2, 1), max(h // 2, 1))
    bw8 = max(w // 64, 2)
    return [vm[address8(x, y, bw8)] for y in range(h) for x in range(w)]
