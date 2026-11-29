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
orig_t = sys.argv[2] if len(sys.argv) > 2 else '17:11:40'
ours_t = sys.argv[3] if len(sys.argv) > 3 else '17:19:38'
def merge(times):
    out = []
    for t in times.split(','):
        out.extend(groups[t])
    return out
orig = merge(orig_t)
ours = merge(ours_t)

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
sa, sb = set(a), set(b)
print('matched %d/%d distinct frame types' % (len(sa & sb), len(sa)))
if sa != sb:
    print('MISSING:', sa - sb); print('EXTRA:', sb - sa); sys.exit(1)
print('CACHE WIRE DIFFERENTIAL PASS')
