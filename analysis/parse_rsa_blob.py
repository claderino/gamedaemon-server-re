import struct
raw = open(r'C:\serverside_re\game\analysis\mem\image.raw','rb').read()
b = raw[0x591aa0:0x591aa0+0x220]
print('first u32', hex(struct.unpack_from('<I',b,0)[0]))
for off in (0,4,0x84,0x88,0x188,0x18c):
    print(hex(off), b[off:off+16].hex())
# Look for repeated 32-bit length markers
for i in range(0,len(b)-4,4):
    v=struct.unpack_from('<I',b,i)[0]
    if v in (0x80,0x100,0x108,0x40,0x200):
        print('marker',hex(i),hex(v))
