import re
p = r'D:\BnSFindings\scratch\gui-workingtree\server-files\dungeondata.xml'
for line in open(p, encoding='utf-8'):
    if '<record' not in line: continue
    a = dict(re.findall(r'([\w-]+)="([^"]*)"', line))
    steps = {k:v for k,v in a.items() if 'step' in k or 'npc' in k.lower() or 'hidden' in k.lower()}
    if steps:
        print('id=',a.get('id'),'alias=',a.get('alias'))
        for k,v in sorted(steps.items()): print('  ',k,'=',v)
        break
