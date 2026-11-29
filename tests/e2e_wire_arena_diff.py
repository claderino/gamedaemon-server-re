#!/usr/bin/env python3
"""Compare the original and reconstruction arena-game hello frames."""
import re, sys, struct
lines = open(sys.argv[1], encoding='utf-8', errors='replace').read().splitlines()
rx = [bytes.fromhex(m.group(1)) for l in lines if (m := re.search(r'RX ([0-9a-f]+)', l))]
assert len(rx) >= 2, 'need two captured hellos'
orig, ours = rx[0], rx[1]

def norm(b):
    b = bytearray(b)
    # public port at +20, arena-listen port at +26; test offsets differ
    b[22:24] = b'\x00\x00'
    b[28:30] = b'\x00\x00'
    return bytes(b)
print('original  :', orig.hex())
print('recon     :', ours.hex())
a, b = norm(orig), norm(ours)
print('normalized:', a.hex())
print('identical:', a == b)
if a != b:
    sys.exit(1)
print('ARENA WIRE DIFFERENTIAL PASS')
