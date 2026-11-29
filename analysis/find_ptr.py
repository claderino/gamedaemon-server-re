import struct, sys
raw = open(sys.argv[1], 'rb').read()
val = int(sys.argv[2], 16)
pat = struct.pack('<Q', val)
p = 0
while True:
    i = raw.find(pat, p)
    if i < 0: break
    print('RVA %#x' % i)
    p = i + 1
