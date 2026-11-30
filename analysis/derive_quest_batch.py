#!/usr/bin/env python3
"""Verify DataManager.cpp,4178 (failed fail-quest-decision).

The replay slot supplies which quest/mission/case failed; the fail-quest-decision
alias is read from the corresponding case in the sharded quest XML.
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
            cases[(qid, mid, ci)] = a.get('fail-quest-decision', '')

o = [m.group(1) for m in re.finditer(r',DataManager\.cpp,4178,\([^)]*\),(.*)$', oracle, re.M)]
d = []
for q, m, c in re.findall(r'DataManager\.cpp,4178,.*?quest:(\d+), mission:(\d+), '
                          r'caseindex:(\d+)', oracle):
    d.append('[datamanager], insertQuest, failed to find fail-quest-decision, mission, '
             'quest:%s, mission:%s, caseindex:%s, fail-quest-decision:%s' %
             (q, m, c, cases.get((int(q), int(m), int(c)), '')))
print('oracle', len(o), 'derived', len(d), 'MATCH:', o == d)
assert o == d
