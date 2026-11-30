import re, os, glob

QD = r'D:\BnSFindings\scratch\gui-workingtree\server-files\quest'
ORACLE = r'C:\serverside_re\game\tests\orig_clean\log\gamed(20261129-141456,22844)20261129-14_01.log'
oracle = open(ORACLE, encoding='utf-8', errors='replace').read()
o = [m.group(1) for m in re.finditer(r',DataManager\.cpp,5628,\([^)]*\),(.*)$', oracle, re.M)]
print('oracle', len(o), o)

dec = {}
for p in glob.glob(os.path.join(QD, 'questdata.*.xml')):
    t = open(p, encoding='utf-8', errors='replace').read()
    q = re.search(r'<quest\s[^>]*\bid="(\d+)"', t)
    if not q: continue
    for f in re.finditer(r'<mission-step-fail\s([^>]*?)/?>', t):
        a = dict(re.findall(r'([\w-]+)="([^"]*)"', f.group(1)))
        if 'quest-decision' in a:
            dec[int(q.group(1))] = a['quest-decision']

d = []
for q, _ in re.findall(r'DataManager\.cpp,5628,.*?quest:(\d+), quest-decision:(\S+)', oracle):
    d.append('[Datamanager], loadHiddenFieldFromQuest, mission-step-fail? quest-decision? '
             '?? ? ????. quest:%s, quest-decision:%s' % (q, dec.get(int(q), '')))
print('derived', len(d), 'MATCH:', o == d)
