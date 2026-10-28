"""A memory dump of the running game (--control's `ram FILE`): the PS2's 32 MB in FILE and, when the game has extra main
memory (the runtime's Ps2GameInfo::extraRamMb: File 1's models' heap is there), that memory in FILE.extra beside it. Read by
guest address: main memory's mirrors (0x20000000, 0x30000000, 0x80000000, 0xA0000000) taken off, 0x02000000 up the extra.

    dump = bh_ram.Dump("ram.bin"); dump.u32(0x292290); dump.read(0x02000000, 64)
"""
import struct
from pathlib import Path

MAIN = 32 << 20
EXTRA_BASE = 0x02000000


class Dump:
    def __init__(self, path):
        self.main = Path(path).read_bytes()
        extra = Path(str(path) + ".extra")
        self.extra = extra.read_bytes() if extra.exists() else b""

    def read(self, address, size):
        """`size` bytes at the guest address; a ValueError where the dump holds no memory"""
        at = address & 0x1FFFFFFF
        if at + size <= MAIN:
            return self.main[at:at + size]
        if EXTRA_BASE <= at and at + size <= EXTRA_BASE + len(self.extra):
            return self.extra[at - EXTRA_BASE:at - EXTRA_BASE + size]
        raise ValueError(f"{size} bytes at {address:#010x}: not in the dump's memory")

    def holds(self, address, size=4):
        at = address & 0x1FFFFFFF
        return at + size <= MAIN or EXTRA_BASE <= at and at + size <= EXTRA_BASE + len(self.extra)

    def u32(self, address):
        return struct.unpack("<I", self.read(address, 4))[0]
