#!/usr/bin/env python3
"""Verify two derived diagnostics: challenge week-start time and main factions."""
import re, os, glob, datetime, calendar

SF = r'D:\BnSFindings\scratch\gui-workingtree\server-files'
ORACLE = r'C:\serverside_re\game\tests\orig_clean\log\gamed(20261129-141456,22844)20261129-14_01.log'
oracle = open(ORACLE, encoding='utf-8', errors='replace').read()

def recs(line):
    return [m.group(1) for m in re.finditer(r',DataManager\.cpp,%d,\([^)]*\),(.*)$' % line, oracle, re.M)]

# 16713 week-start-date-time from challengetimes.xml
o = recs(16713)
d = []
t = open(os.path.join(SF, 'challengelistdata.xml'), encoding='utf-8', errors='replace').read()
for m in re.finditer(r'week-start-date-time="([^"]+)"', t):
    s = m.group(1).strip()
    dt = datetime.datetime.strptime(s, '%Y-%m-%d %H:%M:%S')
    # The original converts with local time (Romance Standard Time, UTC+1).
    epoch = calendar.timegm(dt.timetuple()) - 3600
    formatted = dt.strftime('%a %b %d %H:%M:%S %Y')
    d.append('[data], validateChallengeList, set week-start-date-time, '
             'time:%d(%s' % (epoch, formatted))
print('16713 oracle', len(o), 'derived', len(d), 'MATCH:', o == d)
if o != d:
    print(' oracle', o); print(' ours  ', d)

# 18420 main faction count
o = recs(18420)
t = open(os.path.join(SF, 'factiondata.xml'), encoding='utf-8', errors='replace').read()
n = sum(1 for m in re.findall(r'<record\s([^>]*?)/?>', t)
        if re.search(r'main-faction="y"|faction-type="main"', m))
d = ['[faction data], constructMainFactionId, main-faction count:%d' % n]
print('18420 oracle', len(o), 'derived', len(d), 'MATCH:', o == d)
