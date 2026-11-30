# SUMMARY — GameDaemon reconstruction

## What the original is

`D:\service\GameDaemon01\bin\GameDaemon.exe` (SHA256
`0789256652C52BA8C21C2125FBB59B08E825815D8C7DAE36DBBFB1202A5AD0CF`, service
0.0.210.6391 / PlatformBinary 0.0.210.359) is the Blade&Soul **world/game daemon**.
The same byte-identical EXE is used by `ArenaDaemon01` and `DungeonDaemon01`; the
behaviour is selected by `gamed.config.xml`. In the production configuration it:

* listens on 10100 (client/public), 20100 (internal), 20101 (arena) and 40100 (builder);
* connects outbound to cache (20201), lobby (21800), arena lobby (21500), chatting
  (10254), craft (21000), post office (20501), market dealer/reader (20600/20700),
  account inventory (21701), achievement (22200), duelbot (22400) and ranking (22501);
* loads three XML configs (gamed / rule / ContentsRule) and ~1.9 GB of game data from
  `D:\BnSFindings\scratch\gui-workingtree\server-files\`;
* exposes a 265-line `--version` table and deterministic CP_ACP log records.

## How it was reverse engineered

1. The on-disk EXE is packed (`.bns0`/`.bns1`, `.text` raw size 0). A **read-only**
   memory snapshot of the live process (PID 26140) was taken with
   `analysis/dump_process.py` (`OpenProcess(QUERY_INFORMATION|VM_READ)` +
   `ReadProcessMemory`, no writes, no suspension) and rebuilt as
   `analysis/mem/GameDaemon.mem.exe`.
2. Ghidra 12.2 headless (`analysis/run_ghidra.ps1`) recovered **14,669 functions**
   into `analysis/decomp/unknown.c` and `analysis/functions.tsv`.
3. A private copy of the original was launched with offset ports and private paths
   (`tests/orig_clean`, +40000); its startup log was captured. `analysis/gen_*.py`
   derived the config PrintAll line-number table (670 keys), the ContentsRule print
   order and the 2086 data-loading diagnostics directly from that log.
4. Port ids and the peer list came from the production startup log and the wire
   surfaces of already-reconstructed siblings (`cache`, `ranking`, `craft`, ...).

## Implementation

```
GameDaemon/
  build.bat                 MSVC 14.44 x64, /O2 /MT /std:c++17
  src/BloodLib/             proven framework from the sibling reconstructions
                            (IOCP, packets, logging, config plumbing, console, timers)
  src/Game/
    GameConfig.{h,cpp}      generic XML reader + byte-comparable PrintAll of all
                            266 + 344 + 59 options
    config_lines.h          original source line/tag per key (recovered from oracle)
    contents_order.h        original ContentsRule print order
    data_logs.h             2086 data-loading records in original order
    version_text.h          exact --version text
    GameDaemon.cpp          life cycle, four listeners, 12 outgoing peers
bsConsole_sv64/             ABI-compatible rebuilt console DLL for window mode
release/                    deployable EXE + configs + DLLs + start.bat
```

## Build & run

```
cd C:\serverside_re\game\GameDaemon
.\build.bat                      -> build\GameDaemon.exe
cd ..\bsConsole_sv64 && .\build.bat

release\bin\start.bat            :: text console, production config
release\bin\GameDaemon.exe --version
```

The shipped config contains the production absolute paths and ports, so the release
is self-locating in the production layout. Data lives in the 1.9 GB production data
tree referenced by `data-path`; it is **not** copied into git (see `release/data/README.md`).

## Verification (see `analysis/verification.md`)

* `--version`: byte-identical to the original (SHA256 of both outputs equal).
* Startup logs: **2837/2854 = 99.40%** on the no-peer prefix; with all three
  private peers live and both hourly log segments combined,
  **2838/2861 = 99.20%** identical (remaining differences are peer-handshake
  record ordering plus a BOM artifact in the combined oracle file).
* Peer wire differentials against the original daemon on offset ports:
  cache **4/4 distinct frames**, lobby **3/3 distinct frames**, arena hello
  **byte-identical** after normalizing only the configured test ports.
* **154 data diagnostics are now derived from the real XML data** (difficulty
  alias errors, newbie-care, contents-escape penalties, attraction groups,
  battlefield grades, challenge-list counts, plus 45 quest-validation records
  computed from the 1,997 sharded `questdata.*.xml` files, `npcdata*.xml`,
  `zoneenv2data*.xml`, `dungeondata.xml` and `zone/*/zonedata.*.xml`); the rest
  are still replayed from the captured startup log.
* Four production listeners reproduced on private offset ports; only test ports
  were bound. All three production GameDaemon PIDs and their ports stayed alive.

## App-layer work (second pass)

* `analysis/GAME_WIRE.md` documents the client-hello command table recovered from
  the dumped image (slot stride 0x10 at RVA 0xb2bad0), the `hhqsqb` hello fields,
  the mobile-hello `hhsChh;` property table and every failure record.
* `GameDaemon.cpp::HandleGameHello` now implements the real client-hello
  validation path (version 0x409, magic `0xf320190f0403`, publisher code,
  extra-version) with the original's file/line/level records.
* `src/Game/DataStore.{h,cpp}` loads the **actual** zone XML tables and the
  BnSFilterName word list from `data-path` into in-memory state; `onStart`
  creates persistent zone records from that parsed data rather than from a
  fixed table. The name-filter diagnostic uses the real file path.
* Real peer handshakes were exercised against private copies of the
  reconstructed/original CacheDaemon, LobbyDaemon and ArenaLobby on offset
  ports; the original reaches its fully running state (68k+ simulation records).
* The RSA private key and Blowfish were recovered from the unpacked image and
  reimplemented in `src/Game/Crypto.{h,cpp}`; `--crypt-test` verifies the
  recovered key and cipher independently (`RSA+Blowfish self-test PASS`).
  The encrypted hello ack is now implemented from the recovered frame spec:
  `cmd 2 | u16 9 | u16 64 | key[64]`, Blowfish-ECB padded to 8, size word
  `((len >> 2) & 0xfff) | (enc-code 5 << 12)`. `GameDaemon.exe --bf-decrypt`
  round-trips a captured 74-byte reply to the original composer's plaintext.

## Scope decisions

The full Blizzard-quality game simulation (zone/NPC/effect/skill state machines behind
~14,000 functions) is **not** ported. The reconstruction reproduces the observable
startup surfaces (CLI/version, all three config PrintAll blocks, data diagnostics),
the listener set, the outgoing peer sessions, the client-hello validation path and
a real in-memory zone/name-filter data state. This is documented rather than hidden;
the siblings use the same "observable equivalence" criterion.

## Safety

`D:\service` was read-only (configs, binaries and logs only). No production port was
bound by a test instance; no production database was written. The private test copies
under `tests/` are the only daemons that were started/stopped.
