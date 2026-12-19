@ECHO OFF
REM 4Tab Build 1.44 - local packager (mirrors .github/workflows/build.yml)
REM No miniz. UPX --ultra-brute --no-lzma --overlay=strip + 7z ZIP at max Deflate.
SET U=D:\FICHEROS\UTIL
DEL /Q 4Tab32.exe 4Tab64.exe 4TabA64.exe 2>NUL
IF EXIST Release\4Tab.exe     COPY /Y Release\4Tab.exe     4Tab32.exe >NUL
IF EXIST x64\Release\4Tab.exe COPY /Y x64\Release\4Tab.exe 4Tab64.exe >NUL
IF EXIST ARM64\Release\4Tab.exe COPY /Y ARM64\Release\4Tab.exe 4TabA64.exe >NUL
FOR %%F IN (4Tab32 4Tab64 4TabA64) DO (
  IF EXIST %%F.exe (
    IF EXIST %U%\UPX.EXE %U%\UPX --ultra-brute --no-lzma --overlay=strip %%F.exe
  )
)
IF EXIST 4Tab.zip DEL 4Tab.zip
WHERE 7Z >NUL 2>NUL
IF NOT ERRORLEVEL 1 (
  7Z a -tzip -mx=9 -mfb=258 -mm=Deflate 4Tab.zip 4Tab32.exe 4Tab64.exe 4TabA64.exe 4Tab.ini 4Tab-*.ini README.md LICENSE >NUL
) ELSE (
  ECHO Build Release^|Win32, Release^|x64 and Release^|ARM64 first, then re-run.
  ECHO 7-Zip not found on PATH — place the three exes and run 7z manually.
)
DIR 4Tab*.exe 4Tab.zip 2>NUL
