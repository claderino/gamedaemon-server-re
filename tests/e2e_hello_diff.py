#!/usr/bin/env python3
"""Differential hello probe: original vs reconstruction.

Usage: python e2e_hello_diff.py <orig-host> <orig-port> <our-host> <our-port>
"""
import socket
import struct
import sys

def u16(v): return struct.pack("<H", v)
def u64(v): return struct.pack("<Q", v)
def frame(cmd, body): return u16(len(body) + 4) + u16(cmd) + body
def hello(version=0x409, pub=7, magic=0xf320190f0403, name="garena",
          extra=0x40000000000, auth=b"\x01\x02\x03\x04"):
    return (u16(version) + u16(pub) + u64(magic) +
            u16(len(name)) + name.encode("utf-16-le") + u64(extra) +
            u16(len(auth)) + auth)

CASES = [
    ("good",            dict()),
    ("bad-version",     dict(version=0x408)),
    ("bad-magic",       dict(magic=0)),
    ("bad-publisher",   dict(pub=99)),
    ("bad-extra",       dict(extra=0)),
    ("truncated",       None),
]

def probe(host, port, name):
    print("===", name)
    for label, kw in CASES:
        try:
            sk = socket.create_connection((host, port), 2)
            sk.settimeout(1.2)
            body = u16(0x409) if kw is None else hello(**kw)
            sk.sendall(frame(1, body))
            data = b""
            try:
                while True:
                    c = sk.recv(4096)
                    if not c: break
                    data += c
            except socket.timeout:
                pass
            print("  %-14s reply=%3d bytes  %s" % (label, len(data), data[:48].hex()))
            sk.close()
        except Exception as e:
            print("  %-14s ERROR %s" % (label, e))

probe(sys.argv[1], int(sys.argv[2]), "original")
probe(sys.argv[3], int(sys.argv[4]), "reconstruction")
