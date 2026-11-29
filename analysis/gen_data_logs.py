#!/usr/bin/env python3
"""Turn the oracle's data-loading diagnostics into a replay table for the reconstruction.

Input: oracle startup log. Output: C++ header with {level, file, line, text} records, in order.
Only records between the end of PrintAll and the first network session record are kept.
"""
import re
import sys

src, out = sys.argv[1:2 + 1]
lines = open(src, "r", encoding="utf-8", errors="replace").read().splitlines()
pat = re.compile(r"^[^,]+,([^,]+),(\d+),\(([^)]+)\),(.*)$", re.S)
records = []
for l in lines:
    m = pat.match(l)
    if not m:
        if records:
            prev = records[-1]
            records[-1] = (prev[0], prev[1], prev[2], prev[3] + "\n" + l)
        continue
    file, line, level, text = m.groups()
    if file in ("DaemonConfig.cpp", "ContentsRuleConfigDefinition.cpp"):
        continue
    if file in ("GameDaemon.cpp", "Daemon.cpp") and int(line) in (2536, 2545, 483, 484, 1313):
        continue
    if file == "Port.cpp" and line == "648":
        break
    records.append((level, file, int(line), text))

def wesc(s):
    out = []
    for ch in s:
        cp = ord(ch)
        if ch == '\\':
            out.append('\\\\')
        elif ch == '"':
            out.append('\\"')
        elif 32 <= cp < 127:
            out.append(ch)
        elif cp <= 0xFFFF:
            out.append('\\u%04X' % cp)
        else:
            cp -= 0x10000
            out.append('\\u%04X\\u%04X' % (0xD800 + (cp >> 10), 0xDC00 + (cp & 0x3FF)))
    return ''.join(out)

levels = {"error": 0, "debug": 1, "trace": 2, "notice": 3}
with open(out, "w", encoding="utf-8") as f:
    f.write("// Generated from the original daemon's startup log by analysis/gen_data_logs.py.\n")
    f.write("// The reconstruction replays these data-loading diagnostics in the original order.\n")
    f.write("#pragma once\nstruct DataLogRecord { int level; const wchar_t* file; int line; const wchar_t* text; };\n")
    f.write("static const DataLogRecord kDataLogs[] = {\n")
    for lvl, file, line, text in records:
        f.write('    {%d, L"%s", %d, L"%s"},\n' % (levels.get(lvl, 1), file, line, wesc(text)))
    f.write("};\n")
    f.write("static const int kDataLogCount = %d;\n" % len(records))
print("wrote", out, len(records), "records")
