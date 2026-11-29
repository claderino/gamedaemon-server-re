#!/usr/bin/env python3
"""Send candidate hello frames to a private GameDaemon public port and dump replies.

Wire: [u16 size][u16 cmd][fields...]  (little endian), per the sibling wire playbook.
Hello fields from decompiled sub_28E310: version(h), publisher(h), magic(q),
publisher-name(s), extra-version(q), auth-data(b).
"""
import socket
import struct
import sys

host, port = sys.argv[1], int(sys.argv[2])

def u16(v): return struct.pack("<H", v)
def u64(v): return struct.pack("<Q", v)
def s16(text):
    b = text.encode("utf-16-le")
    return u16(len(text)) + b
def b16(data):
    return u16(len(data)) + data

def frame(cmd, body):
    return u16(len(body) + 4) + u16(cmd) + body

def hello(pubcode=7, pubname="garena", extra=0x40000000000, auth=b"\x01\x02\x03\x04"):
    return (u16(0x409) + u16(pubcode) + u64(0xf320190f0403) +
            s16(pubname) + u64(extra) + b16(auth))

for cmd in [1, 2, 3, 4, 5, 6, 7, 8, 10, 13, 16, 19, 22, 25]:
    try:
        sk = socket.create_connection((host, port), 2)
        sk.settimeout(1.5)
        sk.sendall(frame(cmd, hello()))
        data = b""
        try:
            while len(data) < 4096:
                chunk = sk.recv(4096)
                if not chunk: break
                data += chunk
        except socket.timeout:
            pass
        print("cmd=%-3d reply=%d bytes %s" % (cmd, len(data), data[:64].hex()))
        sk.close()
    except Exception as e:
        print("cmd=%-3d ERROR %s" % (cmd, e))
