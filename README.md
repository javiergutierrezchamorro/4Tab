# 4Tab — The Compact, Lightning-Fast Task Switcher for Windows 11 (and 10)

**4Tab** is a feather-light **Alt-Tab Task Switcher** (ALT Switcher) for Windows 11 and
Windows 10, written in pure C. It replicates the exact Windows 11 Alt-Tab layout — same
tiles, same header, same spacing, same dark and light themes — and then adds everything the
built-in window switcher is missing.

One tiny native binary. **x86, x64 and ARM64.** No .NET, no runtime, no installer, no clutter.

- **Task switching at keystroke speed**: from Alt+Tab to the full panel in a handful of
  milliseconds — faster than you can release the key.
- **Familiar by design**: a pixel-faithful Windows 11 ALT-Tab layout, so there is nothing new
  to learn.
- **Powerful underneath**: type-to-search, per-monitor panels, window actions, Microsoft Store
  app icons, elevated-window support, a built-in updater and full keyboard control.


<img width="1823" height="599" alt="image" src="https://github.com/user-attachments/assets/2eaa0e2a-3dd6-455f-8a5c-243b8eaf3b89" />


## Download

**[⬇ Download 4Tab.zip](https://raw.githubusercontent.com/javiergutierrezchamorro/4Tab/refs/heads/main/4Tab.zip)**
— the latest packaged build for every architecture, plus `4Tab.ini` and the language
catalogues. Unzip anywhere and run the EXE that matches your Windows:

| Your Windows | Run |
|--------------|-----|
| 64-bit Intel / AMD | `4Tab64.exe` |
| ARM64 (Windows on ARM, e.g. Snapdragon) | `4TabA64.exe` |
| 32-bit | `4Tab32.exe` |

Prefer a single architecture? CI builds `4Tab-x86.zip`, `4Tab-x64.zip` and `4Tab-ARM64.zip` from
every push to `main`; they are on the
[continuous release](https://github.com/javiergutierrezchamorro/4Tab/releases/tag/continuous).
No installer, no runtime: 4Tab then keeps itself up to date (see *Built-in updater* below).

## Why 4Tab?

Most window switchers force a choice: good-looking *or* fast. 4Tab refuses the trade-off.

- **Instant by design.** The panel is fully rendered *before* it appears: a message-free
  snapshot collects the window list without ever talking to a foreign window, so a hung or
  busy application can never delay your Alt+Tab. Titles, icons and exe names come from a
  persistent cache and are refreshed by a background collector that repaints only the tiles
  that changed.
- **Cycling that keeps up with you.** Every Alt+Tab repaints exactly two tiles into a
  double-buffered surface and blits them straight to the screen — no repaint round trips, no
  flicker, no perceptible delay even with dozens of windows open.
- **Compact where it counts.** A single small executable in pure C. The whole program is two
  short C files you can read in an afternoon — and they replace a system component that ships
  with a desktop operating system.
- **Windows 11 look, everywhere.** Live DWM thumbnails with the Windows 11 hairline frame,
  real Microsoft Store app icons, accent-coloured selection ring, close button on hover,
  acrylic or see-through backdrop, dark and light themes that follow Windows.

## Features

- **Exact Windows 11 Alt-Tab layout** — tiles, header, gaps and margins measured on Windows 11
  and scaled to every monitor's DPI.
- **Microsoft Store apps show their real icons** — 4Tab resolves the AppUserModelID of every
  UWP window through the shell's AppsFolder, instead of the generic ApplicationFrameHost icon
  other switchers settle for.
- **Live DWM thumbnails** for every window, registered once and reused between shows; if DWM
  cannot deliver one, the app icon is drawn centred, exactly like Windows does.
- **Type to search**: start typing to filter by title or program name; Enter switches, Esc
  cancels, Backspace edits.
- **Tile tooltips**: hover a tile to see the owning process — exe name and PID, current memory
  usage, total CPU time and since when it has been running.
- **Find My Mouse (optional, off by default)**: double-press left Ctrl and every monitor dims
  except a spotlight circle around the cursor, which zooms in and follows the mouse until you
  press any key or click — the same behaviour as the PowerToys utility, from one layered
  window that always covers the whole desktop: following the mouse only rewrites the alpha of
  the circle's band and rewrites just that band, the texture is reused for
  instant re-shows and freed after a minute unused, and holding Ctrl, stuttering keys or
  Ctrl+C, Ctrl+C can never fire it.
- **Multi-monitor**: show the panel on every monitor at once, or only on the active one — and
  optionally list only the windows that live on that monitor.
- **Number keys 1-9** jump straight to a tile; the mouse wheel cycles; hover selects.
- **Win+Tab can open 4Tab too** (optional, on by default): the same panel stays up until you press
  Enter, Esc or click away, with neither Task View nor the Start menu getting in the way.
- **Window actions without leaving the keyboard**: close (Delete), minimize (F5), maximize
  (F6), end task (F9). Middle-click closes, right-click opens a context menu.
- **Built-in updater**: 4Tab checks the GitHub continuous release in the background (at most
  one small fetch per week), downloads a newer build together with the language catalogues,
  stages them safely beside the running files and applies everything at the next start — which
  relaunches the new build on the spot, so you never run the old image twice. The version comes
  straight from the downloaded EXE's VERSIONINFO header, so a stale package can never roll a
  build back.
- **Elevated (administrator) windows are listed too**, with graceful fallbacks under UIPI.
- **Tray icon** with Open (bold, shows the same panel as Alt+Tab), Settings, About, Check for
  updates, Pause, Start with Windows, Exit.
- **Translations** (English, Spanish, French, German, Italian, Portuguese, Dutch, Russian,
  Japanese, Korean and Chinese) via simple INI catalogues next to the exe; the UI language of
  Windows picks the right one automatically.
- **`4Tab.ini` persistence** for every setting.

<img width="1462" height="489" alt="image" src="https://github.com/user-attachments/assets/8a441b49-f43e-4b33-92a4-747323e5be21" />



## Keys

| Key | Action |
|-----|--------|
| Alt+Tab | Open the switcher / next window |
| Alt+Shift+Tab | Open the switcher / previous window |
| Win+Tab | Open the switcher as a panel that stays up (when enabled in Settings) |
| Ctrl+Alt+Tab | Open the sticky switcher panel: it stays up without Alt held, like Windows' own |
| ← → ↑ ↓ / Tab | Navigate tiles |
| Letters / digits / Space | Filter by title or exe name |
| Backspace | Edit the filter |
| Enter | Switch to the selected window |
| release Alt | Switch to the selected task (Alt+Tab panel only — always, even mid-search; the sticky panels stay up) |
| 1-9 | Jump to a tile |
| Esc | Cancel |
| Double left Ctrl | Find My Mouse spotlight (when enabled in Settings) |
| Delete | Close the selected window |
| F5 / F6 / F9 | Minimize / maximize / end task |
| Mouse | Hover selects; click switches; ✕ closes; middle-click closes; right-click menu |

<img width="1470" height="314" alt="image" src="https://github.com/user-attachments/assets/6cc37aa3-e18c-4d49-8888-28f492c4e051" />


## How it stays fast

4Tab splits the work across exactly three threads — no thread pools, no busy-waiting:

1. **UI thread** — renders the panel, owns every window, never blocks on other apps. The
   show-path snapshot is strictly message-free: visibility, styles, cloaked state, owner groups
   and z-order are read with plain kernel calls.
2. **Collector thread** (below normal priority) — fetches titles and real icons (including the
   Store apps' shell icons) in short budgeted passes, front windows first, and repaints the
   affected tiles when data arrives. It sleeps while the panel is closed — no idle polling —
   and every show refreshes the titles. Hung or elevated (UIPI) applications can slow it
   down; they can never slow *you* down.
3. **Hook thread** (highest priority) — owns the low-level keyboard hook, answers within the
   system timeout, and runs a 500 ms watchdog that reconciles the hook with the physical Alt
   state: if an Alt-up is swallowed by another hook or hidden by UIPI, or if Windows silently
   removes the hook, 4Tab commits or reinstalls on its own. Releasing Alt *always* commits.

Committing a switch hides the panel first — instant visual feedback — and then repairs the
system Alt state with a synthetic Alt-up, so the keyboard of the app you land on is never left
thinking Alt is held.

A fourth worker wakes up at most once a week: the **updater** fetches the continuous release,
compares the embedded VERSIONINFO against the running build and stages a newer one. It uses
WinHTTP delay-loaded, so a start that never checks does not even map the network stack.

## Elevated (administrator) windows

Windows blocks a normal process from reading an elevated window's title and icon (UIPI), and it
hides keystrokes from a normal process's hook while an elevated window is in the foreground.

- **Without elevation**: 4Tab still lists elevated windows, showing the exe name as a fallback
  title; switching to them works.
- **Running 4Tab elevated** ("Run as administrator" on `4Tab.exe`): full titles and icons
  appear, and Alt+Tab is also intercepted while an elevated window is in the foreground. An
  elevated 4Tab stays elevated for its whole lifetime.

## Build

Open `4Tab.sln` in Visual Studio 2022/2026 (toolset v143 / v145) and build
Release | Win32, x64 and ARM64. Optimizations (`/O2`, `/GL`, `/LTCG`) are enabled per platform;
on x64 and ARM64 the hot tables are cache-line aligned, and on x86 the same code path stays on
the SSE2 baseline. A 32-bit build, a 64-bit build and a native ARM64 build come out of the same
source files — no per-arch source forks, no assembler.

```
msbuild 4Tab.vcxproj /p:Configuration=Release /p:Platform=x64
```

`_DoIt.bat` packages the three executables (optionally UPX-compressed) together with the INI
catalogues into `4Tab.zip` — the file the **Download** link above points at, so commit it after
every release build. The GitHub workflow builds the same three ZIPs and publishes them
on every push to `main` as the **continuous** release — which is exactly what the built-in
updater downloads.

## Settings (tray → Settings, or edit `4Tab.ini`)

- Show the switcher on every monitor / on the active monitor only
- Active monitor = mouse / foreground window
- Each monitor shows only its own windows
- Background: see-through / blurred (acrylic) / solid
- Select a tile when the pointer moves over it (on by default)
- Replace Win+Tab: show 4Tab instead of Task View (on by default)
- Colours: follow Windows / dark / light
- Check for updates (background, weekly throttle)
- Find My Mouse: double left-Ctrl spotlight around the cursor (off by default)
- Language: Auto / English / any catalogue beside the exe
- Start with Windows
- Pause 4Tab (gives Alt+Tab back to Windows)

## License

MIT — see [LICENSE](LICENSE).
