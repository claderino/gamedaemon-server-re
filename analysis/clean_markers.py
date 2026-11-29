import re
p = r"C:\serverside_re\game\GameDaemon\src\Game\GameDaemon.cpp"
s = open(p, encoding="utf-8").read()
s = re.sub(r'\s*fwprintf\(stderr, L"(?:[^"\\]|\\.)*"(?:, [^;]*)?\);', '', s)
open(p, "w", encoding="utf-8").write(s)
print("remaining fwprintf:", s.count("fwprintf"))
