import re
p=r'D:\BnSFindings\scratch\gui-workingtree\server-files\contentsescapepenaltydata.xml'
recs=re.findall(r'<record[^>]*>',open(p,encoding='utf-8').read())
log=open(r'C:\serverside_re\game\analysis\oracle_startup_full.log',encoding='utf-8',errors='replace').read()
orig=re.findall(r'DataManager\.cpp,17867,.*?contents-type:(\d+), penalty-score:(\d+)',log)
print('XML records',len(recs),'original log records',len(orig))
print('XML first', [re.search(r'penalty-score="(\d+)"',r).group(1) for r in recs[:6]])
print('orig first',orig[:6])
