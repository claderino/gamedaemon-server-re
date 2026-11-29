import socket, struct, sys
host, port = sys.argv[1], int(sys.argv[2])
def u16(v): return struct.pack('<H', v)
def u64(v): return struct.pack('<Q', v)
def hello():
    name = 'garena'
    return (u16(0x409) + u16(7) + u64(0xf320190f0403) + u16(len(name)) +
            name.encode('utf-16-le') + u64(0x40000000000) + u16(4) + b'\x01\x02\x03\x04')
body = hello()
for cmd in range(1, 41):
    frame = u16(len(body)+4) + u16(cmd) + body
    sk = socket.create_connection((host, port), 2)
    sk.settimeout(0.4)
    sk.sendall(frame)
    try:
        d = sk.recv(4096)
    except Exception:
        d = b''
    if d:
        print('cmd=%d reply=%d %s' % (cmd, len(d), d[:48].hex()))
    sk.close()
