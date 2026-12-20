# AGENTS.md

## Project overview

4Tab is a Microsoft Windows ALT-TAB Task Switcher replacement for Windows 10 and later with the same appearance as the one in Windows 11 (26H2).
It adds multimonitor features, FindMyMouse (à la Microsoft PowerToys), fullscreen-game handling (exclusive-mode detection, labelled fallback tiles, opt-in memory-only preview frames, cursor-clip release, display-change debounce), a live reconciling session (selection follows window identity, not index) and other small features.
It runs on Windows 8.1 or later and ships as three native binaries (x86, x64, ARM64) built from one source tree — no per-arch forks, no assembler.

## Repository layout

- `4Tab.c` / `4Tab.h` — the whole application, one translation unit. The file header logs every build's changes; each function carries a "why" comment above it.
- `4TabUpdate.c` / `4TabUpdate.h` — the built-in updater: background check of the GitHub **continuous** release, safe staging, swap + relaunch at next start.
- `4Tab.vcxproj` / `4Tab.sln` / `4Tab.vcxproj.filters` — Visual Studio 2026 (toolset v145) or Visual Studio 2022 (v143; `/std:c17` needs 2019 16.8+); Release/Debug × Win32/x64/ARM64; `/std:c17` via `<LanguageStandard_C>`, `/O2 /GL /LTCG`, SSE2 baseline on x86 (no `/arch:AVX`).
- `4Tab.rc`, `resource.h`, `4Tab.manifest`, `4Tab.ico` — resources, version block (`FILEVERSION`/`PRODUCTVERSION`), manifest.
- `4Tab.ini` — default settings (UTF-16LE with BOM, LF). `4Tab-XX.ini` — UI catalogues for `Tr(L"...")` keys: de, es, fr, it, pt, nl, ru, ja, ko, zh. **Every new translatable string must be added to all ten catalogues.**
- `_DoIt.bat` — release packaging: zips the three EXEs (+ optional UPX/KZIP), `4Tab.ini`, the catalogues, README and LICENSE into `4Tab.zip`. Commit `4Tab.zip` after every release build.
- `README.md` — the GitHub front page: English, marketing/commercial tone.
- Changelogs (`CAMBIOS*.txt`) are written in Spanish; README.md and AGENTS.MD in English.

## Code style

Code should be C code. Focus is placed on error-free, simple, fast and compact, avoiding external dependencies when possible.
Source is built with the latest Visual C++ 2026 compiler for x86, x64 and ARM platforms, in C17 mode (`/std:c17`, set as `<LanguageStandard_C>stdc17</LanguageStandard_C>`). The v145 toolset of VS 2026 dropped `/std:c23`: its CL task rejects the `stdc23` enum (MSB6011) and cl.exe answers D9002 to the switch; C23 survives there only behind `/std:clatest`, deliberately avoided so release builds stay deterministic on v143 and v145. The code uses no C23-only construct (audited).

- All functions and globals are `static`; `g_` prefix for globals; 4-space indent; the prototype block sits at the top of `4Tab.c` (column 0) — declare every function before first use.
- Windows 8.1 is the official floor: guard any newer API behind the `PFN_*` typedef + `LoadLibrary`/`GetProcAddress` pattern already used throughout, with graceful fallbacks (UIPI, missing DWM features, missing shell interfaces). Keep the load-time import set free of anything newer than Vista (shcore's GetDpiForMonitor is run-time bound with a GetDeviceCaps fallback; `PSAPI_VERSION=1` routes psapi through psapi.dll) — the same binaries then also start on Windows 8, 7 SP1 and Vista SP2 and degrade gracefully.
- Version bumps touch exactly: `APP_VERSION` (`4Tab.h`), `FILEVERSION`/`PRODUCTVERSION` (`4Tab.rc`), the build log in the `4Tab.c` header comment, and `_DoIt.bat` if packaging changes.
- Review every new call site for the two bug classes that MSVC alone surfaces: use-before-declaration (C4013) and swapped same-arity pointer arguments (C4133 — e.g. `int*` vs `WinIdent*` arrays). The prototype block at the top of 4Tab.c is the guard; the code compiles warning-clean at the project's settings — keep it that way.

## Architecture invariants (do not break)

- Three threads only: **UI** (renders, owns all windows; the show snapshot is strictly message-free), **collector** (below-normal priority, budgeted passes, sleeps while the panel is closed, owns icon/fullscreen-frame work off the hot path), **hook** (highest priority, answers within the system timeout, 500 ms Alt-state watchdog).
- The show and reconcile paths never send a message to a foreign window (`FastCollect` uses plain kernel calls only): a hung or elevated (UIPI) window can never delay the panel.
- **Selection follows identity, not index.** Windows are identified by `WinIdent {HWND, PID}` (`4Tab.h`) — HWNDs are reused by Windows, so the pair is the identity. `ReconcileSession()` is a pure function (old list + candidates → order + selection); survivors keep their order, additions go to the end, the selection follows identity to its new position, else the nearest previous neighbour.
- Gestures bind to the identity captured at press time (`WM_LBUTTONDOWN`), never to the tile index at release time — list changes between press and release must not retarget the action.
- Fullscreen classification compares each monitor's **live** display mode against its registry (desktop) baseline: a foreign mode = exclusive fullscreen; borderless never changes the mode. Exclusive tiles park the dead DWM thumbnail and show the labelled "Fullscreen app" fallback (or the opt-in captured frame); a sampled all-black frame is rejected.
- The fullscreen frame cache is **opt-in** (`FullscreenFrames`, off by default; the Preferences checkbox is labelled "Frame cache"), **memory-only**, keyed by HWND+PID, captured only while the panel is visible, and wiped on hide, window death, lock, user change, suspend or session background change. **Never write it to disk.**
- The hook's throttled Alt-down warm-up (≤1 Hz) is also the pre-show: it wakes the collector AND queues the message-free structural snapshot (`WM_APP_ASYNC` 2), so windows opened since the last show enter the cache while Alt is still travelling to Tab.
- Find My Mouse raises the 1 ms system timer resolution only while its entry zoom runs (`g_fmmHiRes`); the follow rides the observe-only `WH_MOUSE_LL` hook's move ticks plus a 30 ms safety tick. The spotlight window is input-transparent (`WS_EX_TRANSPARENT`, never `SetCapture`, its hook never eats an event) so the taskbar and everything under the dim keep every click, hover and tooltip — the dismissing click still reaches what was clicked. Dim textures heavier than 24 MB are never prebuilt at start-up and are freed the moment the spotlight hides.
- Alt-state repair: a synthetic Alt-up is sent only when our hook actually swallowed one; releasing Alt always commits.
- While the panel is open, display/DPI/topology changes are debounced and the session is re-laid out **in place** — selection, search and sticky sessions survive.
- GPU drawing is deliberately GDI + DWM: DWM composites and scales the thumbnails on the GPU, the CPU paints only the chrome. Do not add Direct2D/DirectX dependencies without revisiting the documented decision in the build notes.

## Verification before delivery

No MSVC is available on every machine; CI builds the three platforms on every push and publishes them as the continuous release. Local checks must be green before delivering:

- Structural checks over both C files: declaration order (no C4013), no C23 keyword collisions, no K&R-style definitions, call-site parameter sanity.
- Format-string lint over every `wsprintfW`-family call.
- Dead-symbol sweep (every new function has a caller; no write-only globals).
- Translatable-string coverage: all ten catalogues carry every `Tr()` key.
- INI structure: BOM, LF, single `[UI]`, identical key sets, default `4Tab.ini` in sync with the defaults in code.
- The reconciler mirror test (pure-logic reimplementation of `ReconcileSession`): all cases pass.

## Boundaries

Never commit .env or secrets.
Never persist captured screen content to disk.
Source of truth: the code and its comments; when README.md and the code disagree, fix the README.
