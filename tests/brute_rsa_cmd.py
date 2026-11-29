import socket, struct, sys
raw=open(r'C:\serverside_re\game\analysis\mem\image.raw','rb').read()[0x591aa0:0x591aa0+0x220]
n=int.from_bytes(raw[4:0x84],'little'); key=bytes(range(64))
ct=pow(int.from_bytes(key,'big'),65537,n).to_bytes(128,'big')
def u16(v): return struct.pack('<H',v)
def u64(v): return struct.pack('<Q',v)
name='garena'
body=(u16(0x409)+u16(7)+u64(0xf320190f0403)+u16(len(name))+name.encode('utf-16-le')+u64(0x40000000000)+u16(len(ct))+ct)
for cmd in range(0,256):
    frame=u16(len(body)+4)+u16(cmd)+body
    try:
        sk=socket.create_connection(('127.0.0.1',int(sys.argv[1])),2); sk.settimeout(0.2)
        sk.sendall(frame)
        try: d=sk.recv(4096)
        except: d=b''
        if d: print('cmd',cmd,'reply',len(d),d[:32].hex())
        sk.close()
    except Exception as e: pass
