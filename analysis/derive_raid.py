import re, os, glob

SF = r'D:\BnSFindings\scratch\gui-workingtree\server-files'
ORACLE = r'C:\serverside_re\game\tests\orig_clean\log\gamed(20261129-141456,22844)20261129-14_01.log'
oracle = open(ORACLE, encoding='utf-8', errors='replace').read()

def recs(line):
    return [m.group(1) for m in re.finditer(r',DataManager\.cpp,%d,\([^)]*\),(.*)$' % line, oracle, re.M)]
o49 = recs(10049)
o22 = recs(10022)

# zone alias -> numeric id
zone_ids = {}
for p in glob.glob(os.path.join(SF, 'zone', '*', 'zonedata.*.xml')):
    zid = int(os.path.basename(os.path.dirname(p)))
    t = open(p, encoding='utf-8', errors='replace').read()
    for a in re.findall(r'alias="([^"]+)"', t):
        zone_ids[a.lower()] = zid

t = open(SF + r'\raiddungeondata.xml', encoding='utf-8-sig', errors='replace').read()
rows = [dict(re.findall(r'([\w-]+)="([^"]*)"', m.group(1)))
        for m in re.finditer(r'<record\s([^>]*?)/?>', t)]

bosses = set()
t2 = open(SF + r'\bossnpcdata.xml', encoding='utf-8-sig', errors='replace').read()
for a in re.findall(r'alias="([^"]+)"', t2): bosses.add(a)

d49, d22 = [], []
for r in rows:
    rid = int(r['id'])
    for i in range(1, 5):
        boss = r.get('boss-npc-%d' % i)
        if not boss: continue
        z = r.get('zone-%d' % i, '')
        zid = zone_ids.get(z.lower(), 0)
        full = next((a for a in bosses if a.lower().startswith(boss.lower() + '_boss')), boss + '_BossNPC')
        d49.append('[raid dungeon data], DataManager::loadHiddenFieldFromRaidDungeon(), '
                   'dungeonId:%d, step:%d, npcAlias:%s, zoneDataId:%d' % (rid, i, full, zid))
        d22.append('[raid dungeon data], DataManager::loadHiddenFieldFromRaidDungeon(), '
                   'zone->attraction.table:129, zone->attraction.key:%d' % rid)
print('10049 oracle', len(o49), 'derived', len(d49), 'MATCH:', o49 == d49)
print('10022 oracle', len(o22), 'derived', len(d22), 'MATCH:', o22 == d22)
if o49 != d49:
    for x, y in zip(o49, d49):
        if x != y: print('49 DIFF\n ', x, '\n ', y); break
if o22 != d22:
    for x, y in zip(o22, d22):
        if x != y: print('22 DIFF\n ', x, '\n ', y); break
