# 4Tab — The Compact, Lightning-Fast Task Switcher for Windows 11 (and 10)

**4Tab** is a feather-light **Alt-Tab task switcher** for Windows 11 and
Windows 10, written in lean native C++23 (C-style Win32 code, no frameworks). It replicates the exact Windows 11 Alt-Tab layout — same
tiles, same header, same spacing, same dark and light themes — and then adds everything the
built-in window switcher is missing. It does the reverse job too: on **Windows 8, 7 and
Vista** the same binary swaps the fossilized system switcher for this modern one, in looks
and in features.

One tiny native binary. **x86, x64 and ARM64.** No .NET, no runtime, no installer, no clutter.

- **Task switching at keystroke speed**: from Alt+Tab to the full panel in a handful of
  milliseconds — faster than you can release the key.
- **Familiar by design**: a pixel-faithful Windows 11 ALT-Tab layout, so there is nothing new
  to learn.
- **It updates old Windows too**: on Windows 8, 7 or Vista the built-in switcher is still a
  relic — 4Tab replaces it with the Windows 11 panel, an upgrade those systems never got.
- **Powerful underneath**: type-to-search, per-monitor panels, live tiles that keep up while
  the panel is open, fullscreen-game handling, window actions, Microsoft Store app icons,
  elevated-window support, a built-in updater and full keyboard control.


<img width="1823" height="599" alt="image" src="https://github.com/user-attachments/assets/2eaa0e2a-3dd6-455f-8a5c-243b8eaf3b89" />


## Download

Current source release: **4Tab 4.11**.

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

## Requirements

If Windows runs, 4Tab runs — there is nothing to install first:

- **Windows 8.1 or later (official).** Windows 10 or 11 is recommended, where 4Tab mirrors the
  modern Alt-Tab look tile for tile; on 8.1 it degrades gracefully instead of demanding an
  upgrade. The same binaries also run on **Windows 8, Windows 7 SP1 and Windows Vista SP2**
  (experimental; see *The modern Alt+Tab, delivered to old Windows* above): nothing in the
  load-time import set is newer than Vista, every later API is
  bound at run time with a fallback, and DWM live previews keep working wherever Aero/DWM is
  on. What older systems give up: per-monitor DPI (system DPI answers instead), Microsoft
  Store app icons, the Windows 11 acrylic backdrop, and the MDL2 close glyph.
- **Any CPU 4Tab ships for.** An x86 processor with SSE, any x64 processor (SSE2 is part of the
  architecture itself, so every x64 CPU qualifies), or an ARM64 device — the ARM build is
  native, no emulation.
- **Nothing to install.** No .NET or Visual C++ redistributable. The default GDI path has no
  3D-device dependency. The optional Direct2D/DirectComposition backends dynamically use the
  D3D11/DXGI runtimes supplied by Windows; no graphics runtime is bundled, and unsupported
  hardware or drivers fall back to the GDI path.

## Why 4Tab?

Most window switchers force a choice: good-looking *or* fast. 4Tab refuses the trade-off.

- **Instant by design.** The panel is fully rendered *before* it appears: a message-free
  snapshot collects the window list without ever talking to a foreign window, so a hung or
  busy application can never delay your Alt+Tab. Titles, icons and exe names come from a
  persistent cache and are refreshed by a background collector that repaints only the tiles
  that changed.
- **It fixes the Alt+Tab freezes Windows 11 24H2/25H2 still ship.** The stock switcher asks
  every window for data and waits — a wedged app freezes the whole Alt+Tab overlay, a
  regression Microsoft's own forums keep filing. 4Tab's snapshot never sends a message to any
  foreign window, so the same wedged app cannot slow the panel down by a single millisecond.
  New Windows, old bug — solved here.
- **Cycling that keeps up with you.** Every Alt+Tab repaints exactly two tiles into a
  double-buffered surface and blits them straight to the screen — no repaint round trips, no
  flicker, no perceptible delay even with dozens of windows open.
- **Three panel renderer choices, with GDI always available.** Preferences → *Use Direct2D (Experimental)* selects the Direct2D-DC renderer for the panel and the D3D11 + Direct2D/DirectComposition spotlight for Find My Mouse. The DC renderer still paints its shared DIB and presents through the layered window. The opt-in `DirectCompositionPanel=1` entry in `4Tab.ini` enables the GPU-resident panel: a premultiplied-alpha flip-sequential swapchain is attached directly to a DirectComposition visual, so panel pixels no longer pass through a CPU DIB or `BitBlt`. If device creation, composition, drawing or presentation fails, 4Tab tears down that backend, destroys and recreates the incompatible host HWNDs with the layered style required by the fallback (rather than toggling the style in place), rebuilds tooltip/DWM thumbnail targets, and performs a full relayout through the shared painter before returning to Direct2D-DC, then GDI. The tray tooltip and About expose the failure stage and HRESULT. On its first reveal, the cloaked GPU host pair is positioned/sized TOPMOST with SWP_NOACTIVATE before the swapchain is bound and painted, then uncovered only after every monitor is ready. GDI remains the frozen compatibility/reference path. The GPU panel is off by default; neither D2D path uses WARP.
- **Remote Desktop window handling.** 4Tab keeps top-level windows cloaked by their own application (`DWM_CLOAKED_APP`) in the switcher, which matters for apps that leave a window app-cloaked after an RDP reconnect. Windows cloaked by the shell or inherited from an owner remain excluded. The GPU panel uses DXGI flip-model dirty-region presentation, whose metadata can help DWM and terminal-server transports avoid sending unchanged pixels; however, the DirectComposition panel is still experimental and must be benchmarked on the target RDP host/client before claiming a latency advantage.
- **Compact where it counts.** A single small executable in native C++23 — each binary under 150 KB.
  The whole program is three short source files you can read in an afternoon — and they replace a
  system component that ships with a desktop operating system.
- **Windows 11 look, everywhere.** Live DWM thumbnails with the Windows 11 hairline frame,
  real Microsoft Store app icons, accent-coloured selection ring, close button on hover,
  acrylic or see-through backdrop, dark and light themes that follow Windows.

## The modern Alt+Tab, delivered to old Windows

Windows 8, 7 and Vista still run — but their Alt+Tab froze in another decade: a narrow strip
of icons without thumbnails, without search, without a mouse, without high-DPI anything. No
update is coming for them, and replacing the PC is not the answer.

4Tab is that update. The same three binaries that give a Windows 11 PC its switcher run on
those systems and put the current experience in its place: the full Windows 11 panel with
large live thumbnails and hairline frames, the accent selection ring, dark and light themes,
type-to-search, close-button hover highlight, mouse wheel and number-key navigation, window actions and
per-process tooltips — plus things even Windows 11's own switcher lacks, like the live
reconciling panel and Find My Mouse.

Nothing newer than Vista is imported at load time: every later API is bound at run time and
degrades gracefully (per-monitor DPI becomes system DPI, Store app icons and the acrylic
backdrop step aside, DWM live previews keep working wherever Aero/DWM is on). One small
executable, zero dependencies, nothing to install: the old PC gets the newest Alt+Tab
Windows ever shipped — and a Windows 11 machine keeps every pixel of it.

## Features

- **Exact Windows 11 Alt-Tab layout** — tiles, header, gaps and margins measured on Windows 11
  and scaled to every monitor's DPI.
- **Microsoft Store apps show their real icons** — 4Tab resolves the AppUserModelID of every
  UWP window through the shell's AppsFolder, instead of the generic ApplicationFrameHost icon
  other switchers settle for.
- **Live DWM thumbnails** for every window, registered once and reused between shows — DWM's
  compositor scales and samples them on the GPU, so 4Tab never copies tile contents through the
  CPU; if DWM cannot deliver one, the app icon is drawn centred, exactly like Windows does.
- **Type to search**: start typing to filter by title or program name; Enter switches, Esc
  cancels, Backspace edits.
- **A panel that is alive**: windows that close while the panel is open vanish from it in a
  few hundred milliseconds, new windows join at the end without stealing your selection, and
  your selection follows the window — not the position (see *The panel stays alive* below).
- **Tile tooltips**: hover a tile to see the owning process — exe name and PID, current memory
  usage, total CPU time and since when it has been running.
- **Find My Mouse (optional, off by default)**: double-press either Ctrl — or just shake the mouse
  after a few idle seconds, PowerToys' other activation — and every monitor dims except a
  spotlight circle around the cursor, which zooms in and follows the mouse until you press any
  key or click. The wheel resizes the circle live while it is up, and the size is remembered.
  The shake detector is only armed while the input has been silent for a few seconds, so the
  idle program never pays a resident mouse hook. From one layered window that always covers
  the whole desktop: following the mouse rewrites only the alpha of the circle's band, the 1 ms
  timer boost is scoped to the 500 ms entry zoom (afterwards the mouse itself drives the circle
  at native event rate), the texture is reused for instant re-shows and freed when heavy or
  after a minute unused, and holding Ctrl, stuttering keys or Ctrl+C, Ctrl+C can never fire it.
- **Multi-monitor**: show the panel on every monitor at once, or only on the active one — and
  optionally list only the windows that live on that monitor.
- **Virtual desktops, Windows 11 style**: by default 4Tab lists the current desktop's windows,
  exactly like Windows 11's Alt+Tab. Turn on "Show windows from all desktops" and every desktop
  joins the list in most-recently-used order, each foreign tile carrying a "Desktop N" strip —
  the same labelling Task View uses. Switching to a window on another desktop walks you there.
- **Gamepad-ready for handhelds**: on a ROG Xbox Ally, Legion Go or any PC with a controller,
  press **A** (or Start) to open the panel and drive it entirely with the pad — D-pad/stick to
  navigate with auto-repeat, A to switch, B to cancel, LB/RB to jump, X/Y to close/minimize.
  No keyboard required.
- **Number keys 1-9 and 0** (the tenth tile) jump straight to a tile; the mouse wheel rolls the
  list one row per notch in scrollbar mode (classic mode: roll over the tile you are hovering and
  the selection walks from there); hovering only lights the close button, like Windows 11.
- **Use scrollbar (default on)**: every thumbnail keeps the full Windows 11 size in a vertical
  scrollable list — with Windows 11's own overlay scrollbar: a thin 3 dp capsule hugging the
  panel's right edge, no track at rest, widening only while the pointer touches it or a drag is
  in flight. The wheel then belongs to the list: up/down only, one row per notch with a smooth
  eased glide (rapid rolling reads as one continuous motion), never a selection walk. Turn it
  off for the classic 4Tab behaviour of shrinking the tiles to fit.
- **A click is a button**: pressing a tile shrinks the whole card — thumbnail, frame, header and
  name — by the same ~4.6 % the native switcher uses (measured on a Windows 11 capture) until you
  release; the live DWM thumbnail shrinks with it.
- **Win+Tab can open 4Tab too** (optional, off by default since 4.07 — Win+Tab keeps the
  Windows 11 Task View unless you tick "Replace Win+Tab"): 4Tab intercepts the Win+Tab chord
  and shows its own panel instead of Task View — the full-screen window grid Windows ships for
  touch and handhelds. That is what "replacing Task View" means: the gesture stays Windows'
  (the hook even passes it through when the real Task View is already open), but the panel it
  opens is 4Tab's, and unlike the built-in one it is fast, mouse-first and — with the gamepad
  support above — fully navigable from a controller. Handy on handhelds, where Task View is
  the de-facto home screen and the slowest part of Windows.
- **Window actions without leaving the keyboard**: close (Delete), maximize (F6), mute /
  unmute (F8 — grayed when the window is silent and has nothing to unmute), end task (F9).
  Minimize lives in the context menu; F5 is an unpublished force-refresh of the whole panel
  (see below). Middle-click closes, right-click opens a context menu.
- **Audio badge with click-to-mute**: tiles of apps that are playing sound carry a small
  speaker glyph next to the close button — where Windows 11 puts its own audio indicator.
  Click the glyph to mute the app, click again to unmute; muted tiles show the mute glyph,
  and the badge only lights while the app is actually audible (750 ms of grace so it does
  not flicker between tracks). The same toggle sits in the context menu (F8), grayed while
  the window is silent. A quick silence without opening any volume mixer. Since 4.07 the
  badge also hears processes that own no window: Chromium browsers (Chrome, Opera, Edge)
  render through a child Audio Service process, and Store apps like the Windows 11 Media
  Player have their windows hosted by ApplicationFrameHost — both are credited to the right
  tile, by walking the process tree and matching AppUserModelIDs, and the Mute toggle mutes
  exactly the sessions the clicked tile owns.
- **F5 forces a refresh** (unpublished, deliberately in no menu): every paint stamp, the
  fullscreen frame cache and every tile's collector fields are dropped and all panels
  repaint from scratch — the escape hatch if anything on screen ever looks stale.
- **Drag a tile onto another monitor's panel** to move that window there: minimized or
  maximized state is restored and re-maximized on the destination. A live preview of the dragged
  window — its real DWM thumbnail, rounded corners and all — follows the pointer across monitors,
  and the cursor tells you where a drop lands (hand = droppable, barred = not).
- **Built-in updater**: 4Tab checks the GitHub continuous release in the background (at most
  one small fetch per week), downloads a newer build together with the language catalogues,
  stages them safely beside the running files and applies everything at the next start — which
  relaunches the new build on the spot, so you never run the old image twice. The version comes
  straight from the downloaded EXE's VERSIONINFO header, so a stale package can never roll a
  build back.
- **Elevated (administrator) windows are listed too**, with graceful fallbacks under UIPI.
- **Tray icon** with Open (bold; double-click runs the same command), Settings, About, Check for
  updates, Pause and Exit. A single left click opens the menu after one full double-click interval
  from release; double-click runs Open directly, and right-click opens the menu immediately.
- **Translations** (English, Spanish, French, German, Italian, Portuguese, Dutch, Russian,
  Japanese, Korean and Chinese) via simple INI catalogues next to the exe; the UI language of
  Windows picks the right one automatically.
- **`4Tab.ini` persistence** for every setting.

<img width="702" height="709" alt="image" src="https://github.com/user-attachments/assets/cad7df41-506e-4877-95c8-2e052e31ff81" />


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
| 1-9, 0 | Jump to a tile (0 = the tenth) |
| Esc | Cancel |
| Double Ctrl (left or right) | Find My Mouse spotlight (when enabled in Settings) |
| shake the mouse | Find My Mouse spotlight, after a few idle seconds (when enabled) |
| Mouse wheel | Scrollbar mode: scroll the list one row per notch (up/down only). Classic mode: cycle the selection, starting from the hovered tile. Over the Find My Mouse dim: resize the spotlight live |
| Gamepad | A open/switch · B/Start cancel · D-pad or left stick navigate (auto-repeat) · LB/RB jump 8 tiles · X close · Y minimize |
| Delete | Close the selected window |
| F6 / F9 | Maximize / end task |
| F8 | Mute / unmute the selected window (menu entry too; grayed while silent) |
| F5 | Force-refresh the panel — full repaint, stamps and caches dropped (unpublished) |
| Mouse | Hover lights the ✕; click switches (the card presses in like a button); drag moves the window to another monitor; ✕ closes; middle-click closes; right-click menu |

## The panel stays alive

Open the panel and watch it: it is not a photograph frozen at the instant Alt+Tab fired. While
it is on screen, 4Tab keeps reconciling the session with a bounded poll and out-of-context
WinEvents — no injected DLL, and not a single message sent to any foreign window:

- **Windows that close disappear from the panel** within a few hundred milliseconds — including
  windows you close from the panel itself, so you can never select a ghost.
- **New windows join at the end** — during a search, only if they match your query, and always
  without moving your selection.
- **Your selection follows the window, not the position.** Every tile is tracked by identity
  (window handle plus process ID — Windows reuses handles, so the pair is what distinguishes
  one window from another). Close tile 2 and the window that was tile 5 is still the same
  window; a click-press can never release onto a window that slid under the pointer in between.
- **Titles update in place** — a window that renames itself keeps its slot and its number.
- **Displays can change under the panel** — resolution, DPI or a monitor unplugged: the
  session is re-laid out where it stands, selection and search intact.

## Fullscreen games, handled

Exclusive-fullscreen games are the blind spot of every Alt-Tab replacement — three different
problems hiding behind one name, plus a fourth with the cursor. 4Tab reads each monitor's live
display mode against its desktop baseline and answers each problem on its own terms:

- **Borderless fullscreen**: the compositor keeps running, so the live thumbnail works exactly
  as for a maximized window.
- **Exclusive fullscreen / independent flip**: the game bypasses the compositor and no
  redirect surface exists — every switcher draws a black square. 4Tab parks the dead thumbnail
  and labels the tile **"Fullscreen app"**, keeping the title, the icon, the number badge, the
  close button and activation fully alive. With the optional **fullscreen frames** setting 4Tab
  goes further and paints a real, freshly grabbed preview instead of the label.
- **Mode transitions**: entering or leaving a game swaps resolutions, DPI and monitor topology
  mid-flight. While the panel is open, 4Tab debounces the notification storm and lays the
  session out in place — the geometry you see is never a transitional fullscreen size.
- **The trapped cursor**: games pin the mouse with ClipCursor. When the panel is up and the
  game no longer covers that monitor, 4Tab releases the clip for you; returning to the game
  re-confines the cursor as games normally do.

And the optional preview is built to be trusted: **the frame lives in memory only** — one small
scaled copy keyed to the exact window (handle + process), grabbed only while the panel is
visible, and wiped the moment the panel closes, the window dies, the session locks, another
user signs in or the machine sleeps. It is never written to disk and never leaves the process.

## How it stays fast

4Tab splits the work across exactly three threads — no thread pools, no busy-waiting:

1. **UI thread** — renders the panel, owns every window, never blocks on other apps. The
   show-path snapshot is strictly message-free: visibility, styles, cloaked state, owner groups
   and z-order are read with plain kernel calls. While the panel is open, the WinEvent
   callbacks and the bounded reconcile poll ride this thread and stay equally message-free.
2. **Collector thread** (below normal priority) — fetches titles and real icons (including the
   Store apps' shell icons) in short budgeted passes, front windows first, and repaints the
   affected tiles when data arrives. It also grabs the optional fullscreen preview frames — one
   scaled blit, budgeted, so the hot key path never touches a screen DC. It sleeps while the
   panel is closed — no idle polling — and every show refreshes the titles. Hung or elevated
   (UIPI) applications can slow it down; they can never slow *you* down.
3. **Hook thread** (highest priority) — owns the low-level keyboard hook, answers within the
   system timeout, and runs a 500 ms watchdog that reconciles the hook with the physical Alt
   state: if an Alt-up is swallowed by another hook or hidden by UIPI, or if Windows silently
   removes the hook, 4Tab commits or reinstalls on its own. Releasing Alt *always* commits.

Committing a switch hides the panel first — instant visual feedback — and repairs the system
Alt state only when the hook swallowed the final physical release. The repair sends a key-up for
the exact left/right Alt key intercepted; foreground activation never injects a synthetic Alt tap,
so a still-held Shift/Ctrl cannot accidentally form a Windows language-switch shortcut.

A fourth worker wakes up at most once a week: the **updater** fetches the continuous release,
compares the embedded VERSIONINFO against the running build and stages a newer one. It uses
WinHTTP delay-loaded, so a start that never checks does not even map the network stack.

## Elevated (administrator) windows

Windows blocks a normal process from reading an elevated window's title and icon (UIPI), and it
hides keystrokes from a normal process's hook while an elevated window is in the foreground.

- **Without elevation**: 4Tab still lists elevated windows, showing the exe name as a fallback
  title; switching to them works.
- **Find My Mouse keeps working** with an elevated window (Task Manager) in front: it listens through Raw Input as a fallback, so the double Ctrl, the follow and the dismiss all work.
- **Running 4Tab elevated** ("Run as administrator" on `4Tab.exe`): full titles and icons
  appear, and Alt+Tab is also intercepted while an elevated window is in the foreground. An
  elevated 4Tab stays elevated for its whole lifetime.

## Build

Open `4Tab.sln` in Visual Studio 2026 (toolset v145) or Visual Studio 2022 (toolset v143) and
build Release | Win32, x64 and ARM64. The source is C-style Win32 code built as modern
**C++23** (`CompileAsCpp` + `stdcpp23`): every function is declared before use — a whole class
of silent bugs classic of old C cannot hide — and one setting compiles warning-free on both
toolsets. Optimizations (`/O2`, `/GL`, `/LTCG`) are
enabled per
platform; on x64 and ARM64 the hot tables are cache-line aligned, and on x86 the same code
path stays on the SSE2 baseline. A 32-bit build, a 64-bit build and a native ARM64 build come
out of the same source files — no per-arch source forks, no assembler.

```
msbuild 4Tab.vcxproj /p:Configuration=Release /p:Platform=x64
```

`_DoIt.bat` packages the three executables together with the INI
catalogues into `4Tab.zip` — the file the **Download** link above points at, so commit it after
every release build. The GitHub workflow builds the same three ZIPs and publishes them
on every push to `main` as the **continuous** release — which is exactly what the built-in
updater downloads.

## Settings (tray → Settings, or edit `4Tab.ini`)

- Show the switcher on every monitor / on the active monitor only
- Active monitor = mouse / foreground window
- Each monitor shows only its own windows
- Panel opposite the taskbar: pin the panel to the edge away from the taskbar (`PanelAnchor`)
- Show windows from all desktops: virtual-desktop listing with "Desktop N" labels (`VirtualDesktops`)
- Background: see-through / blurred (acrylic) / solid
- Select a tile when the pointer moves over it (off by default since 4.08 — Windows 11 never
  selects on hover; it only lights the close button)
- Use scrollbar: full-size Windows 11 tiles with a vertical overlay scrollbar (on by default
  since 4.07); off = tiles shrink to fit, classic 4Tab
- Replace Win+Tab: show 4Tab instead of Task View (off by default since 4.07)
- Colours: follow Windows / dark / light
- Fullscreen frames ("Frame cache" in Settings): real previews for exclusive-fullscreen games
  (opt-in, off by default, memory-only — never written to disk)
- Check for updates (background, weekly throttle)
- Find My Mouse: double-Ctrl spotlight around the cursor (off by default)
- Shake mouse to spot the cursor: PowerToys' other FMM activation (`FindShake`, on by default);
  the circle size set with the wheel persists (`FmmRadius`)
- Language: Auto / English / any catalogue beside the exe
- Start with Windows
- Pause 4Tab (gives Alt+Tab back to Windows)

## License

MIT — see [LICENSE](LICENSE).
