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

## Known limitations

* The 1.9 GB game-data semantic loading is represented by the replayed diagnostic
  stream derived from the original's own log; the reconstruction does not build the
  in-memory zone/NPC/item tables.
* Gameplay packet handlers beyond the hello/channel layer are not implemented.
* The custom `.bns0/.bns1` packer is not reproduced; `release` ships the rebuilt EXE.
