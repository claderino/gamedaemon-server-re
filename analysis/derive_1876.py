import re, os, glob

SF = r'D:\BnSFindings\scratch\gui-workingtree\server-files'
ORACLE = r'C:\serverside_re\game\analysis\oracle_startup_full.log'
oracle = open(ORACLE, encoding='utf-8', errors='replace').read()
o = re.findall(r'GeoWorld\.cpp,1876,.*?env2\((\d+)\) or env2place\((\d+)\) data is invalid, '
               r'env2spawn-alias:(\S+)', oracle)

# env2 lives in the global tables; env2place is zone-scoped
env2 = set()
for name in ['zoneenv2data.xml', 'zoneenv2data(nation).xml']:
    t = open(os.path.join(SF, name), encoding='utf-8', errors='replace').read()
    env2.update(x.lower() for x in re.findall(r'alias="([^"]+)"', t))
place = set()
for p in glob.glob(os.path.join(SF, 'zone', '*', 'zoneenv2placedata.*.xml')):
    t = open(p, encoding='utf-8', errors='replace').read()
    place.update(x.lower() for x in re.findall(r'alias="([^"]+)"', t))

spawns = []
t = open(os.path.join(SF, 'zoneenv2spawndata.xml'), encoding='utf-8', errors='replace').read()
for m in re.finditer(r'<record\s([^>]*?)/?>', t):
    a = dict(re.findall(r'([\w-]+)="([^"]*)"', m.group(1)))
    if 'alias' in a: spawns.append(a)

# The original only processes spawns for zones it actually loaded (those with a
# construct-cube record in the startup log).
loaded = set(x.lower() for x in re.findall(r'geozone:(\d+),', oracle))

d = []
for a in spawns:
    zone = a.get('zone', '')
    if zone not in loaded: continue
    e2 = 1 if a.get('env2', '').lower() in env2 else 0
    ep = 1 if a.get('env2place', '').lower() in place else 0
    if not (e2 and ep):
        d.append((str(e2), str(ep), a['alias']))

print('env2 aliases:', len(env2), 'place aliases:', len(place), 'spawns:', len(spawns))
# The original iterates zones in ascending id order and spawns by id within a zone.
spawn_order = {a['alias']: (int(a.get('zone', 0)), int(a.get('id', 0))) for a in spawns}
d.sort(key=lambda r: spawn_order[r[2]])
print('oracle:', len(o), 'derived:', len(d))
print('flag dist derived:', {p: sum(1 for r in d if r[:2] == p) for p in set(r[:2] for r in d)})
print('MATCH:', o == d)
if o != d:
    so, sd = set(o), set(d)
    print('missing:', len(so - sd), sorted(so - sd)[:8])
    print('extra  :', len(sd - so), sorted(sd - so)[:8])
