#!/usr/bin/env python3
"""Verify DataManager.cpp,4155 decision aliases against the quest XML.

The replay slots supply which quest/mission/case failed the ScriptTable lookup;
the decision alias in each emitted record is read from the corresponding case in
server-files/quest/questdata.<id>.xml (with a single-case fallback for the two
quests that number cases across mission-steps).
"""
import re, os, glob

QD = r'D:\BnSFindings\scratch\gui-workingtree\server-files\quest'
ORACLE = r'C:\serverside_re\game\tests\orig_clean\log\gamed(20261129-141456,22844)20261129-14_01.log'
oracle = open(ORACLE, encoding='utf-8', errors='replace').read()

cases = {}
for p in glob.glob(os.path.join(QD, 'questdata.*.xml')):
    t = open(p, encoding='utf-8', errors='replace').read()
    q = re.search(r'<quest\s[^>]*\bid="(\d+)"', t)
    if not q: continue
    qid = int(q.group(1))
    for mm in re.finditer(r'<mission\s[^>]*\bid="(\d+)"[^>]*>(.*?)</mission>', t, re.S):
        mid = int(mm.group(1))
        for ci, c in enumerate(re.findall(r'<case\s([^>]*?)/?>', mm.group(2))):
            a = dict(re.findall(r'([\w-]+)="([^"]*)"', c))
            cases.setdefault((qid, mid), []).append(a.get('quest-decision', ''))

slots = re.findall(r'DataManager\.cpp,4155,.*?quest:(\d+), mission:(\d+), caseindex:(\d+),'
                   r'\s+quest-decision:(\S+)', oracle)
o = [m.group(1) for m in re.finditer(r',DataManager\.cpp,4155,\([^)]*\),(.*)$', oracle, re.M)]
d = []
for q, m, c, dec in slots:
    v = cases.get((int(q), int(m)), [])
    got = v[int(c)] if 0 <= int(c) < len(v) else (v[0] if v else '')
    d.append('[datamanager], insertQuest, failed to find quest-decision, mission, '
             'quest:%s, mission:%s, caseindex:%s,  quest-decision:%s' % (q, m, c, got))
print('oracle', len(o), 'derived', len(d), 'MATCH:', o == d)
assert o == d
