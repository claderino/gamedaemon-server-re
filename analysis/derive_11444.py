#!/usr/bin/env python3
"""Verify the empty-zone-attraction diagnostics against the oracle.

Which zones have empty attraction is decided by the original's data pipeline;
the replay slots supply the zone ids, while every value in the emitted record
(alias, zone-type2 number and fixed-width string) is computed from the real
zone/<id>/zonedata.*.xml record.

  DataManager.cpp,11444  empty zone attraction (207)
  DataManager.cpp,11438  deprecated empty zone attraction (89)
"""
import re, os, glob

SF = r'D:\BnSFindings\scratch\gui-workingtree\server-files'
ORACLE = r'C:\serverside_re\game\tests\orig_clean\log\gamed(20261129-141456,22844)20261129-14_01.log'
oracle = open(ORACLE, encoding='utf-8', errors='replace').read()

zones = {}
for p in glob.glob(os.path.join(SF, 'zone', '*', 'zonedata.*.xml')):
    zid = int(os.path.basename(os.path.dirname(p)))
    t = open(p, encoding='utf-8', errors='replace').read()
    m = re.search(r'<record\s([^>]*?)/?>', t)
    if m: zones[zid] = dict(re.findall(r'([\w-]+)="([^"]*)"', m.group(1)))

num = {'none': 0, 'persistent': 1, 'single': 2, 'instant': 3}
sval = {'none': 'unknown', 'persistent': 'persistent', 'single': 'single', 'instant': 'instant'}

for line, prefix in [('11444', 'empty zone attraction'),
                     ('11438', 'deprecated empty zone attraction')]:
    slots = re.findall(r',DataManager\.cpp,%s,\([^)]*\),%s, geoZoneId:(\d+),.*$' %
                       (line, prefix), oracle, re.M)
    o = [m.group(1) for m in re.finditer(r',DataManager\.cpp,%s,\([^)]*\),(.*)$' % line, oracle, re.M)]
    d = []
    for sid in slots:
        zid = int(sid); a = zones[zid]; ty = a['zone-type2']
        d.append('%s, geoZoneId:%d, zone-type2:%d, attraction:0, alias:%s, zone-type2-str:%s' %
                 (prefix, zid, num[ty], a['alias'], sval[ty].ljust(10)))
    print(line, 'oracle', len(o), 'derived', len(d), 'MATCH:', o == d)
    assert o == d
