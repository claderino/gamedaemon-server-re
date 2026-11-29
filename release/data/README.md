# Game data

`gamed.config.xml` points `data-path` at the production data tree:

```
D:\BnSFindings\scratch\gui-workingtree\server-files\
```

That tree contains 16,588 XML/script files (~1.9 GB) and is **not** duplicated in
this repository. The daemon reads it in place, exactly as the original does; deploy
the release on a machine that has the tree at that path (or point `data-path` at an
equivalent copy in a test config).

The reconstruction's `DataManager` replay table (`GameDaemon/src/Game/data_logs.h`)
was derived from the original's startup log against this exact tree, so the data
diagnostics match when the same tree is present.
