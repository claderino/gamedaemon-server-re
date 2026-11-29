@echo off
setlocal
set "MSVC=C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Tools\MSVC\14.44.35207"
if not exist "%MSVC%\bin\Hostx64\x64\cl.exe" for /d %%m in ("C:\Program Files (x86)\Microsoft Visual Studio\2022\*\VC\Tools\MSVC\*") do if not defined MSVC2 set "MSVC2=%%~m"
if defined MSVC2 set "MSVC=%MSVC2%"
set "WININC=C:\Program Files (x86)\Windows Kits\10\Include"
for /f "delims=" %%v in ('dir /b /ad "%WININC%\10.0.*" /o-n') do if not defined SDKVER set "SDKVER=%%v"
"%MSVC%\bin\Hostx64\x64\cl.exe" /nologo /EHsc /std:c++17 /O2 /MT ^
  /I"%MSVC%\include" /I"%WININC%\%SDKVER%\ucrt" /I"%WININC%\%SDKVER%\um" /I"%WININC%\%SDKVER%\shared" ^
  /Fe:"%~dp0oracle_blowfish.exe" "%~dp0oracle_blowfish.cpp" ^
  /link /LIBPATH:"%MSVC%\lib\x64" /LIBPATH:"C:\Program Files (x86)\Windows Kits\10\Lib\%SDKVER%\ucrt\x64" /LIBPATH:"C:\Program Files (x86)\Windows Kits\10\Lib\%SDKVER%\um\x64" kernel32.lib
if errorlevel 1 ( echo BUILD FAILED & exit /b 1 )
"%~dp0oracle_blowfish.exe"

