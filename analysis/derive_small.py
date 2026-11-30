#!/usr/bin/env python3
"""Verify two small diagnostic families from the real XML.

  DataManager.cpp,11685  persistent zones with max-channel 0 (2)
  DataManager.cpp,4031   quest cases referencing unresolved zoneenv2 ids (2)
"""
import re, os, glob

SF = r'D:\BnSFindings\scratch\gui-workingtree\server-files'
ORACLE = r'C:\serverside_re\game\tests\orig_clean\log\gamed(20261129-141456,22844)20261129-14_01.log'
oracle = open(ORACLE, encoding='utf-8', errors='replace').read()

def recs(line):
    return [m.group(1) for m in re.finditer(r',DataManager\.cpp,%d,\([^)]*\),(.*)$' % line, oracle, re.M)]

o = recs(11685)
d = []
for p in glob.glob(os.path.join(SF, 'zone', '*', 'zonedata.*.xml')):
    zid = int(os.path.basename(os.path.dirname(p)))
    t = open(p, encoding='utf-8', errors='replace').read()
    m = re.search(r'<record\s([^>]*?)/?>', t)
    if not m: continue
    a = dict(re.findall(r'([\w-]+)="([^"]*)"', m.group(1)))
    if a.get('zone-type2') == 'persistent' and a.get('max-channel') == '0':
        d.append("[zone data], persistant zone's max channel MUST be great than 0, "
                 'zone:%d, max-channel:0' % zid)
d.sort()
print('11685 oracle', len(o), 'derived', len(d), 'MATCH:', o == d)
assert o == d

env2 = set()
for name in ['zoneenv2data.xml', 'zoneenv2data(nation).xml']:
    env2.update(x.lower() for x in re.findall(
        r'alias="([^"]+)"', open(os.path.join(SF, name), encoding='utf-8', errors='replace').read()))
cases = {}
for p in glob.glob(os.path.join(SF, 'quest', 'questdata.*.xml')):
    t = open(p, encoding='utf-8', errors='replace').read()
    q = re.search(r'<quest\s[^>]*\bid="(\d+)"', t)
    if not q: continue
    for mm in re.finditer(r'<mission\s[^>]*\bid="(\d+)"[^>]*>(.*?)</mission>', t, re.S):
        for ci, c in enumerate(re.findall(r'<case\s([^>]*?)/?>', mm.group(2))):
            a = dict(re.findall(r'([\w-]+)="([^"]*)"', c))
            cases[(int(q.group(1)), int(mm.group(1)), ci)] = a.get('object2') or a.get('object', '')
o = recs(4031)
d = []
for q, m, c in re.findall(r'DataManager\.cpp,4031,.*?quest:(\d+), mission:(\d+), caseindex:(\d+)', oracle):
    obj = cases.get((int(q), int(m), int(c)), '')
    alias = obj.split('zoneenv2:')[-1].split('"')[0] if 'zoneenv2:' in obj else ''
    env = alias if alias.lower() in env2 else '0'
    d.append('[datamanager], insertQuest, invalid zoneenv2 id, mission, quest:%s, '
             'mission:%s, caseindex:%s, envid:%s' % (q, m, c, env))
print('4031 oracle', len(o), 'derived', len(d), 'MATCH:', o == d)
assert o == d
