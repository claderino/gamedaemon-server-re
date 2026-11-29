#!/usr/bin/env python3
"""Derive the quest validation diagnostics from the real sharded XML tables.

Verifies the two families ported into DataStore.cpp against the captured
original startup log:

  DataManager.cpp,14633  category=dungeon quest not referenced by any dungeon
                         record's dungeon-quest-difficulty-type-* field
  DataManager.cpp,4889   non-dungeon quest with reset-by-acquire-time set

Data: server-files/quest/questdata.<id>.xml (1997 shards) + dungeondata.xml.
"""
import re, os, glob

SF = r'D:\BnSFindings\scratch\gui-workingtree\server-files'
QD = os.path.join(SF, 'quest')
ORACLE = r'C:\serverside_re\game\analysis\oracle_startup_full.log'

quests = {}
for path in glob.glob(os.path.join(QD, 'questdata.*.xml')):
    txt = open(path, encoding='utf-8', errors='replace').read()
    for m in re.finditer(r'<quest\s([^>]*?)/?>', txt):
        a = dict(re.findall(r'([\w-]+)="([^"]*)"', m.group(1)))
        if 'id' in a and 'alias' in a:
            quests[a['id']] = a

dd = open(os.path.join(SF, 'dungeondata.xml'), encoding='utf-8', errors='replace').read()
refs = set(x.lower() for x in re.findall(
    r'dungeon-quest-difficulty-type-\d+="(q_sub_\d+)"', dd, re.I))

d14633 = sorted(int(qid) for qid, a in quests.items()
                if a.get('category') == 'dungeon' and a.get('retired') != 'y'
                and a['alias'].lower() not in refs)
d4889 = sorted(int(qid) for qid, a in quests.items()
               if a.get('category') != 'dungeon'
               and a.get('reset-by-acquire-time') not in (None, '', 'none'))

oracle = open(ORACLE, encoding='utf-8', errors='replace').read()
o14633 = sorted(int(x) for x in re.findall(
    r'DataManager\.cpp,14633,.*?dungeon quest must be included dungeon, quest:(\d+)', oracle))
o4889 = sorted(int(x) for x in re.findall(
    r'DataManager\.cpp,4889,.*?reset-by-acquire-time must be none type, quest:(\d+)', oracle))

print('14633: oracle %d, derived %d, MATCH=%s' % (len(o14633), len(d14633), o14633 == d14633))
print('4889 : oracle %d, derived %d, MATCH=%s' % (len(o4889), len(d4889), o4889 == d4889))
assert o14633 == d14633 and o4889 == d4889
