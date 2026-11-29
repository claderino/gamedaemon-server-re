#!/usr/bin/env python3
"""Make a private, offset-port configuration for a *private copy* of the original daemon.

Never writes to D:\service. Usage:
  python make_test_config.py <src gamed.config.xml> <dst gamed.config.xml> <run dir> [offset]
"""
import os
import re
import sys

src, dst, rundir = sys.argv[1:4]
offset = int(sys.argv[4]) if len(sys.argv) > 4 else 40000
s = open(src, "r", encoding="utf-8").read()
rundir = rundir.replace("/", "\\")

# string options
repl = {
    "root-path": rundir + "\\",
    "log-path": rundir + "\\log\\",
    "data-path": "D:\\BnSFindings\\scratch\\gui-workingtree\\server-files\\",
    "cert": rundir + r"\cert.cfg",
    "alert-send-address": "127.0.0.1:" + str(21102 + offset),
}

# every option whose name ends in -port (or is a port) gets the offset, except 5107/9003
def bump(m):
    name, value = m.group(1), m.group(2)
    if name in ("petitiond-port", "sns-writerd-game-port"):
        return m.group(0)
    if name.endswith("-port") and value.isdigit():
        return "<option name='%s' value='%d'/>" % (name, int(value) + offset)
    return m.group(0)

s = re.sub(r"<option name='([^']+)' value='([^']*)'/>", bump, s)

def setstr(m):
    name = m.group(1)
    if name in repl:
        return "<option name='%s' value='%s'/>" % (name, repl[name])
    return m.group(0)

s = re.sub(r"<option name='([^']+)' value='([^']*)'/>", setstr, s)
# test stability: single worker, no dumps
s = re.sub(r"(<option name='worker-thread' value=')[^']*(')", r"\g<1>1\g<2>", s)
s = re.sub(r"(<option name='dump-type' value=')[^']*(')", r"\g<1>0\g<2>", s)
if "--nopeers" in sys.argv:
    s = re.sub(r"(<option name='[^']*-enable' value=')[^']*(')", r"\g<1>no\g<2>", s)
os.makedirs(os.path.dirname(dst), exist_ok=True)
open(dst, "w", encoding="utf-8").write(s)
print("wrote", dst, len(s), "offset", offset)
