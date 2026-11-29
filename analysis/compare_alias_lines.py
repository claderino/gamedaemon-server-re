import re, sys
def lines(p):
    return [int(m.group(1)) for m in re.finditer(
        r'DifficultyNpcBrainCombatParametersTable\.cpp,54,.*?line:(\d+)',
        open(p, encoding='utf-8', errors='replace').read())]
a = lines(sys.argv[1]); b = lines(sys.argv[2])
print('original', len(a), a[:5])
print('reconstruction', len(b), b[:5])
print('identical:', a == b)
