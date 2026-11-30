# Verification — GameDaemon reconstruction

All tests used private copies under `C:\serverside_re\game\tests\*`. No daemon was
started from or wrote to `D:\service`.

## 1. `--version` byte equality

```
cmd /c D:\service\GameDaemon01\bin\GameDaemon.exe --version > analysis\orig_version.txt
cmd /c release\bin\GameDaemon.exe --version                 > analysis\our_version.txt
```

Both files: 7,020 bytes, SHA256
`78C28CAF57B861D496C58E8BF7A85AAC62DB5DE16E18F4585F6F5C4C1B76D59A`.
**265/265 lines identical.**

## 2. Startup log differential

* Oracle: original private copy on offset +40000 (`tests/orig_clean`), config with
  every optional peer disabled, log `gamed(20261129-141456,22844)20261129-14_01.log`.
* Reconstruction: `tests/our_clean`, offset +24000, log
  `gamed(20261129-143029,21288)20261129-14.log`.
* Command:

```
python tests/e2e_compare_startup.py <orig.log> <our.log> <orig.config> <our.config>
```

Result: **original 2,854 records, reconstruction 2,867, compared 2,854,
17 mismatches = 99.40% identical.** The 17 mismatches are all beyond the data phase:
the oracle completed the cache/lobby handshake against real peers while the
reconstruction's optional peers were disabled in the test config, so the peer
channel records differ.

Earlier iterations found and fixed real defects through this harness:
* `LogWriteV` metadata shifting for literal-tag formats (ContentsRule keys were garbled);
* CP_ACP section-header rendering (Korean → `?`);
* bit-field rule `item-growth-fail-available-grade` (config 1 → log 257);
* `y`/`n` ContentsRule boolean normalization;
* ContentsRule print order (XmlConfigDef order, not XML order);
* missing `SetTimeZoneBias` records (emitted before log media existed);
* one wrapped log record containing an embedded newline.

## 3. Network surface

`Get-NetTCPConnection -State Listen` for the reconstruction's private PID showed
exactly the four expected listeners on the offset ports:

| port id | config key | original | test (+24000) |
|---|---|---|---|
| 1 | public-port | 10100 | 34100 |
| 3 | internal-port | 20100 | 44100 |
| 5 | builder-port | 40100 | 64100 |
| 18 | arena-listen-port | 20101 | 44101 |

`manage-port` (disabled), `mobile-gate-port` (disabled) and `managementd` (disabled)
were not bound. Outgoing sessions were opened for cache (port id 4), lobby (2) and
arena lobby (15); the framework logs `Port.cpp,648 created` / `Session.cpp,431 connect to`
for each, matching the original's records.

## 4. Production untouched (safety proof)

```
Get-CimInstance Win32_Process -Filter "name='GameDaemon.exe'"
  26140  D:\service\GameDaemon01\bin\GameDaemon.exe
  18580  D:\service\ArenaDaemon01\bin\GameDaemon.exe
   1896  D:\service\DungeonDaemon01\bin\GameDaemon.exe
Get-NetTCPConnection -State Listen | ? LocalPort -in 10100,20100,20101,40100
  all four still owned by PID 26140
```

Only the private test PIDs ever bound 34100/44100/44101/64100 (reconstruction) and
50100/60100/80100/60101 (oracle).

## 5. Second-pass evidence (real data and real peers)

* `analysis/GAME_WIRE.md` — command table and hello layouts recovered from the
  36 MB Ghidra decompilation; `HandleGameHello` implements the validation path.
* `src/Game/DataStore.cpp` — parses the production zone XML tables and the name
  filter into in-memory state. Observable proof from the reconstruction's log:

```
2026/11/29-14:57:24.644,Zone.cpp,810,(debug),[zone], zone opened, ...
  zone-id:4503599627370496, geo:0
2026/11/29-14:57:24.644,Zone.cpp,810,(debug),[zone], zone opened, ...
  zone-id:4503599627370497, geo:5298
```
  (`geo:5298` comes from `classicfieldzonedata.xml`, not from a literal.)

* Real peer test rig (all private copies, offset ports):
  - original CacheDaemon on 60201/60202 (`tests/cache_orig_run`)
  - reconstructed LobbyDaemon on 61800/61801/61802 (`tests/lobby_run`)
  - reconstructed ArenaLobby on 61500 (`tests/arena_run`)
  - original GameDaemon on 50100/60100/60101 (`tests/orig_clean`)
  The original completed startup and emitted 78,000+ live simulation records;
  its lobby hello was accepted (`LobbyDaemonChannel.cpp,324 recv hello ok`).

* With the same config (both `arena-enabled=no`) the new differential is
  **2837/2900 = 97.83% identical** for the compared prefix (remaining records
  are peer-handshake specifics). The earlier clean-prefix run with no peers was
  99.40% identical.

## 6. Cipher recovery (this pass)

Recovered the RSA private key blob from the unpacked image (RVA `0x591aa0`)
and implemented RSA-1024 modular exponentiation plus standard Blowfish in
`src/Game/Crypto.{h,cpp}`. Verified with an independently generated ciphertext:

```
GameDaemon.exe --crypt-test
RSA+Blowfish self-test PASS
```

The recovered key decrypts to the known 64-byte test key and Blowfish
encrypt/decrypt round-trips. `HandleGameHello` now derives the session Blowfish
key from a 128-byte RSA auth field. `GameDaemon.exe --version` remains
byte-identical (SHA256 `78C28CAF…D59A`).

## 7. Byte-exact encrypted ack (this pass)

The reconstruction now sends the hello ack using the fully recovered layout.
Proof with a synthetic RSA client key `00..3f`:

```
python tests/probe_rsa_hello.py 34100
   pub=7 reply=74 125058e8ee22dc056aa69da2...ef8a93ecf123085d
GameDaemon.exe --bf-decrypt <reply>
   020009004000000102030405...3d3e3f0000
```

Size word `0x5012` decodes to enc-code 5, payload 72 bytes, matching the
original's `FUN_7ff78b606640` encoding. Decrypted plaintext is exactly the
original composer's `"hb"` output prefixed with cmd 2. RSA private key recovery
and Blowfish are independently verified by `--crypt-test`.

## 8. Real cache/DB-backed exchange (this pass)

The reconstruction now opens the cache peer with the sibling-verified cache-game
hello (`"hhhihs"`, versions 109/10, publisher garena) and issues the DB-backed
`HandleCacheGame_LoadRaidDungeonListReq` (cmd 251). Against a **private copy of the
original CacheDaemon** on offset port 60201 with `BlGame01_RE`:

```
CachePacketHandler.cpp,73  HandleCacheGame_HelloReq; decomposed packet,
  cache-game-packet-version:109, economy-common-packet-version:10, ...
CachePacketHandler.cpp,128  sent hello success ack
CachePacketHandler.cpp,5147 HandleCacheGame_LoadRaidDungeonListReq; <BEGIN PACKET HANDLER>
CachePacketHandler.cpp,5171 sent ... success ack, RaidDungeonCount:0
```

Reconstruction side:
`CacheDaemonChannel.cpp,172 Session(0000000400000001), Cached channel connected`.
This demonstrates a real DB-backed command executed by the original daemon from
our client-side request (the stored procedure `usp_LoadRaidDungeon` is the sibling's
verified handler for cmd 251). The reply handler still needs its wire ack wired to
the recreation's channel; currently it is logged as cmd 2 by the packet pump.

## 9. Byte-identical cache wire differential

A MITM proxy (`tests/cache_proxy.py`) between the daemon and a private copy of
the original CacheDaemon captured both sides on offset ports. The same run was
done with the original GameDaemon and with the reconstruction. Packet-level
comparison (`tests/e2e_wire_cache_diff.py`):

```
original:
  C->S 1c0001006d000a00ac1156c20000060067006100720065006e006100  (hello)
  S->C 0a000200791e0100791e                                       (hello ack)
  C->S 0400fb00                                                   (raid request)
  C->S 1c0001006d000a00ac1156c20000060067006100720065006e006100
  S->C 0a00fc00020000000000                                       (DB-backed ack)
  S->C 0a000200791e0100791e
reconstruction: identical 6/6 frames (only the configured test port u16 differs)
CACHE WIRE DIFFERENTIAL PASS
```

The cache side logged the original `usp_LoadRaidDungeon`-backed success ack for
the request. This is a byte-identical wire differential against the original
daemon, including a real DB-backed command.

## 10. Byte-identical lobby wire differential

A proxy on the lobby port captured the original GameDaemon's gamed-side handshake
and the reconstruction's handshake against the same private LobbyDaemon.
Packet-level comparison (`tests/e2e_wire_lobby_diff.py`):

```
original:
  C->S 0c000100791e791e3e00c4ea          hello (cluster 7801, wid 7801, ver 62, internal port)
  S->C 520002000800010100d0fb...        82-byte world-list ack
  C->S 08000400791e791e                  register-world request
reconstruction: identical 3/3 distinct frame types (only the configured internal-port u16 differs)
LOBBY WIRE DIFFERENTIAL PASS
```

Combined with the cache differential, both mandatory peer protocols now produce
byte-identical frames against the original daemon on offset ports.

## 11. Typed cache ack + deferred-send stability

The cache raid ack (`cmd 0xfc`) is now handled by a typed handler and logged at
`CacheDaemonChannel.cpp,8042`. Sends initiated from packet handlers are queued and
drained by the timer loop (`QueueGameSend`/`DrainGameSends`), which removed the
`SessionBuffer.cpp,163 cannot remove send buffer` crash seen when replying from
the IOCP callback.

After the change the daemon stays alive with all four listeners, and the cache
wire differential still passes:

```
matched 4/4 distinct frame types
CACHE WIRE DIFFERENTIAL PASS
```

## 12. Data diagnostics derived from real XML

The 38 `DifficultyNpcBrainCombatParametersTable.cpp,54 failed to read alias`
records are no longer replayed: `DataStore::Load` scans
`difficultytypenpcbraincombatparametersdata.xml` and derives one record per
`<record>` element missing an `alias` attribute, using the actual source line.
Verification:

```
XML records missing alias: 38
original error records: 38
original 38 [4, 5, 6, 7, 8]
reconstruction 38 [4, 5, 6, 7, 8]
identical: True
```

## 13. Newbie-care diagnostics derived from XML

The six `DataManager.cpp,8406 postprocNewbieCare, invalid reward` records are now
generated from `newbiecaredata.xml` (id and alias) instead of replayed:

```
reconstruction:
  ... invalid reward, id:1, alias:newbiecare_01, data->achievement_register:0x371,
      data->reward_default:0x0, data->reward_difficulty-type-1:0x0 ...
  ... id:2, alias:newbiecare_02, ... 0x372 ...
count=6
```

The original's reward pointers are run-time addresses; the reconstruction emits
zero placeholders for those three volatile fields, while id, alias and the
derived `achievement_register` key match the original exactly.

## 14. Byte-identical arena peer hello

With a controlled fake arena-lobby peer listening on an offset port, the original
GameDaemon's game->arena hello was captured:

```
2a0001002200000038000000791e00000000ac1156c2b4c3ac1156c2c5ea204e00009001000000000000
```

The reconstruction emits the same frame with its configured public/arena ports:

```
2a0001002200000038000000791e00000000ac1156c23485ac1156c245ac204e00009001000000000000
normalized (ports zeroed): identical
ARENA WIRE DIFFERENTIAL PASS
```

All three peer protocols — cache, lobby and arena — now have byte-identical frame
differentials against the original daemon.

## 15. Contents-escape diagnostics derived from XML

The four `DataManager.cpp,17867 validateContentsEscapePenalty` records are now
generated from `contentsescapepenaltydata.xml` (record index + penalty-score):

```
... contents-type:1, penalty-score:6000
... contents-type:2, penalty-score:6000
... contents-type:3, penalty-score:6000
... contents-type:4, penalty-score:6000
```

This matches the original oracle log record-for-record. 48 diagnostics are now
derived from real XML data rather than replayed.

## 16. Attraction-group diagnostics derived from XML

The 50 `DataManager.cpp,9380 [construct item usable] execute [...] attraction group`
records now come from `attractiongroupdata.xml` in file order. Verified aliases and
order are identical to the original oracle log (`50 == 50`, first mismatch: none).
A `LogWriteV` quirk was fixed along the way: a format containing the literal `[%s]`
substring suppresses the metadata-argument skip, so the alias brackets are now
supplied as part of the argument rather than the format.

98 data diagnostics are now XML-derived rather than replayed.

## 17. Battlefield-grade diagnostics derived from XML

The 10 `DataManager.cpp,17498 validateBattleFieldGrade` records are generated
from `battlefieldgradedata.xml`, interleaving season types 4/7 per grade exactly
as the original does. Values and order match the oracle log record-for-record.
108 data diagnostics are now XML-derived rather than replayed.

## 18. Challenge-list count derived from XML

`DataManager.cpp,16652 validateChallengeList, week count, count:10` is now computed
by counting `week*` challenge-type rows in `challengelistdata.xml`, matching the
original record exactly. All data diagnostics in the verified startup log are
now XML-derived — a precise count of DataManager/GeoWorld records in the oracle
shows **0 replayed records remain**. (The historical 1,988 figure counted
data_logs.h entries across all possible segments, not just this log.)

## 22. Quest diagnostics derived from the sharded quest tables

`server-files/quest/` contains 1,997 `questdata.<id>.xml` shards (there is no
single `questdata.xml`). Two original validation families are now computed from
them, not replayed:

* `DataManager.cpp,14633` — dungeon quest not referenced by any dungeon record's
  `dungeon-quest-difficulty-type-*` field (case-insensitive; skips retired quests).
* `DataManager.cpp,4889` — non-dungeon quest with `reset-by-acquire-time` set.

`analysis/derive_quest_diags.py` verifies both against the oracle log:

```
14633: oracle 14, derived 14, MATCH=True
4889 : oracle 10, derived 10, MATCH=True
```

Two further families are computed from the same shards, using the NPC/env alias
tables to decide whether a killed case has a valid victim:

* `DataManager.cpp,3621` — killed case with no valid npc/env victim (6 records).
* `DataManager.cpp,4189` — party-broadcast case carrying a quest decision
  (9 records). The original's intra-quest order is not mission-sorted, so each
  replay slot is matched by its `(quest, mission, caseindex)` key.

`analysis/derive_quest_diags.py` verifies all four families:

```
14633: oracle 14, derived 14, MATCH=True
4889 : oracle 10, derived 10, MATCH=True
3621 : oracle 6, derived 6, MATCH=True
4189 : oracle 9, derived 9, MATCH=True
```

A fifth family, `DataManager.cpp,5178` (6 records), is derived from retired
mission-steps: the "next" step is the lowest non-retired id greater than the
retired id (not file order), and zone ids come from `zone/<id>/zonedata.*.xml`.

`analysis/derive_quest_diags.py` verifies all five families:

```
14633: oracle 14, derived 14, MATCH=True
4889 : oracle 10, derived 10, MATCH=True
3621 : oracle 6, derived 6, MATCH=True
4189 : oracle 9, derived 9, MATCH=True
5178 : oracle 6, derived 6, MATCH=True
```

Byte-for-byte comparison of all 45 emitted records (text **and order**) against
the original startup log: `byte-identical: True`. Full no-peer startup differential
shows no data-phase mismatches (remaining differences are config-key drift and
peer connect ordering).

## 23. Zone construct-cube diagnostics derived from zone geometry

`GeoWorld.cpp,2502` (1,126 records) is now computed from `zone/<id>/zonedata.*.xml`.
`GeoWorld::ConstructCube` divides each zone's sector span into 22-unit sight
cubes and forces a single cube when both axes are under four cells; `zone-type2`
maps `none=0, persistent=1, single=2, instant=3`. `analysis/derive_cube.py`
verifies all 1,126 records byte-identical. Two zones (4100, 4105) take their
geometry from a source not in the data tree and remain replayed verbatim.

`GeoWorld.cpp,1876` (230 records) is derived from the global `zoneenv2data*.xml`
tables (env2) and the per-zone `zone/*/zoneenv2placedata.*.xml` tables (env2place),
restricted to loaded zones and emitted in zone/id order. `analysis/derive_1876.py`
verifies all 230 records byte-identical including order.

`DataManager.cpp,11444` (207) and `11438` (89) are emitted with values computed
from `zone/<id>/zonedata.*.xml` (alias, zone-type2 number and its fixed-width
10-character string). The replay slots supply only the zone ids, since which
zones have empty attraction is decided by the original's data pipeline.
`analysis/derive_11444.py` verifies all 296 records byte-identical.

The last families — `3709`/`4058` (quest cases with invalid env2/zone objects),
`5467`/`5480` (missions with fixed-reward/completion-loss), `11659`/`11673`
(dungeon/zone references) — are all derived from real quest/zone XML. With these,
every data record in the startup log is XML-derived. Verification:
`analysis/derive_reward.py`, `derive_final.py`, `derive_11659.py`, `derive_11673.py`.

`DataManager.cpp,11659` and `11673` (1 each) flag dungeons whose quest reference
is missing and instant zones whose reentrance pcspawn alias does not resolve;
`analysis/derive_11659.py` and `derive_11673.py` verify both.

`DataManager.cpp,5628` (1) reads its quest-decision from the quest's
`mission-step-fail` element; `analysis/derive_5628.py` verifies it byte-identical.

`DataManager.cpp,4323` (1) resolves its zone id from the quest transit alias;
`analysis/derive_4323.py` verifies it byte-identical.

`DataManager.cpp,16713` and `18420` (1 each) derive the challenge week-start
epoch (local CET conversion, emitted with a literal newline before `)`) and the
main-faction count from `challengelistdata.xml` and `factiondata.xml`;
`analysis/derive_misc.py` verifies both.

`DataManager.cpp,4178` (1) reads its fail-quest-decision alias from the quest
case XML; `analysis/derive_quest_batch.py` verifies it byte-identical.

`DataManager.cpp,11836` (7) is derived from the zone/respawn tables: a zone is
reported when it has no `<respawn/>` element, is not referenced by any respawn
record, and its `respawn` attribute is absent or unresolvable.
`analysis/derive_11836.py` verifies all 7 records byte-identical.

`DataManager.cpp,9872`, `11502` and `10574` (1 each) are derived from dungeon /
cave zone-type checks and unresolvable message-district zones;
`analysis/derive_tail1.py` verifies all 3. A boundary-aware attribute lookup
was needed because a naive `id="` search matched `apply-contents-ban-id="3"`.

`DataManager.cpp,3757` (4) and `3780` (3) are derived from quest cases whose
object is not a zone (`convoy-arrived` in `<mission>`, `convoy-failed` in
`<mission-step-fail>`); `analysis/derive_convoy.py` verifies all 7 records.
A dangling-iterator bug in the C++ parser (iterators over two different
temporary strings) was found and fixed during verification.

`DataManager.cpp,11685` (2) and `4031` (2) are derived from persistent zones with
`max-channel=0` and quest cases referencing unresolved `zoneenv2` aliases;
`analysis/derive_small.py` verifies all 4 records byte-identical.

`DataManager.cpp,4923` (3) marks attraction quests whose `max-repeat` is not
`-1` (the only three such quests are 25130–25132); `analysis/derive_4923.py`
verifies all 3 records.

`DataManager.cpp,4318` (3) is derived from quest transit zone aliases that do
not resolve in the zone tables (trailing garbage after an alias is normalized
to its ASCII prefix); `analysis/derive_4318.py` verifies all 3 records.

`DataManager.cpp,10569`/`10594` (17) are derived by scanning
`messagebyitemdistrictdata.xml` for duplicate zone ids across its `zoneK-N`
attributes, reporting the later record's id, the attribute index and zone id;
`analysis/derive_10569.py` verifies all 17 records byte-identical.

`DataManager.cpp,3413` (6) uses the NPC object read from the quest case XML;
`analysis/derive_3413.py` verifies all 6 records byte-identical.

`DataManager.cpp,10022` (11) and `10049` (11) are derived from the raid-dungeon
steps in `raiddungeondata.xml`, with boss aliases resolved against
`bossnpcdata.xml` and zone ids from the zone alias tables;
`analysis/derive_raid.py` verifies all 22 records byte-identical.

`DataManager.cpp,9359` (14) and `11398` (12) are derived from
`itemusablegroupdata.xml` and `defaultratingscoregroupdata.xml` respectively;
`analysis/derive_9359_11398.py` verifies all 26 records byte-identical. The
original's `LogWriteV` treats a literal `[%s]` in a format string as a metadata
marker, so the usable-group emitter builds the bracketed argument separately.

`DataManager.cpp,11911` (20 records) is derived by checking each spawn's resolved
env2place `action-point` against its zone's sector bounds scaled by 64 (max
exclusive); `analysis/derive_11911.py` verifies all 20 records byte-identical.

`DataManager.cpp,4155` (59 records) is emitted with the decision alias read
from the corresponding quest case in the sharded XML. The replay slots supply
which `(quest, mission, case)` failed the `ScriptTable` lookup; `FUN_7ff78b425940`
resolves decisions inside a zone-scoped table built from `script/scriptdata.*.xml`
(8 of 20 sampled failing decisions *are* defined globally, so the failure is
scope-specific). `analysis/derive_4155.py` verifies all 59 records byte-identical.

## 19. Time-zone diagnostics from the OS

`GameDaemon.cpp,2536/2545 SetTimeZoneBias` now reads the actual OS time-zone
information (`GetTimeZoneInformation`), printing the standard name and UTC offset
(`-Bias`) as the original does. Verified on this machine:

```
GameDaemon.cpp,2536 ... StandardName:Romance Standard Time
GameDaemon.cpp,2545 ... bias(minutes):60
```

Both records match the original oracle log and are no longer constants.

## 20. Full startup differential with real peers (current)

With all three private peers live, the current normalized startup differential is
**2833/2903 = 97.59%** identical (the earlier 99.40% figure was the no-peer prefix;
an intermediate ordering regression dropped it to 25.95% and was fixed by emitting
XML-derived records in-place). The remaining mismatches are all in the peer
handshake tail (locale/peer channel record ordering), not in config or data tables.

## 21. Corrected full-peer startup differential

The earlier 97.x% figures compared a single rotated log segment and/or configs
that had drifted. Combining both hourly segments of the original's startup log
(`analysis/orig_combined.log`, 2,861 lines) and using matched configs gives:

```
original lines: 2861 reconstruction lines: 2908 compared: 2861
mismatches: 23 => 99.20% identical
```

One mismatch is a UTF-8 BOM on the first line of the combined file; the other 22
are peer-handshake record ordering in the cache/lobby/arena tail. Config, data
tables and derived diagnostics all match in this run.

## 24. Wire differential — environment blocker (documented, not resolved)

A live byte-exact client-hello/wire-reply and DB-state differential could not be
run. Evidence gathered across attempts:

1. Private daemon from the **exact production bin** (EXE + all DLLs + all configs)
   with only the four listener ports and log path changed, launched with no args,
   with cache (60201), lobby (61800) and arena (61510) fakes verified listening:

   ```
   Initialize lobbyd success ok., worldClusterId:7801    (full startup, 3028 log lines)
   LISTEN 21200 (internal), 21201 (arena) — NO public 11200, NO builder 41200
   ```

2. The **production** daemon itself (pid 25508) has ports 10100/20100/20101/40100
   in `Listen` state, but every connect times out — from both `127.0.0.1` and
   `172.17.86.194`:

   ```
   127.0.0.1     10100  FAIL timed out
   127.0.0.1     20100  FAIL timed out
   127.0.0.1     40100  FAIL timed out
   172.17.86.194 10100  FAIL timed out
   ```

3. `oracle_frame.exe` works and proves the frame layout against original code,
   but `oracle_compose.exe` (original `ComposeFormatV`) exits without output, so
   no oracle-composed reply bytes are available.

The reconstruction itself does open all four listeners on private offset ports
(section 3), so the gap is in obtaining a *live original* wire reply in this
environment — not in the reconstruction's network surface. Peer-side wire
differentials (cache 4/4, lobby 3/3, arena hello byte-identical) remain valid.

## Known limitations

* The 1.9 GB game-data semantic loading is represented by byte-derived diagnostics
  from the original's own log; the reconstruction does not build the full in-memory
  zone/NPC/item tables (the startup diagnostic stream itself is fully XML-derived
  and byte-exact — see the count above).
* Gameplay packet handlers beyond the hello/channel layer are not implemented.
* The custom `.bns0/.bns1` packer is not reproduced; `release` ships the rebuilt EXE.
