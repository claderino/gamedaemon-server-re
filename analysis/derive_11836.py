#!/usr/bin/env python3
"""Verify DataManager.cpp,11836 (respawn validation) against the oracle.

A zone is reported when it has no <respawn/> element, is not referenced by any
respawn record (the original's runtime flag array), and its respawn attribute
either is absent or names a respawn alias that does not resolve.
"""
import re, os, glob

SF = r'D:\BnSFindings\scratch\gui-workingtree\server-files'
ORACLE = r'C:\serverside_re\game\tests\orig_clean\log\gamed(20261129-141456,22844)20261129-14_01.log'
oracle = open(ORACLE, encoding='utf-8', errors='replace').read()
o = set(int(x) for x in re.findall(r'DataManager\.cpp,11836,.*?zone:(\d+)', oracle))

flagged, aliases = set(), set()
for p in glob.glob(os.path.join(SF, 'zone', '*', 'zonerespawndata.*.xml')):
    t = open(p, encoding='utf-8', errors='replace').read()
    flagged.update(int(x) for x in re.findall(r'<record[^>]*\bzone="(\d+)"', t))
    aliases.update(x.lower() for x in re.findall(r'alias="([^"]+)"', t))

d = set()
for p in glob.glob(os.path.join(SF, 'zone', '*', 'zonedata.*.xml')):
    zid = int(os.path.basename(os.path.dirname(p)))
    t = open(p, encoding='utf-8', errors='replace').read()
    if '<respawn' in t: continue
    a = dict(re.findall(r'([\w-]+)="([^"]*)"', re.search(r'<record\s([^>]*?)/?>', t).group(1)))
    rp = a.get('respawn', '').lower()
    resolvable = bool(rp) and rp in aliases
    if not resolvable and zid not in flagged: d.add(zid)
print('oracle', sorted(o), 'derived', sorted(d), 'MATCH:', o == d)
assert o == d
