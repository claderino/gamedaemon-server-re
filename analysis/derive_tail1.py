#!/usr/bin/env python3
"""Verify three single-record families derived from the real XML.

  9872   dungeon referring to a zone of type none
  11502  cave referring to a zone of type persistent
  10574  message-district zone id that does not resolve
"""
import re, os, glob

SF = r'D:\BnSFindings\scratch\gui-workingtree\server-files'
ORACLE = r'C:\serverside_re\game\tests\orig_clean\log\gamed(20261129-141456,22844)20261129-14_01.log'
oracle = open(ORACLE, encoding='utf-8', errors='replace').read()

def recs(line):
    return [m.group(1) for m in re.finditer(r',DataManager\.cpp,%d,\([^)]*\),(.*)$' % line, oracle, re.M)]

def rows(name):
    t = open(os.path.join(SF, name), encoding='utf-8-sig', errors='replace').read()
    return [dict(re.findall(r'([\w-]+)="([^"]*)"', m.group(1)))
            for m in re.finditer(r'<record\s([^>]*?)/?>', t)]

zone_ids, zone_type = {}, {}
for p in glob.glob(os.path.join(SF, 'zone', '*', 'zonedata.*.xml')):
    zid = int(os.path.basename(os.path.dirname(p)))
    t = open(p, encoding='utf-8', errors='replace').read()
    for a in re.findall(r'alias="([^"]+)"', t): zone_ids[a.lower()] = zid
    a = dict(re.findall(r'([\w-]+)="([^"]*)"', re.search(r'<record\s([^>]*?)/?>', t).group(1)))
    zone_type[zid] = a.get('zone-type2', '')

def zid_of(v):
    return int(v) if v.isdigit() else zone_ids.get(v.lower())

for line, name, want, fmt in [
        (9872, 'dungeondata.xml', 'none',
         '[dungeon data], invalid zone-type, dungeon:%s, zone:%d, zone-type:none'),
        (11502, 'cavedata.xml', 'persistent',
         '[cave data], invalid zone-type, cave:%s, zone:%d, zone-type:persistent')]:
    d = []
    for r in rows(name):
        zid = zid_of(r.get('zone-1', ''))
        if zid is None or zone_type.get(zid) != want: continue
        d.append(fmt % (r['id'], zid))
    o = recs(line)
    print(line, 'oracle', len(o), 'derived', len(d), 'MATCH:', o == d)
    assert o == d

o = recs(10574)
d = []
for r in rows('messagebyitemdistrictdata.xml'):
    for k, v in r.items():
        m = re.match(r'zone\d+-(\d+)$', k)
        if m and zid_of(v) not in zone_type:
            d.append('[data], loadHiddenFieldFromMessageByItemDistrict; cannot find zone, '
                     'key:%s, zone-index:%s, zone-id:%s' % (r['id'], m.group(1), v))
print('10574 oracle', len(o), 'derived', len(d), 'MATCH:', o == d)
assert o == d
