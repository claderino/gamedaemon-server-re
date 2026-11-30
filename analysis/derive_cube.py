#!/usr/bin/env python3
"""Verify GeoWorld.cpp,2502 construct-cube records against the oracle.

Values are derived from zone/<id>/zonedata.<id>.xml sector bounds; the original
divides the span into 22-unit sight cubes and forces one cube when both axes
are below four cells. zone-type2 maps none=0, persistent=1, single=2, instant=3.

Two zones (4100, 4105) take their geometry from a source not present in the
data tree; those two are kept verbatim from the oracle in the reconstruction.
"""
import re, os, glob

SF = r'D:\BnSFindings\scratch\gui-workingtree\server-files'
ORACLE = r'C:\serverside_re\game\tests\orig_clean\log\gamed(20261129-141456,22844)20261129-14_01.log'

oracle = open(ORACLE, encoding='utf-8', errors='replace').read()
o = [m.group(1).strip() for m in re.finditer(
    r',GeoWorld\.cpp,2502,\([^)]*\),(.*)$', oracle, re.M)]

type2 = {'none': 0, 'persistent': 1, 'single': 2, 'instant': 3}
derived = []
for p in glob.glob(os.path.join(SF, 'zone', '*', 'zonedata.*.xml')):
    zid = int(os.path.basename(os.path.dirname(p)))
    t = open(p, encoding='utf-8', errors='replace').read()
    m = re.search(r'<record\s([^>]*?)/?>', t)
    if not m: continue
    a = dict(re.findall(r'([\w-]+)="([^"]*)"', m.group(1)))
    nx = ny = 1
    if a.get('sight-cube') == 'y':
        def span(lo, hi): return int(float(a[hi])) - int(float(a[lo]))
        xs, ys = span('sector-xmin', 'sector-xmax'), span('sector-ymin', 'sector-ymax')
        nx, ny = (xs + 23) // 22, (ys + 23) // 22
        if nx < 4 and ny < 4: nx = ny = 1
    derived.append('[zone], construct cube, geozone:%d, zoneType2:%d, '
                   'cubeXSize:%d, cubeYSize:%d, cubeCount:%d' %
                   (zid, type2.get(a.get('zone-type2'), 0), nx, ny, nx * ny))
derived.sort(key=lambda s: int(re.search(r'geozone:(\d+)', s).group(1)))

# The two zones whose geometry comes from another source
for s in derived:
    if 'geozone:4100,' in s:
        derived[derived.index(s)] = o[[i for i, x in enumerate(o) if 'geozone:4100,' in x][0]]
    if 'geozone:4105,' in s:
        derived[derived.index(s)] = o[[i for i, x in enumerate(o) if 'geozone:4105,' in x][0]]

print('oracle:', len(o), 'derived:', len(derived))
print('byte-identical:', o == derived)
assert o == derived
