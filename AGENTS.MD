# AGENTS.md

## Project overview

4Tab is a Microsoft Windows ALT-TAB Task Switcher replacement for Windows 10 and later with the same appearance as the one in Windows 11 (26H2).
It adds multimonitor features, FindMyMouse (à la Microsoft PowerToys), fullscreen-game handling (exclusive-mode detection, labelled fallback tiles, opt-in memory-only preview frames, cursor-clip release, display-change debounce), a live reconciling session (selection follows window identity, not index) and other small features.
It runs on Windows 8.1 or later and ships as three native binaries (x86, x64, ARM64) built from one source tree — no per-arch forks, no assembler.

## Repository layout

- `4Tab.cpp` / `4Tab.h` — the whole application: UI, collector and hooks in one big
  translation unit (plus `4TabUpdate.cpp` below and the `4TabD2D.cpp` chrome module). The
  file header logs every build's changes; each function carries a "why" comment above it.
- `4TabUpdate.cpp` / `4TabUpdate.h` — the built-in updater: background check of the GitHub **continuous** release, safe staging, swap + relaunch at next start.
- `4TabD2D.cpp` / `4TabD2D.h` — the optional Direct2D chrome module (plus the Find My Mouse
  DirectComposition renderer the same module owns when the D2D option is on); the header also owns
  the shared Win11 geometry constants both paint paths include.
- `4Tab.vcxproj` / `4Tab.sln` / `4Tab.vcxproj.filters` — Visual Studio 2026 (toolset v145) or Visual Studio 2022 (v143); Release/Debug × Win32/x64/ARM64; the sources are C-style Win32 code built as **C++23** (`<CompileAs>CompileAsCpp</CompileAs>`, `<LanguageStandard>stdcpp23</LanguageStandard>` on every configuration), `/O2 /GL /LTCG`, SSE2 baseline on x86 (no `/arch:AVX`); `hid.lib` (XP-era, gamepad reports) linked in all six configurations. The stale pure-C tree (`4Tab.c`, `4TabUpdate.c`) is gone — CI fails if a `.c` twin reappears.
- `winget/` — the winget manifest trio for a release tag (`make-manifest.ps1` fills the installer SHA256 from `4Tab.zip`).
- `msix/` — MSIX-ready package: `AppxManifest.xml` with `runFullTrust`, generated logo assets and `Make-Msix.ps1` (makeappx + signtool; Store submission needs a signed package).
- `4Tab.rc`, `resource.h`, `4Tab.manifest`, `4Tab.ico` — resources, version block (`FILEVERSION`/`PRODUCTVERSION`), manifest.
- `4Tab.ini` — default settings (UTF-16LE with BOM, LF). `4Tab-XX.ini` — UI catalogues for `Tr(L"...")` keys: de, es, fr, it, pt, nl, ru, ja, ko, zh. **Every new translatable string must be added to all ten catalogues.**
- `_DoIt.bat` — release packaging: zips the three EXEs (+ optional KZIP), `4Tab.ini`, the catalogues, README and LICENSE into `4Tab.zip`. Commit `4Tab.zip` after every release build. No packer: the EXEs ship as the compiler produced them.
- `README.md` — the GitHub front page: English, marketing/commercial tone.
- Changelogs (`CAMBIOS*.txt`) are written in Spanish; README.md and AGENTS.MD in English.

## Code style

Code stays C-style Win32 C — no STL, no frameworks — built as **C++23** (`CompileAsCpp`, `LanguageStandard=stdcpp23`) so the COM call sites can use the native C++ member syntax. Focus is placed on error-free, simple, fast and compact, avoiding external dependencies when possible.
Source is built with the latest Visual C++ 2026 compiler for x86, x64 and ARM platforms. (History: the tree was pure C compiled with `/std:c17`; the C++23 flip arrived with the Direct2D build and CI now rejects any leftover `.c` file.)

- All functions and globals are `static`; `g_` prefix for globals; 4-space indent; the prototype block sits at the top of `4Tab.cpp` (column 0) — declare every function before first use.
- Windows 8.1 is the official floor: guard any newer API behind the `PFN_*` typedef + `LoadLibrary`/`GetProcAddress` pattern already used throughout, with graceful fallbacks (UIPI, missing DWM features, missing shell interfaces). Keep the load-time import set free of anything newer than Vista (shcore's GetDpiForMonitor is run-time bound with a GetDeviceCaps fallback; `PSAPI_VERSION=1` routes psapi through psapi.dll) — the same binaries then also start on Windows 8, 7 SP1 and Vista SP2 and degrade gracefully.
- Version bumps touch exactly: `APP_VERSION` (`4Tab.h`), `FILEVERSION`/`PRODUCTVERSION` (`4Tab.rc`), the build log in the `4Tab.cpp` header comment, and `_DoIt.bat` if packaging changes.
- Review every new call site for swapped same-arity pointer arguments (C4133 — e.g. `int*` vs `WinIdent*` arrays). The prototype block at the top of 4Tab.cpp is the guard; the code compiles warning-clean at the project's settings — keep it that way.

## Architecture invariants (do not break)

- Three threads only: **UI** (renders, owns all windows; the show snapshot is strictly message-free), **collector** (below-normal priority, budgeted passes, sleeps while the panel is closed, owns icon/fullscreen-frame work off the hot path), **hook** (highest priority, answers within the system timeout, 500 ms Alt-state watchdog).
- The show and reconcile paths never send a message to a foreign window (`FastCollect` uses plain kernel calls only): a hung or elevated (UIPI) window can never delay the panel.
- **Selection follows identity, not index.** Windows are identified by `WinIdent {HWND, PID}` (`4Tab.h`) — HWNDs are reused by Windows, so the pair is the identity. `ReconcileSession()` is a pure function (old list + candidates → order + selection); survivors keep their order, additions go to the end, the selection follows identity to its new position, else the nearest previous neighbour.
- Gestures bind to the identity captured at press time (`WM_LBUTTONDOWN`), never to the tile index at release time — list changes between press and release must not retarget the action.
- Fullscreen classification compares each monitor's **live** display mode against its registry (desktop) baseline: a foreign mode = exclusive fullscreen; borderless never changes the mode. Exclusive tiles park the dead DWM thumbnail and show the labelled "Fullscreen app" fallback (or the opt-in captured frame); a sampled all-black frame is rejected.
- The fullscreen frame cache is **opt-in** (`FullscreenFrames`, off by default; the Preferences checkbox is labelled "Frame cache"), **memory-only**, keyed by HWND+PID, requested only while the panel is visible (the grab itself lands on the collector's next wake), and wiped on hide, window death, lock, user change, suspend or session background change. **Never write it to disk.**
- The hook's throttled Alt-down warm-up (≤1 Hz) is also the pre-show: it wakes the collector AND queues the message-free structural snapshot (`WM_APP_ASYNC` 2), so windows opened since the last show enter the cache while Alt is still travelling to Tab.
- The Alt-down warm-up also **pre-paints the chrome off-screen** (`PrePaintIdle`, same message-free rules, same ≤1 Hz throttle): it runs the show's own `PaintChromeFull` into the hidden backbuffers and stamps the frame with a fingerprint of every paint input (`PaintStamp`/`PaintHash`). A show whose fingerprint still matches and whose tiles carry no dirty flags skips its paint (`PaintHit`, 10 s TTL since Build 3.08 — safe only because the fingerprint is complete). If the collector's burst lands afterwards, a coalesced `WM_APP_PREPAINT` refreshes the stamped frame once. A one-shot `TM_PREPAINT` returns the surfaces to the post-hide state when Tab never comes. The pre-paint must stay strictly message-free, must never move/show/present a window, and every input a paint depends on must be folded into `PaintHash` — a new paint-relevant input that is not folded (or an invalidation that is not wired) means a stale first frame. Since Build 3.08 the fingerprint covers `g_iActiveMon`, `g_cMon` and `g_cWin` (the per-monitor filter and the cache behind `g_tile` are paint inputs), and the pre-paint and the show resolve the active monitor through ONE shared helper (`ActiveMonitorIndex`) — never two hand-copied loops.
- The per-monitor tile filter can never widen (Build 3.08): `FilterList` clamps a stale `g_iActiveMon` to monitor 0. An out-of-range index used to drop the restriction entirely and list every monitor's windows — "all windows on the first open". A wrong monitor choice must degrade to the conservative side (one monitor's set), never to "all".
- The panel D2D DC target tries `HARDWARE`, then `DEFAULT`, then `SOFTWARE`; a failed hardware/default `EndDraw` retries once in software and pins that fallback for the session. Factories stay loaded. The hook runs on the UI thread: never make an Alt-down rebuild a D3D device (Windows skips a slow hook and shows its own Alt+Tab). D3D/DComp setup is warmed on the idle UI path, not inside the low-level hook.
- `Tr()` callers may pass reused buffers: never cache by pointer.
- `Tr()` callers may pass reused buffers: never cache by pointer.
- Find My Mouse raises the 1 ms system timer resolution only while its entry zoom runs (`g_fmmHiRes`); the follow rides the observe-only `WH_MOUSE_LL` hook's move ticks plus a 30 ms safety tick. The spotlight window is input-transparent (`WS_EX_TRANSPARENT`, never `SetCapture`, its hook never eats an event) so the taskbar and everything under the dim keep every click, hover and tooltip — the dismissing click still reaches what was clicked. With the D2D option on the spotlight is a DirectComposition visual per monitor drawn by D2D (no CPU texture, surface dropped at hide, d3d11/dcomp bound at run time, one-shot fallback to the layered windows); on GDI, dim textures heavier than 24 MB are never prebuilt at start-up and are freed the moment the spotlight hides.
- ONE `WH_MOUSE_LL` observer serves every mouse feature: FMM tracking, the dismiss-on-click and the live wheel resize while the spotlight is up, and the shake detector when it is armed. The shake detector (PowerToys' other activation, `FindShake`) is armed by `TM_SHAKEARM` only after 3 s of total input silence (`GetLastInputInfo`) and disarms again once movement reads normal — the idle program never pays a mouse-hook hop. It observes only and never swallows.
- The wheel over the dim resizes the spotlight live; the chosen radius persists in `FmmRadius` (96-dpi px, 0 = PowerToys' default) written once at hide.
- Virtual desktops ride the documented `IVirtualDesktopManager` on the collector thread ONLY — the calls are shell RPCs, so the show path stays strictly message-free. Classification runs once per window per generation; a failed or absent query means "unknown" and the filter never hides unknown windows. `VirtualDesktops=1` lists every desktop in MRU order with a "Desktop %d" strip under foreign tiles (first-seen ordinal numbering; the shell exposes no user numbering).
- Gamepad input is RawInput (`RIDEV_INPUTSINK` on the message window, joypad + gamepad usages) parsed with `HidP_*` from hid.dll; everything runs on the UI thread, buttons act on rising edges, D-pad/stick repeat through `TM_GAMEPAD`. Opening from the pad uses the sticky session (how = 2) so the click-away rule cannot dismiss it while a game keeps the foreground. The button list is `USAGE` (USHORT) and axis reads go through `HidP_GetUsageValue` — the only HidP value-getter the SDK ships.
- `ReplaceWinTab=1` (default) turns Win+Tab into 4Tab: the keyboard hook swallows the chord (Task View never opens), the Win release is masked through the ledger (`LED_WINMASK` + one 0xE8 tap), and the panel opens as `SESSION_WIN_TAB_STICKY` (how = 3). When the system switcher is already foreground the Tab passes through untouched — the two views never stack. The setting is a plain INI bit, no registry keys are written.
- All big 32-bpp top-down DIB sections — overlay backbuffers, the FMM dim texture, the fullscreen frame — come from one shared, byte-bounded pool (`DibAcquire`/`DibRelease`); equal-size reacquires after DPI/topology changes are pointer swaps, and over-budget releases delete immediately.
- Find My Mouse under an elevated foreground: UIPI blinds the low-level hooks, so a `RIDEV_INPUTSINK` Raw Input sink on the message window is the fallback (keyboard while the feature is on, mouse only while the spotlight is up). Hooks stay primary; raw events they already delivered are dropped via the hook-key ring (`FmmHookKey`/`FmmRawKey`). The wheel stays hook-only.
- Settings, About and the info TaskDialog are one-at-a-time (`s_hTrayDlg`, `s_hInfo`): a repeated request raises the open dialog.
- The window cache (`g_win`) and the collector's fetch scratch are heap buffers grown on demand to the real window count (never beyond MAX_WINDOWS, never shrunk mid-session); `_aligned_malloc(…, 64)` keeps the snapshot's cache-line walk aligned on x64/ARM64. Growth happens only inside `g_csWin` (FastCollect) or before the collector starts.
- A QPC micro-chronometer rings show / relayout / collector-pass / snapshot phases (`PerfRing`); the About dialog prints them on a double click. Each ring lives on the thread that measures it.
- `PanelAnchor=1` pins the panel to the edge opposite the taskbar; the edge comes from the AppBar windows of the panel's monitor (class + rect, message-free) with `ABM_GETTASKBARPOS` as the primary fallback, cached per monitor enumeration.
- Alt-state repair: a synthetic Alt-up is sent only when our hook actually swallowed one; releasing Alt always commits. Since Build 3.06 the repair is injected the moment the hook swallows the up (inside LLKeyboardProc and AltWatchdog), not at SessionEnd: a system-Alt-down left stale for even one pump turn turns the user's next Shift/Ctrl tap into the language-change combo (LAlt+Shift / Ctrl+Shift). The FG-granting Alt tap in SwitchToWindow is likewise vetoed while Shift or Ctrl is physically held (Build 3.06).
- While the panel is open, display/DPI/topology changes are debounced and the session is re-laid out **in place** — selection, search and sticky sessions survive.
- GPU drawing: DWM composites and scales the thumbnails on the GPU, and the optional Direct2D module (Build 3.00) paints the panel chrome and — since Build 3.03 — the Find My Mouse spotlight into DirectComposition surfaces; all D2D/D3D/DComp libraries are bound at run time so the load-time import set stays Vista-clean. The GDI path remains the default and the safety net: every renderer falls back to it.
- The spotlight's D2D carve is a WRITE, not a composite: the one-pass gradient fill must run under `D2D1_PRIMITIVE_BLEND_COPY` (+ `D2D1_ANTIALIAS_MODE_ALIASED`, free on the integer-aligned fill rect). D2D's default SourceOver composites (`out = src + dst·(1−srcA)`), so a transparent hole can never erase the previous frame — Build 3.07's moving-ball trails and wrong-shade backdrop were exactly that. GDI assigns pixels (`FmmFillDim`/`FmmCarve`); the D2D carve must too. The radial profile DIM·(6x+x²)/7 over d = r·(1+x/3) is r-independent: the 65-stop GAMMA_1_0 stop collection is built once and only `SetRadiusX/Y` rides the zoom — never rebuild brush resources per tick.
- `IDCompositionSurface::BeginDraw` protocol (hard-won, do not regress): the returned context is already inside its draw session (only the surface's EndDraw closes it), draw exactly a requested-size rect at the returned offset (it may differ from the requested top-left), a freshly created surface's FIRST BeginDraw covers the whole surface, every pixel of the update rect must be written, and Commit is the caller's single atomic publish — no Commit inside the render (it flushes the other monitors' pending updates out of order and shows a transparent surface for a frame).

## Verification before delivery

No MSVC is available on every machine; CI builds the three platforms on every push and publishes them as the continuous release. Local checks must be green before delivering:

- Structural checks over the three C++ files: declaration order, no K&R-style definitions, call-site parameter sanity.
- Format-string lint over every `wsprintfW`-family call.
- Dead-symbol sweep (every new function has a caller; no write-only globals).
- Translatable-string coverage: all ten catalogues carry every `Tr()` key.
- INI structure: BOM, LF, single `[UI]`, identical key sets, default `4Tab.ini` in sync with the defaults in code.
- The reconciler mirror test (pure-logic reimplementation of `ReconcileSession`): all cases pass.
- Virtual-desktop discipline: no `IVirtualDesktopManager` call site outside FetchOne/CollectorThread; the show path's message-free invariant is re-checked by grep.

## Boundaries

Never commit .env or secrets.
Never persist captured screen content to disk.
Source of truth: the code and its comments; when README.md and the code disagree, fix the README.
- **Packaged (MSIX/Store) runs**: `GetCurrentPackageFullName` (run-time bound) flips `g_bPackaged`; the INI then lives in `%LOCALAPPDATA%\4Tab`, and the self-updater and the Run-key autostart are disabled (the Store updates the package, the manifest's `startupTask` handles sign-in launch). Ship the plain (uncompressed) EXE in the MSIX.
- **Shake detector**: streaming per-axis stroke counter (`ShakeAxisFeed`), never a ring of raw mouse points (the hook sees up to 1000 moves/s). Its poll timer runs only while Find My Mouse + shake are enabled and 4Tab is not paused (`ShakeTimerSync`).
- **DIB pool** (`DibAcquire/DibRelease/DibDiscard/DibPoolAge`): both the UI and the collector thread use it, so it is behind an SRW lock. Free surfaces are capped (`DIB_POOL_KEEP`) and aged out by the watchdog (`DIB_IDLE_MS`). Anything holding screen content (frame cache) or a huge texture (Find My Mouse dim) must be `DibDiscard`ed, never `DibRelease`d.
- **Shake poll** (`ShakeArmTick`) only ever arms the detector (and only when idle); it must not disarm because input is flowing — that is the hook's `SHAKE_RESUME_MS`. Disarming on activity cancels shakes in progress.
