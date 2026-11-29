@echo off
REM Start the reconstructed GameDaemon in text-console mode.
REM The shipped gamed.config.xml contains absolute production paths/ports; deploy this
REM folder as the GameDaemon01 bin directory (or pass --conf=<dir> for a private config).
start "" "%~dp0GameDaemon.exe" --text %*
