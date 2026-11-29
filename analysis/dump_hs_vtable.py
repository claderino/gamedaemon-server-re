import struct
raw=open(r'C:\serverside_re\game\analysis\mem\image.raw','rb').read()
base=0x7ff78b0c0000
vt=0xa83f78
for i in range(32):
    p=struct.unpack_from('<Q',raw,vt+i*8)[0]
    print('slot %2d +0x%02x = %#018x  rva=%#08x' % (i,i*8,p,p-base))
