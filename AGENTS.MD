# AGENTS.md

## Project overview
4Tab is a Microsoft Windows ALT-TAB Task Switcher replacement for Windows 10 and later with same appearance to the one in Windows 11 26H2.
It adds multimonitor features, FindMyMouse (ala Microsoft PowerToys way) and other small features.

## Code style
Code should be C code. Focus is placed in error free, simple, fast and compact avoiding external dependencies when possible.
Source is built with latest Visual C++ 2026 compiler for x86, x64 and ARM plattforms.

## Boundaries
Never commit .env or secrets.
