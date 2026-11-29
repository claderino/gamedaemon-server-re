import re
p = r'D:\BnSFindings\scratch\gui-workingtree\server-files\dungeondata.xml'
for line in open(p, encoding='utf-8'):
    if '<record' not in line: continue
    a = dict(re.findall(r'([\w-]+)="([^"]*)"', line))
    if a.get('id') == '1':
        for k, v in a.items():
            if any(x in k for x in ('mission', 'npc', 'step')) or k in ('id','alias','zone-1','zone-2'):
                print(k, '=', v)
        break
