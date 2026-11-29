#!/usr/bin/env python3
"""Dump a 16-byte-stride command table from the dumped image."""
import struct
import sys

raw = open(sys.argv[1], "rb").read()
base = int(sys.argv[2], 16)
start = int(sys.argv[3], 16)
count = int(sys.argv[4]) if len(sys.argv) > 4 else 80
names = {}
for line in open(sys.argv[5], encoding="utf-8") if len(sys.argv) > 5 else []:
    parts = line.split()
    if len(parts) >= 3 and parts[0] != "#":
        try:
            names[int(parts[0], 16)] = parts[2]
        except ValueError:
            pass
for i in range(count):
    off = start + i * 16
    a, b = struct.unpack_from("<QQ", raw, off)
    n = names.get(a - base, "")
    if a or b:
        print("idx=%3d @%#08x  fn=%#018x rva=%#08x %-28s aux=%#x" % (i, off, a, a - base, n, b))
