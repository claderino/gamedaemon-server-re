import re
p = r'C:\serverside_re\game\GameDaemon\src\Game\Crypto.cpp'
s = open(p, encoding='utf-8').read()
ct = '2e7ebdb1e8aaa979a72b1df30ddc59ba0f6e8421ab20beb77bbfe93e04201f2fe3dcadbb81791aac23ec336dde4ae13cc118894a2722b4f422b1e896801b079aff6486fe53ffef201ee2c22ff7fe8591df17422f5011dda5e4116a5dc38d7ccc67dd0e0a53285b443f610b0880ad2b00aeeba6cd203599b0479aebb703b398d8'
vals = [ct[i:i+2] for i in range(0, len(ct), 2)]
body = '    static const unsigned char ct[128] = {\n'
for i in range(0, 128, 12):
    body += '        ' + ', '.join('0x'+v for v in vals[i:i+12]) + ',\n'
body += '    };\n'
s = re.sub(r'    static const unsigned char ct\[128\] = \{.*?\n    \};\n', body, s, flags=re.S)
open(p, 'w', encoding='utf-8').write(s)
print('patched', len(vals), 'bytes')
