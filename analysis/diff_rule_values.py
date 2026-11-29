#!/usr/bin/env python3
"""Compare rule-config values logged by the original with the XML file values."""
import re
import sys

log, cfg = sys.argv[1:3]
vals = dict(re.findall(r"<option name='([^']+)' value='([^']*)'/>",
                       open(cfg, encoding="utf-8").read()))
seen = {}
for line in open(log, encoding="utf-8", errors="replace"):
    m = re.search(r"DaemonConfig\.cpp,\d+,\([^)]*\),\[rule-config\], ([^:]+) : (.+)$", line.rstrip())
    if m:
        seen[m.group(1).strip()] = m.group(2).strip()
diffs = [(k, v, seen[k]) for k, v in vals.items() if k in seen and seen[k] != v]
print("rule keys:", len(seen), "different:", len(diffs))
for k, v, logged in diffs[:80]:
    print("%-50s xml=%-12s log=%s" % (k, v, logged))
