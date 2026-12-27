# 4Tab — The Windows 11-Style Alt+Tab, Built for Power Users

**Keep the familiar Windows switcher. Get a lot more control.**

**4Tab** is a native Windows Alt+Tab replacement that brings the Windows 11 tile-based switcher to your desktop and extends it with the features a serious daily workflow needs: instant, hang-resistant switching, live session updates, multi-monitor control, virtual-desktop awareness, fullscreen-game handling, per-window audio mute, gamepad navigation and Find My Mouse.

It is built directly on Win32 and C++23. No .NET, no browser runtime, no third-party framework and no installer are required. Each build is a standalone native executable, available for **x86, x64 and ARM64**.

<p align="center">
  <img width="1475" height="272" alt="image" src="https://github.com/user-attachments/assets/c406e16c-451a-4d3b-bfca-e9f669ed7f64" />
</p>

## Why 4Tab?

A task switcher should do more than display a row of thumbnails. It should stay responsive when applications misbehave, keep its view accurate while your desktop changes, and let you act on a window without leaving the switcher.

4Tab brings those jobs together in one compact native app.

### The difference is in how it works

- **The hot path does not wait for other apps.** When you press Alt+Tab, 4Tab builds its structural window snapshot using message-free system queries. It does not send window messages to other applications just to show the panel. A hung, busy or elevated app therefore cannot hold up the initial switcher display. Slower metadata work—such as retrieving titles and icons—runs separately in a low-priority collector and fills in tiles as it becomes available.
- **A live session, not a frozen list.** While the panel is open, 4Tab reconciles the window set. Closed windows disappear, new ones join without stealing the selection, and titles update in place. Selection follows the actual window identity (HWND + process ID), not its current tile number, so changes in the list do not unexpectedly redirect your choice.
- **Difficult windows are first-class citizens.** 4Tab accounts for exclusive-fullscreen games, windows on other virtual desktops, elevated applications and app-cloaked windows left behind by some Remote Desktop reconnects. Where Windows cannot provide a live thumbnail, 4Tab uses an appropriate fallback instead of leaving a misleading black tile.
- **Useful actions are built into the tiles.** Close, minimize, maximize, move to another monitor, end task and mute/unmute are available from the keyboard or tile context menu. Apps playing sound can show a clickable audio badge, so muting a noisy app does not require opening Volume Mixer.
- **It fits more than one way of working.** Use the mouse, keyboard or a standard HID game controller. Spread panels across monitors, keep a separate list on each display, or use Find My Mouse to spotlight the cursor across the desktop.

The goal is not to turn Alt+Tab into a separate task manager or compete on visual effects alone. 4Tab keeps the Windows 11 grid people already know and puts the engineering effort where it changes everyday use: a non-blocking opening path, a session that stays in sync, reliable fallbacks for difficult windows, and actions that are available directly from each tile. The strength is that combination—not a single gimmick or a different layout.

<p align="center">
  <img width="1479" height="503" alt="image" src="https://github.com/user-attachments/assets/112fc427-5914-4787-8a86-7f08f03cfde9" />
</p>

## Download

**Current source version: 4.34.

`4Tab.exe /timing` measures opening, cycling, searching and closing the panel with GDI and Direct2D and writes `4Tab-timing.txt`. `_PGO.bat` uses the same run to build with profile-guided optimisation.** Download the latest continuous build for the architecture you use:

| Windows device | Download | Executable inside |
|---|---|---|
| 64-bit Intel / AMD | [4Tab-x64.zip](https://github.com/javiergutierrezchamorro/4Tab/releases/download/continuous/4Tab-x64.zip) | `4Tab64.exe` |
| Windows on ARM | [4Tab-ARM64.zip](https://github.com/javiergutierrezchamorro/4Tab/releases/download/continuous/4Tab-ARM64.zip) | `4TabA64.exe` |
| 32-bit Windows | [4Tab-x86.zip](https://github.com/javiergutierrezchamorro/4Tab/releases/download/continuous/4Tab-x86.zip) | `4Tab32.exe` |

Each ZIP contains the matching executable, `4Tab.ini` and the language catalogues. Extract it and run the executable—no setup wizard or runtime installation is needed. Continuous builds are produced from the latest `main` branch; use a versioned GitHub Release when you need a pinned release build.

## What you get

### A familiar Windows 11 switcher

- **Windows 11-style tile layout** with live window thumbnails, title, icon, number badge, selection ring and close button.
- **Dark and light themes** that can follow Windows automatically, plus see-through, acrylic/blurred or solid panel backgrounds.
- **Real icons for Microsoft Store apps**, resolved through their AppUserModelIDs instead of showing the generic host-process icon.
- **Live DWM thumbnails** that Windows' compositor scales and presents. If a thumbnail is unavailable, 4Tab falls back to the app icon or a labelled tile where appropriate.
- **Responsive tile interactions:** hover highlights the close button, click gives the tile a native-style pressed effect, and selection-on-hover is available as an option.
- **Tooltips with process details**, including executable name, PID, memory use, accumulated CPU time and process start information.

### Search and navigation

Start typing while the panel is open to filter windows by **title or executable name**. Search works while Alt is still held; Backspace edits the query, Enter activates the selected result and Esc cancels the session.

Navigate with the keyboard, mouse wheel, mouse clicks or a gamepad. Number keys provide direct access to the first ten visible results when search is not active.

<p align="center">
  <img width="1478" height="560" alt="image" src="https://github.com/user-attachments/assets/d6f219fa-5593-4d62-8552-12665db2cad0" />
</p>

### Multi-monitor control

4Tab can show a switcher on **every monitor** or only on the active display. Choose whether the active monitor is determined by the pointer or by the foreground window, and optionally restrict each panel to windows belonging to its own monitor.

You can also:

- Drag a tile from one monitor's panel to another to move that window to the destination display. A live thumbnail follows the pointer and the cursor indicates whether the drop is valid.
- Use **F7** or the tile context menu to move the selected window to the monitor showing that panel, when cross-monitor windows are allowed.
- Pin the panel to the edge opposite the taskbar instead of centring it in the work area. This works with the taskbar on different edges and across monitors.
- Choose the Windows 11-style overlay scrollbar, which keeps thumbnails at full size and scrolls the list, or switch to the classic layout that shrinks tiles to fit.

<p align="center">
  <img width="1427" height="453" alt="image" src="https://github.com/user-attachments/assets/8a42b92d-4d8e-439b-bfe4-fb66c45ad0c0" />
</p>

### Virtual desktops that make sense

By default, 4Tab lists windows on the current virtual desktop, matching Windows 11 Alt+Tab. Enable **Show windows from all desktops** to include windows from every virtual desktop in most-recently-used order. Tiles on another desktop receive a **Desktop N** label, and selecting one takes you to that desktop.

Windows on another virtual desktop are not always composited by DWM on the current desktop. When a live thumbnail is unavailable, 4Tab can use a small captured snapshot; if a useful snapshot cannot be obtained, it falls back to the app icon. These snapshots are kept in memory only and are discarded when the panel session ends.

<p align="center">
  <img width="702" height="929" alt="image" src="https://github.com/user-attachments/assets/031fdf20-f29f-48b6-999a-4173128609d0" />
</p>

### Fullscreen games without dead tiles

4Tab distinguishes borderless fullscreen from exclusive fullscreen instead of treating both the same:

- **Borderless fullscreen:** DWM remains available, so the live thumbnail continues to work.
- **Exclusive fullscreen:** when the game changes the monitor's display mode and DWM no longer supplies a usable thumbnail, 4Tab parks that thumbnail and shows a clearly labelled **Fullscreen app** tile. The title, icon and window actions remain available.
- **Optional frame cache:** enable *Frame cache* to show a small captured preview for exclusive-fullscreen apps where capture is possible. Captured frames stay in memory only, are requested while the panel is visible and are cleared when the panel hides or the session changes. They are never written to disk.
- **Display-mode transitions:** resolution, DPI and monitor-topology changes are debounced and the open session is laid out again without discarding the search or selection.
- **Trapped game cursor:** when a fullscreen game has clipped the cursor, 4Tab releases that clip while the switcher needs the display and restores normal game behaviour when you return.

### Find My Mouse

Find My Mouse is an optional desktop-wide cursor spotlight, inspired by the familiar PowerToys interaction:

- Double-press **Ctrl** (left or right) to dim the monitors and spotlight and magnify the cursor area.
- Alternatively, enable **Shake mouse to spot the cursor** and give the mouse a deliberate shake after a few seconds of inactivity.
- Move the pointer to move the spotlight. Press a key or click to dismiss it.
- Use the mouse wheel while the spotlight is visible to resize the circle; the chosen radius is remembered.

The shake detector is armed only after input has been idle for a while, so it does not keep a permanent mouse hook active just to watch for movement. Find My Mouse also has a Raw Input fallback for elevated foreground applications.

### Audio-aware tiles and window actions

When an app is producing sound, its tile can display a speaker badge. Click it to mute or unmute the app; the same action is available from **F8** and the tile context menu. The badge remains available for unmuting, and is inactive when there is no audible or muted session to toggle.

4Tab attributes audio sessions to the window that owns them, including common cases where the process producing the audio has no top-level window of its own—for example, Chromium-based browsers using an Audio Service process and packaged apps hosted by ApplicationFrameHost.

Other built-in window actions:

- **Close** the selected window.
- **Minimize** or **maximize/restore** it.
- **End task** when an application needs to be terminated.
- **Move to this monitor** when the panel is showing windows from other displays.

### Keyboard, mouse and controller support

Use the input method that fits the moment. The switcher supports mouse hover, click, middle-click close, right-click context menus and cross-monitor drag-and-drop, alongside keyboard and gamepad control.

Standard HID gamepads can open and operate the panel: the D-pad or left stick navigates with key-like repeat, **A** switches, **B/Start** cancels, **LB/RB** jump through the list, **X** closes and **Y** minimizes. When opened from a controller, the panel stays up without requiring an Alt key to be held—useful on handheld PCs and controller-first setups.

### Elevated apps and Remote Desktop

A normal, non-elevated 4Tab can still list elevated windows and switch to them; Windows may restrict access to their full title and icon through UIPI, so the executable name is used as a fallback. Running 4Tab as administrator allows full metadata and keyboard-hook coverage while an elevated window is in the foreground.

4Tab also keeps eligible top-level windows that are cloaked by their own application in the switcher, which can help with applications left app-cloaked after an RDP reconnect. Shell-cloaked and owner-inherited windows remain excluded.

## Keyboard shortcuts

| Shortcut | Action |
|---|---|
| `Alt` + `Tab` | Open the switcher / move to the next window |
| `Alt` + `Shift` + `Tab` | Open the switcher / move to the previous window |
| `Ctrl` + `Alt` + `Tab` | Open a sticky panel that stays visible without holding Alt |
| `Win` + `Tab` | Open 4Tab instead of Windows Task View (optional; enable **Replace Win+Tab**) |
| `Tab` / `Shift` + `Tab`, arrow keys | Navigate between tiles |
| `Page Up` / `Page Down` | Move by a page |
| `Home` / `End` | Select the first / last tile |
| Type letters, digits or spaces | Search by window title or executable name |
| `Backspace` | Edit the search query |
| `Enter` | Activate the selected window |
| Release `Alt` | Activate the selection in a normal Alt+Tab session |
| `1`–`9`, `0` | Jump to tiles 1–10 (when search is not active) |
| `Esc` | Cancel the switcher |
| `Delete` | Close the selected window |
| `F6` | Maximize / restore the selected window |
| `F7` | Move the selected window to the panel's monitor, when available |
| `F8` | Mute / unmute the selected app |
| `F9` | End the selected app's process |
| Double-press `Ctrl` | Show Find My Mouse (when enabled) |
| Mouse wheel | Scroll the list in scrollbar mode; otherwise cycle selection from the hovered tile |

**Mouse:** hover to highlight the close button; click a tile to switch; click **✕** or middle-click to close; right-click for window actions; drag a tile to another monitor's panel to move it.

**Gamepad:** `A` switches, `B` or `Start` cancels, D-pad / left stick navigates, `LB` / `RB` jump eight tiles, `X` closes and `Y` minimizes. `A` or `Start` opens the panel when it is hidden.

## Performance and rendering

4Tab is designed around the Alt+Tab hot path rather than making every operation compete for it:

- **Prepared display:** 4Tab warms the collector and paints the panel chrome off-screen before the switcher is requested. When the cached frame is still valid, it can be reused instead of redrawing the whole panel.
- **Background collection:** titles, icons, process details and optional captured frames are fetched in budgeted work outside the keyboard hook. The collector sleeps when there is no useful work, rather than continuously polling at full speed.
- **Targeted updates:** only changed tiles and dirty areas need repainting; cached DWM thumbnails, icons, text layouts and drawing resources avoid repeating expensive work.
- **No foreign-window messaging on show:** the initial snapshot and live reconciliation avoid sending messages to other applications. A hung app may delay its own metadata, but it does not get to hold the switcher open.

Choose the renderer in **Settings → Use Direct2D**:

- **Direct2D / DirectComposition:** the hardware-accelerated panel path uses a D3D11 device and DirectComposition. Find My Mouse can use the same hardware graphics stack.
- **Direct2D-DC fallback:** if the GPU composition path cannot be created or presented, 4Tab can fall back to the Direct2D device-context renderer.
- **GDI:** disable Direct2D to force the classic GDI renderer. GDI is also the final fallback if the Direct2D path is unavailable.

The GPU path is hardware-only; 4Tab does not force WARP software rendering. Live DWM thumbnails are composed by Windows independently of the panel renderer. Renderer status and diagnostic details are available in About and the tray tooltip.

## Settings

Open **Settings** from the tray icon. Changes can be applied live and are saved in `4Tab.ini`.

| Setting | What it controls |
|---|---|
| Show on every monitor / active monitor only | Where the switcher panel appears |
| Active monitor: mouse / foreground window | How 4Tab chooses the active display |
| Each monitor shows only its own windows | Whether panels filter windows by display |
| Panel opposite the taskbar | Anchor the panel to the edge opposite the taskbar |
| Use scrollbar | Keep full-size Windows 11 tiles and scroll vertically |
| Select on hover | Move selection when the pointer enters a tile |
| Background | See-through, blurred/acrylic or solid |
| Colours | Follow Windows, force dark or force light |
| Show windows from all desktops | Include and label windows on other virtual desktops |
| Frame cache | Enable temporary, memory-only previews for exclusive-fullscreen apps |
| Find My Mouse / Shake mouse | Enable the cursor spotlight and its shake activation |
| Replace Win+Tab | Use 4Tab instead of Windows Task View |
| Use Direct2D | Select the Direct2D/DirectComposition renderer or force GDI |
| Language | Auto-detect Windows UI language or choose a catalogue |
| Start with Windows | Launch 4Tab when you sign in |
| Check for updates | Enable background update checks or check immediately |

4Tab includes **11 UI languages**: English, Spanish, French, German, Italian, Portuguese, Dutch, Russian, Japanese, Korean and Chinese. In Auto mode, the Windows UI language is used when a matching catalogue is available.

The tray menu provides **Open**, **Settings**, **About**, **Check for updates**, **Pause 4Tab** and **Exit**. Pause temporarily hands Alt+Tab back to Windows without exiting 4Tab.

## Built-in updater

4Tab can check GitHub for a newer continuous build in the background, with automatic checks throttled to no more than once a week. You can also start a check manually from Settings or the tray menu.

The updater downloads the ZIP for the current architecture, validates its expected contents and CRCs, compares the executable's embedded version information with the running build, and stages the executable and language catalogues together. A newer build is applied on the next start and 4Tab relaunches into the updated version; an older package is not used to roll the app back.

## Requirements and compatibility

- **Officially supported:** Windows 8.1 or later. Windows 10 and Windows 11 are recommended for the full modern experience.
- **Legacy compatibility (best effort):** the same native binaries can also run on Windows 8, Windows 7 SP1 and Windows Vista SP2. These systems may lack newer conveniences such as per-monitor DPI handling, Microsoft Store app icons, the Windows 11 acrylic backdrop and the modern close glyph.
- **Architectures:** x86, x64 and native ARM64. The ARM64 build runs natively on Windows on ARM.
- **Dependencies:** no .NET or Visual C++ redistributable is required. GDI works without creating a 3D device. Direct2D uses the Windows graphics components available on the system and falls back when the required hardware or driver path is unavailable.

## Build from source

Open `4Tab.sln` in Visual Studio 2026 (toolset v145). Visual Studio 2022 can also be used with its v143 toolset; pass `/p:PlatformToolset=v143` to MSBuild when building with VS2022. Build Release for `x86`, `x64` or `ARM64`:

```powershell
msbuild 4Tab.sln /m /p:Configuration=Release /p:Platform=x64
msbuild 4Tab.sln /m /p:Configuration=Release /p:Platform=x86
msbuild 4Tab.sln /m /p:Configuration=Release /p:Platform=ARM64
```

<p align="center">
  <img width="602" height="464" alt="image" src="https://github.com/user-attachments/assets/7fe3dc4e-a833-4a3b-ad31-fce8b001498d" />
</p>


For Visual Studio 2022, append `/p:PlatformToolset=v143` to each command. The application is written as compact Win32 code and compiled as **C++23** from one source tree for all three architectures. Release builds use native compiler optimizations and link the C runtime statically. There are no per-architecture source forks or bundled third-party frameworks.

The GitHub Actions workflow builds all three architectures and publishes architecture-specific ZIPs to the [continuous release](https://github.com/javiergutierrezchamorro/4Tab/releases/tag/continuous). The repository also includes the local packaging script (`_DoIt.bat`), Winget manifest templates and MSIX packaging scripts.

## License

4Tab is open source and released under the **MIT License**. See [LICENSE](LICENSE).
