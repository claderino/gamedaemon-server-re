import re, os, glob

SF = r'D:\BnSFindings\scratch\gui-workingtree\server-files'
ORACLE = r'C:\serverside_re\game\tests\orig_clean\log\gamed(20261129-141456,22844)20261129-14_01.log'
oracle = open(ORACLE, encoding='utf-8', errors='replace').read()
o = [m.group(1) for m in re.finditer(r',DataManager\.cpp,11673,\([^)]*\),(.*)$', oracle, re.M)]

pcspawns = set()
for p in glob.glob(os.path.join(SF, 'zone', '*', 'zonepcspawndata.*.xml')):
    for a in re.findall(r'alias="([^"]+)"', open(p, encoding='utf-8', errors='replace').read()):
        pcspawns.add(a.lower())

d = []
for p in glob.glob(os.path.join(SF, 'zone', '*', 'zonedata.*.xml')):
    zid = int(os.path.basename(os.path.dirname(p)))
    t = open(p, encoding='utf-8', errors='replace').read()
    a = dict(re.findall(r'([\w-]+)="([^"]*)"', re.search(r'<record\s([^>]*?)/?>', t).group(1)))
    if a.get('zone-type2') != 'instant': continue
    rp = a.get('reentrance-pcspawn', '')
    if rp and rp.lower() not in pcspawns:
        d.append('[zone data], invalid reentrance_pcspawn, dungeon(instant-party) type '
                 'must have reentrance_pcspawn. zone:%d reentrance_pcspawn:0' % zid)
print('oracle', len(o), o[:3])
print('derived', len(d), d[:5], 'MATCH:', o == d)
