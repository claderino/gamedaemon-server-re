#!/usr/bin/env python3
"""Compare original vs reconstruction cache-game wire frames (packet-level)."""
import re, sys
from collections import Counter
lines = open(sys.argv[1], encoding='utf-8', errors='replace').read().splitlines()
groups = {}
for l in lines:
    m = re.match(r'(\d\d:\d\d:\d\d) ([CS])->([CS]) ([0-9a-f]+)', l)
    if m:
        t = m.group(1)
        groups.setdefault(t, []).append((m.group(2)+'->'+m.group(3), m.group(4)))
orig = groups['17:11:40']
ours = groups['17:19:38']

def frames(entries):
    out = []
    for d, h in entries:
        b = bytes.fromhex(h)
        pos = 0
        while pos + 2 <= len(b):
            n = int.from_bytes(b[pos:pos+2], 'little')
            if n < 2 or pos + n > len(b): break
            pkt = bytearray(b[pos:pos+n])
            if len(pkt) == 28 and pkt[2:4] == b'\x01\x00':
                pkt[12:14] = b'\x00\x00'  # configured public-port differs by offset
            out.append((d, pkt.hex()))
            pos += n
    return out
a, b = frames(orig), frames(ours)
print('original:');  [print(' ', d, h) for d, h in a]
print('reconstruction:'); [print(' ', d, h) for d, h in b]
ca, cb = Counter(a), Counter(b)
missing = ca - cb; extra = cb - ca
print('matched %d/%d frames; missing=%d extra=%d' % (sum((ca & cb).values()), sum(ca.values()), sum(missing.values()), sum(extra.values())))
if missing or extra:
    print('MISSING:', list(missing.elements()))
    print('EXTRA:', list(extra.elements()))
    sys.exit(1)
print('CACHE WIRE DIFFERENTIAL PASS')
