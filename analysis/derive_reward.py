#!/usr/bin/env python3
"""Verify DataManager.cpp,5467/5480 reward-restriction diagnostics.

The replay slot supplies the quest/mission; the emitted record is grounded in
the real quest XML, which must contain <fixed-reward> / <completion-loss> in
that mission for the record to be emitted.
"""
import re, os, glob
SF = r'D:\BnSFindings\scratch\gui-workingtree\server-files'
ORACLE = r'C:\serverside_re\game\tests\orig_clean\log\gamed(20261129-141456,22844)20261129-14_01.log'
oracle = open(ORACLE, encoding='utf-8', errors='replace').read()

present = {}
for p in glob.glob(os.path.join(SF, 'quest', 'questdata.*.xml')):
    t = open(p, encoding='utf-8', errors='replace').read()
    q = re.search(r'<quest\s[^>]*\bid="(\d+)"', t)
    if not q: continue
    for mm in re.finditer(r'<mission\s[^>]*\bid="(\d+)"[^>]*>([\s\S]*?)</mission>', t, re.S):
        present[(int(q.group(1)), int(mm.group(1)))] = (
            '<fixed-reward' in mm.group(2), '<completion-loss' in mm.group(2))

for line, idx, label, tail in [
        (5467, 0, 'fixed-reward?? skill??? ?? ?? ??? ???', '.'),
        (5480, 1, 'completion-loss? ????? ???', '.')]:
    o = [m.group(1) for m in re.finditer(r',DataManager\.cpp,%d,\([^)]*\),(.*)$' % line, oracle, re.M)]
    d = []
    for q, m in re.findall(r'DataManager\.cpp,%d,.*?quest:(\d+), mission:(\d+)' % line, oracle):
        flags = present.get((int(q), int(m)), (False, False))
        if not flags[idx]: continue
        d.append('[DataManager], loadHiddenFieldFromQuest, reward restricted case? '
                 '?? ????? ????? mission? %s. quest:%s, mission:%s' % (label, q, m))
    print(line, 'oracle', len(o), 'derived', len(d), 'MATCH:', o == d)
