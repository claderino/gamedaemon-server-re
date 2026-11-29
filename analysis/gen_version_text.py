#!/usr/bin/env python3
"""Embed the original's --version output as a wide C++ literal."""
import sys
src, out = sys.argv[1:3]
data = open(src, "rb").read().decode("utf-8").replace("\r\n", "\n")

def esc(s):
    r = []
    for ch in s:
        cp = ord(ch)
        if ch == '\\': r.append('\\\\')
        elif ch == '"': r.append('\\"')
        elif ch == '\n': r.append('\\n')
        elif 32 <= cp < 127: r.append(ch)
        else: r.append('\\u%04X' % cp)
    return ''.join(r)

with open(out, "w", encoding="utf-8") as f:
    f.write("// Generated from the original GameDaemon.exe --version output.\n")
    f.write("#pragma once\nstatic const wchar_t* kGameVersionText =\n    L\"" + esc(data) + "\";\n")
print("wrote", out, len(data), "bytes")
