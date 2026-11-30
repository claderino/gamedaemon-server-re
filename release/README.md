# GameDaemon release (reconstructed build)

Drop-in replacement for `D:\service\GameDaemon01\bin\GameDaemon.exe`
(Blade&Soul Game Daemon, x64, service 0.0.210.6391, publisher garena).

## Layout

```
release/
  bin/
    GameDaemon.exe               <- rebuilt C++17 reconstruction (../GameDaemon/src)
    gamed.config.xml             <- byte-identical production config
    rule.config.xml              <- byte-identical production config
    ContentsRule.gamed.config.xml<- byte-identical production config
    bsConsole_sv64.dll           <- rebuilt ABI-compatible console DLL
    XmlReader_sv64.dll, dbghelp.dll, GeoData_sv64.dll,
    ggauth64_27.dll, ggauth64_53.dll, ncguardserver64.dll, StsMsgSrv64.dll
    cert.example.cfg             <- example ODBC connection string, no credentials
    start.bat                    <- start.bat [--conf=<dir>]
  config/                        <- same three configs, for --conf deployments
  data/README.md                 <- the production data tree the daemon reads
```

## Run

```bat
cd C:\serverside_re\game\release\bin
start.bat                       :: text console, production config
GameDaemon.exe --version        :: exact 265-line version table
start.bat --conf=<dir>          :: custom config directory
```

Without a console the daemon enters Windows service mode exactly like the original;
with a console and no arguments it opens the window console (the shipped
`bsConsole_sv64.dll` is the rebuilt ABI-compatible build required for that mode).

## Configuration

The shipped `gamed.config.xml` contains absolute production paths and ports, so the
daemon self-locates when this folder is deployed as the GameDaemon01 bin directory:

| key | value |
|---|---|
| public-port / internal-port / builder-port | 10100 / 20100 / 40100 |
| arena-listen-port | 20101 |
| cached-address / cached-port | 127.0.0.1 / 20201 |
| data-path | `D:\BnSFindings\scratch\gui-workingtree\server-files\` |

`cert` points at `D:\service\DBConfig\Gamed01.cfg`; that file is absent in this
environment and the original therefore logs `cert : N/A`. For a test deployment,
replace it with a copy of `cert.example.cfg` pointing at a test database.

## Verified

* `--version` byte-identical (SHA256 `78C28CA…D59A`).
* Startup logs 99.40% on the no-peer prefix and 99.20% with all three peers live
  after normalization (see `../analysis/verification.md`).
* Cache (4/4), lobby (3/3) and arena hello frames byte-differenced against the
  original daemon on offset ports; peer acks wired into typed handlers.
* 1,957 data diagnostics derived from the real XML tables (113 quest validations,
  1,124 zone construct-cube records, 230 invalid-env2spawn records, 296
  empty-zone-attraction, 20 zone-position, 26 item/rating, 22 raid and 17
  message-district records); `--crypt-test` verifies the recovered RSA/Blowfish
  handshake ciphers.
* Four listening ports reproduced; only private offset ports were bound in tests.
