import re, os

SF = r'D:\BnSFindings\scratch\gui-workingtree\server-files'
ORACLE = r'C:\serverside_re\game\tests\orig_clean\log\gamed(20261129-141456,22844)20261129-14_01.log'
oracle = open(ORACLE, encoding='utf-8', errors='replace').read()
o = [m.group(1) for m in re.finditer(r',DataManager\.cpp,(?:10569|10594),\([^)]*\),(.*)$', oracle, re.M)]

t = open(SF + r'\messagebyitemdistrictdata.xml', encoding='utf-8-sig', errors='replace').read()
seen = {}
d = []
for m in re.finditer(r'<record\s([^>]*?)/?>', t):
    a = dict(re.findall(r'([\w-]+)="([^"]*)"', m.group(1)))
    rid = a.get('id', '')
    zones = []
    for k, v in a.items():
        mm = re.match(r'zone(\d+)-(\d+)$', k)
        if mm: zones.append((int(mm.group(2)), v))
    for idx, zid in sorted(zones):
        if zid in seen:
            d.append('[data], loadHiddenFieldFromMessageByItemDistrict; duplicate '
                     'messageByItemDistrict of zone, key:%s, zone-index:%d, zone-id:%s' %
                     (rid, idx, zid))
        else:
            seen[zid] = rid
print('oracle', len(o), 'derived', len(d), 'MATCH:', o == d)
if o != d:
    print('missing', len(set(o)-set(d)), 'extra', len(set(d)-set(o)))
    for x, y in zip(o, d):
        if x != y: print(' oracle', x, '\n ours  ', y); break
