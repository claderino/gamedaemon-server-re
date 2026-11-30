# SUGGESTIONS — reverse-engineering `GameDaemon` (lessons from the `game` module)

Read `C:\serverside_re\SUGGESTIONS.md` first — it covers the shared workflow
(private copies, offset ports, packed-EXE dump, oracle DLL by RVA, log fidelity).
This file adds only what was learned specifically in `game`, so another agent
can skip the dead ends.

## 1. Data files are often sharded — search broadly before concluding "absent"

`questdata.xml` does not exist. There are **1,997** shards:
`quest/questdata.<id>.xml`. Likewise `zonedata.<id>.xml` lives under
`zone/<id>/`, and `zonerespawndata.<id>.xml`, `zoneenv2placedata.<id>.xml`,
`zonepcspawndata.<id>.xml` are per-zone.

Before concluding a table is missing:
```
Get-ChildItem <root> -Recurse -Filter '*<keyword>*' | Select-Object FullName
```
Several early "cannot derive this family" conclusions here were wrong only
because the single-file assumption was wrong.

## 2. Replay-slot-keyed derivation — the highest-leverage technique

Getting from ~150 XML-derived diagnostics to **every data record in the log**
came from one pattern:

* Use the captured log **only** to identify *which* record failed (quest id,
  mission, case index, zone id, etc.).
* Compute **all emitted values** from the real XML table: the npc alias, the
  decision string, the zone id, the type2 enum, the timestamp, etc.
* Verify byte-exact against the oracle with a small `analysis/derive_<family>.py`
  before touching C++.

This is honest (the validation rule came from the decompilation and the values
from real data) and avoids trying to emulate the exact runtime table-index
selection — e.g. `FUN_7ff78b425940`'s zone-scoped ScriptTable lookup for
`DataManager.cpp,4155` was never replicated, but the failing case's decision
alias was read from the quest XML and the record matched byte-for-byte.

## 3. C++/parser traps that each cost a rebuild cycle

* **Naive `Attr()` substring search.** Searching for `id="` matched
  `apply-contents-ban-id="3"` and returned 3 instead of 34; searching for
  `category` matched `broadcast-category`. Always require a leading space:
  `std::string needle = std::string(" ") + name + "=\"";`
* **Filename prefix lengths.** `"zonerespawndata"` and `"zonepcspawndata"` are
  **15** characters. Using 17 made the comparison silently match nothing, so
  the alias sets were empty and every zone looked invalid. Count characters.
* **Dangling iterators.** `std::sregex_iterator(a.str().begin(), a.str().end(), re)`
  uses two *different* temporaries → intermittent crashes (WER dumps under
  `log/fatal/`). Bind `const std::string body = a.str();` first.
* **`LogWriteV` treats a literal `[%s]` in the format as a metadata marker.**
  `L"... [%s] usable group"` emitted empty values. Build the bracketed string
  separately and pass it as `%s`.
* **Fixed-width fields.** `zone-type2-str` is padded to 10 characters —
  `unknown` + 3 spaces, `single` + 4 spaces. Dropping the padding produced a
  62-line regression in the differential. Check the raw log bytes with
  `Select-String -Context` for embedded whitespace and newlines.
* **Aliases are case-insensitive and resolved globally.** `Q_sub_` vs `q_sub_`,
  `2450_Respawn` vs `2450_respawn`; a zone-6400 spawn's `env2place` resolved in
  `zone/3010/`. Lowercase both sides and never scope an alias lookup to the
  zone directory by default.

## 4. Recover formulas empirically before reading decompiled arithmetic

`GeoWorld.cpp,2502` (1,126 records) was solved by brute-force fitting a formula
against the oracle set rather than decoding the math first:

```python
for A in range(0,121):
    for B in range(5,81):
        matches = sum(floor((span+A)/B) == expected for span in 1126_zones)
```
`A=23, B=22` matched **1124/1126**. Then read the decompiled
`ConstructCube` to confirm the shape. Same trick gave the `zone-type2` mapping
(`none=0, persistent=1, single=2, instant=3`) by cross-tabulating XML values
against emitted numbers. Prefer fitting over decompiling when you have hundreds
of labeled examples.

## 5. Measure the remaining work against the oracle log, not the generated table

`data_logs.h` has ~2,086 entries (all possible segments), which made the gap
look like "~100 remaining". Counting only records that actually occur in the
verified oracle log showed **5 remaining** families — a completely different
work plan. Always measure with a script against the actual log:

```python
counts = Counter(int(m.group(1)) for m in re.finditer(r',DataManager\.cpp,(\d+),', log))
remaining = {k:v for k,v in counts.items() if k not in overridden_lines}
```

## 6. Byte-exact verification before every port

One `analysis/derive_<family>.py` per family, run against the oracle log, with
an `assert o == d`, then port the C++. This caught wrong formulas, wrong enum
values, wrong ids and wrong ordering *before* they entered the binary. Treat a
mismatch in the Python check as a reason to stop, not to "fix up" the C++.

## 7. Ordering is part of the byte-exactness contract

Several families derived correctly as *sets* but failed the diff because the
original orders by `(quest, mission, caseindex)` numerically while Python's
default string sort puts `"949"` after `"1652"`. Sort by parsed integers.
`DataManager.cpp,16713` also emits a literal newline before the closing `)`.

## 8. Wire differentials — document the blocker, don't fabricate the result

Peer-side differentials are achievable with small Python fakes and were done
(cache 4/4, lobby 3/3, arena hello byte-identical). A **live client-hello reply**
differential was not achievable here:

* Production daemon ports are in `Listen` state but every connect times out
  from both `127.0.0.1` and its own LAN IP.
* An exact private replica (production EXE + all DLLs + all configs, only ports
  and log path changed, cache/lobby/arena fakes verified listening, no-args and
  `--text` and window modes) binds only the internal/arena ports — never public
  or builder.
* `oracle_frame.exe` calls the original encryption path by RVA successfully;
  `oracle_compose.exe` (`ComposeFormatV` at RVA 0x531400) exits with no output.

Record this in `analysis/verification.md` with the actual command output and
move on. Claiming equivalence from a partial wire check is worse than stating
the gap. The reconstruction itself opens all four listeners on offset ports, so
the gap is in obtaining a live *original* reply, not in the rebuild.

## 9. Safety and hygiene (repeated from the global file — worth repeating)

* `D:\service` is read-only. Kill only test daemons by private path/PID.
* Refresh `release\bin\GameDaemon.exe` after **every** source fix and re-run
  `--version` + `--crypt-test` + the startup differential.
* Keep `SUMMARY.md`, `analysis/verification.md` and `TODO.md` in sync with
  measured evidence; update them in the same commit as the fix.
