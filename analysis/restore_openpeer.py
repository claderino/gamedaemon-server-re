import subprocess
p = r'C:\serverside_re\game\GameDaemon\src\Game\GameDaemon.cpp'
old = subprocess.check_output(['git', '-C', r'C:\serverside_re\game', 'show',
                               'HEAD:GameDaemon/src/Game/GameDaemon.cpp'], text=True,
                              encoding='utf-8')
a = old.index('bool GameDaemon::OpenPeer(')
b = old.index('\nbool GameDaemon::initNetwork()', a)
block = old[a:b]
s = open(p, encoding='utf-8').read()
marker = '\nbool GameDaemon::initNetwork()'
pos = s.index(marker)
s = s[:pos] + '\n' + block + s[pos:]
open(p, 'w', encoding='utf-8').write(s)
print('restored OpenPeer', len(block))
