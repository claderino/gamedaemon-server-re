#!/usr/bin/env python3
"""Verify DataManager.cpp,11911 zone-env position diagnostics.

The original checks each zoneenv2spawn's resolved env2place position against the
zone's sector bounds, scaled by 64 (upper bound exclusive). Env2place aliases
resolve globally across all zone/*/zoneenv2placedata.*.xml files.
"""
import re, os, glob

SF = r'D:\BnSFindings\scratch\gui-workingtree\server-files'
ORACLE = r'C:\serverside_re\game\analysis\oracle_startup_full.log'
oracle = open(ORACLE, encoding='utf-8', errors='replace').read()
o = [m.group(1) for m in re.finditer(r',DataManager\.cpp,11911,\([^)]*\),(.*)$', oracle, re.M)]

places = {}
for pf in glob.glob(os.path.join(SF, 'zone', '*', 'zoneenv2placedata.*.xml')):
    for m in re.finditer(r'<record\s([^>]*?)/?>', open(pf, encoding='utf-8', errors='replace').read()):
        r = dict(re.findall(r'([\w-]+)="([^"]*)"', m.group(1)))
        if 'alias' in r and 'action-point' in r:
            p = [int(x) for x in r['action-point'].split(',')]
            places[r['alias'].lower()] = (p[0], p[1])

spawns = []
for m in re.finditer(r'<record\s([^>]*?)/?>',
                     open(os.path.join(SF, 'zoneenv2spawndata.xml'), encoding='utf-8', errors='replace').read()):
    r = dict(re.findall(r'([\w-]+)="([^"]*)"', m.group(1)))
    if 'id' in r and 'zone' in r and 'env2place' in r:
        spawns.append((int(r['zone']), int(r['id']), r['env2place'].lower()))

d = []
for p in glob.glob(os.path.join(SF, 'zone', '*', 'zonedata.*.xml')):
    zid = int(os.path.basename(os.path.dirname(p)))
    t = open(p, encoding='utf-8', errors='replace').read()
    m = re.search(r'<record\s([^>]*?)/?>', t)
    if not m: continue
    a = dict(re.findall(r'([\w-]+)="([^"]*)"', m.group(1)))
    try:
        xmin = int(float(a['sector-xmin'])) * 64
        xmax = (int(float(a['sector-xmax'])) + 1) * 64
        ymin = int(float(a['sector-ymin'])) * 64
        ymax = (int(float(a['sector-ymax'])) + 1) * 64
    except Exception:
        continue
    for sz, sid, place in spawns:
        if sz != zid: continue
        xy = places.get(place)
        if not xy: continue
        x, y = xy
        if x == 0 and y == 0: continue
        if x < xmin or x >= xmax or y < ymin or y >= ymax:
            d.append((zid, sid, 'Manager::validateGeoZone() zone %d Env id (%d) position is out of '
                      'range(zone.x/y min max [%d,%d]-[%d,%d]' % (zid, sid, xmin, ymin, xmax, ymax)))
d.sort()
print('oracle', len(o), 'derived', len(d), 'MATCH:', [x[2] for x in d] == o)
for z, sid, txt in d[:5]: print(' ', z, sid, txt)
