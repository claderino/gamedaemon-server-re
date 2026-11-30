#!/usr/bin/env python3
"""Verify two small data families derived from their XML tables.

  DataManager.cpp,9359   item-usable groups (14)
  DataManager.cpp,11398  default rating score groups (12)
"""
import re, os

SF = r'D:\BnSFindings\scratch\gui-workingtree\server-files'
ORACLE = r'C:\serverside_re\game\tests\orig_clean\log\gamed(20261129-141456,22844)20261129-14_01.log'
oracle = open(ORACLE, encoding='utf-8', errors='replace').read()

def oracle_recs(line):
    return [m.group(1) for m in re.finditer(r',DataManager\.cpp,%d,\([^)]*\),(.*)$' % line, oracle, re.M)]

def xml_rows(name):
    t = open(os.path.join(SF, name), encoding='utf-8', errors='replace').read()
    return [dict(re.findall(r'([\w-]+)="([^"]*)"', m.group(1)))
            for m in re.finditer(r'<record\s([^>]*?)/?>', t)]

o9359 = oracle_recs(9359)
d9359 = ['[construct item usable] execute [%s] usable group' % r['alias']
         for r in xml_rows('itemusablegroupdata.xml')]
print('9359 oracle', len(o9359), 'derived', len(d9359), 'MATCH:', o9359 == d9359)
assert o9359 == d9359

o = oracle_recs(11398)
rows = xml_rows('defaultratingscoregroupdata.xml')
season = {'duel-death-match-1vs1': 1, 'duel-tag-match-3vs3': 3,
          'party-battle-capture-the-flag': 4, 'party-battle-occupation-war': 7}
d = []
for r in rows:
    gid = int(r['group-id']); gid_next = [x for x in rows
        if x['season-contents-type'] == r['season-contents-type']
        and int(x['group-id']) == gid + 1]
    mx = int(gid_next[0]['min-rating-score']) - 1 if gid_next else 2147483647
    d.append('[default-rating-score-group-data] loaded default rating score group data record, '
             'season-contents-type:%d, group-id:%d, min-rating-score:%d, max-rating-score:%d, '
             'default-rating-score:%d, is-placement-test:%d' %
             (season[r['season-contents-type']], gid, int(r['min-rating-score']), mx,
              int(r['default-rating-score']), 1 if r['is-placement-test'] == 'y' else 0))
d.sort(key=lambda s: (int(re.search(r'group-id:(\d+)', s).group(1)),
                      int(re.search(r'season-contents-type:(\d+)', s).group(1))))
print('11398 oracle', len(o), 'derived', len(d), 'MATCH:', o == d)
assert o == d
