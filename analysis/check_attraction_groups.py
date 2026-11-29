import re
p=r'D:\BnSFindings\scratch\gui-workingtree\server-files\attractiongroupdata.xml'
aliases=re.findall(r'<record\s+alias="([^"]+)"',open(p,encoding='utf-8').read())
log=open(r'C:\serverside_re\game\analysis\oracle_startup_full.log',encoding='utf-8',errors='replace').read()
orig=re.findall(r'DataManager\.cpp,9380,.*?execute \[([^\]]+)\] attraction group',log)
print('XML aliases',len(aliases),'original log records',len(orig))
print('identical order:',aliases==orig)
print('first mismatch:',next(((i,a,b) for i,(a,b) in enumerate(zip(aliases,orig)) if a!=b),None))
