#!/usr/bin/env python3
"""Generate C++ tables of original config log line numbers from an oracle startup log.

Records look like:
  2026/...,DaemonConfig.cpp,132,(debug),[config], ==== path ====
  2026/...,DaemonConfig.cpp,141,(debug),[config], public-port : 10100
"""
import re
import sys

log = open(sys.argv[1], "r", encoding="utf-8", errors="replace").read()
out = sys.argv[2]
pat = re.compile(r",DaemonConfig\.cpp,(\d+),\([^)]*\),\[([^\]]+)\], (.+)$", re.M)
seen = {}
for line, tag, msg in pat.findall(log):
    if msg.startswith("==== "):
        continue
    m = re.match(r"([^:]+) : ", msg)
    if m:
        seen[m.group(1).strip()] = (int(line), tag)
pat2 = re.compile(r",ContentsRuleConfigDefinition\.cpp,(\d+),\([^)]*\),\[([^\]]+)\], ([^:]+) : (.+)$", re.M)
for line, tag, key, value in pat2.findall(log):
    if key == "reload-count":
        continue
    seen[key.strip()] = (int(line), tag)
with open(out, "w", encoding="utf-8") as f:
    f.write("// Generated from the original's startup log by analysis/gen_config_tables.py.\n")
    f.write("// key -> {original DaemonConfig.cpp line, log tag}\n")
    f.write("#pragma once\n#include <unordered_map>\n#include <string>\n")
    f.write("struct ConfigLine { int line; const wchar_t* tag; };\n")
    f.write("static const std::unordered_map<std::string, ConfigLine> kConfigLines = {\n")
    for key in sorted(seen):
        line, tag = seen[key]
        f.write('    {"%s", {%d, L"%s"}},\n' % (key.replace('"', '\\"'), line, tag))
    f.write("};\n")
print("wrote", out, len(seen), "keys")
