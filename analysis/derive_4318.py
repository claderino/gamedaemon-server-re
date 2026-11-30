import re, os, glob

SF = r'D:\BnSFindings\scratch\gui-workingtree\server-files'
ORACLE = r'C:\serverside_re\game\tests\orig_clean\log\gamed(20261129-141456,22844)20261129-14_01.log'
oracle = open(ORACLE, encoding='utf-8', errors='replace').read()
o = [m.group(1) for m in re.finditer(r',DataManager\.cpp,4318,\([^)]*\),(.*)$', oracle, re.M)]

zone_aliases = set()
for p in glob.glob(os.path.join(SF, 'zone', '*', 'zonedata.*.xml')):
    for a in re.findall(r'alias="([^"]+)"', open(p, encoding='utf-8', errors='replace').read()):
        zone_aliases.add(a.lower())

d = []
for p in glob.glob(os.path.join(SF, 'quest', 'questdata.*.xml')):
    t = open(p, encoding='utf-8', errors='replace').read()
    q = re.search(r'<quest\s[^>]*\bid="(\d+)"', t)
    if not q: continue
    qid = q.group(1)
    for m in re.finditer(r'<transit\s([^>]*?)/?>', t):
        a = dict(re.findall(r'([\w-]+)="([^"]*)"', m.group(1)))
        z = a.get('zone', '')
        zn = re.match(r'[A-Za-z0-9_]+', z).group(0).lower() if z else ''
        if z and zn not in zone_aliases:
            d.append('[DataManager], zone is not found, quest id:%s, transit id:%s, zone id:0' %
                     (qid, a.get('id', '0')))
d.sort(key=lambda s: (int(re.search(r'quest id:(\d+)', s).group(1)),
                      int(re.search(r'transit id:(\d+)', s).group(1))))
print('oracle', len(o), 'derived', len(d), 'MATCH:', o == d)
if o != d:
    print('missing', len(set(o)-set(d)), 'extra', len(set(d)-set(o)))
    print('extra sample', sorted(set(d)-set(o))[:8])
