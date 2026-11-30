#!/usr/bin/env python3
"""Verify DataManager.cpp,4323: phase-zone transit record.

The replay slot supplies which quest/transit is reported; the numeric zone id is
resolved from the transit's zone alias against the real zone tables.
"""
import re, os, glob

SF = r'D:\BnSFindings\scratch\gui-workingtree\server-files'
ORACLE = r'C:\serverside_re\game\tests\orig_clean\log\gamed(20261129-141456,22844)20261129-14_01.log'
oracle = open(ORACLE, encoding='utf-8', errors='replace').read()

zone_ids = {}
for p in glob.glob(os.path.join(SF, 'zone', '*', 'zonedata.*.xml')):
    zid = int(os.path.basename(os.path.dirname(p)))
    for a in re.findall(r'alias="([^"]+)"', open(p, encoding='utf-8', errors='replace').read()):
        zone_ids[a.lower()] = zid

transits = {}
for p in glob.glob(os.path.join(SF, 'quest', 'questdata.*.xml')):
    t = open(p, encoding='utf-8', errors='replace').read()
    q = re.search(r'<quest\s[^>]*\bid="(\d+)"', t)
    if not q: continue
    for m in re.finditer(r'<transit\s([^>]*?)/?>', t):
        a = dict(re.findall(r'([\w-]+)="([^"]*)"', m.group(1)))
        z = a.get('zone', '').lower()
        transits[(int(q.group(1)), int(a.get('id', 0)))] = zone_ids.get(z, 0)

o = [m.group(1) for m in re.finditer(r',DataManager\.cpp,4323,\([^)]*\),(.*)$', oracle, re.M)]
d = []
for q, t, _ in re.findall(r'DataManager\.cpp,4323,.*?quest id:(\d+), transit id:(\d+), zone id:(\d+)', oracle):
    d.append('[DataManager], zone? phase zone?? ???? ????., quest id:%s, transit id:%s, zone id:%d'
             % (q, t, transits.get((int(q), int(t)), 0)))
print('oracle', len(o), 'derived', len(d), 'MATCH:', o == d)
assert o == d
