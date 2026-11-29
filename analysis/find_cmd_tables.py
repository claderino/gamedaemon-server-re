#!/usr/bin/env python3
"""Find pointer tables in the dumped image that reference app-layer handlers."""
import struct
import sys

raw = open(sys.argv[1], "rb").read()
base = int(sys.argv[2], 16) if len(sys.argv) > 2 else 0x7ff78b0c0000
target = base + int(sys.argv[3], 16) if len(sys.argv) > 3 else base + 0x28e310
pat = struct.pack("<Q", target)
pos = 0
while True:
    i = raw.find(pat, pos)
    if i < 0:
        break
    print("reference at RVA %#x" % i)
    lo = max(0, i - 0x80)
    hi = min(len(raw), i + 0x80)
    vals = []
    for a in range(lo, hi, 8):
        v = struct.unpack_from("<Q", raw, a)[0]
        vals.append((a, v))
    for a, v in vals:
        mark = " <== handler" if v == target else ""
        print("  %#08x : %#018x%s" % (a, v, mark))
    pos = i + 1
