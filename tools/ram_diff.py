#!/usr/bin/env python3
"""Lists where two dumps of main memory differ (PS2_REPLAY_DUMP), as ranges: ram_diff.py A B [--skip-stack]"""
import sys

a = open(sys.argv[1], "rb").read()
b = open(sys.argv[2], "rb").read()
end = 0x1F00000 if "--skip-stack" in sys.argv else len(a)
i = 0
ranges = []
while i < end:
    if a[i] != b[i]:
        j = i
        while j + 1 < end and (a[j + 1] != b[j + 1] or (j + 1 < end - 1 and a[j + 2] != b[j + 2])) and j - i < 4096:
            j += 1
        ranges.append((i, j))
        i = j + 1
    else:
        i += 1
print(f"{len(ranges)} ranges differ")
for lo, hi in ranges[:30]:
    print(f"  {lo:08x}-{hi:08x} ({hi - lo + 1} bytes): {a[lo:lo+8].hex()} / {b[lo:lo+8].hex()}")
