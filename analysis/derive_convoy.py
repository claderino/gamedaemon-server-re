import re, os, glob

QD = r'D:\BnSFindings\scratch\gui-workingtree\server-files\quest'
ORACLE = r'C:\serverside_re\game\tests\orig_clean\log\gamed(20261129-141456,22844)20261129-14_01.log'
oracle = open(ORACLE, encoding='utf-8', errors='replace').read()

for line, ctype in [(3757, 'convoy-arrived'), (3780, 'convoy-failed')]:
    o = [m.group(1) for m in re.finditer(r',DataManager\.cpp,%d,\([^)]*\),(.*)$' % line, oracle, re.M)]
    d = []
    for p in glob.glob(os.path.join(QD, 'questdata.*.xml')):
        t = open(p, encoding='utf-8', errors='replace').read()
        q = re.search(r'<quest\s[^>]*\bid="(\d+)"', t)
        if not q: continue
        qid = int(q.group(1))
        for mm in re.finditer(r'<mission\s[^>]*\bid="(\d+)"[^>]*>(.*?)</mission>', t, re.S):
            mid = int(mm.group(1))
            for ci, c in enumerate(re.findall(r'<case\s([^>]*?)/?>', mm.group(2))):
                a = dict(re.findall(r'([\w-]+)="([^"]*)"', c))
                if a.get('type') != ctype: continue
                obj = a.get('object2') or a.get('object', '')
                if obj.startswith('zone:'): continue
                prefix = ('[datamanager], insertQuest, object is not zone in convoy-arrived case, '
                          'mission') if line == 3757 else (
                          '[datamanager], insertQuest, object is not zone in convoy-failed case, '
                          'mission-step-fail')
                d.append('%s, quest:%d, mission:%d, caseindex:%d, ' % (prefix, qid, mid, ci))
    if line == 3780:
        d = []
        for p in glob.glob(os.path.join(QD, 'questdata.*.xml')):
            t = open(p, encoding='utf-8', errors='replace').read()
            q = re.search(r'<quest\s[^>]*\bid="(\d+)"', t)
            if not q: continue
            qid = int(q.group(1))
            for ms in re.finditer(r'<mission-step\s[^>]*\bid="(\d+)"[^>]*>([\s\S]*?)</mission-step>', t, re.S):
                sid = int(ms.group(1))
                for fail in re.finditer(r'<mission-step-fail\b[^>]*>([\s\S]*?)</mission-step-fail>',
                                        ms.group(2), re.S):
                    for ci, c in enumerate(re.findall(r'<case\s([^>]*?)/?>', fail.group(1))):
                        a = dict(re.findall(r'([\w-]+)="([^"]*)"', c))
                        if a.get('type') != 'convoy-failed': continue
                        obj = a.get('object2') or a.get('object', '')
                        if obj.startswith('zone:'): continue
                        d.append('[datamanager], insertQuest, object is not zone in '
                                 'convoy-failed case, mission-step-fail, quest:%d, '
                                 'mission-step:%d, caseindex:%d, ' % (qid, sid, ci))
    d.sort(key=lambda s: tuple(int(x) for x in re.findall(r'(\d+)', s)))
    print('===', line, 'oracle', len(o), 'derived', len(d), 'MATCH:', o == d)
    if o != d:
        print(' missing', len(set(o)-set(d)), 'extra', len(set(d)-set(o)))
        for x in sorted(set(d)-set(o))[:5]: print('  extra', x)
