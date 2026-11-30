import re, os, glob

SF = r'D:\BnSFindings\scratch\gui-workingtree\server-files'
ORACLE = r'C:\serverside_re\game\tests\orig_clean\log\gamed(20261129-141456,22844)20261129-14_01.log'
oracle = open(ORACLE, encoding='utf-8', errors='replace').read()
o = [m.group(1) for m in re.finditer(r',DataManager\.cpp,11659,\([^)]*\),(.*)$', oracle, re.M)]

quest_ids = set()
for p in glob.glob(os.path.join(SF, 'quest', 'questdata.*.xml')):
    m = re.search(r'<quest\s[^>]*\bid="(\d+)"', open(p, encoding='utf-8', errors='replace').read())
    if m: quest_ids.add(int(m.group(1)))

t = open(os.path.join(SF, 'dungeondata.xml'), encoding='utf-8', errors='replace').read()
d = []
for m in re.finditer(r'<record\s([^>]*?)/?>', t):
    a = dict(re.findall(r'([\w-]+)="([^"]*)"', m.group(1)))
    refs = [v for k, v in a.items() if k.startswith('dungeon-quest-')]
    bad = False
    for v in refs:
        qm = re.match(r'q_sub_(\d+)$', v, re.I)
        if qm and int(qm.group(1)) not in quest_ids: bad = True
    if refs and bad:
        d.append('[dungeon data], invalid dungeon quest, dungeon must have a quest. dungeon:%s'
                 % a['id'])
print('oracle', len(o), o)
print('derived', len(d), d[:10], 'MATCH:', o == d)
