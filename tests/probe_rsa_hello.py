#!/usr/bin/env python3
"""Send an RSA-encrypted game hello to the original and dump the encrypted reply."""
import os, socket, struct, sys

raw = open(r'C:\serverside_re\game\analysis\mem\image.raw','rb').read()[0x591aa0:0x591aa0+0x220]
n = int.from_bytes(raw[4:0x84], 'little')
e = 65537
key = bytes(range(0x40))  # deterministic 64-byte session key
ct = pow(int.from_bytes(key, 'big'), e, n).to_bytes(128, 'big')
print('key', key.hex(), 'ct', ct.hex()[:40])

def u16(v): return struct.pack('<H', v)
def u64(v): return struct.pack('<Q', v)
def frame(cmd, body): return u16(len(body)+4) + u16(cmd) + body

for pub in (7, 8, 1):
    name = 'garena'
    body = (u16(0x409) + u16(pub) + u64(0xf320190f0403) +
            u16(len(name)) + name.encode('utf-16-le') + u64(0x40000000000) +
            u16(len(ct)) + ct)
    sk = socket.create_connection(('127.0.0.1', int(sys.argv[1])), 3)
    sk.settimeout(8)
    sk.sendall(frame(1, body))
    data = b''
    try:
        while True:
            d = sk.recv(4096)
            if not d: break
            data += d
    except socket.timeout:
        pass
    print('pub=%d reply=%d %s' % (pub, len(data), data.hex()))
    sk.close()
