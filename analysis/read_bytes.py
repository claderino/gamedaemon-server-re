import sys
raw = open(sys.argv[1], 'rb').read()
off = int(sys.argv[2], 16)
n = int(sys.argv[3])
print(raw[off:off+n])
print(raw[off:off+n].hex())
