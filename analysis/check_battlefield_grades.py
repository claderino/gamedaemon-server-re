import re, collections
p=r'D:\BnSFindings\scratch\gui-workingtree\server-files\battlefieldgradedata.xml'
recs=[dict(re.findall(r'([\w-]+)="([^"]*)"',r)) for r in re.findall(r'<record[^>]*>',open(p,encoding='utf-8').read())]
print('records',len(recs),'types',collections.Counter(r['season-type'] for r in recs))
log=open(r'C:\serverside_re\game\analysis\oracle_startup_full.log',encoding='utf-8',errors='replace').read()
orig=re.findall(r'DataManager\.cpp,17498,.*?season-type:(\d+), grade:(\d+), score:(\d+), bonus-percent:(\d+)',log)
print('orig',len(orig),orig[:6])
