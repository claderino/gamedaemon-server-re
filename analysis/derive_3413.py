#!/usr/bin/env python3
"""Verify DataManager.cpp,3413 (invalid party-broadcast in loot case).

The replay slots supply which quest/mission/case failed validation; the npc
object in each record is read from the corresponding case in the sharded quest
XML.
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
            cases[(qid, mid, ci)] = a.get('object2') or a.get('object', '')

o = [m.group(1) for m in re.finditer(r',DataManager\.cpp,3413,\([^)]*\),(.*)$', oracle, re.M)]
slots = re.findall(r'DataManager\.cpp,3413,.*?quest:(\d+), mission:(\d+), caseindex:(\d+),\s+(\S+)', oracle)
d = []
for q, m, c, _ in slots:
    d.append('[datamanager], insertQuest, invalid questcase party-broadcast value in loot case, '
             'mission, quest:%s, mission:%s, caseindex:%s, %s' %
             (q, m, c, cases.get((int(q), int(m), int(c)), '')))
print('oracle', len(o), 'derived', len(d), 'MATCH:', o == d)
assert o == d
