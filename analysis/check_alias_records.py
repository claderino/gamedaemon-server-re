p = r'D:\BnSFindings\scratch\gui-workingtree\server-files\difficultytypenpcbraincombatparametersdata.xml'
n = 0
lines = []
for i, l in enumerate(open(p, encoding='utf-8'), 1):
    if '<record' in l and 'alias="' not in l:
        n += 1
        lines.append(i)
log = open(r'C:\serverside_re\game\analysis\oracle_startup_full.log',
           encoding='utf-8', errors='replace').read()
print('XML records missing alias:', n)
print('original error records:', log.count('DifficultyNpcBrainCombatParametersTable.cpp,54'))
print('first XML lines:', lines[:5])
