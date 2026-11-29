import sys
raw = open(r'C:\serverside_re\game\analysis\mem\image.raw','rb').read()
blob = raw[0x591aa0:0x591aa0+264]
assert blob[0] == 0x80 and blob[0x84] == 0x80, blob[:8].hex()
with open(r'C:\serverside_re\game\GameDaemon\src\Game\rsa_blob.h','w') as f:
    f.write('// RSA private key blob recovered from GameDaemon.mem.exe RVA 0x591aa0.\n')
    for i in range(0, 264, 12):
        f.write('        ' + ', '.join('0x%02x' % b for b in blob[i:i+12]) + ',\n')
print('wrote 264 bytes')
