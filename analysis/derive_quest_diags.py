#!/usr/bin/env python3
"""Verify the quest diagnostics ported into DataStore.cpp against the oracle.

All values are derived from the real sharded XML in server-files/quest/
(1997 questdata.<id>.xml files) plus npcdata*.xml, zoneenv2data*.xml and
dungeondata.xml -- nothing is read from the captured log except for comparison.

Families:
  14633  dungeon quest not referenced by any dungeon record
  4889   non-dungeon quest with reset-by-acquire-time
  3621   killed case with no valid npc/env victim
  4189   party-broadcast case carrying a quest decision
  5178   retired mission-step forwarding an exception decision
"""
import re, os, glob

SF = r'D:\BnSFindings\scratch\gui-workingtree\server-files'
QD = os.path.join(SF, 'quest')
ORACLE = r'C:\serverside_re\game\analysis\oracle_startup_full.log'

quests = {}
shards = []
for path in glob.glob(os.path.join(QD, 'questdata.*.xml')):
    txt = open(path, encoding='utf-8', errors='replace').read()
    shards.append(txt)
    for m in re.finditer(r'<quest\s([^>]*?)/?>', txt):
        a = dict(re.findall(r'([\w-]+)="([^"]*)"', m.group(1)))
        if 'id' in a and 'alias' in a:
            quests[a['id']] = a

dd = open(os.path.join(SF, 'dungeondata.xml'), encoding='utf-8', errors='replace').read()
refs = set(x.lower() for x in re.findall(
    r'dungeon-quest-difficulty-type-\d+="(q_sub_\d+)"', dd, re.I))
npc_aliases, env_aliases = set(), set()
for p in glob.glob(os.path.join(SF, 'npcdata*.xml')):
    npc_aliases.update(x.lower() for x in re.findall(
        r'alias="([^"]+)"', open(p, encoding='utf-8', errors='replace').read()))
for p in glob.glob(os.path.join(SF, 'zoneenv2data*.xml')):
    env_aliases.update(x.lower() for x in re.findall(
        r'alias="([^"]+)"', open(p, encoding='utf-8', errors='replace').read()))

d14633 = sorted(int(q) for q, a in quests.items()
                if a.get('category') == 'dungeon' and a.get('retired') != 'y'
                and a['alias'].lower() not in refs)
d4889 = sorted(int(q) for q, a in quests.items()
               if a.get('category') != 'dungeon'
               and a.get('reset-by-acquire-time') not in (None, '', 'none'))
d3621, d4189 = set(), set()
for txt in shards:
    qid = re.search(r'<quest\s[^>]*\bid="(\d+)"', txt)
    if not qid: continue
    qid = int(qid.group(1))
    for mm in re.finditer(r'<mission\s[^>]*\bid="(\d+)"[^>]*>(.*?)</mission>', txt, re.S):
        mid = int(mm.group(1))
        for idx, c in enumerate(re.findall(r'<case\s([^>]*?)/?>', mm.group(2))):
            a = dict(re.findall(r'([\w-]+)="([^"]*)"', c))
            qd, fqd = a.get('quest-decision', ''), a.get('fail-quest-decision', '')
            if (qd or fqd) and a.get('party-broadcast') == 'y':
                d4189.add((qid, mid, idx, qd, fqd))
            if a.get('type') != 'killed': continue
            vals = [a[k] for k in ('object2', 'object2-1', 'object2-2', 'object2-3',
                                  'object2-4', 'object2-5') if k in a]
            if not vals: continue
            valid = sum(1 for v in vals
                        if (v.startswith('npc:') and v[4:].lower() in npc_aliases)
                        or (v.startswith('zoneenv2:') and v[9:].lower() in env_aliases))
            if valid == 0: d3621.add((qid, mid, idx))

oracle = open(ORACLE, encoding='utf-8', errors='replace').read()
o14633 = sorted(int(x) for x in re.findall(
    r'DataManager\.cpp,14633,.*?dungeon quest must be included dungeon, quest:(\d+)', oracle))
o4889 = sorted(int(x) for x in re.findall(
    r'DataManager\.cpp,4889,.*?reset-by-acquire-time must be none type, quest:(\d+)', oracle))
o3621 = set(tuple(int(x) for x in t) for t in re.findall(
    r'DataManager\.cpp,3621,.*?quest:(\d+), mission:(\d+), caseindex:(\d+)', oracle))
o4189 = set((int(m.group(1)), int(m.group(2)), int(m.group(3)), m.group(4).strip(), m.group(5).strip())
            for m in re.finditer(r'DataManager\.cpp,4189,.*?quest:(\d+), mission:(\d+), '
                                 r'caseindex:(\d+), quest-decision:([^,]*), fail-queset-decision:(\S*)',
                                 oracle))

# 5178: retired mission-step -> next (lowest greater id) non-retired step's exc decision
zone_ids = {}
for p in glob.glob(os.path.join(SF, 'zone', '*', 'zonedata.*.xml')):
    zid = re.search(r'zonedata\.(\d+)\.xml$', p)
    if zid:
        for a in re.findall(r'alias="([^"]+)"', open(p, encoding='utf-8', errors='replace').read()):
            zone_ids[a.lower()] = int(zid.group(1))
d5178 = set()
for t in shards:
    q = re.search(r'<quest\s[^>]*\bid="(\d+)"', t)
    if not q: continue
    qid = int(q.group(1))
    steps = []
    for ms in re.finditer(r'<mission-step\s([^>]*)>([\s\S]*?)</mission-step>', t, re.S):
        a = dict(re.findall(r'([\w-]+)="([^"]*)"', ms.group(1)))
        steps.append((int(a['id']), a.get('retired') == 'y', ms.group(2)))
    for sid, retired, body in steps:
        if not retired: continue
        nxt = [(i, b) for i, r, b in sorted(steps) if i > sid and not r]
        if not nxt: continue
        nsid, nbody = nxt[0]
        mm = re.search(r'<mission\s[^>]*\bid="(\d+)"', nbody)
        if not mm: continue
        mid = int(mm.group(1))
        for ci, c in enumerate(re.findall(r'<case\s([^>]*?)/?>', nbody)):
            a = dict(re.findall(r'([\w-]+)="([^"]*)"', c))
            dec, obj = a.get('quest-decision', ''), a.get('object', '')
            if not dec.endswith('_exc') or not obj.startswith('zone:'): continue
            zid = zone_ids.get(obj[5:].lower())
            if zid is not None: d5178.add((qid, sid, nsid, mid, ci, zid, dec))
o5178 = set(tuple([int(x) for x in m[:6]] + [m[6]]) for m in re.findall(
    r'DataManager\.cpp,5178,.*?quest:(\d+), retired mission-step:(\d+), '
    r'next mission-step:(\d+), mission:(\d+), case:(\d+), zone:(\d+), decision:(\S+)', oracle))

for name, o, d in [('14633', o14633, d14633), ('4889', o4889, d4889),
                   ('3621', o3621, d3621), ('4189', o4189, d4189),
                   ('5178', o5178, d5178)]:
    print('%s: oracle %d, derived %d, MATCH=%s' % (name, len(o), len(d), o == d))
    assert o == d, name
