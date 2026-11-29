import socket, struct, sys, time
host, port = sys.argv[1], int(sys.argv[2])
def u16(v): return struct.pack('<H', v)
def u64(v): return struct.pack('<Q', v)
name='garena'
body = u16(0x409)+u16(7)+u64(0xf320190f0403)+u16(len(name))+name.encode('utf-16-le')+u64(0x40000000000)+u16(4)+b'\x01\x02\x03\x04'
frame = u16(len(body)+4)+u16(1)+body
print('frame len', len(frame), 'declared', len(body)+4, frame.hex())
sk = socket.create_connection((host, port), 3)
sk.settimeout(6)
sk.sendall(frame)
t=time.time()
while time.time()-t < 6:
    try:
        d = sk.recv(4096)
        if not d:
            print('closed'); break
        print('reply', len(d), d.hex())
    except socket.timeout:
        print('timeout'); break
sk.close()
