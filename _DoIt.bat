@ECHO OFF
REM 4Tab Build 4.05 - local packager (mirrors .github/workflows/build.yml)
REM No miniz. No packer. 7z ZIP at max Deflate (KZIP fallback).
SET U=D:\FICHEROS\UTIL
DEL /Q 4Tab32.exe 4Tab64.exe 4TabA64.exe 2>NUL
IF EXIST Release\4Tab.exe     COPY /Y Release\4Tab.exe     4Tab32.exe >NUL
IF EXIST x64\Release\4Tab.exe COPY /Y x64\Release\4Tab.exe 4Tab64.exe >NUL
IF EXIST ARM64\Release\4Tab.exe COPY /Y ARM64\Release\4Tab.exe 4TabA64.exe >NUL
IF EXIST 4Tab.zip DEL 4Tab.zip
WHERE 7Z >NUL 2>NUL
IF NOT ERRORLEVEL 1 (
  7Z a -tzip -mx=9 -mfb=258 -mm=Deflate 4Tab.zip 4Tab32.exe 4Tab64.exe 4TabA64.exe 4Tab.ini 4Tab-*.ini README.md LICENSE >NUL
) ELSE (
  %U%\KZIP 4Tab.zip 4Tab32.exe 4Tab64.exe 4TabA64.exe 4Tab.ini 4Tab-*.ini README.md LICENSE
)
DIR 4Tab*.exe 4Tab.zip 2>NUL
