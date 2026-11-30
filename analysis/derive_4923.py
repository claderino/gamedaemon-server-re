import re, os, glob

QD = r'D:\BnSFindings\scratch\gui-workingtree\server-files\quest'
ORACLE = r'C:\serverside_re\game\tests\orig_clean\log\gamed(20261129-141456,22844)20261129-14_01.log'
oracle = open(ORACLE, encoding='utf-8', errors='replace').read()
o = [int(x) for x in re.findall(r'DataManager\.cpp,4923,.*?quest:(\d+)', oracle)]
print('oracle', o)

rows = []
for p in glob.glob(os.path.join(QD, 'questdata.*.xml')):
    t = open(p, encoding='utf-8', errors='replace').read()
    m = re.search(r'<quest\s([^>]*?)/?>', t)
    if not m: continue
    a = dict(re.findall(r'([\w-]+)="([^"]*)"', m.group(1)))
    if a.get('category') == 'attraction':
        rows.append((int(a['id']), a.get('attraction-1', ''), a.get('max-repeat', '')))
rows.sort()
bad = sorted(r[0] for r in rows if r[2] != '-1')
print('attraction with max-repeat != -1:', bad, 'oracle:', o)
print('attraction quests:', len(rows))
for r in rows:
    if 25100 <= r[0] <= 25160: print(' ', r)
