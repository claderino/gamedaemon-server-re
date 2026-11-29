import re
p = r'C:\serverside_re\game\GameDaemon\src\Game\Crypto.cpp'
s = open(p, encoding='utf-8').read()
s = re.sub(r'    \{\n        Big b3.*?\n    \}\n', '', s, flags=re.S)
s = re.sub(r'    \{\n        static const unsigned char blob\[264\].*?\n    \}\n', '', s, flags=re.S)
s = re.sub(r'        char hex\[129\];.*?\n    \}\n', '', s, flags=re.S)
open(p, 'w', encoding='utf-8').write(s)
print('debug blocks left:', s.count('enc-test limbs'), s.count('pow(3,5,7)'))
