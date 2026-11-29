#!/usr/bin/env python3
"""Compare original vs reconstruction lobby-game hello/world-list frames."""
import re, sys
from collections import Counter
lines = open(sys.argv[1], encoding='utf-8', errors='replace').read().splitlines()
groups = {}
for l in lines:
    m = re.match(r'(\d\d:\d\d:\d\d) ([CS])->([CS]) ([0-9a-f]+)', l)
    if m:
        groups.setdefault(m.group(1), []).append((m.group(2)+'->'+m.group(3), m.group(4)))
orig = groups['17:38:07']; ours = groups['17:49:03']

def frames(entries):
    out = []
    for d, h in entries:
        b = bytes.fromhex(h); pos = 0
        while pos + 2 <= len(b):
            n = int.from_bytes(b[pos:pos+2], 'little')
            if n < 2 or pos + n > len(b): break
            pkt = bytearray(b[pos:pos+n])
            if len(pkt) == 12 and pkt[2:4] == b'\x01\x00':
                pkt[10:12] = b'\x00\x00'  # internal-port differs by test offset
            out.append((d, pkt.hex())); pos += n
    return out
a, b = frames(orig), frames(ours)
print('original:'); [print(' ', d, h) for d, h in a]
print('reconstruction:'); [print(' ', d, h) for d, h in b]
sa, sb = set(a), set(b)
print('matched %d/%d distinct frame types' % (len(sa & sb), len(sa)))
if sa != sb:
    print('MISSING', sa - sb); print('EXTRA', sb - sa); sys.exit(1)
print('LOBBY WIRE DIFFERENTIAL PASS')
