import re,sys
p=r'C:\serverside_re\game\analysis\decomp\unknown.c'
lines=open(p,encoding='utf-8',errors='replace').read().splitlines()
for rva in sys.argv[1:]:
    pat=re.compile(r'^// ===== sub_'+rva+r'\s')
    idx=next((i for i,l in enumerate(lines) if pat.match(l)),None)
    print('===',rva,'line',idx+1 if idx is not None else None)
    if idx is not None:
        for l in lines[idx:idx+30]: print(l[:190])
