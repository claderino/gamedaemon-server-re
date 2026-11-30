# TODO — GameDaemon reconstruction

Current state: clean git at `5d33247`, pushed. Release folder current,
`--version` byte-identical, `--crypt-test` PASS. All DataManager/GeoWorld
diagnostics in the verified startup log are derived from real XML and byte-exact
(zero replayed records). Peer-side wire diffs pass (cache 4/4, lobby 3/3, arena
hello byte-identical).

## Open items

### 1. Startup log parity — 18 remaining mismatches (99.37% no-peer)
- [ ] Determine the source of the two config-key value mismatches. The diff
      harness compares `arena-lobby-port` (61500 vs 61510) and
      `arena-lobby-adress` (172.17.86.194 vs 127.0.0.1) between the oracle
      config and the test config; normalize these or align the test configs.
      See `tests/e2e_compare_startup.py` and `analysis/verification.md` §21.
- [ ] Fix the remaining 16 peer-handshake ordering mismatches in the tail
      (cache/lobby/arena connect/authorize/world-id records). The original
      opens two cache sessions back-to-back and interleaves their records with
      the lobby connect; see `GameDaemon.cpp` `OpenPeer` and
      `BloodLib/Session.cpp` `deferConnectLogs`.
- [ ] Re-run with all three peers live and confirm the full-peer differential
      (was 99.20%) after the fixes.

### 2. Live client-hello / wire-reply differential (BLOCKED — environment)
Evidence in `analysis/verification.md` §24:
- [ ] Obtain a host/session where the production daemon (pid 25508) accepts
      connections on 10100 (it is in `Listen` state but all connects time out
      from both 127.0.0.1 and 172.17.86.194), OR obtain a raw production
      client-hello wire capture.
- [ ] Alternatively, determine why an exact private replica (production EXE +
      DLLs + configs, only ports changed, healthy peers, matching launch) binds
      only internal/arena ports and never the public/builder ports. Check the
      SvcDispatcher `/SpawnPorts` mechanism and any inherited socket handles.
- [ ] With a live reply: compare byte-exact against the reconstruction's hello
      ack; validate with `GameDaemon.exe --bf-decrypt <hex>`.
- [ ] Repair `analysis/oracle_compose.cpp` (original `ComposeFormatV` at RVA
      0x531400 — currently exits without output) to get oracle-composed reply
      bytes without a live daemon.

### 3. DB-state differential
- [ ] Set up a test DB copy (as in `C:\serverside_re\SUGGESTIONS.md`:
      backup/restore to `<Module>DB_RE` on localhost\SQLEXPRESS, Driver 17,
      trusted connection).
- [ ] Run original and reconstruction on offset ports against the copied DB.
- [ ] Snapshot and diff table rows before/after a state-changing command.

### 4. Simulation / data-table / DB layer (sustained port)
- [ ] Port the ~14,000-function game simulation and in-memory table
      construction from `analysis/decomp/unknown.c`. The startup diagnostic
      stream is fully derived, but the daemon does not build the actual
      zone/NPC/item tables or gameplay state.
- [ ] Wire remaining cache/lobby/arena replies into typed handlers.
- [ ] Implement gameplay packet handlers beyond hello/channel.

### 5. Housekeeping
- [ ] Refresh `release\bin\GameDaemon.exe` after every source fix (build.bat →
      copy → re-run `--version`, `--crypt-test`).
- [ ] Keep `SUMMARY.md` and `analysis/verification.md` in sync with measured
      evidence; do not claim equivalence without a byte-exact differential.
- [ ] Never run or modify `D:\service`; use private copies and offset ports.
