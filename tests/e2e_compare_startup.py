#!/usr/bin/env python3
"""Normalized startup-log differential: original vs reconstruction.

Usage: python e2e_compare_startup.py <orig.log> <our.log>
Normalizes timestamps, run directories, offset ports, session ids and pointers.
"""
import re
import sys

sys.stdout.reconfigure(encoding="utf-8", errors="replace")

def normalize(path, run_name):
    out = []
    for line in open(path, "r", encoding="utf-8", errors="replace"):
        line = line.rstrip("\r\n").lstrip("\ufeff")
        # timestamp
        line = re.sub(r"^\d{4}/\d\d/\d\d-\d\d:\d\d:\d\d\.\d\d\d,", "", line)
        # our private run dir -> original private run dir
        line = line.replace(run_name, "<RUN>")
        # offset-port pairs: reconstruction (+24000) -> original (+40000)
        for ours, theirs in ((34100,50100),(44100,60100),(64100,80100),(44101,60101),
                             (45800,61800),(44201,60201),(45500,61500),(34254,50254),
                             (45000,61000),(44501,60501),(44600,60600),(44700,60700),
                             (45701,61701),(46000,62000),(46200,62200),(46400,62400),
                             (46501,62501),(45102,61102)):
            line = line.replace(str(ours), str(theirs))
        # volatile values
        line = re.sub(r"0x[0-9a-fA-F]+", "0xPTR", line)
        line = re.sub(r"\b[0-9A-Fa-f]{12,}\b", "PTR", line)
        line = re.sub(r"session-id:\d+", "session-id:<ID>", line)
        line = re.sub(r"loading time: \d+", "loading time: <MS>", line)
        out.append(line)
    return out

orig, ours, origcfg, ourcfg = sys.argv[1:5]

def option_pairs(a, b):
    def read(p):
        return dict(re.findall(r"<option name='([^']+)' value='([^']*)'/>",
                               open(p, encoding="utf-8").read()))
    x, y = read(a), read(b)
    return [(y[k], x[k]) for k in x if k in y and x[k] != y[k] and y[k].isdigit() and "port" in k]

portmap = option_pairs(origcfg, ourcfg)
def remap_ports(line):
    for o, n in portmap:
        if o != n:
            line = re.sub(r"(?<![0-9])" + re.escape(n) + r"(?![0-9])", o, line)
    return line

_normalize = normalize
def normalize(path, run_name):
    return [remap_ports(x) for x in _normalize(path, run_name)]

a = normalize(orig, "orig_clean")
b = normalize(ours, "our_clean")
n = min(len(a), len(b))
diffs = [(i+1, x, y) for i, (x, y) in enumerate(zip(a, b)) if x != y]
print("original lines:", len(a), "reconstruction lines:", len(b), "compared:", n)
print("mismatches:", len(diffs), "=> %.2f%% identical" % (100.0 * (n - len(diffs)) / max(n, 1)))
for i, x, y in diffs[:12]:
    print("--- line", i)
    print("  orig:", x[:220])
    print("  our :", y[:220])
