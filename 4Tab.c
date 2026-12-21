/* 4Tab — Build 2.19
   Windows 11 look (panel sized to its tiles, large thumbnails, close button on rollover),
   keyboard hook on the UI thread + 500 ms watchdog, cached icons/fonts/theme,
   double-buffered partial repaints painted immediately (no round-trip through the queue).
   The window list is a persistent cache: a strictly message-free filter+snapshot runs at every
   show (hung or elevated UIPI apps can never delay the panel); titles and real icons are
   fetched only by the collector thread, which repaints the affected tiles when data arrives.
   The collector sleeps while the panel is closed (no idle polling): every show starts a new
   generation, so titles are refreshed right after the panel appears, front windows first.
   The theme, overlay windows and fonts are built once at start-up while idle, so the very
   first Alt+Tab is as fast as the hundredth.
   A tile's monitor is recomputed at every snapshot: MonitorFromWindow answers the parked
   (-32000,-32000) frame for minimized windows, so for those the restore position decides —
   a stale monitor once made the per-monitor filter drop groups of real windows.
   Hovering a tile pops a tooltip with the owning process: exe name + PID, working set with
   its peak, commit charge, total CPU time, the local start time with uptime, and the window
   class (queried only while it shows; peak/commit/class come from calls the tooltip already
   made).
   Store (UWP) apps answer the generic frame-host icon over WM_GETICON; their real icon is
   resolved from the window's AppUserModelID through the shell's AppsFolder, on the collector
   thread. Thumbnails get the Windows 11 hairline frame, and when DWM cannot deliver one the
   app icon is drawn centred instead.
   Committing a switch hides the panel first (instant feedback) and then repairs the system Alt
   state with a synthetic Alt-up — only when our hook really swallowed one, so a commit made by
   clicking a tile while Alt is still held leaves the modifier intact and the very next Tab
   re-opens the panel exactly like Windows' own switcher.
   Releasing Alt always commits (hook, poll and watchdog all agree, each one sees the truth even
   if another link of the chain missed the event).
   Tray: Open... (default/bold, opens the panel), Preferences, About, Check for updates, Pause,
   Exit. While paused the tray icon shows desaturated and its tooltip says so. The updater
   (4TabUpdate.c) checks the GitHub continuous release in the background and stages the new EXE
   and language INIs; they are swapped in before anything runs at next start. Its one manual
   notification is a TaskDialog (ESC closes it even though it has no Cancel button).
   Find My Mouse (optional, off by default): PowerToys-style spotlight — two clean left-Ctrl
   presses dim every monitor except a circle around the cursor, which zooms in, follows the
   mouse, and ends at the first key press or mouse click. The dim window is input-transparent
   and owns no input (an observe-only mouse hook sees clicks and moves while the spotlight is
   up), so nothing under it — the taskbar above all — ever loses a click, hover or tooltip. An
   8 ms timer drives continuous tracking via TM_FMMTRACK on the message window; only the
   changed band of the texture is rewritten.
   Build 1.65: tray dialogs no longer need a real Alt press (no synthetic Alt; LockSetForeground
   + brief TOPMOST; owner=NULL); FMM circle moves again; chrome-before-thumbs show path;
   updater fails fast offline. Keys 1-9 and 0, mouse wheel, min/max/close/end-task.
   Build 1.66: full review pass. Win+Tab really opens the panel (it used to behave like a quick
   Alt+Tab tap) and no longer lets the Start menu pop up on the Win release; an applied update
   relaunches the new build at once instead of running the old image until the next start;
   stale DWM thumbnails no longer linger when a search matches nothing; Alt+F4 while the panel is
   open no longer closes the selected tile; Find My Mouse presents only its dirty rectangle and no
   longer takes a screen DC per frame; dead code, duplicate start-up work and no-op parameters gone.
   Build 1.70: the type-to-search filter accepts letters while Alt is still held — the flag that
   marks "Alt is down" used to exclude every key from the search branch, so in the natural
   Alt+Tab flow (panel up, Alt not released) only digits 1-9 (and now 0) did anything (window jump); the
   hook now swallows those keys, so neither the system menu nor the app behind sees them.
   Preferences gains an Apply button: it reads the controls, applies everything live (theme,
   background kind, language, autostart, the Find My Mouse teardown) and stays open without
   writing the INI; Cancel rolls the whole session back, including the registry autostart and
   the recreated overlay windows. Search keystrokes that keep the tile set unchanged touch no
   tile at all when the selection already sits on tile 0 — one strip band blit per overlay.
   Maintenance pass: /arch:AVX dropped from the x64 Release (nothing vectorizes here; the SSE2
   floor lets the EXE start on any x64 CPU or VM), TrackMouseEvent re-armed when the overlay
   windows are rebuilt (hover-leave used to die after a Settings or display change), the tile
   clear-out margin unified with the partial-repaint blit margin (no stray key-colour pixels at
   any DPI), class-icon lookups and window-class registration unified, the update dialog's OK
   button localized, and six language catalogues added (pt, nl, ru, ja, ko, zh) with Korean added
   to the auto-detect switch.
   Perceived-latency pass: every show path now paints before it becomes visible (the panel blits
   its full frame into the hidden window and Find My Mouse ULWs its carved frame before the show),
   so the first composed frame already carries the content — no backdrop-only flash frame. The
   FMM zoom animation runs with a 1 ms system timer resolution while the spotlight is up (user
   timers otherwise fire every ~15.6 ms, quartering the animation's frame rate). Typing in the
   search box and collector updates under an active search repaint one strip band plus the moved
   selection instead of a full relayout + DWM thumbnail pass, and the parked-thumbnail calls no
   longer sit between the panel hide and the switch.
   Chord-ledger pass: the switcher session is now one explicit state machine instead of a pile of
   independent flags (SESSION_IDLE, SESSION_ALT_ARMED, SESSION_ALT_TAB_TRANSIENT,
   SESSION_ALT_TAB_LATCHED, SESSION_CTRL_ALT_TAB_STICKY, SESSION_WIN_TAB_STICKY, SESSION_MENU,
   SESSION_REPLAY); the volatile flags stay as the hook's fast-path view, derived at every
   transition. Every key the hook consumes is logged in a ledger and teardown balances it exactly:
   replay goes out in reverse consumption order (LIFO), and modifiers the hook never swallowed —
   a Shift held since before the chord, an AltGr — are never synthesized (suppression by entry
   order). Ctrl+Alt+Tab now opens the sticky panel like Windows' own (it used to be excluded by
   the Ctrl check); the sticky states survive the Alt release and commit on Enter / tile click /
   click-away, Esc cancels. If Windows' own switcher (MultitaskingViewFrame: Task View, the
   Alt+Tab overlay, the Win11 XAML host) is already foreground — our hook arrived late — the hook
   passes the Tab through instead of stacking our panel on top, and a claim that raced one at
   pump time replays the swallowed Tabs back to the foreign view (quarantine).
   Hook-thread budget: everything that shares the hook's thread is bounded to 200 ms (since
   Windows 7 a LL callback that exceeds LowLevelHooksTimeout is silently removed, and PowerToys
   learned the same rule applies to joins on the hook's thread): the collector join at Exit used
   to wait 2000 ms and now waits 200, and the commit spins (restore + foreground waits) share one
   200 ms deadline instead of each stacking its own.
   Build 1.80: release sweep. The tile tooltip gains the peak working set (in parentheses after
   the current memory, from the same PSAPI call), the commit charge and the window class — the
   class is cached once per window by the collector's seeding block (one GetClassNameW, no
   message). The tile context menu shows each command's shortcut as a reminder (Close Del,
   Minimize F5, Maximize F6, End Task F9 — exactly the keys the hook processes). Preferences
   puts Apply rightmost in the property-sheet order (OK, Cancel, Apply). No dead symbols in the
   reference scan, no debug remnants; language keys Peak/Commit/Class added to all ten
   catalogues.
   Build 2.00: fullscreen, live session. Fullscreen is three problems, handled separately:
   (1) borderless — the window covers the monitor but DWM still composes, so the thumbnail works
   as with a maximized window; (2) exclusive (the monitor is running a foreign mode — detected by
   comparing the live display mode against the registry's desktop mode) has no redirection surface
   to sample, so the thumbnail is parked and the tile shows a cached frame (opt-in, see below) or
   a black tile labelled "Fullscreen app" that keeps title, icon, number, close and activation;
   (3) mode transitions arrive as a burst of display/DPI/composition notifications — they are
   debounced 400 ms and then reconciled IN PLACE: the sticky session and the selection survive,
   and no transient fullscreen-mode geometry is retained. The cursor clip: a game that forgot to
   release ClipCursor before yielding gets it released while the panel is visible — only when the
   clip (nearly) equals one monitor's rect and the foreground no longer covers that monitor.
   The frame cache (FullscreenFrames=1 in the INI, off by default) keeps ONE small resident frame
   (≤480 px wide) of a foreground that covers a monitor, captured by the collector thread with a
   single StretchBlt — the hook's path never captures or waits. It is keyed by identity (hwnd +
   pid), lives only while the panel shows, and is dropped at hide, session lock or switch, and
   suspend. Resident screen content: opt-in, memory only, never written to disk.
   The visible session is not a photo: a ~256 ms poll over the session's own tiles, out-of-context
   WinEvents (destroy, title-change; coalesced into one reconcile) and the display debounce feed
   one pure reconcile — survivors keep their display order, additions go to the end, and the
   selection follows IDENTITY (hwnd + pid, because Windows reuses HWND values): to the moved
   position, else to the nearest previous neighbour. A press-and-release gesture binds its action
   to the identity captured at press-down, so a reconcile under the cursor can never close
   another window.
   GPU: the tiles are already composited by DWM on the GPU (DwmRegisterThumbnail) — 4Tab never
   copies tile content on the CPU; the panel chrome is plain GDI band blits into a layered window
   the compositor itself samples. Direct2D/DXGI would add dependencies and start-up cost for
   near-zero gain, so the only real GPU opportunity (fullscreen capture) stays GDI on a background
   thread, downscaled at capture time.
   Release sweep for 2.00: the frame cache is now reachable from Preferences ("Frame cache",
   same opt-in FullscreenFrames key, tooltip in every catalogue, dropped at once when unchecked);
   /std:c17 rides on <LanguageStandard_C>: the VS 2026 v145 toolset dropped /std:c23 (MSB6011
   on the property, D9002 on the switch) and the code uses no C23-only construct, so one
   setting compiles warning-free on v143 and v145; the shipped default 4Tab.ini is back in
   sync with the code defaults; the FMM dim fill reuses the texture
   allocator's row-memcpy trick; one unreachable branch and a per-overlay GetCapture call are
   gone. No dead symbols: every function has a caller, every global is read.
   Build 2.01: research pass over the open-source switchers (PowerToys' FindMyMouse and its
   composition-driven spotlight, VistaSwitcher's and AltTab Terminator's resident-cache model,
   AltSnap's lean hook callbacks, window-selector's WinEvent-driven MRU) folded into what the
   architecture already had. The hook's throttled Alt-down warm-up now also queues the message-
   free snapshot, so windows that appeared since the last show enter the cache while Alt is
   still travelling to Tab and the show path finds the set ready (window-selector and the
   resident switchers keep the list warm for exactly this reason). Find My Mouse holds the
   1 ms system timer resolution only while the entry zoom runs — once it lands, the tracking
   tick drops to 30 ms and WM_MOUSEMOVE (capture keeps moves flowing over the alpha-0 disk)
   drives the circle at native event rate, so a long spotlight session no longer keeps every
   system timer coarse for nothing; FmmUpdate still no-ops when the cursor has not moved. A
   dim texture heavier than 24 MB (beyond one 4K monitor) is never prebuilt at start-up and
   is freed the moment the spotlight hides instead of lingering a minute — on dual-4K the
   texture cost ~98 MB resident for nothing but instant re-shows. Compatibility floor: the
   shcore import is gone — GetDpiForMonitor (Windows 8.1+) is bound at run time with a
   GetDeviceCaps fallback, and PSAPI_VERSION=1 routes the tooltip's memory counters through
   psapi.dll, which every target back to Vista carries. With no load-time import newer than
   Vista, the same binaries also start on Windows 8, 7 and Vista SP2 and degrade gracefully
   (DWM live previews need Aero/DWM on, per-monitor DPI and Store icons need 8.1+). The
   manifest's Windows 8.1 and 10 supportedOS GUIDs had drifted from the documented values,
   so Windows ignored the declaration — repaired. The tile close glyph falls back from Segoe
   MDL2 Assets (Windows 10+) to Segoe UI's multiplication sign on older systems.
   Build 2.02: the PSAPI_VERSION=1 switch renames the psapi call sites, but the tooltip's
   memory query still spelled the PSAPI_VERSION=2 name K32GetProcessMemoryInfo — C4013 on all
   three architectures and an unresolved external at link time (x86). It calls the classic
   GetProcessMemoryInfo now and psapi.lib is linked explicitly (#pragma comment plus all six
   vcxproj configurations). Compatibility audit of the Windows 8/7/Vista support: every
   run-time-bound API is resolved once at start-up or inside a cached one-shot (shcore DPI,
   InternalGetWindowText, SwitchToThisWindow, SetWindowCompositionAttribute, the shell
   property store, GetApplicationUserModelId, SetProcessInformation, RtlGetVersion,
   IsWow64Process2), so no hot path ever pays a LoadLibrary/GetProcAddress and new Windows
   lose nothing to the fallbacks; psapi.dll is a thin kernel32 forwarder on Windows 7+ and the
   tooltip's memory line is its only call. Release sweep: the write-only g_dispDeb (three
   writes, zero reads) is gone, and the two duplicate-position compactions (SetHotSel, the
   search keystroke path) are one shared helper. README gains the marketing section for 4Tab's
   second job: delivering today's Alt+Tab to Windows 8, 7 and Vista.
   Build 2.03: Find My Mouse no longer breaks the main monitor's taskbar. The spotlight was a
   topmost full-screen window holding the mouse capture, so while it was up every click, hover
   and tooltip went to the overlay instead of the taskbar, and the dismissing click was eaten
   before it could reach Start or the pinned buttons. The window is now input-transparent
   (WS_EX_TRANSPARENT) and owns no input at all; a WH_MOUSE_LL observer — installed on show,
   removed on hide, so the idle program never pays a mouse-hook hop — watches clicks and moves
   without ever eating one: the dismissing click still reaches the taskbar or the desktop
   beneath, and the circle follows the cursor even over the alpha-0 disk, where a layered
   window's WM_MOUSEMOVE never arrives. The keyboard dismiss path is unchanged.
   Build 2.04: release sweep, no behaviour changes. The virtual-screen rect query that Find My
   Mouse made twice (show and idle pre-build) is one FmmVirtualRect helper; the spotlight's
   WM_MOUSEACTIVATE case is gone — an input-transparent window is never hit-tested, so the
   message can never arrive; a fresh session resets the mouse hook's move-throttle stamp, so a
   fast re-trigger cannot swallow its first tracking tick; two stacked FmmShow comments merged.
   No dead symbols, no debug remnants; the structural, catalogue, INI and reconciler checks all
   pass.
   Build 2.05: the panel learns the other inputs and the desktops learn to filter.
   - Win+Tab → 4Tab (the optional Task View replacement): while ReplaceWinTab is on (it is),
     the keyboard hook intercepts Win+Tab, swallows it so the Task View never opens, and shows
     the same panel in the sticky Win-chord session; the Win release is masked through the
     ledger so Start never flashes. The gesture stays Windows' — with the real Task View (or
     the panel) already foreground, Tab passes through untouched. That is what replacing Task
     View means: the full-screen window grid Windows ships for touch and handhelds becomes
     4Tab's panel, controller-ready through the gamepad path below — exactly what the ROG Xbox
     Ally-class handhelds need, where Task View is awkward and the new full-screen launcher is
     where Microsoft is pushing the gesture.
   - Gamepad (RawInput): a controller opens and drives the panel — A commits, B/Start cancel,
     Start opens, D-pad and left stick navigate with 150 ms auto-repeat, LB/RB jump eight tiles,
     X closes and Y minimizes the selected window. HidP_* reads the standard HID usages
     (hid.dll — an XP-era system DLL, no vendor SDK), so any Xbox-layout pad works; the
     RIDEV_INPUTSINK registration on the message window delivers WM_INPUT even under a
     fullscreen game. Everything runs on the UI thread, buttons are edge-triggered there.
   - Virtual desktops, Windows 11 style: the documented shell object IVirtualDesktopManager is
     created on the collector thread and classifies every window once per generation — never on
     the show path, which stays strictly message-free (an RPC to the shell could hang exactly
     like a message to a hung window). Default: only the current desktop's windows, which is
     Windows 11's own Alt+Tab default. VirtualDesktops=1 lists every desktop in MRU order, and
     tiles from another desktop carry a "Desktop N" strip below the thumbnail, like Task View's
     labels; activation still walks to the window's desktop on its own. The class is absent
     before Windows 10 1607 — a failed query reads "unknown", and unknown never hides a tile.
   - Shake to activate: Find My Mouse also fires on a mouse shake, PowerToys' other activation.
     To keep the idle program free of a resident mouse hook, the detector is armed only after
     3 s of total input silence (GetLastInputInfo, polled by a timer) and disarms again once
     movement resumes and reads normal: a shake is a long path inside a 500 ms window with six
     direction reversals, more than any normal gesture produces. The spotlight's WH_MOUSE_LL
     observer and the detector share one hook; FindShake=0 keeps Ctrl-only.
   - Wheel: over a panel, the wheel walks the selection from the hovered tile with proper notch
     accumulation (high-resolution wheels included); over the dim, the wheel resizes the
     spotlight live and the size persists (FmmRadius, 96-dpi px, 0 = PowerToys' default).
   - Memory: one shared DIB pool now serves overlay backbuffers, the Find My Mouse dim texture
     and the fullscreen preview frame — equal-size reacquires after a DPI/topology change are
     pointer swaps instead of free+realloc, the resident set is byte-bounded and evicted
     least-recently-released. The window cache and the collector's scratch buffers grow on
     demand to the real window count instead of assuming MAX_WINDOWS up front.
   - Timing: a QPC micro-chronometer rings show / relayout / collector-pass / snapshot phases;
     double-clicking the About dialog prints last/min/avg/max in µs — regressions are now
     catchable without external instrumentation.
   - Taskbar at any edge (26H2): PanelAnchor=1 pins the panel to the edge that faces away from
     the taskbar instead of centring it in the work area; the edge is read from the AppBar
     windows of the panel's monitor (class + rect, message-free) with ABM_GETTASKBARPOS as the
     primary fallback.
   - Theme signals: ColorPrevalence decides the selection ring — accent while the user shows
     the accent colour on system chrome, the neutral system-switcher ring otherwise — and the
     About/Settings dialogs get dark title bars that follow the theme.
   Build 2.05 fix: hidpi.h needs NTSTATUS, which WIN32_LEAN_AND_MEAN leaves out of windows.h (typedef added
   before the include); FetchRes is declared before its scratch pointer (C2143/C4133); WinInfo gains vdOk;
   HidP_GetValueCaps gets a USHORT length; the RAWINPUT buffer is 8-aligned.
   Sweep pass: the shake detector is rewritten as a streaming stroke counter (the old 14-sample ring
   spanned milliseconds at 1000 Hz and could never see a shake); its 750 ms idle poll now exists only
   while Find My Mouse + shake are on and 4Tab is not paused; Shake sits under Find My Mouse in
   Preferences and follows its enabled state; the tile-tooltip rects refresh after the first frame and
   thumbnails instead of inside the show path; MSIX/Store runs keep the INI in %LOCALAPPDATA%\\4Tab and
   switch the updater and Run-key autostart off; dead DibSlot.tick and three dead locals removed.
   Second sweep: a failed realloc can no longer drop the window cache or overflow it (FastCollect and
   CollectStep clamp to the capacity actually obtained); the tooltip text is built with bounded
   wnsprintfW/StrCatBuffW; the overlay pair is placed with one batched DeferWindowPos that skips an
   unchanged position or size (no DWM surface reallocation on repeated Alt+Tabs); a "paint" ring in the
   About splits RenderFull out of the relayout figure.

   Build 2.10: memory and keys.
   - Growth from 9 to 46 MB over hours was the shared DIB pool, not a handle leak: it kept every
     released surface (each distinct tile count is a new size) up to 96 MB, parked the 4K dim texture
     and the fullscreen preview frame it was supposed to free, and was driven by the UI and the
     collector thread with no lock (two threads could claim one slot and lose a DIB). It is now locked,
     capped at 24 MB of free surfaces, aged out by the watchdog after 20 s idle, and screen-content or
     texture surfaces are discarded at once (DibDiscard). A stray icon from a collector pass that raced
     the cache is destroyed instead of dropped.
   - 0 jumps to the tenth tile (and is its label), after 9; keypad 0 too.
   - Preferences: "Check for updates" sits just above the last-check line and "Check now"; the other
     options close up (Hover/Shake, Frame cache/Replace Win+Tab).
   - The Find My Mouse radius is persisted when the texture is given back, not in FmmHide, so the
     dismiss never waits on an INI write.
   Build 2.10b: shake and dialogs.
   - Shake: the 750 ms idle poll used to DISARM the detector as soon as input flowed, i.e. in the
     middle of the shake it was waiting for (GetLastInputInfo is no longer idle once the mouse
     moves), so a poll landing inside the first ~0.5 s cancelled it. The poll now only arms (and
     resets the detector clean); standing down after plain movement is the hook's job.
   - Dialogs: the Settings tooltip control is tracked and destroyed explicitly (never two per open),
     and the About title font is released from its control before it is deleted.
   README spells out the Task View / handheld story and the 24H2/25H2 Alt+Tab freeze argument.
   Build 2.11: dialogs, Find My Mouse under elevated windows, live titles, leaks.
   - Settings, About and the update/timing TaskDialog are one-at-a-time: they are modal loops that
     keep pumping the message window, so a second tray command nested a second copy on top of the
     first. A repeated request now raises the open one (s_hTrayDlg / s_hInfo).
   - Find My Mouse with Task Manager (or any elevated window) in front: UIPI hides input from the
     low-level hooks, so the double-Ctrl never arrived and the spotlight could not be dismissed.
     A Raw Input sink on the message window is the fallback — keyboard while the feature is enabled,
     mouse moves/clicks only while the spotlight is up — and every raw event a hook already
     delivered is recognised (ring of hook keys) and dropped, so nothing counts twice.
   - Find My Mouse show no longer presents the whole virtual-screen surface (33 MB on 4K) after the
     first time: the window keeps its last frame, only the old and the new circle are presented.
   - Live titles: the snapshot overwrote retitled windows silently and then cleared every dirty flag,
     so a title change never reached the panel. It now flags the tile; the poll repaints dirty tiles.
     A collector WM_APP_ASYNC that found nothing new no longer forces a full relayout.
   - Perceived speed: the display-mode query (a driver round trip per monitor, on every show and
     every 256 ms poll) runs only for monitors a window actually covers; a full repaint no longer
     keys every tile twice.
   - Leaks: the font selected in an overlay's backbuffer DC could not be deleted when fonts were
     rebuilt (one GDI font per theme/DPI change); the shake detector's mouse hook survived Exit;
     shcore.dll is loaded from System32 only and a failed load is no longer dereferenced.
   - TaskbarEdgeCb asks for the class name once per window.
   Build 2.12: perceived latency, activation reliability, backdrop parity with OmniTab.
   - Backdrop (OmniTab): acrylic NC-activate pulse immediately before paint+show; solid forces
     DWMSBT_NONE. Backgrounds stay on the panel host, not a full-screen dim.
   - Activation (AltTabio #77): unlock FG once; no synthetic Alt while the hook holds physical Alt.
   - Icons (AltTabio #79/#81): after the first WM_GETICON timeout, use a non-generic class icon.
   - Show path: second BltOverlay only when surfaces are shown; FmmHide hides first for speed.
   Build 2.13: memory, GDI leaks, idle trim, icon/stock caching.
   - FmmFree: deselect the DIB from its DC before DeleteDC/DibDiscard (GDI could retain the
     surface across many spotlight sessions and look like a growing memory leak).
   - shcore.dll: HMODULE kept in g_hShcore and FreeLibrary on process exit (was LoadLibrary without free).
   - HideSwitcher: DibPoolAge after FreeBackbuffer so free DIBs past the idle age leave sooner.
   - FreeBackbuffer: release surfaces ≥1.5 MP on hide (~6 MB); small panels stay warm for re-show.
   - ClassIconOf / GetWinIcon: cache the shared IDI_APPLICATION stock icon (never DestroyIcon).
   Build 2.14: AltTabio #79/#81/#77 depth pass — icons under load, FG without taskbar flash.
   - CollectStep prioritises windows without a class icon (HasClassIcon) so WM_SETICON-only
     tiles are not starved when a busy class-icon peer burns the collector budget (AltTabio #81).
   - GetWinIcon reports blank timeouts; the first leaves haveIcon clear (retry next pass), the
     second locks the class/stock fallback (two consecutive blanks = cooldown).
   - SwitchToWindow: pull FG onto the message window first while the panel is up, then the
     target; AttachThreadInput never attaches to the target's thread (hung target would park
     past LowLevelHooksTimeout).
   Build 2.15: full audit — FreeWinCache leak, collector race, TileIcon hot path.
   - FreeWinCache destroyed neither owned Store-app icons nor took the CS: on Exit, GDI icon
     handles leaked until process death, and a collector pass that outlived the 200 ms join
     could touch freed g_win. Now under g_csWin: DestroyIcon(ownIcon), ClearThumbs, then free.
   - CollectStep merge aborts safely if g_win is already NULL (shutdown race).
   - TileIcon caches IDI_APPLICATION (hot paint path; was LoadIconW per tile without icon).
   Build 2.16: pass 2–4 — dialogs, FastCollect O(n), updater stuck-flag, cleanup.
   - ForceForeground: AttachThreadInput only if the current FG window is not hung (same
     LowLevelHooksTimeout rule as SwitchToWindow); dialogs no longer risk parking the UI thread.
   - FastCollect: open-addressing HWND→index map (HMAP=512) + live[] flags; match and drop
     paths are O(n) instead of O(n²) nested scans over the persistent cache.
   - BltOverlay: kept as BitBlt into the color-keyed layered front (UpdateLayeredWindow would
     force a full-surface alpha path and larger working set; measured risk not worth it).
   - UpdThreadProc: if PostMessage to the notify window fails, clear s_upd.bRunning so a
     destroyed window cannot leave UpdateCheck permanently stuck (4TabUpdate.c).
   - WM_DESTROY: indentation/order cleanup of the teardown sequence.
   Build 2.17: FMM per-monitor, deferred thumbs, aggressive large-texture free.
   - Find My Mouse: one layered window + DIB per physical monitor (no virtual-screen
     bounding-box texture). Memory ≈ sum of monitors; presents are local; a circle that
     crosses a bezel simply appears in both surfaces. FMM_TEXTURE_KEEP lowered to 12 MB.
   - FmmHide frees the whole set when total resident bytes exceed the keep budget (was only
     the single virtual texture size check).
   - Alt-Tab: RevealAllThumbs deferred via WM_APP_THUMBS so the first composed frame shows
     chrome (icons/titles) before DWM thumbnail registration cost.
   Build 2.18: FMM multi-mon correctness.
   - FmmShow presents every monitor before any ShowWindow (no one-monitor-ahead flash).
   - WM_DISPLAYCHANGE dismisses FMM and frees per-monitor DIBs (old sizes are invalid).
   - FmmFillDim clamps to the texture (never writes past the DIB).
   - FmmHide kills TM_FMMFREE before the free-or-rearm choice.
   - FmmWheel restored (lost in the 2.17 multi-mon rewrite; C4013/LNK2001).
   Build 2.19: release polish.
   - FmmMon.surf removed (write-only; never read).
   - StopCollector always CloseHandle's the collector thread (timeout path no longer leaks
     the HANDLE).
*/


#include "4Tab.h"
#include "4TabUpdate.h"
#include <commctrl.h>                /* tile tooltips: TOOLTIPS_CLASS, TTN_GETDISPINFO */
#include <math.h>                   /* sqrt: the spotlight's per-row circle extents */
#include <mmsystem.h>               /* timeBeginPeriod: full frame rate for the FMM zoom (LEAN_AND_MEAN drops it) */
#include <psapi.h>                   /* GetProcessMemoryInfo (PSAPI_VERSION=1): the tooltip's memory line */
#include <wtsapi32.h>                /* session lock / disconnect: the frame cache is dropped */
#ifndef _NTDEF_
#ifndef NTSTATUS
typedef LONG NTSTATUS;               /* hidpi.h needs it; WIN32_LEAN_AND_MEAN leaves it out of windows.h */
#endif
#endif
#include <hidusage.h>                /* gamepad usages (HID_USAGE_PAGE_GENERIC, HATSWITCH) */
#include <hidpi.h>                   /* HidP_*: parse raw gamepad reports without vendor SDKs */
#include <malloc.h>                  /* _aligned_malloc/_aligned_realloc: the grown window cache */

#pragma comment(lib, "user32.lib")
#pragma comment(lib, "winmm.lib")
#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "shlwapi.lib")
#pragma comment(lib, "dwmapi.lib")
#pragma comment(lib, "wtsapi32.lib")
#pragma comment(lib, "psapi.lib")   /* PSAPI_VERSION=1 routes GetProcessMemoryInfo through psapi.dll (since XP) */
#pragma comment(lib, "advapi32.lib")
#pragma comment(lib, "ole32.lib")   /* shcore is NOT linked: GetDpiForMonitor is bound at run time
                                          (see MonitorDpi) so the binary keeps no 8.1+ load-time import */
#pragma comment(lib, "uuid.lib")
#pragma comment(lib, "comctl32.lib")   /* TaskDialogIndirect: the update result dialog */
#pragma comment(lib, "hid.lib")     /* hid.dll ships since XP: HidP_* parse the gamepad's raw HID reports */

#define W2(x) L##x
#define W1(x) W2(x)

#if defined(_M_ARM64) || defined(__aarch64__)
#define APP_ARCH L"ARM64"
#elif defined(_M_X64) || defined(__x86_64__)
#define APP_ARCH L"x64"
#else
#define APP_ARCH L"x86"
#endif

/* ---- per-architecture tuning (x86 / x64 / ARM64) ----
   The hot paths are Win32/DWM/GDI syscalls, which dominate any codegen difference, so the
   per-arch work is deliberately small and factual:
   - x64/ARM64: the big sequential tables (window cache, snapshot scratch buffers) are 64-byte
     aligned so the snapshot copy walks whole cache lines. On x86 it buys nothing and is skipped.
   - all architectures: Sc() replaces the MulDiv library call with bounded 32-bit math, the
     flags shared with the keyboard hook go through volatile/Interlocked accesses, and no struct
     is packed in a way that would create unaligned 64-bit accesses.
   - The toolset covers the rest: /O2 + /GL + /LTCG per platform in the vcxproj, SSE2 baseline
     on x86, native load/store pairing on ARM64. Hand-written SIMD would not help: the pixel
     work lives in DWM and GDI, not in this code. */
#if defined(_MSC_VER) && (defined(_M_X64) || defined(_M_ARM64))
#define CACHEALIGN __declspec(align(64))
#else
#define CACHEALIGN
#endif

#define TM_POLL         1
#define TM_REFRESH      2
#define TM_FMMFREE      3                  /* frees the Find My Mouse texture after an idle spell */
#define TM_FMMTRACK     4                  /* FMM circle follow: on the msg window so it always pumps */
#define TM_WATCHDOG     5                  /* Alt state / hook-alive check (was on the old hook thread) */
#define TM_DISPDEB      6                  /* display-change burst: one relayout once it settles */
#define TM_SHAKEARM     7                  /* arms/disarms the shake detector from input-idle polls */
#define TM_GAMEPAD      8                  /* stick / D-pad auto-repeat while the panel is open */
#define WATCHDOG_MS     500                /* hook-thread watchdog: Alt state check interval */
#define HOOK_BUDGET_MS  200                /* everything on the hook's thread parks it at most this
                                              long: since Windows 7 a LL callback over
                                              LowLevelHooksTimeout is silently removed, and joins
                                              on the hook thread count too (the PowerToys rule) */
#define KEY_COLOR       RGB(255, 0, 255)   /* transparent colour of the front window */
#define RING_INFLATE(dpi) (Sc(RING_GAP_D + RING_DARK_D + RING_W_D, dpi) + 3)  /* tile clear-out margin */
#define COLLECT_BUDGET_MS 150              /* collector-thread budget per pass (ms) */
#define TITLE_TIMEOUT_MS  40               /* collector: WM_GETTEXT timeout per window (ms) */
#define ICON_TIMEOUT_MS   10               /* collector: WM_GETICON timeout per attempt (ms) */
#define AUMID_ICON_PX     48               /* shell icon size fetched for Store apps (64 on high-dpi) */
#define HK_MAGIC        ((ULONG_PTR)0x54414234)   /* marker on our own injected input */

/* DWM attributes newer than some SDKs */
#define K_DWM_TRANSITIONS   3
#define K_DWM_DARK          20
#define K_DWM_CORNER        33
#define K_DWM_BACKDROP      38

typedef struct { int AccentState, AccentFlags; DWORD GradientColor; int AnimationId; } ACCENTPOLICY;
typedef struct { int Attribute; PVOID Data; ULONG DataSize; } WCADATA;
typedef BOOL (WINAPI *PFN_SetWCA)(HWND, WCADATA*);
typedef void (WINAPI *PFN_SwitchToThisWindow)(HWND, BOOL);
typedef BOOL (WINAPI *PFN_IsWow64Process2)(HANDLE, USHORT*, USHORT*);
typedef LONG (WINAPI *PFN_RtlGetVersion)(OSVERSIONINFOW*);
typedef int  (WINAPI *PFN_InternalGetWindowText)(HWND, LPWSTR, int);
typedef LONG (WINAPI *PFN_GetAppUserModelId)(HANDLE, UINT32*, PWSTR);
typedef BOOL (WINAPI *PFN_SetProcessInformation)(HANDLE, int, LPVOID, DWORD);
typedef HRESULT (WINAPI *PFN_GetDpiForMon)(HMONITOR, UINT, UINT*, UINT*);   /* shcore.dll, Windows 8.1+: run-time bound */
static PFN_GetDpiForMon pGetDpiMon;
static HMODULE g_hShcore;                 /* LoadLibraryEx of shcore.dll — FreeLibrary on exit */

typedef struct { int cw, ch, cols, rows, pw, ph, ox, oy; } Layout;

/* ---- OS-version compatibility (the binaries run from Windows Vista SP2 up) ----
   The load-time import set must stay free of anything newer than Vista; every later API is
   bound at run time with a graceful fallback (the PFN_* + GetProcAddress pattern above). The
   two remaining culprits were shcore.dll's GetDpiForMonitor (8.1+) — now run-time bound — and
   the PSAPI_VERSION=2 import of K32GetProcessMemoryInfo from kernel32 (Windows 7+); the
   project now sets PSAPI_VERSION=1, so the very same call imports GetProcessMemoryInfo from
   psapi.dll, present since Windows XP. What older systems lose is deliberate and small:
   per-monitor DPI (system DPI answers instead), Store app icons and the Acrylic/Mica/DWM-
   attribute calls that fail SUCCEEDED() guards, and the Segoe MDL2 Assets glyph font. */

/* effective DPI of a monitor. GetDpiForMonitor answers on Windows 8.1+; the GetDeviceCaps
   fallback (the system's LOGPIXELSX) keeps Windows 8 / 7 / Vista at the correct system-scaled
   size instead of failing. 96 is the floor answer. */
static UINT MonitorDpi(HMONITOR hMon)
{
    UINT dx = 0, dy = 0;
    HDC dc;
    if (pGetDpiMon && SUCCEEDED(pGetDpiMon(hMon, 0 /* MDT_EFFECTIVE_DPI */, &dx, &dy)) && dx) return dx;
    dc = GetDC(NULL);
    dx = dc ? (UINT)GetDeviceCaps(dc, LOGPIXELSX) : 96;
    if (dc) ReleaseDC(NULL, dc);
    return dx ? dx : 96;
}

/* the running Windows build number (RtlGetVersion — the honest version API): -1 when it cannot
   answer. Gates Windows 10+ only conveniences such as the Segoe MDL2 Assets glyph font. */
static int OsBuild(void)
{
    static int s_build = -1;
    static BYTE s_done;
    if (!s_done) {
        PFN_RtlGetVersion p = (PFN_RtlGetVersion)GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "RtlGetVersion");
        OSVERSIONINFOW vi;
        s_done = 1;
        ZeroMemory(&vi, sizeof(vi));
        vi.dwOSVersionInfoSize = sizeof(vi);
        if (p && p(&vi) == 0) s_build = (int)vi.dwBuildNumber;
    }
    return s_build;
}

/* the tile close glyph: U+E8BB lives in Segoe MDL2 Assets (Windows 10+); older systems draw
   the multiplication sign U+00D7, which Segoe UI has carried since Vista */
static const WCHAR s_glyphMdl[]   = { 0xE8BB, 0 };
static const WCHAR s_glyphPlain[] = { 0xD7, 0 };
static LPCWSTR CloseGlyph(void) { return OsBuild() >= 10240 ? s_glyphMdl : s_glyphPlain; }
static int CloseGlyphIsMdl(void) { return OsBuild() >= 10240; }

typedef struct {
    HWND hBack, hFront;
    HMONITOR hMon;
    RECT rcWork;
    int dpi, backKind;          /* backKind: 0 alpha, 1 opaque, 2 system backdrop, 3 accent */
    int cnt, tracking;
    Layout L;
    short list[MAX_WINDOWS];    /* position -> index into g_tile */
    short jOf[MAX_WINDOWS];     /* index into g_tile -> position, or -1 */
    RECT  tr[MAX_WINDOWS];
    BYTE  dirty[MAX_WINDOWS];
    BYTE  noThumb[MAX_WINDOWS]; /* DWM gave no thumbnail: draw the app icon centred */
    HDC hdc; HBITMAP hbm, hbmOld; int bw, bh;
    HFONT fTitle, fSmall, fSearch, fGlyph; int fontDpi;
    HPEN penAccent, penDark;            /* cached selection ring, rebuilt with the theme */
    int penEpoch;
    HWND hTip; int tipTools;            /* one tooltip tool per tile, text via TTN_GETDISPINFO */
} Overlay;

typedef struct {
    HMONITOR hMon; RECT rcWork; RECT rcMon; int dpi;
    int taskEdge;                       /* edge hosting a taskbar: 0 top, 1 bottom, 2 left, 3 right,
                                           -1 unknown yet (PanelAnchor's opposite-edge pinning) */
    DWORD modeW, modeH;                 /* desktop (registry) mode: the baseline the fullscreen
                                           classifier compares the live mode against */
    WCHAR dev[32];                      /* display device for EnumDisplaySettingsExW */
} MonInfo;

typedef struct {
    int light;
    COLORREF panel, tileSel, tileUnsel, stroke, text, textDim, accent, thumbStroke;
    COLORREF ring;                      /* selection ring: accent when ColorPrevalence, else neutral */
    HBRUSH bPanel, bSel, bUnsel, bClose, bThumb;
} Theme;

static HINSTANCE g_hInst;
static HWND      g_hMsgWnd;
static DWORD     g_dwPid;               /* our own process id, read once: CanBeTile runs for every window */
static int       g_fmmUser;             /* Find My Mouse spotlight radius, 96-dpi px (FmmRadius; 0 = default) */
static Settings  g_cfg = { 0, 1, 1, 0, 0, 0, 0, 1, 0, 1, 1, 0, 1, 0, 0, L"" };
static WCHAR     g_szIniPath[MAX_PATH], g_szExeDir[MAX_PATH];
static NOTIFYICONDATAW g_nid;
static HICON     g_hIconNrm, g_hIconGray;   /* tray icon and its desaturated paused twin */
static int       g_bTray;
static UINT      g_uTaskbarCreated;
static PFN_SwitchToThisWindow pSwitchToThisWindow;
static PFN_SetWCA pSetWCA;
static PFN_InternalGetWindowText pIntTitle;   /* user32, undocumented but stable since NT: message-free caption */
static PFN_GetAppUserModelId pGetAumidProc;   /* kernel32: AUMID of a packaged process */

static volatile LONG g_bVisible;
static int       g_iSelected, g_iHot, g_bHotX, g_iActiveMon, g_bBigIcons, g_nRefresh;
static int       g_cWin, g_cTile, g_cMon, g_cOv;
static int       g_monDirty = 1;        /* re-enumerate monitors after display topology change */
/* collector fetch ticket: what a window still needs, moved up here so the heap scratch buffers
   above can carry it (the type used to be declared next to the collector code) */
#define NEED_TITLE  1
#define NEED_ICON   2
#define NEED_VD     4

/* virtual-desktop classification (Build 2.05) */
#define VD_UNKNOWN  0
#define VD_CURRENT  1
#define VD_OTHER    2

typedef struct {
    HWND   h;
    int    need, tOk, ownIcon, aumidMiss, iconTimed;
    WCHAR  title[MAX_TITLE];
    HICON  icon;
    BYTE   vd;                         /* 0 query failed / API absent, else VD_CURRENT/VD_OTHER */
    BYTE   vdOk;                       /* the desktop id came with it */
    GUID   vdId;
} FetchRes;

/* ---- window cache: heap, grown on demand to the real window count (Build 2.05) ----
   g_win and its FastCollect rebuild buffer used to be fixed MAX_WINDOWS arrays (~560 KB of
   always-resident statics for a machine with twenty windows open). Both now grow lazily —
   start at 64, double up to MAX_WINDOWS, aligned 64 so the cache-line walk the snapshot does
   on x64/ARM64 keeps its alignment — and the collector's fetch scratch grows the same way.
   Capacity never shrinks mid-session (no realloc on the hot path); FreeWinCache returns it
   all at shutdown. */
static WinInfo*  g_win;                 /* CACHEALIGN: _aligned_malloc(64) keeps the base 64-aligned */
static WinInfo*  s_nwScratch;           /* FastCollect's rebuild buffer, same capacity as g_win */
static FetchRes* s_resScratch;          /* CollectStep's fetch buffer, grows with the work list */
static int       g_capWin, s_capRes;
static int       g_tile[MAX_WINDOWS];


/* grow the cache + rebuild buffer to hold n entries (max MAX_WINDOWS); the callers hold
   g_csWin or run before the collector starts, so the realloc never races a reader */
static void EnsureWinCap(int n)
{
    int nc;
    if (n <= g_capWin) return;
    nc = g_capWin ? g_capWin * 2 : 64;
    while (nc < n) nc *= 2;
    if (nc > MAX_WINDOWS) nc = MAX_WINDOWS;
    {                                             /* temporaries: a failed realloc must never drop the old block */
        WinInfo* a = (WinInfo*)_aligned_realloc(g_win, sizeof(WinInfo) * (size_t)nc, 64);
        WinInfo* b;
        if (a) g_win = a;
        else return;                              /* old buffers stay valid at the old capacity */
        b = (WinInfo*)_aligned_realloc(s_nwScratch, sizeof(WinInfo) * (size_t)nc, 64);
        if (b) { s_nwScratch = b; g_capWin = nc; }
    }
}

static void EnsureResCap(int n)
{
    int nc;
    if (n <= s_capRes) return;
    nc = s_capRes ? s_capRes * 2 : 64;
    while (nc < n) nc *= 2;
    if (nc > MAX_WINDOWS) nc = MAX_WINDOWS;
    {
        FetchRes* a = (FetchRes*)_aligned_realloc(s_resScratch, sizeof(FetchRes) * (size_t)nc, 64);
        if (a) { s_resScratch = a; s_capRes = nc; }
    }
}

/* shutdown: everything the caches grew goes back to the heap */
/* FreeWinCache defined after ClearThumbs (needs g_csWin + ClearThumbs) */


static MonInfo   g_mons[MAX_MONITORS];
static Overlay   g_ov[MAX_MONITORS];
static WCHAR     g_szSearch[MAX_SEARCH];
static POINT     g_ptMouse;
static Theme     g_th;
static int       g_themeEpoch;          /* bumped by BuildTheme: pens tied to the epoch */
static int       g_sysLight, g_sysHc, g_sysCp;   /* the system theme BuildTheme saw: a change is detected at every show */
static COLORREF  g_sysAcc1, g_sysAcc2;
static HBRUSH    g_brKey;
static int       g_pressP = -1, g_pressX;
static int       g_themeDirty = 1;      /* rebuild the theme at the next show */
static int       g_bAltShown;           /* panel was opened by the Alt+Tab hotkey */
static HWND      g_hFgAtShow;           /* foreground window when the tray opened the panel */

/* ---- live session + fullscreen (Build 2.00) ----
   The visible session is reconciled in place from three sources: a ~256 ms poll on the message
   window's timer, out-of-context WinEvents for destroy / title-change (coalesced into one
   reconcile), and a debounced display-change burst. Selection follows identity (hwnd + pid),
   never the index. Fullscreen windows are classified per monitor: borderless (DWM composes, the
   thumbnail works) vs a monitor running a foreign mode (exclusive fullscreen — no redirection
   surface to sample, so the thumbnail would be black). An opt-in frame cache keeps ONE small
   in-memory frame of the covering foreground, captured by the collector thread, never on disk. */
static BYTE      g_monModeDiff[MAX_MONITORS];   /* monitor currently in a foreign (fullscreen) mode */
static UINT      g_pollTicks;                   /* 60 Hz poll counter → ~256 ms session cadence */
static volatile LONG g_reconQ;                   /* a WM_APP_RECONCILE is already queued */
static HWINEVENTHOOK g_hWinEvtD, g_hWinEvtN;     /* destroy / name-change watchers, registered while visible */
static WinIdent  g_pressId;                     /* the pressed tile's window: actions bind to identity */
static WinIdent  g_fsReq;                       /* UI → collector: capture this fullscreen foreground */
static WinIdent  g_fsId;                        /* identity of the cached frame */
static HBITMAP   g_fsHbm;                       /* the frame itself: a small 32-bpp DIB section */
static int       g_fsW, g_fsH;
#define FS_FRAME_MAX_W  480                     /* cached frame width cap: ≈ 500 KB of resident memory */

/* collector thread: titles/icons/exe are fetched off the critical path */
static CRITICAL_SECTION g_csWin;
static HANDLE    g_hColThread, g_hColWake;
static volatile LONG g_bRun = 1;
static volatile LONG g_bShuttingDown;
static volatile LONG g_colGen = 1;      /* bumped at every show: titles fetched under an older generation are refreshed */

static TrPair    g_tr[MAX_TR];
static int       g_cTr;

/* state shared with the keyboard hook (read from the LL callback, written from UI) */
static volatile LONG g_hkActive, g_hkSearch, g_hkMenu, g_hkAlt, g_hkAteUp;
                                  /* g_hkAteUp: our hook consumed an Alt-up the system never saw */
static volatile LONG g_hkVis;           /* 1 while the panel is visible (Alt+Tab or tray) */
static volatile LONG g_bFmmOn;          /* Find My Mouse spotlight is on screen */
static HHOOK     g_hHook;                 /* WH_KEYBOARD_LL on the UI thread (same as g_hMsgWnd) */

/* ---- chord ledger ----
   One explicit session state answers "what is the switcher doing right now" instead of a pile of
   independent flags; the volatile flags above stay as the hook's fast-path view and are derived
   at every transition. Hook, pump, watchdog, timers and dialogs all run on the UI thread, so a
   plain int is safe. */
typedef enum {
    SESSION_IDLE = 0,            /* no chord: the hook is pass-through */
    SESSION_ALT_ARMED,           /* an Alt is down, Tab not yet seen */
    SESSION_ALT_TAB_TRANSIENT,   /* Alt+Tab claimed: quick tap or panel, decided by the Alt-up */
    SESSION_ALT_TAB_LATCHED,     /* panel visible, Alt held: each new Tab cycles */
    SESSION_CTRL_ALT_TAB_STICKY, /* Ctrl+Alt+Tab: sticky panel, survives the Alt release */
    SESSION_WIN_TAB_STICKY,      /* Win+Tab: sticky panel, Win masked */
    SESSION_MENU,                /* tile context menu open above the session's base state */
    SESSION_REPLAY               /* teardown in flight: the ledger is being balanced */
} SESSION_STATE;
static SESSION_STATE g_session;
static SESSION_STATE g_sessionBase;       /* what SESSION_MENU returns to */
/* Keys the hook consumed and the system never saw, in consumption order. Teardown balances
   exactly these and nothing else: a Shift held since before the chord, or an AltGr, went through
   untouched and must stay that way (suppression by entry order). The swallowed Alt-up is not
   logged here — its balance is the g_hkAteUp flag and RepairAltState owns it. */
typedef enum { LED_TAB = 1, LED_WINMASK = 2 } LEDGER_EVENT;
static struct { BYTE ev; WORD vk; } g_ledg[16];
static int       g_cLedg;

static LRESULT CALLBACK MsgWndProc(HWND, UINT, WPARAM, LPARAM);
static LRESULT CALLBACK OverlayProc(HWND, UINT, WPARAM, LPARAM);
static LRESULT CALLBACK BackdropProc(HWND, UINT, WPARAM, LPARAM);
static LRESULT CALLBACK FmmProc(HWND, UINT, WPARAM, LPARAM);
static LRESULT CALLBACK FmmMouseProc(int, WPARAM, LPARAM);
static LRESULT CALLBACK LLKeyboardProc(int, WPARAM, LPARAM);
static INT_PTR CALLBACK AboutProc(HWND, UINT, WPARAM, LPARAM);
static INT_PTR CALLBACK PrefsProc(HWND, UINT, WPARAM, LPARAM);
static void HideSwitcher(int doSwitch);
static void RelayoutAll(void);
static void ShowSwitcher(int dir, int how);
static void RenderFull(const Overlay* o);
static void FsFrameCapture(void);                 /* collector's fullscreen frame step */
static HBITMAP DibAcquire(int w, int h, void** bits);   /* shared 32-bpp DIB pool (Build 2.05) */
static void DibRelease(HBITMAP hbm);
static void DibDiscard(HBITMAP hbm);
static void DibPoolAge(int all);
static void EnsureWinCap(int n);                  /* window cache grows to the real window count */
static void FreeWinCache(void);
static void ClearThumbs(WinInfo* w);
static int  TaskbarEdgeFor(int m);                /* which edge of a monitor hosts its taskbar */
static void MouseHookUpdate(void);                /* one WH_MOUSE_LL for FMM tracking + shake */
static void ShakeMove(const MSLLHOOKSTRUCT* m);   /* shake detector: one observed move tick */
static void ShakeArmTick(void);                   /* arm the shake detector on input silence */
static void ShakeReset(void);
static void ShakeTimerSync(void);                 /* run the idle poll only while the shake feature can fire */
static int  TileVdTag(const WinInfo* w);          /* does this tile carry the "Desktop N" strip */
static void GamepadRegister(void);                /* RawInput sink on the message window */
static void GamepadShutdown(void);
static void GamepadInput(const RAWINPUT* ri);     /* WM_INPUT: HID report → panel actions */
static void GamepadNav(int dir);
static void PerfReport(HWND owner);               /* About double-click: µs per phase */

/* Scale a design-pixel length by the monitor DPI. MulDiv's 64-bit intermediate is not needed:
   every input is bounded (<= ~500 dp, dpi <= 480), so one 32-bit imul plus a rounded division
   is exact — a single instruction sequence on x86, x64 and ARM64, no library call. */
#if defined(_MSC_VER) && !defined(__clang__)
#define SC_INLINE __forceinline
#else
#define SC_INLINE inline
#endif
static SC_INLINE int Sc(int v, int dpi) { return (v * dpi + 48) / 96; }

/* ---- µs chronometer (Build 2.05) ----
   QueryPerformanceCounter rings for the phases whose regressions a stopwatch cannot see:
   show (snapshot + rebuild + first painted frame), relayout (one overlay pass), the collector
   pass and the message-free snapshot itself. Running last/min/avg/max statistics live on the
   UI thread (show, relayout) or the collector thread (its two) — never shared across threads.
   The About dialog prints them on a double click, so latency work needs no external tooling. */
typedef struct { DWORD n; double last, min, max, sum; } PerfRing;
static PerfRing g_perfShow, g_perfLayout, g_perfPaint, g_perfCollect, g_perfSnap;
static LARGE_INTEGER g_perfQpf;                    /* counter frequency, queried once */
static void PerfBegin(LARGE_INTEGER* t) { QueryPerformanceCounter(t); }
static void PerfEnd(PerfRing* r, const LARGE_INTEGER* t)
{
    LARGE_INTEGER e;
    double us;
    QueryPerformanceCounter(&e);
    if (!g_perfQpf.QuadPart) QueryPerformanceFrequency(&g_perfQpf);
    us = (double)(e.QuadPart - t->QuadPart) * 1000000.0 / (double)g_perfQpf.QuadPart;
    if (!r->n || us < r->min) r->min = us;
    if (!r->n || us > r->max) r->max = us;
    r->sum += us;
    r->last = us;
    r->n++;
}
/* PerfReport is defined next to TaskInfo, the dialog it prints into (About double click) */
/* ---- i18n ---- */
static void LangListCatalogs(WCHAR codes[][8], int* pCount)
{
    *pCount = 0;
    WCHAR pat[MAX_PATH];
    PathCombineW(pat, g_szExeDir, L"4Tab-*.ini");
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW(pat, &fd);
    if (h == INVALID_HANDLE_VALUE) return;
    do {
        WCHAR* p = fd.cFileName;
        if (_wcsnicmp(p, L"4Tab-", 5)) continue;
        WCHAR* dot = wcsrchr(p, L'.');
        if (!dot || lstrcmpiW(dot, L".ini")) continue;
        int n = (int)(dot - (p + 5));
        if (n < 2 || n > 6 || *pCount >= MAX_LANGS) continue;
        lstrcpynW(codes[*pCount], p + 5, n + 1);
        (*pCount)++;
    } while (FindNextFileW(h, &fd));
    FindClose(h);
}

static void LangReload(void)
{
    WCHAR lang[16] = L"", path[MAX_PATH];
    static WCHAR buf[16384];
    WCHAR* p;
    g_cTr = 0;
    if (!lstrcmpiW(g_cfg.lang, L"en")) return;
    if (g_cfg.lang[0] && lstrcmpiW(g_cfg.lang, L"auto"))
        lstrcpynW(lang, g_cfg.lang, 16);
    else {
        switch (PRIMARYLANGID(GetUserDefaultUILanguage())) {
        case LANG_SPANISH:    lstrcpyW(lang, L"es"); break;
        case LANG_FRENCH:     lstrcpyW(lang, L"fr"); break;
        case LANG_GERMAN:     lstrcpyW(lang, L"de"); break;
        case LANG_ITALIAN:    lstrcpyW(lang, L"it"); break;
        case LANG_PORTUGUESE: lstrcpyW(lang, L"pt"); break;
        case LANG_DUTCH:      lstrcpyW(lang, L"nl"); break;
        case LANG_RUSSIAN:    lstrcpyW(lang, L"ru"); break;
        case LANG_JAPANESE:   lstrcpyW(lang, L"ja"); break;
        case LANG_KOREAN:     lstrcpyW(lang, L"ko"); break;
        case LANG_CHINESE:    lstrcpyW(lang, L"zh"); break;
        }
    }
    if (!lang[0]) return;
    PathCombineW(path, g_szExeDir, L"4Tab-");
    lstrcatW(path, lang); lstrcatW(path, L".ini");
    if (!GetPrivateProfileSectionW(L"UI", buf, 16384, path)) return;
    for (p = buf; *p && g_cTr < MAX_TR; p += lstrlenW(p) + 1) {
        WCHAR* eq = wcschr(p, L'=');
        if (!eq || eq == p) continue;
        *eq = 0;
        lstrcpynW(g_tr[g_cTr].eng, p, 128);
        lstrcpynW(g_tr[g_cTr].tr, eq + 1, 256);
        g_cTr++;
    }
}

static LPCWSTR Tr(LPCWSTR eng)
{
    int i;
    for (i = 0; i < g_cTr; i++)
        if (!lstrcmpW(g_tr[i].eng, eng)) return g_tr[i].tr;
    return eng;
}

static void LangDialog(HWND hDlg)
{
    WCHAR t[256];
    HWND c;
    for (c = GetWindow(hDlg, GW_CHILD); c; c = GetWindow(c, GW_HWNDNEXT))
        if (GetWindowTextW(c, t, 256) > 0) {
            LPCWSTR tr = Tr(t);
            if (tr != t) SetWindowTextW(c, tr);
        }
    if (GetWindowTextW(hDlg, t, 256) > 0) {
        LPCWSTR tr = Tr(t);
        if (tr != t) SetWindowTextW(hDlg, tr);
    }
}

/* ---- settings ---- */
/* MSIX / Store: the package directory is read-only, so the settings live in %LOCALAPPDATA%\4Tab
   (the catalogues are only read and stay next to the EXE); the self-updater and the Run-key
   autostart are off there — the Store updates the package and the manifest's startupTask
   handles the sign-in launch. Detection is run-time bound (Windows 8+ kernel32). */
static BYTE g_bPackaged;

static void BuildIniPath(void)
{
    typedef LONG (WINAPI* PFN_GCPFN)(UINT32*, PWSTR);
    PFN_GCPFN pf = (PFN_GCPFN)GetProcAddress(GetModuleHandleW(L"kernel32.dll"), "GetCurrentPackageFullName");
    UINT32 n = 0;
    GetModuleFileNameW(NULL, g_szExeDir, MAX_PATH);
    PathRemoveFileSpecW(g_szExeDir);
    PathCombineW(g_szIniPath, g_szExeDir, INI_NAME);
    g_bPackaged = (BYTE)(pf && pf(&n, NULL) == ERROR_INSUFFICIENT_BUFFER);
    if (g_bPackaged) {
        WCHAR dir[MAX_PATH];
        DWORD len = GetEnvironmentVariableW(L"LOCALAPPDATA", dir, MAX_PATH);
        if (len && len < MAX_PATH - 16) {
            PathAppendW(dir, L"4Tab");
            CreateDirectoryW(dir, NULL);
            PathCombineW(g_szIniPath, dir, INI_NAME);
        }
    }
}

static int IniInt(LPCWSTR key, int def, int hi)
{
    int v = (int)GetPrivateProfileIntW(L"Settings", key, def, g_szIniPath);
    return v < 0 || v > hi ? def : v;
}

static void LoadSettings(void)
{
    g_cfg.showOnAllMonitors = IniInt(L"ShowOnAllMonitors", 0, 1);
    g_cfg.activeIsCursor    = IniInt(L"ActiveIsCursor", 1, 1);
    g_cfg.onlyOnThisMonitor = IniInt(L"OnlyOnThisMonitor", 1, 1);
    g_cfg.startWithWindows  = IniInt(L"StartWithWindows", 0, 1);
    g_cfg.background        = IniInt(L"Background", 0, 2);
    g_cfg.colours           = IniInt(L"Colours", 0, 2);
    g_cfg.updates           = IniInt(L"UpdateCheck", 1, 1);
    g_cfg.findMouse         = IniInt(L"FindMyMouse", 0, 1);
    g_cfg.selectOnHover     = IniInt(L"SelectOnHover", 1, 1);
    g_cfg.replaceWinTab     = IniInt(L"ReplaceWinTab", 1, 1);
    g_cfg.fullFrames        = IniInt(L"FullscreenFrames", 0, 1);   /* opt-in: resident frame of a fullscreen foreground */
    g_cfg.findShake         = IniInt(L"FindShake", 1, 1);          /* PowerToys' other activation: shake the mouse */
    g_cfg.vdMode            = IniInt(L"VirtualDesktops", 0, 1);    /* 0 = current desktop only, like Windows 11's Alt+Tab */
    g_cfg.panelAnchor       = IniInt(L"PanelAnchor", 0, 1);        /* 1 = pin the panel opposite the taskbar */
    g_fmmUser               = IniInt(L"FmmRadius", 0, 600);        /* 0 = PowerToys' default spotlight size */
    GetPrivateProfileStringW(L"Settings", L"Language", L"auto", g_cfg.lang, 16, g_szIniPath);
}

static void SaveSettings(void)
{
    WCHAR b[16];
#define WINT(k,v) wsprintfW(b,L"%d",(v)); WritePrivateProfileStringW(L"Settings",k,b,g_szIniPath)
    WINT(L"ShowOnAllMonitors", g_cfg.showOnAllMonitors);
    WINT(L"ActiveIsCursor",    g_cfg.activeIsCursor);
    WINT(L"OnlyOnThisMonitor", g_cfg.onlyOnThisMonitor);
    WINT(L"StartWithWindows",  g_cfg.startWithWindows);
    WINT(L"Background",        g_cfg.background);
    WINT(L"Colours",           g_cfg.colours);
    WINT(L"UpdateCheck",       g_cfg.updates);
    WINT(L"FindMyMouse",       g_cfg.findMouse);
    WINT(L"SelectOnHover",     g_cfg.selectOnHover);
    WINT(L"ReplaceWinTab",     g_cfg.replaceWinTab);
    WINT(L"FullscreenFrames",  g_cfg.fullFrames);
    WINT(L"FindShake",         g_cfg.findShake);
    WINT(L"VirtualDesktops",   g_cfg.vdMode);
    WINT(L"PanelAnchor",       g_cfg.panelAnchor);
#undef WINT
    WritePrivateProfileStringW(L"Settings", L"Language", g_cfg.lang[0] ? g_cfg.lang : L"auto", g_szIniPath);
}

#define RUN_KEY L"Software\\Microsoft\\Windows\\CurrentVersion\\Run"
#define STARTUP_APPROVED_KEY L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\StartupApproved\\Run"

/* Task Manager can disable a Run entry via StartupApproved (odd first byte = off) while leaving
   the Run value in place — treat that as "not starting with Windows", like OmniTab. */
static void ClearStartupApproved(void)
{
    HKEY k;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, STARTUP_APPROVED_KEY, 0, KEY_SET_VALUE, &k) == ERROR_SUCCESS) {
        RegDeleteValueW(k, APP_NAME);
        RegCloseKey(k);
    }
}

static int IsAutostart(void)
{
    BYTE buf[16];
    DWORD cb = 0, cbBuf = sizeof(buf);
    if (RegGetValueW(HKEY_CURRENT_USER, RUN_KEY, APP_NAME, RRF_RT_REG_SZ, NULL, NULL, &cb) != ERROR_SUCCESS)
        return 0;
    if (RegGetValueW(HKEY_CURRENT_USER, STARTUP_APPROVED_KEY, APP_NAME, RRF_RT_REG_BINARY, NULL, buf, &cbBuf) == ERROR_SUCCESS
        && cbBuf >= 1 && (buf[0] & 1))
        return 0;                                     /* odd first byte: disabled in Task Manager */
    return 1;
}

static void ApplyAutostart(int on)
{
    HKEY k;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, RUN_KEY, 0, KEY_SET_VALUE, &k) != ERROR_SUCCESS) return;
    if (on) {
        WCHAR path[MAX_PATH + 2];
        path[0] = L'"';
        GetModuleFileNameW(NULL, path + 1, MAX_PATH);
        lstrcatW(path, L"\"");
        RegSetValueExW(k, APP_NAME, 0, REG_SZ, (BYTE*)path, (DWORD)((lstrlenW(path) + 1) * sizeof(WCHAR)));
        RegCloseKey(k);
        ClearStartupApproved();                       /* re-enable if Task Manager had disabled it */
    } else {
        RegDeleteValueW(k, APP_NAME);
        RegCloseKey(k);
        ClearStartupApproved();
    }
    g_cfg.startWithWindows = on;
    SaveSettings();
}

/* ---- tray ---- */

/* header of a 32 bpp top-down DIB (icon bitmaps and the Find My Mouse texture share it) */
static void InitBmi32(BITMAPINFO* bi, int w, int h)
{
    ZeroMemory(bi, sizeof(*bi));
    bi->bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bi->bmiHeader.biWidth = w;
    bi->bmiHeader.biHeight = -h;
    bi->bmiHeader.biPlanes = 1;
    bi->bmiHeader.biBitCount = 32;
    bi->bmiHeader.biCompression = BI_RGB;
}

/* ---- shared DIB pool (Build 2.05, bounded + aged in 2.10) ----
   The overlay backbuffers, the Find My Mouse dim texture and the fullscreen preview frame are
   all 32 bpp top-down DIB sections whose size tracks DPI and monitor topology; every resize
   used to free + recreate, and two overlays of one size could never share. A small pool keeps
   RELEASED surfaces resident so an equal-size acquire — DPI changes, dual-monitor shows — is a
   pointer swap instead of an allocation.
   2.10 fixes what made this look like a leak: (1) the budget counted every slot and let up to
   96 MB of stale sizes sit free forever (every distinct tile count is a new size), so the
   process grew from 9 to 46 MB over a day; free surfaces are now capped at DIB_POOL_KEEP and
   any free surface idle for DIB_IDLE_MS is deleted by the watchdog tick; (2) surfaces holding
   screen content or the 4K dim texture are DibDiscard()ed at once — pooling them contradicted
   "the frame cache dies at hide" and kept memory the idle timers had promised to give back;
   (3) the collector thread (frame grabs) and the UI thread both drive the pool, so the slot
   table is now behind an SRW lock — two threads picking the same free slot lost a DIB. */
typedef struct { HBITMAP hbm; void* bits; int w, h; BYTE used; DWORD rel; } DibSlot;
#define DIB_POOL_SLOTS 20
#define DIB_POOL_KEEP  (24u * 1024 * 1024)        /* free (unused) bytes kept resident */
#define DIB_IDLE_MS    20000                      /* a free surface unused this long is deleted */
static DibSlot s_dib[DIB_POOL_SLOTS];
static SRWLOCK s_dibLock = SRWLOCK_INIT;

static DWORD DibFreeBytes(void)                   /* lock held */
{
    DWORD b = 0;
    int i;
    for (i = 0; i < DIB_POOL_SLOTS; i++)
        if (s_dib[i].hbm && !s_dib[i].used) b += (DWORD)s_dib[i].w * (DWORD)s_dib[i].h * 4;
    return b;
}

static HBITMAP DibAcquire(int w, int h, void** bits)
{
    BITMAPINFO bi;
    HBITMAP hbm;
    void* p = NULL;
    int i, slot = -1;
    AcquireSRWLockExclusive(&s_dibLock);
    for (i = 0; i < DIB_POOL_SLOTS; i++)
        if (s_dib[i].hbm && !s_dib[i].used && s_dib[i].w == w && s_dib[i].h == h) {
            s_dib[i].used = 1;                    /* warm hit: same size, already resident */
            if (bits) *bits = s_dib[i].bits;
            hbm = s_dib[i].hbm;
            ReleaseSRWLockExclusive(&s_dibLock);
            return hbm;
        }
    InitBmi32(&bi, w, h);
    hbm = CreateDIBSection(NULL, &bi, DIB_RGB_COLORS, &p, NULL, 0);
    if (!hbm) { ReleaseSRWLockExclusive(&s_dibLock); if (bits) *bits = NULL; return NULL; }
    for (i = 0; i < DIB_POOL_SLOTS; i++)
        if (!s_dib[i].hbm) { slot = i; break; }
    if (slot >= 0) {
        s_dib[slot].hbm = hbm; s_dib[slot].bits = p; s_dib[slot].w = w; s_dib[slot].h = h;
        s_dib[slot].used = 1;
    }                                             /* no slot: untracked, deletes on release */
    ReleaseSRWLockExclusive(&s_dibLock);
    if (bits) *bits = p;
    return hbm;
}

/* keep=1: back to the pool (warm reuse, aged out by DibPoolAge); keep=0: gone now */
static void DibDrop(HBITMAP hbm, int keep)
{
    int i;
    if (!hbm) return;
    AcquireSRWLockExclusive(&s_dibLock);
    for (i = 0; i < DIB_POOL_SLOTS; i++)
        if (s_dib[i].hbm == hbm) {
            s_dib[i].used = 0;
            s_dib[i].rel = GetTickCount();
            if (!keep || DibFreeBytes() > DIB_POOL_KEEP) { DeleteObject(hbm); ZeroMemory(&s_dib[i], sizeof(s_dib[i])); }
            ReleaseSRWLockExclusive(&s_dibLock);
            return;
        }
    ReleaseSRWLockExclusive(&s_dibLock);
    DeleteObject(hbm);                            /* never tracked: the plain old free path */
}

static void DibRelease(HBITMAP hbm) { DibDrop(hbm, 1); }
static void DibDiscard(HBITMAP hbm) { DibDrop(hbm, 0); }

/* watchdog tick: a free surface idle past DIB_IDLE_MS goes back to the system (all = shutdown) */
static void DibPoolAge(int all)
{
    DWORD now = GetTickCount();
    int i;
    AcquireSRWLockExclusive(&s_dibLock);
    for (i = 0; i < DIB_POOL_SLOTS; i++)
        if (s_dib[i].hbm && !s_dib[i].used && (all || now - s_dib[i].rel >= DIB_IDLE_MS)) {
            DeleteObject(s_dib[i].hbm);
            ZeroMemory(&s_dib[i], sizeof(s_dib[i]));
        }
    ReleaseSRWLockExclusive(&s_dibLock);
}

/* a desaturated copy of the tray icon, shown while 4Tab is paused. The colour bitmaps of a
   modern icon are 32 bpp ARGB; luminance replaces the RGB channels and the alpha stays
   untouched, so the shape is identical. Anything not 32 bpp keeps the normal icon. */
static HICON MakeGrayIcon(HICON src)
{
    static BYTE s_px[64 * 64 * 4];
    ICONINFO ii, gi;
    BITMAP bm;
    BITMAPINFO bi;
    HBITMAP hbm;
    HDC hdc;
    void* bits;
    HICON hIcon = NULL;
    int n, i;
    if (!GetIconInfo(src, &ii)) return NULL;
    if (ii.hbmColor && GetObjectW(ii.hbmColor, sizeof(bm), &bm) && bm.bmBitsPixel == 32 &&
        bm.bmWidth > 0 && bm.bmHeight > 0 && bm.bmWidth * bm.bmHeight <= 64 * 64) {
        InitBmi32(&bi, bm.bmWidth, bm.bmHeight);
        hdc = CreateCompatibleDC(NULL);
        n = bm.bmWidth * bm.bmHeight;
        if (hdc && GetDIBits(hdc, ii.hbmColor, 0, bm.bmHeight, s_px, &bi, DIB_RGB_COLORS)) {
            for (i = 0; i < n; i++) {
                BYTE* p = s_px + i * 4;
                if (p[3]) p[0] = p[1] = p[2] = (BYTE)((p[2] * 77 + p[1] * 151 + p[0] * 28) >> 8);
            }
            hbm = CreateDIBSection(hdc, &bi, DIB_RGB_COLORS, &bits, NULL, 0);
            if (hbm) {
                memcpy(bits, s_px, (size_t)n * 4);
                gi = ii; gi.hbmColor = hbm;
                hIcon = CreateIconIndirect(&gi);
                DeleteObject(hbm);
            }
        }
        if (hdc) DeleteDC(hdc);
    }
    if (ii.hbmColor) DeleteObject(ii.hbmColor);
    DeleteObject(ii.hbmMask);
    return hIcon;
}

static void TrayTipText(WCHAR* tip)
{
    if (g_cfg.paused) wsprintfW(tip, L"%s %s \x2014 %s", APP_NAME, APP_VERSION, Tr(L"Paused"));
    else wsprintfW(tip, L"%s %s", APP_NAME, APP_VERSION);
}

/* push the icon for the current pause state plus the tooltip text; called at every re-add
   (explorer restart) and on every pause toggle */
static void TrayRefresh(void)
{
    if (!g_hIconNrm) return;
    if (g_cfg.paused) {
        if (!g_hIconGray) g_hIconGray = MakeGrayIcon(g_hIconNrm);
        g_nid.hIcon = g_hIconGray ? g_hIconGray : g_hIconNrm;
    } else g_nid.hIcon = g_hIconNrm;
    TrayTipText(g_nid.szTip);
    if (g_bTray) {
        g_nid.uFlags |= NIF_ICON | NIF_TIP;
        Shell_NotifyIconW(NIM_MODIFY, &g_nid);
        g_nid.uFlags &= ~(NIF_ICON | NIF_TIP);
    }
}

static int TrayAdd(void)
{
    if (g_bTray) return 1;
    if (!g_hIconNrm)                                   /* loaded once: a re-add (explorer restart) reuses it */
        g_hIconNrm = (HICON)LoadImageW(g_hInst, MAKEINTRESOURCEW(IDI_4TAB), IMAGE_ICON,
            GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), LR_DEFAULTCOLOR);
    ZeroMemory(&g_nid, sizeof(g_nid));
    g_nid.cbSize = sizeof(g_nid);
    g_nid.hWnd = g_hMsgWnd; g_nid.uID = 1;
    g_nid.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
    g_nid.uCallbackMessage = WM_APP_TRAY;
    TrayRefresh();
    g_bTray = Shell_NotifyIconW(NIM_ADD, &g_nid) != 0;
    return g_bTray;
}

/* one tray balloon; the info flag only matters at call time and is cleared right after, so a
   later re-add (explorer restart) never replays the balloon */
static void TrayBalloon(LPCWSTR text, LPCWSTR title)
{
    if (!g_bTray) return;
    g_nid.uFlags |= NIF_INFO;
    lstrcpynW(g_nid.szInfo, text, ARRAYSIZE(g_nid.szInfo));
    lstrcpynW(g_nid.szInfoTitle, title, ARRAYSIZE(g_nid.szInfoTitle));
    g_nid.dwInfoFlags = NIIF_INFO;
    Shell_NotifyIconW(NIM_MODIFY, &g_nid);
    g_nid.uFlags &= ~NIF_INFO;
}

static void TrayRemove(void)
{
    if (!g_bTray) return;
    Shell_NotifyIconW(NIM_DELETE, &g_nid);
    if (g_hIconNrm) { DestroyIcon(g_hIconNrm); g_hIconNrm = NULL; }
    if (g_hIconGray) { DestroyIcon(g_hIconGray); g_hIconGray = NULL; }
    g_nid.hIcon = NULL;
    g_bTray = 0;
}

/* ---- monitors ---- */
static BOOL CALLBACK EnumMonCb(HMONITOR hMon, HDC hdc, LPRECT prc, LPARAM lp)
{
    MONITORINFOEXW mi;
    DEVMODEW dm;
    (void)hdc; (void)prc; (void)lp;
    if (g_cMon >= MAX_MONITORS) return FALSE;
    ZeroMemory(&mi, sizeof(mi));
    mi.cbSize = sizeof(mi);
    if (!GetMonitorInfoW(hMon, (MONITORINFO*)&mi)) return TRUE;
    g_mons[g_cMon].hMon = hMon;
    g_mons[g_cMon].rcWork = mi.rcWork;
    g_mons[g_cMon].rcMon = mi.rcMonitor;
    g_mons[g_cMon].dpi = (int)MonitorDpi(hMon);
    g_mons[g_cMon].taskEdge = -1;       /* resolved lazily, only when PanelAnchor asks for it */
    lstrcpynW(g_mons[g_cMon].dev, mi.szDevice, 32);
    /* the desktop mode is the registry's, not the live one: the baseline must not be recorded
       while an exclusive-fullscreen app already owns the monitor */
    ZeroMemory(&dm, sizeof(dm));
    dm.dmSize = sizeof(dm);
    g_mons[g_cMon].modeW = g_mons[g_cMon].modeH = 0;
    if (EnumDisplaySettingsExW(mi.szDevice, ENUM_REGISTRY_SETTINGS, &dm, 0)) {
        g_mons[g_cMon].modeW = dm.dmPelsWidth;
        g_mons[g_cMon].modeH = dm.dmPelsHeight;
    }
    g_monModeDiff[g_cMon] = 0;
    g_cMon++;
    return TRUE;
}

/* ---- taskbar edge per monitor (Build 2.05, PanelAnchor) ----
   Windows 11 26H2 lets the taskbar sit on any edge of any monitor again, so the panel can be
   pinned to the edge that faces AWAY from the bar. The AppBar windows are found by class name
   (Shell_TrayWnd = primary, Shell_SecondaryTrayWnd = the per-monitor bars) and matched to the
   monitor by MonitorFromWindow — class name and rect are kernel answers, no message, so the
   same hung/elevated immunity as the show path holds. ABM_GETTASKBARPOS is the fallback for
   the primary bar. Result cached per monitor enumeration; -1 = no bar found (keep centre). */
typedef struct { HMONITOR hMon; RECT rcMon; int edge; } TbeCtx;

static BOOL CALLBACK TaskbarEdgeCb(HWND h, LPARAM lp)
{
    static const LPCWSTR barCls[] = { L"Shell_TrayWnd", L"Shell_SecondaryTrayWnd" };
    TbeCtx* c = (TbeCtx*)lp;
    WCHAR cls[24];
    RECT r;
    int i;
    if (!GetClassNameW(h, cls, 24)) return TRUE;
    for (i = 0; i < (int)(sizeof(barCls) / sizeof(barCls[0])); i++)
        if (!lstrcmpW(cls, barCls[i])) break;
    if (i == (int)(sizeof(barCls) / sizeof(barCls[0]))) return TRUE;
    if (!IsWindowVisible(h) || IsIconic(h)) return TRUE;
    if (MonitorFromWindow(h, MONITOR_DEFAULTTONEAREST) != c->hMon) return TRUE;
    if (!GetWindowRect(h, &r)) return TRUE;
    if (r.right - r.left >= r.bottom - r.top)           /* horizontal bar: hugs top or bottom */
        c->edge = (r.top - c->rcMon.top <= c->rcMon.bottom - r.bottom) ? 0 : 1;
    else                                                /* vertical bar: hugs left or right */
        c->edge = (r.left - c->rcMon.left <= c->rcMon.right - r.right) ? 2 : 3;
    return FALSE;                                       /* first bar on this monitor decides */
}

static int TaskbarEdgeFor(int m)
{
    TbeCtx c;
    APPBARDATA ab;
    if (m < 0 || m >= g_cMon) return -1;
    if (g_mons[m].taskEdge >= 0) return g_mons[m].taskEdge;
    c.hMon = g_mons[m].hMon; c.rcMon = g_mons[m].rcMon; c.edge = -1;
    EnumWindows(TaskbarEdgeCb, (LPARAM)&c);
    if (c.edge < 0) {                                   /* no per-monitor bar: try the primary */
        ZeroMemory(&ab, sizeof(ab));
        ab.cbSize = sizeof(ab);
        if (SHAppBarMessage(ABM_GETTASKBARPOS, &ab) && MonitorFromRect(&ab.rc, MONITOR_DEFAULTTONEAREST) == c.hMon) {
            if (ab.rc.right - ab.rc.left >= ab.rc.bottom - ab.rc.top)
                c.edge = (ab.rc.top - c.rcMon.top <= c.rcMon.bottom - ab.rc.bottom) ? 0 : 1;
            else
                c.edge = (ab.rc.left - c.rcMon.left <= c.rcMon.right - ab.rc.right) ? 2 : 3;
        }
    }
    g_mons[m].taskEdge = c.edge;
    return c.edge;
}

static HMONITOR MonitorFromCursor(void)
{
    POINT pt; GetCursorPos(&pt);
    return MonitorFromPoint(pt, MONITOR_DEFAULTTONEAREST);
}

static HMONITOR MonitorFromForeground(void)
{
    HWND fg = GetForegroundWindow();
    HMONITOR m = fg ? MonitorFromWindow(fg, MONITOR_DEFAULTTONEAREST) : NULL;
    return m ? m : MonitorFromCursor();
}

/* The monitor a window belongs to. MonitorFromWindow answers the frame's current position,
   which for a minimized window is the parked spot at (-32000,-32000) — the wrong monitor, so
   the per-monitor filter used to drop whole groups of real windows ("no windows on this
   monitor" with tiles plainly on screen). For minimized windows the restore position decides:
   GetWindowPlacement reports workspace coordinates, offset from the screen by the primary
   work area origin. Every call here is message-free, so it stays safe in the show path. */
static HMONITOR MonitorOfWindow(HWND h)
{
    if (IsIconic(h)) {
        WINDOWPLACEMENT wp = { sizeof(wp) };
        RECT wa = { 0, 0, 0, 0 };
        POINT pt;
        if (GetWindowPlacement(h, &wp)) {
            SystemParametersInfoW(SPI_GETWORKAREA, 0, &wa, 0);
            pt.x = (wp.rcNormalPosition.left + wp.rcNormalPosition.right) / 2 + wa.left;
            pt.y = (wp.rcNormalPosition.top + wp.rcNormalPosition.bottom) / 2 + wa.top;
            return MonitorFromPoint(pt, MONITOR_DEFAULTTONEAREST);
        }
    }
    return MonitorFromWindow(h, MONITOR_DEFAULTTONEAREST);
}

/* ---- windows (Windows Alt-Tab rules: owner groups, last active popup, cloaked, tool windows) ---- */
static HWND GroupOf(HWND h)
{
    int d;
    for (d = 0; d < 64; d++) {
        HWND o;
        if (GetWindowLongPtrW(h, GWL_EXSTYLE) & WS_EX_APPWINDOW) return h;
        o = GetWindow(h, GW_OWNER);
        if (!o) return h;
        h = o;
    }
    return h;
}

/* No GetWindowTextLength here: it sends WM_GETTEXTLENGTH to the target and blocks on hung or
   elevated (UIPI) windows. Untitled windows stay candidates; the exe name is shown as fallback. */
static int CanBeTile(HWND h)
{
    LONG_PTR ex;
    int cloaked = 0;
    DWORD pid;
    if (!IsWindowVisible(h)) return 0;
    GetWindowThreadProcessId(h, &pid);
    if (!pid || pid == g_dwPid) return 0;
    ex = GetWindowLongPtrW(h, GWL_EXSTYLE);
    if (!(ex & WS_EX_APPWINDOW) && (ex & (WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE))) return 0;
    if (SUCCEEDED(DwmGetWindowAttribute(h, DWMWA_CLOAKED, &cloaked, sizeof(cloaked))) && cloaked) return 0;
    return 1;
}

static int IsTile(HWND h)
{
    HWND g, p;
    if (!CanBeTile(h)) return 0;
    g = GroupOf(h);
    p = GetLastActivePopup(g);
    if (p != g && CanBeTile(p) && GroupOf(p) == g) return h == p;
    return h == g;
}

/* the window's class icon, big-first or small-first, with the generic fallback */
static HICON ClassIconOf(HWND h, int big)
{
    static HICON stock;
    ULONG_PTR r = GetClassLongPtrW(h, big ? GCLP_HICON : GCLP_HICONSM);
    if (!r) r = GetClassLongPtrW(h, big ? GCLP_HICONSM : GCLP_HICON);
    if (r) return (HICON)r;
    if (!stock) stock = LoadIconW(NULL, IDI_APPLICATION);
    return stock;
}

/* message-free: does the window class publish a non-null icon? AltTabio #81 prioritises windows
   without one so their WM_SETICON-only icons are not starved by slow class-icon peers. */
static int HasClassIcon(HWND h)
{
    return GetClassLongPtrW(h, GCLP_HICON) || GetClassLongPtrW(h, GCLP_HICONSM) ? 1 : 0;
}

/* *pTimedOut: 1 if every WM_GETICON attempt timed out / failed and only a class/stock fallback
   remains. Caller may leave haveIcon clear so a later pass can recover (AltTabio #81). */
static HICON GetWinIcon(HWND h, int* pTimedOut)
{
    static const WPARAM bigFirst[3] = { ICON_BIG, ICON_SMALL2, ICON_SMALL };
    static const WPARAM smallFirst[3] = { ICON_SMALL2, ICON_SMALL, ICON_BIG };
    static HICON stock;
    const WPARAM* o = g_bBigIcons ? bigFirst : smallFirst;
    DWORD_PTR r = 0;
    int i, anyOk = 0;
    if (pTimedOut) *pTimedOut = 0;
    if (!stock) stock = LoadIconW(NULL, IDI_APPLICATION);
    for (i = 0; i < 3; i++) {
        if (SendMessageTimeoutW(h, WM_GETICON, o[i], 0, SMTO_ABORTIFHUNG | SMTO_BLOCK, ICON_TIMEOUT_MS, &r) && r) {
            anyOk = 1;
            return (HICON)r;
        }
        if (i == 0) {
            HICON cls = ClassIconOf(h, g_bBigIcons);
            if (cls && cls != stock)
                return cls;                           /* solid class fallback: not a blank timeout */
        }
    }
    if (pTimedOut) *pTimedOut = anyOk ? 0 : 1;
    return ClassIconOf(h, g_bBigIcons);
}

/* ---- Microsoft Store (UWP) icons ----
   Store apps run inside ApplicationFrameHost.exe: WM_GETICON and the process image answer the
   generic frame icon there. The real icon belongs to the package, reached through the window's
   AppUserModelID and the shell's AppsFolder. The window's property store is asked first; when it
   has nothing, the AUMID of the hosted app's own process is used. (GetProp is NOT an option: a
   property value is a raw pointer of the owning process.) Collector thread only.
   SHGetPropertyStoreForWindow is bound dynamically so no import beyond COM is added. */
static const PROPERTYKEY kAumidKey = { { 0x9F4C2855, 0x9F79, 0x4B39, { 0xA8, 0xD0, 0xE1, 0xD4, 0x2D, 0xE1, 0xD5, 0xF3 } }, 5 };  /* PKEY_AppUserModel_ID */

typedef HRESULT (WINAPI *PFN_SHGetPropStore)(HWND, REFIID, void**);
static PFN_SHGetPropStore pSHGetPropStore;

static BOOL GetWindowAumid(HWND h, WCHAR* aumid, int cch)
{
    IPropertyStore* ps;
    HWND core;
    DWORD pid = 0;
    aumid[0] = 0;
    if (pSHGetPropStore && SUCCEEDED(pSHGetPropStore(h, &IID_IPropertyStore, (void**)&ps))) {
        PROPVARIANT v;
        PropVariantInit(&v);
        if (SUCCEEDED(ps->lpVtbl->GetValue(ps, &kAumidKey, &v)) && v.vt == VT_LPWSTR && v.pwszVal)
            lstrcpynW(aumid, v.pwszVal, cch);
        PropVariantClear(&v);                       /* frees the CoTaskMemAlloc'ed string */
        ps->lpVtbl->Release(ps);
        if (aumid[0]) return TRUE;
    }
    /* second route: the frame host's child CoreWindow belongs to the hosted app's own packaged
       process, whose AUMID the kernel knows (a CoreWindow passed in directly is that window) */
    core = FindWindowExW(h, NULL, L"Windows.UI.Core.CoreWindow", NULL);
    if (pGetAumidProc && GetWindowThreadProcessId(core ? core : h, &pid) && pid) {
        HANDLE hp = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
        if (hp) {
            UINT32 n = (UINT32)cch;
            if (pGetAumidProc(hp, &n, aumid) != ERROR_SUCCESS) aumid[0] = 0;
            CloseHandle(hp);
        }
    }
    return aumid[0] != 0;
}

/* the shell hands out 32 bpp ARGB bitmaps; an icon with an empty mask carries the alpha */
static HICON IconFromAlphaBitmap(HBITMAP hbm)
{
    BITMAP bm;
    BITMAPINFO bi;
    ICONINFO ii;
    HICON hIcon = NULL;
    HDC hdc;
    void* bits;
    if (!GetObjectW(hbm, sizeof(bm), &bm)) return NULL;
    InitBmi32(&bi, bm.bmWidth, bm.bmHeight);
    ZeroMemory(&ii, sizeof(ii));
    ii.fIcon = TRUE;
    ii.hbmColor = CreateDIBSection(NULL, &bi, DIB_RGB_COLORS, &bits, NULL, 0);
    if (!ii.hbmColor) return NULL;
    hdc = GetDC(NULL);
    if (hdc && GetDIBits(hdc, hbm, 0, bm.bmHeight, bits, &bi, DIB_RGB_COLORS) &&
        (ii.hbmMask = CreateBitmap(bm.bmWidth, bm.bmHeight, 1, 1, NULL)) != NULL) {
        hIcon = CreateIconIndirect(&ii);
        DeleteObject(ii.hbmMask);
    }
    if (hdc) ReleaseDC(NULL, hdc);
    DeleteObject(ii.hbmColor);
    return hIcon;
}

static HICON GetAumidIcon(HWND h, int cx)
{
    WCHAR aumid[130], item[160];            /* 130 = APPLICATION_USER_MODEL_ID_MAX_LENGTH */
    IShellItem* psi;
    IShellItemImageFactory* f;
    HICON hIcon = NULL;
    if (!GetWindowAumid(h, aumid, 130)) return NULL;
    lstrcpynW(item, L"shell:AppsFolder\\", 160);
    lstrcatW(item, aumid);
    if (FAILED(SHCreateItemFromParsingName(item, NULL, &IID_IShellItem, (void**)&psi)))
        return NULL;
    if (SUCCEEDED(psi->lpVtbl->QueryInterface(psi, &IID_IShellItemImageFactory, (void**)&f))) {
        HBITMAP hbm = NULL;
        SIZE sz;
        sz.cx = cx; sz.cy = cx;
        if (SUCCEEDED(f->lpVtbl->GetImage(f, sz, SIIGBF_ICONONLY, &hbm)) && hbm) {
            hIcon = IconFromAlphaBitmap(hbm);
            DeleteObject(hbm);
        }
        f->lpVtbl->Release(f);
    }
    psi->lpVtbl->Release(psi);
    return hIcon;
}

/* ---- window collection ----
   g_win is a persistent cache. A cheap message-free filter (visibility, styles, cloaked state,
   owner groups) runs at every show; titles/icons/exe are reused from the cache and only fetched
   for unknown windows, within a small time budget. A collector thread does the rest in the
   background, so hung or elevated (UIPI) apps can never delay the panel. */
typedef struct { HWND* v; int n, cap; } EnumCtx;

static BOOL CALLBACK FastEnumCb(HWND hwnd, LPARAM lp)
{
    EnumCtx* c = (EnumCtx*)lp;
    WCHAR cls[16];
    if (c->n >= c->cap) return FALSE;
    if (!IsTile(hwnd)) return TRUE;        /* CanBeTile already rejected our own PID */
    if (GetClassNameW(hwnd, cls, 16) && !lstrcmpW(cls, L"Progman")) return TRUE;
    c->v[c->n++] = hwnd;
    return TRUE;
}

/* ---- virtual desktops (Build 2.05) ----
   The documented shell object (IVirtualDesktopManager, CLSID VirtualDesktopManager, Windows 10
   1607+) tells whether a top-level window sits on the current virtual desktop and which desktop
   id it carries. Both answers are RPCs to the shell: a hung explorer could block them exactly
   like a message to a hung window, so they run ONLY on the collector thread, never on the show
   path — the show's message-free guarantee is untouched. Each window is asked once per
   generation (every show bumps the generation), and unknown never hides a tile: on systems
   without the class every window simply reads as "on the current desktop". The desktop ids
   get stable ordinal numbers in first-seen order (the shell offers no public way to read the
   user's own numbering), so foreign tiles can be labelled "Desktop N" like Task View's. */
typedef struct IVdm IVdm;
typedef struct {
    HRESULT (STDMETHODCALLTYPE* QI)(IVdm*, REFIID, void**);
    ULONG   (STDMETHODCALLTYPE* AddRef)(IVdm*);
    ULONG   (STDMETHODCALLTYPE* Release)(IVdm*);
    HRESULT (STDMETHODCALLTYPE* IsWindowOnCurrentVirtualDesktop)(IVdm*, HWND, BOOL*);
    HRESULT (STDMETHODCALLTYPE* GetWindowDesktopId)(IVdm*, HWND, GUID*);
    HRESULT (STDMETHODCALLTYPE* MoveWindowToDesktop)(IVdm*, HWND, GUID*);
} IVdmVtbl;
struct IVdm { const IVdmVtbl* lpVtbl; };
static const CLSID s_vdCls = { 0xAA509086, 0x5CA9, 0x4C25, { 0x8F, 0x95, 0x58, 0x9D, 0x3C, 0x07, 0xB4, 0x8A } };
static const IID   s_vdIid = { 0xA5CD92FF, 0x29BE, 0x454C, { 0x8D, 0x04, 0xD8, 0x28, 0x79, 0xFB, 0x3F, 0x1B } };
static IVdm* g_pVdm;                               /* created on the collector thread's apartment */
static GUID   s_vdOrd[16];                         /* desktops seen this session, in first-seen order */
static int    s_cVdOrd;

static void VdInit(void)
{
    if (FAILED(CoCreateInstance(&s_vdCls, NULL, CLSCTX_INPROC_SERVER | CLSCTX_LOCAL_SERVER, &s_vdIid, (void**)&g_pVdm)))
        g_pVdm = NULL;                             /* pre-1607 Windows: every desktop is "current" */
}

static void VdShutdown(void)
{
    if (g_pVdm) { g_pVdm->lpVtbl->Release(g_pVdm); g_pVdm = NULL; }
}

static int VdOrdinal(const GUID* id)               /* UI thread only (tile paint): first-seen order */
{
    int i;
    for (i = 0; i < s_cVdOrd; i++)
        if (!memcmp(&s_vdOrd[i], id, sizeof(GUID))) return i + 1;
    if (s_cVdOrd < (int)(sizeof(s_vdOrd) / sizeof(s_vdOrd[0]))) {
        s_vdOrd[s_cVdOrd++] = *id;
        return s_cVdOrd;
    }
    return 0;                                      /* beyond 16 desktops the label drops the number */
}

/* messaging part: runs on the collector thread only — never on the UI thread. Fetches only
   what the cache still lacks (the exe name never needs messages: FastCollect already has it) */
static void FetchOne(HWND h, int need, FetchRes* r)
{
    r->h = h; r->need = need; r->tOk = 0; r->ownIcon = 0; r->aumidMiss = 0; r->iconTimed = 0; r->icon = NULL;
    r->vd = 0; r->vdOk = 0; ZeroMemory(&r->vdId, sizeof(r->vdId));
    if (need & NEED_VD && g_pVdm) {               /* shell RPC: collector thread only (see above) */
        BOOL onCur = FALSE;
        if (SUCCEEDED(g_pVdm->lpVtbl->IsWindowOnCurrentVirtualDesktop(g_pVdm, h, &onCur))) {
            r->vd = onCur ? VD_CURRENT : VD_OTHER;
            r->vdOk = SUCCEEDED(g_pVdm->lpVtbl->GetWindowDesktopId(g_pVdm, h, &r->vdId));
        }
    }
    if (need & NEED_TITLE) {
        DWORD_PTR got = 0;
        if (SendMessageTimeoutW(h, WM_GETTEXT, MAX_TITLE, (LPARAM)r->title, SMTO_ABORTIFHUNG | SMTO_BLOCK, TITLE_TIMEOUT_MS, &got) && got > 0) {
            r->title[got < MAX_TITLE ? got : MAX_TITLE - 1] = 0;
            r->tOk = 1;
        }
    }
    if (need & NEED_ICON) {
        WCHAR cls[40];
        int timed = 0;
        /* Store apps: skip the classic chain (it only answers the frame host's generic icon) */
        GetClassNameW(h, cls, 40);
        if (!lstrcmpW(cls, L"ApplicationFrameWindow") || !lstrcmpW(cls, L"Windows.UI.Core.CoreWindow")) {
            r->icon = GetAumidIcon(h, g_bBigIcons ? 64 : AUMID_ICON_PX);
            r->aumidMiss = r->icon == NULL;          /* the shell was not ready, or the app has no AUMID yet */
        }
        r->ownIcon = r->icon != NULL;
        if (!r->icon) r->icon = GetWinIcon(h, &timed);
        r->iconTimed = timed;
    }
}

/* unregister every DWM thumbnail of one window (any overlay slot) */
static void ClearThumbs(WinInfo* w)
{
    int s;
    for (s = 0; s < MAX_MONITORS; s++)
        if (w->thumbs[s]) { DwmUnregisterThumbnail(w->thumbs[s]); w->thumbs[s] = NULL; SetRectEmpty(&w->thumbRc[s]); }
}

/* shutdown: free the window cache. Owns the CS so a collector pass that outlived
   StopCollector's 200 ms join cannot touch g_win while we free it. */
static void FreeWinCache(void)
{
    int i;
    EnterCriticalSection(&g_csWin);
    if (g_win) {
        for (i = 0; i < g_cWin; i++) {
            if (g_win[i].ownIcon && g_win[i].icon) { DestroyIcon(g_win[i].icon); g_win[i].icon = NULL; }
            ClearThumbs(&g_win[i]);
        }
        _aligned_free(g_win); g_win = NULL;
    }
    g_cWin = 0;
    if (s_nwScratch) { _aligned_free(s_nwScratch); s_nwScratch = NULL; }
    if (s_resScratch) { _aligned_free(s_resScratch); s_resScratch = NULL; }
    g_capWin = s_capRes = 0;
    LeaveCriticalSection(&g_csWin);
}

static void DestroyThumbs(void)
{
    int i;
    EnterCriticalSection(&g_csWin);
    for (i = 0; i < g_cWin; i++) ClearThumbs(&g_win[i]);
    LeaveCriticalSection(&g_csWin);
}

/* exe name + class icon without sending a single message: safe next to hung and elevated
   (UIPI) windows, and cheap enough for the show path. Titles and per-window icons are left to
   the collector thread. */
static void FastExeIcon(HWND h, DWORD pid, WCHAR* exe, HICON* cls)
{
    HANDLE hp;
    exe[0] = 0;
    *cls = NULL;
    if (pid && (hp = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid)) != NULL) {
        WCHAR path[MAX_PATH];
        DWORD cch = MAX_PATH;
        if (QueryFullProcessImageNameW(hp, 0, path, &cch)) lstrcpynW(exe, PathFindFileNameW(path), 64);
        CloseHandle(hp);
    }
    *cls = ClassIconOf(h, 1);                         /* placeholder icon: big-first like GetWinIcon's fallback */
}

/* UI thread. Rebuilds g_win in z-order reusing the persistent cache. Strictly message-free:
   the show can never block on a foreign window. New windows get exe name + class icon here;
   titles and real icons arrive from the collector thread, which is woken right after the
   panel becomes visible and repaints the affected tiles. The whole pass holds g_csWin: the
   collector must not interleave between the snapshot and the commit, or its freshly fetched
   fields would be overwritten (and the moved HICONs leaked). */
static int FastCollect(void)
{
    HWND zlist[MAX_WINDOWS];
    int nz, nn = 0, i, k, chg;
    LARGE_INTEGER tS;
    EnumCtx ctx;
    PerfBegin(&tS);
    ctx.v = zlist; ctx.n = 0; ctx.cap = MAX_WINDOWS;
    EnumWindows(FastEnumCb, (LPARAM)&ctx);
    nz = ctx.n;
    EnterCriticalSection(&g_csWin);
    if (nz > g_capWin) EnsureWinCap(nz);           /* the cache grows to the real window count */
    if (!g_win || !s_nwScratch) { LeaveCriticalSection(&g_csWin); return 0; }   /* alloc failed: keep the old set */
    if (nz > g_capWin) nz = g_capWin;              /* growth failed: list what fits, never write past the buffers */
    /* O(n) reuse of the persistent cache: open-addressing HWND→index map (was O(n²) nested scans).
       HMAP is power-of-two ≥ 2×MAX_WINDOWS so load factor stays under 0.5. */
    {
        enum { HMAP = 512 };
        int map[HMAP], slot;
        BYTE live[MAX_WINDOWS];
        unsigned h;
        for (slot = 0; slot < HMAP; slot++) map[slot] = -1;
        ZeroMemory(live, (size_t)g_cWin);
        for (k = 0; k < g_cWin; k++) {
            h = ((unsigned)(ULONG_PTR)g_win[k].hwnd >> 3) & (HMAP - 1);
            while (map[h] >= 0) h = (h + 1) & (HMAP - 1);
            map[h] = k;
        }
        for (i = 0; i < nz; i++) {
            WinInfo* src = NULL;
            h = ((unsigned)(ULONG_PTR)zlist[i] >> 3) & (HMAP - 1);
            while (map[h] >= 0) {
                if (g_win[map[h]].hwnd == zlist[i]) { src = &g_win[map[h]]; live[map[h]] = 1; break; }
                h = (h + 1) & (HMAP - 1);
            }
            if (src) s_nwScratch[nn++] = *src;
            else {
                WinInfo* w = &s_nwScratch[nn++];
                ZeroMemory(w, sizeof(*w));
                w->hwnd = zlist[i];
                w->hMon = MonitorOfWindow(zlist[i]);
                GetWindowThreadProcessId(zlist[i], &w->pid);
            }
        }
        for (i = 0; i < g_cWin; i++) if (!live[i]) {  /* drop what the new list does not keep */
            if (g_win[i].ownIcon && g_win[i].icon) { DestroyIcon(g_win[i].icon); g_win[i].icon = NULL; }
            ClearThumbs(&g_win[i]);
        }
    }
    for (i = 0; i < nn; i++) {                        /* message-free refresh + enrichment */
        s_nwScratch[i].hMon = MonitorOfWindow(s_nwScratch[i].hwnd);   /* windows move and minimize: re-place them */
        GetWindowRect(s_nwScratch[i].hwnd, &s_nwScratch[i].rcWin);    /* for the fullscreen classifier (no message) */
        if (!s_nwScratch[i].seeded) {
            s_nwScratch[i].seeded = 1;
            FastExeIcon(s_nwScratch[i].hwnd, s_nwScratch[i].pid, s_nwScratch[i].exe, &s_nwScratch[i].clsIcon);
            GetClassNameW(s_nwScratch[i].hwnd, s_nwScratch[i].cls, 40);   /* tooltip: identify the app by its class (no message) */
        }
        if (pIntTitle) {                              /* the kernel's own caption: no message, no UIPI limit, */
            WCHAR t[MAX_TITLE];                       /* so the first frame already carries the real titles */
            if (pIntTitle(s_nwScratch[i].hwnd, t, MAX_TITLE) > 0) {
                t[MAX_TITLE - 1] = 0;
                if (lstrcmpW(s_nwScratch[i].title, t)) {       /* a retitle repaints its tile (live session) */
                    lstrcpyW(s_nwScratch[i].title, t);
                    s_nwScratch[i].dirty = 1;
                }
                s_nwScratch[i].gen = g_colGen;        /* settled: the collector need not ask the window */
            }
        }
    }
    chg = nn != g_cWin;                               /* did the window set or its order change? */
    for (i = 0; !chg && i < nn; i++) chg = s_nwScratch[i].hwnd != g_win[i].hwnd || s_nwScratch[i].pid != g_win[i].pid;
    memcpy(g_win, s_nwScratch, sizeof(WinInfo) * (size_t)nn);
    g_cWin = nn;
    PerfEnd(&g_perfSnap, &tS);
    LeaveCriticalSection(&g_csWin);
    return chg;
}

typedef struct { HWND h; int need; BYTE noCls; } Work;  /* noCls: prioritise WM_SETICON-only windows */

/* collector-thread pass: complete the cached fields of the windows already in g_win — icons once,
   titles once per generation (every show starts a new one). Structural changes (add/drop) are
   left to the UI thread, which runs FastCollect on its own. Returns a bit mask: 1 = fields
   changed, 2 = the window set differs, 4 = the time budget ran out and work is left. */
static int CollectStep(void)
{
    HWND zlist[MAX_WINDOWS];
    Work work[MAX_WINDOWS];
    LARGE_INTEGER tC;
    LONG gen = g_colGen;
    int nz, changed = 0, diff = 0, i, k, nWork = 0, nDone = 0;
    DWORD t0 = GetTickCount();
    EnumCtx ctx;
    PerfBegin(&tC);
    ctx.v = zlist; ctx.n = 0; ctx.cap = MAX_WINDOWS;
    EnumWindows(FastEnumCb, (LPARAM)&ctx);
    nz = ctx.n;
    EnterCriticalSection(&g_csWin);
    if (!g_win) { LeaveCriticalSection(&g_csWin); return 0; }  /* shutting down */
    if (g_cWin != nz) diff = 2;
    for (i = 0; i < nz; i++) {                           /* z-order = tile order: front windows first */
        for (k = 0; k < g_cWin; k++)
            if (g_win[k].hwnd == zlist[i]) {
                int need = (g_win[k].gen != gen ? NEED_TITLE : 0) | (g_win[k].haveIcon ? 0 : NEED_ICON);
                /* the desktop filter and the "Desktop N" labels want fresh classification once
                   per generation, plus any window the shell never answered for */
                if (g_pVdm && ((need & NEED_TITLE) || g_win[k].vdCur == VD_UNKNOWN)) need |= NEED_VD;
                if (need) {
                    work[nWork].h = zlist[i];
                    work[nWork].need = need;
                    /* AltTabio #81: windows without a class icon are queried first so a slow
                       class-icon peer cannot exhaust the budget before their WM_SETICON lands. */
                    work[nWork].noCls = (BYTE)((need & NEED_ICON) && !HasClassIcon(zlist[i]));
                    nWork++;
                }
                break;
            }
        if (k == g_cWin) diff = 2;                       /* a window the cache has not seen */
    }
    LeaveCriticalSection(&g_csWin);
    /* stable partition: noCls first, relative order otherwise preserved (z-order within each group) */
    {
        int a = 0, b;
        for (b = 0; b < nWork; b++)
            if (work[b].noCls) {
                if (a != b) { Work t = work[a]; work[a] = work[b]; work[b] = t; }
                a++;
            }
    }
    EnsureResCap(nWork);                                 /* fetch scratch grows with the work list */
    if (!s_resScratch) return 0;
    if (nWork > s_capRes) nWork = s_capRes;              /* growth failed: serve what fits */
    for (i = 0; i < nWork; i++) {
        FetchOne(work[i].h, work[i].need, &s_resScratch[i]);
        nDone = i + 1;
        if (GetTickCount() - t0 > COLLECT_BUDGET_MS) break;
    }
    EnterCriticalSection(&g_csWin);
    if (!g_win) {                                        /* FreeWinCache won the race on shutdown */
        for (i = 0; i < nDone; i++)
            if (s_resScratch[i].ownIcon && s_resScratch[i].icon) DestroyIcon(s_resScratch[i].icon);
        LeaveCriticalSection(&g_csWin);
        return 0;
    }
    for (i = 0; i < nDone; i++) {
        const FetchRes* r = &s_resScratch[i];
        WinInfo* w = NULL;
        for (k = 0; k < g_cWin; k++) if (g_win[k].hwnd == r->h) { w = &g_win[k]; break; }
        if (!w) {                                        /* the window vanished: do not leak its icon */
            if (r->ownIcon && r->icon) DestroyIcon(r->icon);
            continue;
        }
        if (r->need & NEED_TITLE) {
            w->gen = gen;                                /* settled, even when blocked (UIPI) */
            if (r->tOk && lstrcmpW(w->title, r->title)) {
                lstrcpynW(w->title, r->title, MAX_TITLE);
                w->dirty = 1; changed = 1;
            }
        }
        if ((r->need & NEED_ICON) && !w->haveIcon) {
            if (w->ownIcon && w->icon) DestroyIcon(w->icon);
            w->icon = r->icon;
            w->ownIcon = (BYTE)r->ownIcon;
            /* AltTabio #81: one blank timeout keeps haveIcon clear so the next pass can recover;
               two consecutive blanks lock the class/stock fallback (cooldown). Store aumid miss
               always leaves haveIcon clear so the shell can answer later. */
            if (r->aumidMiss) {
                w->haveIcon = 0;
            } else if (r->iconTimed) {
                if (w->iconTries < 255) w->iconTries++;
                w->haveIcon = (w->iconTries >= 2);     /* two blanks → stop burning the budget */
            } else {
                w->iconTries = 0;
                w->haveIcon = 1;
            }
            w->dirty = 1; changed = 1;
        } else if (r->ownIcon && r->icon) DestroyIcon(r->icon);   /* answered meanwhile: nobody else owns this one */
        if (r->vd && (r->vd != w->vdCur || (r->vdOk && !w->vdOk))) {
            w->vdCur = r->vd;                            /* label repaints via dirty; a tile that left
                                                            the current desktop leaves the panel at
                                                            the next reconcile poll (FilterList) */
            if (r->vdOk) { w->vdId = r->vdId; w->vdOk = 1; }
            w->dirty = 1; changed = 1;
        }
    }
    LeaveCriticalSection(&g_csWin);
    PerfEnd(&g_perfCollect, &tC);
    return changed | diff | (nDone < nWork ? 4 : 0);
}

static DWORD WINAPI CollectorThread(LPVOID p)
{
    (void)p;
    CoInitializeEx(NULL, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);   /* the shell's icon handlers are apartment-threaded */
    VdInit();                                         /* IVirtualDesktopManager on this apartment only */
    while (WaitForSingleObject(g_hColWake, INFINITE) == WAIT_OBJECT_0 && g_bRun) {
        int st;
        FsFrameCapture();                             /* the fullscreen frame request, if one is pending */
        st = CollectStep();
        if (st & 3) PostMessageW(g_hMsgWnd, WM_APP_ASYNC, (WPARAM)(st & 3), 0);
        if (st & 4) SetEvent(g_hColWake);             /* budget ran out: carry on right away */
    }
    VdShutdown();                                     /* released where it was created (same apartment) */
    CoUninitialize();
    return 0;
}

static void StartCollector(void)
{
    g_hColWake = CreateEventW(NULL, FALSE, FALSE, NULL);
    g_hColThread = CreateThread(NULL, 0, CollectorThread, NULL, 0, NULL);
    if (g_hColThread) SetThreadPriority(g_hColThread, THREAD_PRIORITY_BELOW_NORMAL);
}

static void StopCollector(void)
{
    g_bRun = 0;
    if (g_hColWake) SetEvent(g_hColWake);
    if (g_hColThread) {
        /* Exit runs on the hook's thread: join at most HOOK_BUDGET_MS so LowLevelHooksTimeout
           cannot drop the LL hook. A straggler may still be in FetchOne; FreeWinCache and
           CollectStep guard g_win under the CS. Always CloseHandle — the timeout path used to
           leak the thread HANDLE until process exit. */
        WaitForSingleObject(g_hColThread, HOOK_BUDGET_MS);
        CloseHandle(g_hColThread);
        g_hColThread = NULL;
    }
    if (g_hColWake) { CloseHandle(g_hColWake); g_hColWake = NULL; }
}

/* exe names are filled by FastCollect; elevated or blocked titles fall back to them */
static int MatchSearch(const WinInfo* w)
{
    if (!g_szSearch[0]) return 1;
    if (StrStrIW(w->title, g_szSearch)) return 1;
    return w->exe[0] && StrStrIW(w->exe, g_szSearch) != NULL;
}

/* tiles are the collected windows that pass the monitor restriction and the search filter */
/* the filter+partition rule shared by every rebuild: the per-monitor restriction when only one
   monitor shows, plus the search query, over the z-order snapshot (message-free). idx[] receives
   the g_win indices; ids[] optionally receives the same entries as identities for the reconciler. */
static int FilterList(int* idx, WinIdent* ids)
{
    int i, n = 0;
    HMONITOR only = (g_cfg.onlyOnThisMonitor && !g_cfg.showOnAllMonitors && g_iActiveMon < g_cMon)
                    ? g_mons[g_iActiveMon].hMon : NULL;
    EnterCriticalSection(&g_csWin);
    for (i = 0; i < g_cWin; i++)
        if ((!only || g_win[i].hMon == only) && MatchSearch(&g_win[i])
            && (g_cfg.vdMode || g_win[i].vdCur != VD_OTHER)) {   /* Windows 11 default: the current
                                                            desktop's windows; VirtualDesktops=1
                                                            lists every desktop. Unknown passes —
                                                            the filter never hides on a failed query */
            idx[n] = i;
            if (ids) { ids[n].hwnd = g_win[i].hwnd; ids[n].pid = g_win[i].pid; }
            n++;
        }
    LeaveCriticalSection(&g_csWin);
    return n;
}

static void RebuildTiles(void)
{
    g_cTile = FilterList(g_tile, NULL);
}

/* ---- theme ---- */
static int RegDword(LPCWSTR sub, LPCWSTR name, DWORD* out)
{
    DWORD cb = sizeof(DWORD), t = 0;
    return RegGetValueW(HKEY_CURRENT_USER, sub, name, RRF_RT_REG_DWORD, &t, out, &cb) == ERROR_SUCCESS;
}

static void DeleteTheme(void)
{
    if (g_th.bPanel) {
        DeleteObject(g_th.bPanel);
        DeleteObject(g_th.bSel);
        DeleteObject(g_th.bUnsel);
        DeleteObject(g_th.bClose);
        DeleteObject(g_th.bThumb);
    }
    ZeroMemory(&g_th, sizeof(g_th));
}

/* What the system theme says right now: the Windows (system) light/dark switch, the accent
   palette, whether the user shows the accent colour on system chrome (ColorPrevalence — the
   signal the real switcher uses to decide between its accent and neutral selection ring), and
   whether a high-contrast theme is active. Cheap (a few registry reads and one SPI call), so
   ShowSwitcher compares it with what the last BuildTheme saw at every show. */
static void ReadSystemTheme(int* light, COLORREF* light2, COLORREF* dark1, int* hc, int* cp)
{
    static const WCHAR pers[] = L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize";
    BYTE pal[32];
    DWORD cb = sizeof(pal), v = 0, col;
    BOOL opaque;
    HIGHCONTRASTW h;
    *light2 = RGB(76, 194, 255); *dark1 = RGB(0, 103, 192);
    /* the real Alt-Tab panel follows the Windows (system) theme, not the apps' one —
       reading the apps key first made the panel disagree with the system switcher */
    if (!RegDword(pers, L"SystemUsesLightTheme", &v))
        RegDword(pers, L"AppsUseLightTheme", &v);
    *light = v != 0;
    *cp = 0;
    RegDword(pers, L"ColorPrevalence", &v);       /* accent shown on title bars / windows */
    *cp = v != 0;
    if (RegGetValueW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\Accent",
                     L"AccentPalette", RRF_RT_REG_BINARY, NULL, pal, &cb) == ERROR_SUCCESS && cb >= 20) {
        *light2 = RGB(pal[4], pal[5], pal[6]);        /* AccentLight2 */
        *dark1  = RGB(pal[16], pal[17], pal[18]);     /* AccentDark1 */
    } else if (SUCCEEDED(DwmGetColorizationColor(&col, &opaque)))   /* no palette: the live DWM accent */
        *light2 = *dark1 = RGB((col >> 16) & 255, (col >> 8) & 255, col & 255);
    ZeroMemory(&h, sizeof(h));
    h.cbSize = sizeof(h);
    *hc = SystemParametersInfoW(SPI_GETHIGHCONTRAST, sizeof(h), &h, 0) && (h.dwFlags & HCF_HIGHCONTRASTON);
}

static int SystemThemeChanged(void)
{
    int light, hc, cp;
    COLORREF a, b;
    ReadSystemTheme(&light, &a, &b, &hc, &cp);
    return light != g_sysLight || hc != g_sysHc || cp != g_sysCp || a != g_sysAcc1 || b != g_sysAcc2;
}

/* Colours measured on Windows 11 (dark) and the matching WinUI light tokens. With "Follow
   Windows" every input comes from the current system theme: light/dark, accent, and — under a
   high-contrast theme — the user's own system colours. */
static void BuildTheme(void)
{
    COLORREF light2, dark1;
    int sysLight, hc, cp;
    DeleteTheme();
    g_themeEpoch++;                       /* cached theme-dependent pens must be rebuilt */
    ReadSystemTheme(&sysLight, &light2, &dark1, &hc, &cp);
    g_sysLight = sysLight; g_sysHc = hc; g_sysCp = cp; g_sysAcc1 = light2; g_sysAcc2 = dark1;
    g_th.light = g_cfg.colours ? g_cfg.colours == 2 : sysLight;
    if (g_th.light) {
        g_th.panel = RGB(243, 243, 243); g_th.tileSel = RGB(249, 249, 249); g_th.tileUnsel = RGB(218, 218, 218);
        g_th.stroke = RGB(218, 218, 218); g_th.text = RGB(26, 26, 26); g_th.textDim = RGB(95, 95, 95);
        g_th.thumbStroke = RGB(213, 213, 213);
        g_th.accent = dark1;
    } else {
        g_th.panel = RGB(32, 32, 32); g_th.tileSel = RGB(40, 40, 40); g_th.tileUnsel = RGB(11, 11, 11);
        g_th.stroke = RGB(10, 10, 10); g_th.text = RGB(255, 255, 255); g_th.textDim = RGB(197, 197, 197);
        g_th.thumbStroke = RGB(66, 66, 66);
        g_th.accent = light2;
    }
    /* Look 2027: the ring is the accent while the user shows the accent colour on system chrome
       (ColorPrevalence), and the neutral system-switcher ring otherwise — one more signal the
       panel shares with the real thing. */
    g_th.ring = cp ? g_th.accent : (g_th.light ? RGB(0, 0, 0) : RGB(255, 255, 255));
    if (hc && !g_cfg.colours) {           /* high contrast: the system's own colours, nothing invented */
        COLORREF win = GetSysColor(COLOR_WINDOW), txt = GetSysColor(COLOR_WINDOWTEXT);
        g_th.light = ((GetRValue(win) * 77 + GetGValue(win) * 151 + GetBValue(win) * 28) >> 8) > 127;
        g_th.panel = g_th.tileSel = g_th.tileUnsel = win;
        g_th.stroke = g_th.thumbStroke = g_th.text = txt;
        g_th.textDim = GetSysColor(COLOR_GRAYTEXT);
        g_th.accent = g_th.ring = GetSysColor(COLOR_HOTLIGHT);
    }
    g_th.bPanel = CreateSolidBrush(g_th.panel);
    g_th.bSel = CreateSolidBrush(g_th.tileSel);
    g_th.bUnsel = CreateSolidBrush(g_th.tileUnsel);
    g_th.bClose = CreateSolidBrush(RGB(193, 21, 36));
    g_th.bThumb = CreateSolidBrush(g_th.thumbStroke);
}

/* ---- layout (pure) ---- */
static void ComputeLayout(int workW, int workH, int dpi, int count, int strip, Layout* L)
{
    int gap = Sc(GAP_D, dpi), mx = Sc(MARGIN_X_D, dpi), my = Sc(MARGIN_Y_D, dpi);
    int availW = workW * PANEL_MAX_W_PCT / 100 - 2 * mx;
    int availH = workH * PANEL_MAX_H_PCT / 100 - 2 * my - strip;
    int maxW = Sc(TILE_W_D, dpi), minPW = Sc(EMPTY_W_D, dpi);
    int c, bestC = 1, bestW = 0, rows, used;
    ZeroMemory(L, sizeof(*L));
    if (count < 1) {
        L->pw = minPW; L->ph = 2 * my + strip + Sc(EMPTY_H_D, dpi);
        return;
    }
    for (c = 1; c <= count; c++) {                    /* biggest tile wins; ties prefer fewer rows */
        int r = (count + c - 1) / c;
        int w1 = (availW - (c - 1) * gap) / c;
        int w2 = (availH - (r - 1) * gap) / r * TILE_W_D / TILE_H_D;
        int w = w1 < w2 ? w1 : w2;
        if (w > maxW) w = maxW;
        if (w >= bestW) { bestW = w; bestC = c; }
    }
    if (bestW < 24) bestW = 24;
    rows = (count + bestC - 1) / bestC;
    L->cw = bestW; L->ch = bestW * TILE_H_D / TILE_W_D;
    L->cols = bestC; L->rows = rows;
    used = bestC * L->cw + (bestC - 1) * gap;
    L->pw = used + 2 * mx; L->ph = 2 * my + strip + rows * L->ch + (rows - 1) * gap;
    if (L->pw < minPW) L->pw = minPW;
    L->ox = (L->pw - used) / 2;
    L->oy = my + strip;
}

static void TilePos(const Layout* L, int cnt, int j, int dpi, int* px, int* py)
{
    int gap = Sc(GAP_D, dpi), row = j / L->cols, col = j % L->cols, off = 0;
    int last = cnt - (L->rows - 1) * L->cols;
    if (row == L->rows - 1 && last < L->cols) off = (L->cols - last) * (L->cw + gap) / 2;
    *px = L->ox + off + col * (L->cw + gap);
    *py = L->oy + row * (L->ch + gap);
}

/* ---- DWM thumbnails ----
   OmniTab / AltTabio measured pattern: register once, keep across shows, only update the
   destination when the tile moved, and hide (fVisible=FALSE) while the panel is down so DWM
   does not composite dozens of live surfaces in the background. */
static void UpdateThumbs(Overlay* o)
{
    BYTE on[MAX_WINDOWS];
    int s = (int)(o - g_ov), j, i;
    int hdr, ins;
    if (!o->hFront) return;                         /* cnt == 0 still runs the cleanup below */
    hdr = Sc(HDR_H_D, o->dpi);
    ins = Sc(THUMB_INSET_D, o->dpi);
    ZeroMemory(on, sizeof(on));
    for (j = 0; j < o->cnt; j++) {
        int wi = g_tile[o->list[j]];
        WinInfo* w = &g_win[wi];
        const RECT* t = &o->tr[j];
        int tagH = TileVdTag(w) ? Sc(15, o->dpi) : 0;      /* the tag strip shrinks the thumbnail area
                                                              exactly like PaintTile carved it */
        int bx = t->left + ins, by = t->top + hdr;
        int bw = t->right - t->left - 2 * ins, bh = t->bottom - by - ins - tagH;
        int dw = bw, dh = bh;
        SIZE src = { 0, 0 };
        DWM_THUMBNAIL_PROPERTIES pr;
        on[wi] = 1;
        o->noThumb[j] = 0;
        if (w->fsClass == 2) {            /* exclusive fullscreen: no redirection surface to sample,
                                              the thumbnail would be black — park it and let the
                                              frame cache or the labelled fallback carry the tile */
            o->noThumb[j] = 1;
            if (w->thumbs[s] && !IsRectEmpty(&w->thumbRc[s])) {
                DWM_THUMBNAIL_PROPERTIES pk;
                ZeroMemory(&pk, sizeof(pk));
                pk.dwFlags = DWM_TNP_VISIBLE;
                pk.fVisible = FALSE;
                DwmUpdateThumbnailProperties(w->thumbs[s], &pk);
                SetRectEmpty(&w->thumbRc[s]);     /* park once: no per-repaint DWM call */
            }
            continue;
        }
        if (!w->thumbs[s]) {
            SetRectEmpty(&w->thumbRc[s]);   /* a new registration knows nothing yet */
            if (FAILED(DwmRegisterThumbnail(o->hFront, w->hwnd, &w->thumbs[s]))) {
                w->thumbs[s] = NULL;
                o->noThumb[j] = 1;          /* Windows falls back to the centred app icon */
                continue;
            }
        }
        DwmQueryThumbnailSourceSize(w->thumbs[s], &src);
        if (src.cx > 0 && src.cy > 0 && bw > 0 && bh > 0) {
            if ((LONGLONG)src.cx * bh > (LONGLONG)src.cy * bw) dh = (int)((LONGLONG)bw * src.cy / src.cx);
            else dw = (int)((LONGLONG)bh * src.cx / src.cy);
        }
        ZeroMemory(&pr, sizeof(pr));
        pr.dwFlags = DWM_TNP_RECTDESTINATION | DWM_TNP_VISIBLE;
        pr.fVisible = TRUE;
        pr.rcDestination.left = bx + (bw - dw) / 2;
        pr.rcDestination.top = by + (bh - dh) / 2;
        pr.rcDestination.right = pr.rcDestination.left + dw;
        pr.rcDestination.bottom = pr.rcDestination.top + dh;
        /* always touch VISIBLE on a show (thumbs were hidden on dismiss); RECT only if moved */
        if (!EqualRect(&w->thumbRc[s], &pr.rcDestination)) {
            DwmUpdateThumbnailProperties(w->thumbs[s], &pr);
            w->thumbRc[s] = pr.rcDestination;
        } else {
            pr.dwFlags = DWM_TNP_VISIBLE;
            DwmUpdateThumbnailProperties(w->thumbs[s], &pr);
        }
    }
    for (i = 0; i < g_cWin; i++)
        if (!on[i] && g_win[i].thumbs[s]) {
            DwmUnregisterThumbnail(g_win[i].thumbs[s]);
            g_win[i].thumbs[s] = NULL;
            SetRectEmpty(&g_win[i].thumbRc[s]);
        }
}

/* park live thumbnails while the panel is hidden: keeps registrations warm, stops DWM work */
static void HideThumbs(void)
{
    int s, i;
    DWM_THUMBNAIL_PROPERTIES pr;
    ZeroMemory(&pr, sizeof(pr));
    pr.dwFlags = DWM_TNP_VISIBLE;
    pr.fVisible = FALSE;
    for (s = 0; s < g_cOv && s < MAX_MONITORS; s++)
        for (i = 0; i < g_cWin; i++)
            if (g_win[i].thumbs[s]) DwmUpdateThumbnailProperties(g_win[i].thumbs[s], &pr);
}

/* ---- tile tooltips ----
   One tool per tile rectangle (the rects follow every relayout); the text is delivered through
   TTN_GETDISPINFO the moment the tooltip is about to show, so nothing is queried until the
   user actually hovers. The process data costs a few kernel calls at hover speed and never
   touches the switching hot path. */

static void FmtBytes(DWORD64 cb, WCHAR* psz)
{
    DWORD64 w;
    int f;
    LPCWSTR u;
    if (cb >= 0x40000000)    { w = cb >> 30; f = (int)(((cb & 0x3FFFFFFF) * 10) >> 30); u = L"GB"; }
    else if (cb >= 0x100000) { w = cb >> 20; f = (int)(((cb & 0xFFFFF) * 10) >> 20); u = L"MB"; }
    else                     { w = cb >> 10; f = (int)(((cb & 0x3FF) * 10) >> 10); u = L"KB"; }
    if (w >= 100 || !f) wsprintfW(psz, L"%u %s", (UINT)w, u);
    else wsprintfW(psz, L"%u.%u %s", (UINT)w, f, u);
}

static void FmtDuration(DWORD64 sec, WCHAR* psz)
{
    UINT h = (UINT)(sec / 3600), m = (UINT)(sec / 60) % 60, s = (UINT)(sec % 60);
    if (h) wsprintfW(psz, L"%u:%02u:%02u", h, m, s);
    else wsprintfW(psz, L"%u:%02u", m, s);
}

/* the tooltip body: exe + PID (+ 32-bit marker), working set with its peak, commit charge,
   total CPU time, the local start time with uptime, and the window class. exe/pid/cls are
   copied under the lock — the collector updates them. */
static LPCWSTR TileTipText(const WinInfo* w)
{
    static WCHAR s_tip[1600];             /* Tr() values may be long; wsprintfW caps at 1024 */
    WCHAR exe[64], cls[40], line[320], num[64];
    HANDLE hp;
    DWORD pid;
    DWORD64 k, u, created, cpu = 0, now, up = 0, mem = 0, peak = 0, commit = 0;
    FILETIME ftC, ftX, ftK, ftU, ftNow;
    SYSTEMTIME stC, stL;
    PROCESS_MEMORY_COUNTERS pmc;
    BOOL wow = FALSE;
    int haveTimes = 0;
    EnterCriticalSection(&g_csWin);
    pid = w->pid;
    lstrcpynW(exe, w->exe, 64);
    lstrcpynW(cls, w->cls, 40);
    LeaveCriticalSection(&g_csWin);
    hp = pid ? OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid) : NULL;
    if (hp) {
        if (GetProcessTimes(hp, &ftC, &ftX, &ftK, &ftU)) {
            k = ((DWORD64)ftK.dwHighDateTime << 32) | ftK.dwLowDateTime;
            u = ((DWORD64)ftU.dwHighDateTime << 32) | ftU.dwLowDateTime;
            cpu = (k + u) / 10000000;
            created = ((DWORD64)ftC.dwHighDateTime << 32) | ftC.dwLowDateTime;
            GetSystemTimeAsFileTime(&ftNow);
            now = ((DWORD64)ftNow.dwHighDateTime << 32) | ftNow.dwLowDateTime;
            up = created && now > created ? (now - created) / 10000000 : 0;
            haveTimes = 1;
        }
        IsWow64Process(hp, &wow);                     /* stays FALSE when it fails or is native */
        ZeroMemory(&pmc, sizeof(pmc));
        pmc.cb = sizeof(pmc);
        if (GetProcessMemoryInfo(hp, &pmc, sizeof(pmc))) {
            mem = pmc.WorkingSetSize;
            peak = pmc.PeakWorkingSetSize;            /* the high-water mark: how much it used at worst */
            commit = pmc.PagefileUsage;               /* commit charge: what it actually allocated */
        }
        CloseHandle(hp);
    }
    if (exe[0]) wnsprintfW(s_tip, 1600, L"%s (PID %lu%s%s)", exe, pid, wow ? L", " : L"", wow ? Tr(L"32-bit") : L"");
    else wnsprintfW(s_tip, 1600, L"PID %lu", pid);
    if (mem) {
        FmtBytes(mem, num);
        if (peak > mem) {
            WCHAR num2[64];
            FmtBytes(peak, num2);
            wnsprintfW(line, 320, L"\r\n%s: %s (%s: %s)", Tr(L"Memory"), num, Tr(L"Peak"), num2);
        } else wnsprintfW(line, 320, L"\r\n%s: %s", Tr(L"Memory"), num);
        StrCatBuffW(s_tip, line, 1600);
    }
    if (commit) {
        FmtBytes(commit, num);
        wnsprintfW(line, 320, L"\r\n%s: %s", Tr(L"Commit"), num);
        StrCatBuffW(s_tip, line, 1600);
    }
    if (haveTimes) {
        FmtDuration(cpu, num);
        wnsprintfW(line, 320, L"\r\n%s: %s", Tr(L"CPU time"), num);
        StrCatBuffW(s_tip, line, 1600);
        FileTimeToSystemTime(&ftC, &stC);
        if (!SystemTimeToTzSpecificLocalTime(NULL, &stC, &stL)) stL = stC;
        if (up) {
            FmtDuration(up, num);
            wnsprintfW(line, 320, L"\r\n%s: %02u:%02u (%s)", Tr(L"Started"), stL.wHour, stL.wMinute, num);
        } else wnsprintfW(line, 320, L"\r\n%s: %02u:%02u", Tr(L"Started"), stL.wHour, stL.wMinute);
        StrCatBuffW(s_tip, line, 1600);
    }
    if (cls[0]) {
        wnsprintfW(line, 320, L"\r\n%s: %s", Tr(L"Class"), cls);
        StrCatBuffW(s_tip, line, 1600);
    }
    return s_tip;
}

/* the tooltip window; created once per overlay pair, owned by the front window. The
   Common-Controls v6 assembly the manifest depends on registers TOOLTIPS_CLASS at startup. */
static void EnsureTooltip(Overlay* o)
{
    if (o->hTip) return;
    o->hTip = CreateWindowExW(WS_EX_TOPMOST | WS_EX_NOACTIVATE, TOOLTIPS_CLASSW, NULL,
        WS_POPUP | TTS_NOPREFIX | TTS_ALWAYSTIP, 0, 0, 0, 0, o->hFront, NULL, g_hInst, NULL);
    if (o->hTip) {
        SendMessageW(o->hTip, TTM_SETMAXTIPWIDTH, 0, 280);    /* our \r\n lines never wrap */
        o->tipTools = 0;
    }
}

/* keep one tool per tile; called from LayoutOverlay so the rects follow the layout */
static void UpdateTooltipTools(Overlay* o)
{
    TOOLINFOW ti;
    int j;
    if (!o->hTip) return;
    ZeroMemory(&ti, sizeof(ti));
    ti.cbSize = sizeof(ti);
    ti.hwnd = o->hFront;
    ti.uFlags = TTF_SUBCLASS;
    ti.lpszText = LPSTR_TEXTCALLBACK;
    for (j = 0; j < o->cnt; j++) {
        ti.uId = (UINT_PTR)j;
        ti.rect = o->tr[j];
        if (j < o->tipTools) SendMessageW(o->hTip, TTM_NEWTOOLRECTW, 0, (LPARAM)&ti);
        else SendMessageW(o->hTip, TTM_ADDTOOLW, 0, (LPARAM)&ti);
    }
    for (; j < o->tipTools; j++) {
        ti.uId = (UINT_PTR)j;
        SendMessageW(o->hTip, TTM_DELTOOLW, 0, (LPARAM)&ti);
    }
    o->tipTools = o->cnt;
}

/* ---- overlay windows ---- */
static HFONT MkFont(int dpi, int h, LPCWSTR face)
{
    return CreateFontW(-Sc(h, dpi), 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET,
        OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, face);
}

static void FreeFontsPens(Overlay* o)
{
    if (o->hdc) SelectObject(o->hdc, GetStockObject(SYSTEM_FONT));   /* a font still selected into the backbuffer DC cannot be deleted: it leaked */
    if (o->fTitle) { DeleteObject(o->fTitle); DeleteObject(o->fSmall); DeleteObject(o->fSearch); DeleteObject(o->fGlyph); o->fTitle = NULL; }
    if (o->penAccent) { DeleteObject(o->penAccent); DeleteObject(o->penDark); o->penAccent = NULL; }
}

static void EnsureFonts(Overlay* o)
{
    if (o->fTitle && o->fontDpi == o->dpi && o->penEpoch == g_themeEpoch) return;
    FreeFontsPens(o);
    o->fTitle  = MkFont(o->dpi, 15, L"Segoe UI");
    o->fSmall  = MkFont(o->dpi, 11, L"Segoe UI");
    o->fSearch = MkFont(o->dpi, 14, L"Segoe UI");
    o->fGlyph  = MkFont(o->dpi, 10, CloseGlyphIsMdl() ? L"Segoe MDL2 Assets" : L"Segoe UI");
    o->penAccent = CreatePen(PS_INSIDEFRAME, Sc(RING_W_D, o->dpi), g_th.ring);
    o->penDark   = CreatePen(PS_INSIDEFRAME, Sc(RING_DARK_D, o->dpi), g_th.stroke);
    o->fontDpi = o->dpi;
    o->penEpoch = g_themeEpoch;
}

static void EnsureBackbuffer(Overlay* o)
{
    if (o->hbm && o->bw == o->L.pw && o->bh == o->L.ph) return;
    if (!o->hdc) { o->hdc = CreateCompatibleDC(NULL); SetBkMode(o->hdc, TRANSPARENT); }
    if (o->hbm) { SelectObject(o->hdc, o->hbmOld); DibRelease(o->hbm); }
    /* the backbuffer is a pooled 32 bpp top-down DIB section now (it was a DDB taken off the
       screen DC): identical GDI semantics, but an equal-size realloc after a DPI/topology
       change — and the twin monitor's identical panel — come from the shared pool instead of
       the allocator */
    o->hbm = DibAcquire(o->L.pw, o->L.ph, NULL);
    o->hbmOld = (HBITMAP)SelectObject(o->hdc, o->hbm);
    o->bw = o->L.pw; o->bh = o->L.ph;
}

static void FreeBackbuffer(Overlay* o, int force)
{
    /* force: always; else release when the surface is larger than ~1.5 MP (~6 MB at 32 bpp).
       Keeping small panels warm helps the next Alt+Tab; large multi-monitor buffers do not. */
    if (!o->hbm || (!force && (LONGLONG)o->bw * o->bh < 1500000)) return;
    if (o->hdc) SelectObject(o->hdc, o->hbmOld);
    DibRelease(o->hbm);                               /* back to the shared pool (bounded there) */
    o->hbm = NULL; o->bw = o->bh = 0;
}

/* push the backbuffer (or one rect of it) to the screen right now: no WM_PAINT round trip */
static void BltOverlay(const Overlay* o, const RECT* r)
{
    HDC wdc;
    if (!o->hbm || !o->hFront) return;
    wdc = GetDC(o->hFront);
    if (!wdc) return;
    if (r) BitBlt(wdc, r->left, r->top, r->right - r->left, r->bottom - r->top, o->hdc, r->left, r->top, SRCCOPY);
    else BitBlt(wdc, 0, 0, o->bw, o->bh, o->hdc, 0, 0, SRCCOPY);
    ReleaseDC(o->hFront, wdc);
}

static int CreateOverlayWindows(Overlay* o)
{
    DWORD ex = WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE;
    int off = 1, round = 2;
    if (o->hTip) { DestroyWindow(o->hTip); o->hTip = NULL; }       /* owned by the front window */
    if (o->hBack) { DestroyWindow(o->hBack); o->hBack = NULL; }    /* never leak a partial pair */
    if (o->hFront) { DestroyWindow(o->hFront); o->hFront = NULL; }
    o->tracking = 0;    /* TME_LEAVE was armed on the old HWND: re-arm on the new one or hover-leave dies */
    o->hBack = CreateWindowExW(ex | (g_cfg.background == 0 ? WS_EX_LAYERED : 0), APP_BACKDROP, L"", WS_POPUP,
        0, 0, 100, 100, NULL, NULL, g_hInst, o);
    o->hFront = CreateWindowExW(ex | WS_EX_LAYERED, APP_OVERLAY, L"", WS_POPUP,
        0, 0, 100, 100, NULL, NULL, g_hInst, o);
    if (!o->hBack || !o->hFront) {
        if (o->hBack) DestroyWindow(o->hBack);
        if (o->hFront) DestroyWindow(o->hFront);
        o->hBack = o->hFront = NULL;
        return 0;
    }
    EnsureTooltip(o);
    SetLayeredWindowAttributes(o->hFront, KEY_COLOR, 0, LWA_COLORKEY);
    DwmSetWindowAttribute(o->hBack, K_DWM_TRANSITIONS, &off, sizeof(off));
    DwmSetWindowAttribute(o->hFront, K_DWM_TRANSITIONS, &off, sizeof(off));
    DwmSetWindowAttribute(o->hBack, K_DWM_CORNER, &round, sizeof(round));
    /* background: 0 see-through (layered alpha), 1 blurred acrylic (OmniTab-style), 2 solid opaque */
    if (g_cfg.background == 0) {
        SetLayeredWindowAttributes(o->hBack, 0, 235, LWA_ALPHA);
        o->backKind = 0;
    } else if (g_cfg.background == 1) {
        MARGINS m = { -1, -1, -1, -1 };
        int acrylic = 3;                              /* DWMSBT_TRANSIENTWINDOW = Acrylic */
        DwmExtendFrameIntoClientArea(o->hBack, &m);
        if (SUCCEEDED(DwmSetWindowAttribute(o->hBack, K_DWM_BACKDROP, &acrylic, sizeof(acrylic))))
            o->backKind = 2;
        else if (pSetWCA) o->backKind = 3;            /* AccentPolicy blur fallback (Win10) */
        else {
            SetWindowLongPtrW(o->hBack, GWL_EXSTYLE, GetWindowLongPtrW(o->hBack, GWL_EXSTYLE) | WS_EX_LAYERED);
            SetLayeredWindowAttributes(o->hBack, 0, 235, LWA_ALPHA);
            o->backKind = 0;
        }
    } else {
        int none = 1;                                 /* DWMSBT_NONE — no mica/acrylic under solid fill */
        DwmSetWindowAttribute(o->hBack, K_DWM_BACKDROP, &none, sizeof(none));
        o->backKind = 1;
    }
    return 1;
}

static void DestroyOverlayWindows(void)
{
    int i;
    DestroyThumbs();
    for (i = 0; i < MAX_MONITORS; i++) {
        Overlay* o = &g_ov[i];
        if (o->hTip) { DestroyWindow(o->hTip); o->hTip = NULL; }
        if (o->hFront) DestroyWindow(o->hFront);
        if (o->hBack) DestroyWindow(o->hBack);
        o->hFront = o->hBack = NULL;
        FreeBackbuffer(o, 1);
        if (o->hdc) { DeleteDC(o->hdc); o->hdc = NULL; }
        FreeFontsPens(o);
    }
}

/* per-show backdrop tweaks that depend on the theme.
   OmniTab (and the DWM research behind it): acrylic only blurs when DWM thinks the frame is
   active; an always-NOACTIVATE panel must be told so via WM_NCACTIVATE just before it shows.
   Backgrounds are on the panel host (hBack), never a full-screen dim of the desktop. */
static void PrepareBackdrop(Overlay* o)
{
    if (!o->hBack) return;
    if (o->backKind == 2) {
        BOOL dark = !g_th.light;
        DwmSetWindowAttribute(o->hBack, K_DWM_DARK, &dark, sizeof(dark));
        SendMessageW(o->hBack, WM_NCACTIVATE, TRUE, 0);
    } else if (o->backKind == 3) {
        ACCENTPOLICY ap = { 4, 2, 0xCC000000u | (g_th.panel & 0xFFFFFFu), 0 };
        WCADATA d = { 19, &ap, sizeof(ap) };
        if (pSetWCA) pSetWCA(o->hBack, &d);
    } else if (o->backKind == 1) {
        /* solid: keep DWMSBT_NONE so a prior acrylic choice cannot leave mica under the fill */
        int none = 1;
        DwmSetWindowAttribute(o->hBack, K_DWM_BACKDROP, &none, sizeof(none));
    }
}

/* ---- fullscreen + live session ---- */

/* does this rect physically cover monitor m? tolerance: a few px of slop for borderless apps
   that size themselves one pixel short */
static BOOL CoversMon(const RECT* rc, int m)
{
    const RECT* mr = &g_mons[m].rcMon;
    return rc->left <= mr->left + 8 && rc->top <= mr->top + 8 &&
           rc->right >= mr->right - 8 && rc->bottom >= mr->bottom - 8;
}

/* which monitor does this rect (nearly) cover, or -1 */
static int MonCovering(const RECT* rc)
{
    int m;
    for (m = 0; m < g_cMon; m++) if (CoversMon(rc, m)) return m;
    return -1;
}

/* per monitor: is the live mode different from the desktop (registry) mode? An exclusive-
   fullscreen game switches the display mode; borderless apps do not. One kernel call per
   monitor per tick — no messages, no cost to the hook. Returns whether anything changed. */
static int FsModeRefresh(void)
{
    int m, i, changed = 0;
    BYTE cov[MAX_MONITORS];
    EnterCriticalSection(&g_csWin);
    for (m = 0; m < g_cMon; m++) {                    /* only a monitor some window covers can host a
                                                         fullscreen tile: the display-mode query (a driver
                                                         round trip) is skipped for every other one */
        cov[m] = 0;
        for (i = 0; i < g_cWin && !cov[m]; i++) cov[m] = (BYTE)CoversMon(&g_win[i].rcWin, m);
    }
    LeaveCriticalSection(&g_csWin);
    for (m = 0; m < g_cMon; m++) {
        DEVMODEW dm;
        BYTE diff = 0;
        if (cov[m]) {
            ZeroMemory(&dm, sizeof(dm));
            dm.dmSize = sizeof(dm);
            diff = (BYTE)(EnumDisplaySettingsExW(g_mons[m].dev, ENUM_CURRENT_SETTINGS, &dm, 0) &&
                   (dm.dmPelsWidth != g_mons[m].modeW || dm.dmPelsHeight != g_mons[m].modeH));
        }
        if (g_monModeDiff[m] != diff) { g_monModeDiff[m] = diff; changed = 1; }
    }
    return changed;
}

/* classify every window: 0 windowed, 1 covers a monitor (borderless — DWM composes, thumbnail
   works), 2 covers a monitor in a foreign mode (exclusive — no redirection surface, thumbnail
   would be black). Called under the lock after every snapshot. Returns how many re-classified. */
static int FsClassRefresh(void)
{
    int i, m, changed = 0;
    EnterCriticalSection(&g_csWin);
    for (i = 0; i < g_cWin; i++) {
        BYTE c = 0;
        for (m = 0; m < g_cMon; m++)
            if (CoversMon(&g_win[i].rcWin, m)) { c = g_monModeDiff[m] ? 2 : 1; break; }
        if (g_win[i].fsClass != c) { g_win[i].fsClass = c; changed++; }
    }
    LeaveCriticalSection(&g_csWin);
    return changed;
}

/* drop the cached frame. The cache is a session thing: it lives only while the panel shows and
   dies at hide, session lock / disconnect, suspend, window death or an identity change — it is
   resident screen content, so it is opt-in, memory-only and never written anywhere. */
static void FsFrameFree(void)
{
    EnterCriticalSection(&g_csWin);
    g_fsId.hwnd = NULL; g_fsId.pid = 0;
    if (g_fsHbm) { DibDiscard(g_fsHbm); g_fsHbm = NULL; }   /* screen content: never parked in the pool */
    g_fsW = g_fsH = 0;
    LeaveCriticalSection(&g_csWin);
}

/* draw the cached frame into a tile's thumbnail area. The DIB is stolen out of the cache for
   the duration of the blit (the collector may replace it concurrently) and freed afterwards —
   no lock is held across the copy. */
static BOOL FsFrameDraw(HDC hdc, const RECT* br, const WinInfo* w)
{
    HBITMAP hb = NULL;
    int fw, fh;
    EnterCriticalSection(&g_csWin);
    if (g_fsHbm && g_fsW && g_fsH && g_fsId.hwnd == w->hwnd && g_fsId.pid == w->pid) {
        hb = g_fsHbm; fw = g_fsW; fh = g_fsH;
        g_fsHbm = NULL;                               /* ownership moves to this blit */
    }
    LeaveCriticalSection(&g_csWin);
    if (!hb) return FALSE;
    {
        HDC mdc = CreateCompatibleDC(hdc);
        if (mdc) {
            HGDIOBJ old = SelectObject(mdc, hb);
            SetStretchBltMode(hdc, COLORONCOLOR);
            StretchBlt(hdc, br->left, br->top, br->right - br->left, br->bottom - br->top,
                       mdc, 0, 0, fw, fh, SRCCOPY);
            SelectObject(mdc, old);
            DeleteDC(mdc);
        }
        DibDiscard(hb);                               /* the frame was stolen out of the cache: it ends here */
        return mdc != NULL;
    }
}

/* collector thread: one small frame of the requested fullscreen foreground. GDI work off the
   hook's thread; the store is a single slot keyed by identity. A frame that sampled all-black
   (exclusive modes sometimes still hand back a dead surface) is rejected so the tile keeps its
   labelled fallback. */
static void FsFrameCapture(void)
{
    WinIdent req;
    RECT rc;
    int w, h, fw, fh, i, lit = 0;
    DWORD stride;
    HDC sdc, mdc;
    HBITMAP hb = NULL;
    BYTE* bits = NULL;
    EnterCriticalSection(&g_csWin);
    req = g_fsReq;
    g_fsReq.hwnd = NULL; g_fsReq.pid = 0;
    LeaveCriticalSection(&g_csWin);
    if (!req.hwnd || !g_cfg.fullFrames) return;
    if (!IsWindow(req.hwnd) || !GetWindowRect(req.hwnd, &rc)) return;
    if (MonCovering(&rc) < 0) return;                 /* it no longer covers a monitor */
    w = rc.right - rc.left; h = rc.bottom - rc.top;
    if (w <= 0 || h <= 0) return;
    fw = w > FS_FRAME_MAX_W ? FS_FRAME_MAX_W : w;
    fh = (int)((LONGLONG)h * fw / w);
    if (fh < 1) fh = 1;
    sdc = GetDC(NULL);
    if (!sdc) return;
    mdc = CreateCompatibleDC(sdc);
    if (mdc) {
        hb = DibAcquire(fw, fh, (void**)&bits);
        if (hb) {                                     /* a DIB section always delivers its bits pointer */
            HGDIOBJ old = SelectObject(mdc, hb);
            SetStretchBltMode(mdc, COLORONCOLOR);
            StretchBlt(mdc, 0, 0, fw, fh, sdc, rc.left, rc.top, w, h, SRCCOPY);
            SelectObject(mdc, old);
            stride = (DWORD)fw * 4;
            for (i = 0; i < 64 && !lit; i++)          /* spread sample: reject a dead black surface */
                if (bits[((i * 37) % fh) * stride + ((i * 91) % fw) * 4] |
                    bits[((i * 37) % fh) * stride + ((i * 91) % fw) * 4 + 1] |
                    bits[((i * 37) % fh) * stride + ((i * 91) % fw) * 4 + 2]) lit = 1;
        }
        DeleteDC(mdc);
    }
    ReleaseDC(NULL, sdc);
    if (hb && lit) {
        EnterCriticalSection(&g_csWin);
        if (g_fsHbm) DibDiscard(g_fsHbm);
        g_fsHbm = hb; g_fsW = fw; g_fsH = fh;
        g_fsId = req;
        LeaveCriticalSection(&g_csWin);
    } else if (hb) {
        DibDiscard(hb);
    }
}

/* UI tick: when the opt-in is on and the foreground physically covers a monitor that is running
   a foreign mode, ask the collector for a frame. The hook's path never captures or waits. */
static void FsFrameRequestTick(void)
{
    HWND fg;
    RECT rc;
    int m;
    DWORD pid = 0;
    if (!g_cfg.fullFrames) return;
    fg = GetForegroundWindow();
    if (!fg || !GetWindowRect(fg, &rc) || (m = MonCovering(&rc)) < 0 || !g_monModeDiff[m]) return;
    GetWindowThreadProcessId(fg, &pid);
    EnterCriticalSection(&g_csWin);
    g_fsReq.hwnd = fg; g_fsReq.pid = pid;
    LeaveCriticalSection(&g_csWin);
    SetEvent(g_hColWake);
}

/* the cursor clip. A game confines the cursor with ClipCursor and the docs say it must release
   before yielding; some do not. While our panel is visible, a clip that still (nearly) equals
   one monitor's rect and whose owner no longer covers that monitor is a leak: release it — but
   only then. Cancelling back to the game re-confines (or the game has a bug of its own). */
static void ClipGuardTick(void)
{
    RECT clip, frc;
    int m = -1, i;
    HWND fg;
    if (!GetClipCursor(&clip)) return;
    if (clip.left <= GetSystemMetrics(SM_XVIRTUALSCREEN) &&
        clip.top <= GetSystemMetrics(SM_YVIRTUALSCREEN) &&
        clip.right >= GetSystemMetrics(SM_XVIRTUALSCREEN) + GetSystemMetrics(SM_CXVIRTUALSCREEN) &&
        clip.bottom >= GetSystemMetrics(SM_YVIRTUALSCREEN) + GetSystemMetrics(SM_CYVIRTUALSCREEN))
        return;                                       /* the whole desktop: nothing is clipped */
    for (i = 0; i < g_cMon && m < 0; i++) {
        const RECT* mr = &g_mons[i].rcMon;
        if (clip.left >= mr->left - 8 && clip.top >= mr->top - 8 &&
            clip.right <= mr->right + 8 && clip.bottom <= mr->bottom + 8 &&
            clip.right - clip.left > (mr->right - mr->left) * 3 / 4 &&
            clip.bottom - clip.top > (mr->bottom - mr->top) * 3 / 4)
            m = i;                                    /* the clip ≈ this monitor */
    }
    if (m < 0) return;                                /* a custom narrow clip is none of our business */
    fg = GetForegroundWindow();
    if (!fg || !GetWindowRect(fg, &frc) || CoversMon(&frc, m)) return;   /* the game still owns it */
    ClipCursor(NULL);
}

/* Pure session reconcile — testable without a desktop. old[] is the visible session in display
   order with the selection index; nw[] is the candidate set now (z order). Policy:
   - survivors keep their display order, so numbers stay where the user learned them and a title
     that changed never moves the selected tile on its own (the next keystroke re-filters);
   - additions go to the end (search: the caller passes only matches, so a window that starts
     matching appears without moving the selection);
   - the selection follows IDENTITY, not the index: to the moved position if it survived, else to
     the nearest previous neighbour by the old order, else the following one, else the first.
   out[] receives the new display order as indices into nw[]; returns the new selection (-1 empty). */
static int ReconcileSession(const WinIdent* old, int nOld, int oldSel,
                            const WinIdent* nw, int nNew, int* out, int* nOut)
{
    BYTE used[MAX_WINDOWS] = { 0 };
    int i, j, k, sel = -1;
    *nOut = 0;
    for (i = 0; i < nOld; i++)                        /* survivors keep their order */
        for (j = 0; j < nNew; j++)
            if (!used[j] && nw[j].hwnd == old[i].hwnd && nw[j].pid == old[i].pid) {
                used[j] = 1; out[(*nOut)++] = j; break;
            }
    for (j = 0; j < nNew; j++)                        /* additions at the end */
        if (!used[j]) out[(*nOut)++] = j;
    if (oldSel >= 0 && oldSel < nOld) {
        for (k = 0; k < *nOut && sel < 0; k++)        /* same window, wherever it sits now */
            if (nw[out[k]].hwnd == old[oldSel].hwnd && nw[out[k]].pid == old[oldSel].pid) sel = k;
        for (i = oldSel - 1; i >= 0 && sel < 0; i--)  /* it died: the previous neighbour first */
            for (k = 0; k < *nOut && sel < 0; k++)
                if (nw[out[k]].hwnd == old[i].hwnd && nw[out[k]].pid == old[i].pid) sel = k;
        for (i = oldSel + 1; i < nOld && sel < 0; i++)/* then the following one */
            for (k = 0; k < *nOut && sel < 0; k++)
                if (nw[out[k]].hwnd == old[i].hwnd && nw[out[k]].pid == old[i].pid) sel = k;
    }
    if (sel < 0) sel = *nOut ? 0 : -1;
    return sel;
}

/* the identity of session tile p, under the lock */
static WinIdent TileIdentity(int p)
{
    WinIdent id = { NULL, 0 };
    EnterCriticalSection(&g_csWin);
    if (p >= 0 && p < g_cTile) { id.hwnd = g_win[g_tile[p]].hwnd; id.pid = g_win[g_tile[p]].pid; }
    LeaveCriticalSection(&g_csWin);
    return id;
}

/* the session tile index currently holding this identity, or -1 */
static int TileIndexOfId(WinIdent id)
{
    int i, hit = -1;
    EnterCriticalSection(&g_csWin);
    for (i = 0; i < g_cTile; i++)
        if (g_win[g_tile[i]].hwnd == id.hwnd && g_win[g_tile[i]].pid == id.pid) { hit = i; break; }
    LeaveCriticalSection(&g_csWin);
    return hit;
}

/* out-of-context WinEvent: a session window died or changed its title. No DLL is injected; the
   callback runs on this thread and only coalesces one reconcile message. */
static void CALLBACK WinEvtCb(HWINEVENTHOOK h, DWORD ev, HWND hwnd, LONG idObj, LONG idChild, DWORD tid, DWORD t)
{
    int i, hit = 0;
    (void)h; (void)tid; (void)t;
    if (ev != EVENT_OBJECT_DESTROY && ev != EVENT_OBJECT_NAMECHANGE) return;
    if (idObj != OBJID_WINDOW || idChild != CHILDID_SELF) return;
    if (!g_bVisible || !hwnd) return;
    EnterCriticalSection(&g_csWin);
    for (i = 0; i < g_cTile && !hit; i++)
        hit = g_win[g_tile[i]].hwnd == hwnd;          /* only our visible session reacts */
    LeaveCriticalSection(&g_csWin);
    if (hit && InterlockedCompareExchange(&g_reconQ, 1, 0) == 0)
        PostMessageW(g_hMsgWnd, WM_APP_RECONCILE, 0, 0);
}

/* paint + place + show the chrome. Thumbnails are a second pass (RevealAllThumbs) so every
   monitor's panel is on screen before any DwmRegisterThumbnail cost — OmniTab's Prepare/Reveal. */
/* an unchanged position or size is never re-applied: re-sizing a layered window makes DWM
   reallocate its surface, and consecutive Alt+Tabs over the same tile count land on the very
   same geometry (the warm-up parks the pair at 1x1, which simply differs and takes the full path) */
static UINT PlaceFlags(HWND h, int x, int y, int w, int ht, UINT fl)
{
    RECT r;
    if (GetWindowRect(h, &r)) {
        if (r.left == x && r.top == y) fl |= SWP_NOMOVE;
        if (r.right - r.left == w && r.bottom - r.top == ht) fl |= SWP_NOSIZE;
    }
    return fl;
}

static void LayoutOverlay(Overlay* o)
{
    int p, j, strip = g_szSearch[0] ? Sc(STRIP_D, o->dpi) : 0;
    int workW = o->rcWork.right - o->rcWork.left, workH = o->rcWork.bottom - o->rcWork.top;
    int px, py;
    UINT show = g_bVisible ? SWP_SHOWWINDOW : 0;
    LARGE_INTEGER tL;
    PerfBegin(&tL);                                   /* µs chronometer: one overlay's full relayout pass */
    o->cnt = 0;
    for (p = 0; p < g_cTile; p++) {
        o->jOf[p] = -1;
        if (g_cfg.onlyOnThisMonitor && g_win[g_tile[p]].hMon != o->hMon) continue;
        o->jOf[p] = (short)o->cnt;
        o->list[o->cnt++] = (short)p;
    }
    ComputeLayout(workW, workH, o->dpi, o->cnt, strip, &o->L);
    for (j = 0; j < o->cnt; j++) {
        int x, y;
        TilePos(&o->L, o->cnt, j, o->dpi, &x, &y);
        o->tr[j].left = x; o->tr[j].top = y;
        o->tr[j].right = x + o->L.cw; o->tr[j].bottom = y + o->L.ch;
    }
    ZeroMemory(o->noThumb, sizeof(o->noThumb));
    px = o->rcWork.left + (workW - o->L.pw) / 2;
    py = o->rcWork.top + (workH - o->L.ph) / 2;
    if (g_cfg.panelAnchor) {                          /* pin away from the taskbar (Build 2.05) */
        int mi, e, mx = Sc(MARGIN_X_D, o->dpi), my = Sc(MARGIN_Y_D, o->dpi);
        for (mi = 0; mi < g_cMon; mi++) if (g_mons[mi].hMon == o->hMon) break;
        e = mi < g_cMon ? TaskbarEdgeFor(mi) : -1;
        if (e == 0)      py = o->rcWork.bottom - o->L.ph - my;   /* bar on top: panel to the bottom */
        else if (e == 1) py = o->rcWork.top + my;                /* bar at the bottom: panel to the top */
        else if (e == 2) px = o->rcWork.right - o->L.pw - mx;    /* bar on the left: panel to the right */
        else if (e == 3) px = o->rcWork.left + mx;               /* bar on the right: panel to the left */
        if (px < o->rcWork.left) px = o->rcWork.left;
        if (py < o->rcWork.top)  py = o->rcWork.top;
        if (px + o->L.pw > o->rcWork.right)  px = o->rcWork.right - o->L.pw;
        if (py + o->L.ph > o->rcWork.bottom) py = o->rcWork.bottom - o->L.ph;
    }
    EnsureBackbuffer(o);
    {
        LARGE_INTEGER tP;                             /* RenderFull alone: shows how much of the relayout is GDI painting */
        PerfBegin(&tP);
        EnterCriticalSection(&g_csWin);
        RenderFull(o);
        for (p = 0; p < g_cTile; p++) g_win[g_tile[p]].dirty = 0;   /* this full paint consumed every pending flag */
        LeaveCriticalSection(&g_csWin);
        PerfEnd(&g_perfPaint, &tP);
    }
    ZeroMemory(o->dirty, sizeof(o->dirty));
    /* paint-then-show: both surfaces already hold their frame while still hidden, so the first
       frame DWM composes is complete — no backdrop-only flash between SetWindowPos and WM_PAINT */
    {
        HDC bdc = GetDC(o->hBack);                    /* replicate BackdropProc's erase on the hidden surface */
        if (bdc) {
            RECT rc = { 0, 0, o->L.pw, o->L.ph };
            if (o->backKind >= 2) FillRect(bdc, &rc, (HBRUSH)GetStockObject(BLACK_BRUSH));   /* black = glass */
            else if (g_th.bPanel) FillRect(bdc, &rc, g_th.bPanel);
            ReleaseDC(o->hBack, bdc);
        }
    }
    /* Acrylic needs the NC-active pulse immediately before the show composition (OmniTab).
       Doing it only in PrepareBackdrop was sometimes too early relative to the first present. */
    if (o->backKind == 2)
        SendMessageW(o->hBack, WM_NCACTIVATE, TRUE, 0);
    BltOverlay(o, NULL);
    {                                                 /* one batched move+show: DWM updates both surfaces in a single pass */
        UINT fl = SWP_NOACTIVATE | SWP_NOCOPYBITS | show;
        UINT fb = PlaceFlags(o->hBack, px, py, o->L.pw, o->L.ph, fl);
        UINT ff = PlaceFlags(o->hFront, px, py, o->L.pw, o->L.ph, fl);
        HDWP dw = BeginDeferWindowPos(2);
        if (dw) dw = DeferWindowPos(dw, o->hBack, HWND_TOPMOST, px, py, o->L.pw, o->L.ph, fb);
        if (dw) dw = DeferWindowPos(dw, o->hFront, HWND_TOPMOST, px, py, o->L.pw, o->L.ph, ff);
        if (!dw || !EndDeferWindowPos(dw)) {          /* any failure: the plain pair, same order */
            SetWindowPos(o->hBack, HWND_TOPMOST, px, py, o->L.pw, o->L.ph, fb);
            SetWindowPos(o->hFront, HWND_TOPMOST, px, py, o->L.pw, o->L.ph, ff);
        }
    }
    /* second present only when the layered size actually changed (front is color-keyed layered) */
    if (show)
        BltOverlay(o, NULL);
    PerfEnd(&g_perfLayout, &tL);
}

/* the tile tooltips only matter after the pointer has rested on a tile for a while, so their
   rects are refreshed AFTER the chrome and the live thumbnails are on screen — one control
   message per tile no longer sits between Alt+Tab and the first visible frame */
static void UpdateAllTooltips(void)
{
    int i;
    for (i = 0; i < g_cOv; i++) UpdateTooltipTools(&g_ov[i]);
}

static void RevealAllThumbs(void)
{
    int i;
    for (i = 0; i < g_cOv; i++) UpdateThumbs(&g_ov[i]);
}

static void RelayoutAll(void)
{
    int i;
    for (i = 0; i < g_cOv; i++) LayoutOverlay(&g_ov[i]);
    if (g_bVisible) { RevealAllThumbs(); UpdateAllTooltips(); }
}

/* elevated (UIPI-blocked) or not-yet-fetched titles fall back to the exe name */
static LPCWSTR TileTitle(const WinInfo* w)
{
    if (w->title[0]) return w->title;
    return w->exe[0] ? w->exe : w->title;
}

/* icon shown on a tile: the collector's real icon once fetched, else the message-free class icon */
static HICON TileIcon(const WinInfo* w)
{
    static HICON stock;
    if (w->icon) return w->icon;
    if (w->clsIcon) return w->clsIcon;
    if (!stock) stock = LoadIconW(NULL, IDI_APPLICATION);
    return stock;
}

/* does this tile carry a "Desktop N" strip? Only when every desktop is listed (VirtualDesktops=1)
   and the shell classified the window onto a different one. The strip must sit BELOW the
   thumbnail area: a live DWM preview composites above any pixels drawn inside its rect. */
static int TileVdTag(const WinInfo* w)
{
    return g_cfg.vdMode && w->vdCur == VD_OTHER && w->vdOk;
}

/* ---- paint ---- */
static void PaintTile(const Overlay* o, int j, int clear)
{
    HDC hdc = o->hdc;
    RECT t = o->tr[j], clr, xr, tr, br;
    int p = o->list[j], dpi = o->dpi, sel = (p == g_iSelected), hot = (p == g_iHot);
    int hdr = Sc(HDR_H_D, dpi), R = Sc(CORNER_D, dpi), ic = Sc(ICON_D, dpi);
    int ins = Sc(THUMB_INSET_D, dpi);
    int gap = Sc(RING_GAP_D, dpi), dk = Sc(RING_DARK_D, dpi), rw = Sc(RING_W_D, dpi);
    int tagH;
    const WinInfo* w = &g_win[g_tile[p]];
    HRGN rg;

    tagH = TileVdTag(w) ? Sc(15, dpi) : 0;            /* "Desktop N" strip below the thumbnail */

    clr = t; InflateRect(&clr, RING_INFLATE(dpi), RING_INFLATE(dpi));   /* must cover what the partial-repaint blit clears */
    if (clear) FillRect(hdc, &clr, g_brKey);          /* RenderFull has just keyed the whole panel */

    if (sel) {
        /* the ring pens live in the overlay (rebuilt only with the theme), so cycling pays
           zero GDI-object churn per repaint */
        HGDIOBJ ob = SelectObject(hdc, GetStockObject(NULL_BRUSH)), op;
        RECT r = t;
        int e = gap + dk;
        InflateRect(&r, e, e);
        op = SelectObject(hdc, o->penDark);
        RoundRect(hdc, r.left, r.top, r.right, r.bottom, 2 * (R + e), 2 * (R + e));
        InflateRect(&r, rw, rw);
        SelectObject(hdc, o->penAccent);
        RoundRect(hdc, r.left, r.top, r.right, r.bottom, 2 * (R + e + rw), 2 * (R + e + rw));
        SelectObject(hdc, op); SelectObject(hdc, ob);
    }

    rg = CreateRoundRectRgn(t.left, t.top, t.right + 1, t.bottom + 1, 2 * R, 2 * R);
    SelectClipRgn(hdc, rg);
    FillRect(hdc, &t, sel ? g_th.bSel : g_th.bUnsel);

    /* Windows 11 frames the thumbnail area with a hairline, and when DWM cannot deliver a
       thumbnail it centres the app icon instead — both stay inside the rounded clip. The
       virtual-desktop tag (if any) carves its strip out of the thumbnail area. */
    br.left = t.left + ins; br.top = t.top + hdr; br.right = t.right - ins; br.bottom = t.bottom - ins - tagH;
    if (o->noThumb[j]) {
        int fb = Sc(THUMB_FALLBACK_D, dpi);
        if (w->fsClass == 2) {
            /* exclusive fullscreen: no thumbnail. A cached frame when the opt-in captured one,
               else the black tile labelled as a fullscreen app — title, icon, number, close and
               activation all still work on it. */
            if (!FsFrameDraw(hdc, &br, w)) {
                RECT brc;
                FillRect(hdc, &br, (HBRUSH)GetStockObject(BLACK_BRUSH));
                DrawIconEx(hdc, (br.left + br.right - fb) / 2, (br.top + br.bottom - fb) / 2,
                           TileIcon(w), fb, fb, 0, NULL, DI_NORMAL);
                brc = br;
                brc.top = brc.bottom - (brc.bottom - brc.top) / 3;
                SelectObject(hdc, o->fSmall);
                SetTextColor(hdc, g_th.textDim);
                DrawTextW(hdc, Tr(L"Fullscreen app"), -1, &brc,
                          DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
            }
        } else {
            DrawIconEx(hdc, (br.left + br.right - fb) / 2, (br.top + br.bottom - fb) / 2,
                       TileIcon(w), fb, fb, 0, NULL, DI_NORMAL);
        }
    }
    InflateRect(&br, 1, 1);
    FrameRect(hdc, &br, g_th.bThumb);

    xr.left = t.right - hdr; xr.top = t.top; xr.right = t.right; xr.bottom = t.top + hdr;
    if (hot && g_bHotX) FillRect(hdc, &xr, g_th.bClose);
    SelectClipRgn(hdc, NULL);
    DeleteObject(rg);

    DrawIconEx(hdc, t.left + Sc(ICON_X_D, dpi), t.top + (hdr - ic) / 2, TileIcon(w), ic, ic, 0, NULL, DI_NORMAL);

    tr.left = t.left + Sc(TEXT_X_D, dpi); tr.top = t.top; tr.right = t.right - hdr; tr.bottom = t.top + hdr;
    if (p < 10) {
        WCHAR num[2];
        RECT nr = tr;
        num[0] = (WCHAR)(p < 9 ? L'1' + p : L'0'); num[1] = 0;      /* the tenth tile answers to 0 */
        nr.left = tr.right - Sc(16, dpi);
        SelectObject(hdc, o->fSmall);
        SetTextColor(hdc, g_th.textDim);
        DrawTextW(hdc, num, 1, &nr, DT_RIGHT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
        tr.right = nr.left - Sc(4, dpi);
    }
    SelectObject(hdc, o->fTitle);
    SetTextColor(hdc, g_th.text);
    DrawTextW(hdc, TileTitle(w), -1, &tr, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);

    if (hot) {
        SelectObject(hdc, o->fGlyph);
        SetTextColor(hdc, g_bHotX ? RGB(255, 255, 255) : g_th.text);
        DrawTextW(hdc, CloseGlyph(), 1, &xr, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    }

    if (tagH) {
        RECT tg;
        WCHAR lb[48];
        tg.left = t.left + ins; tg.right = t.right - ins;
        tg.top = t.bottom - ins - tagH; tg.bottom = t.bottom - ins;
        wsprintfW(lb, Tr(L"Desktop %d"), VdOrdinal(&w->vdId));
        SelectObject(hdc, o->fSmall);
        SetTextColor(hdc, g_th.textDim);
        DrawTextW(hdc, lb, -1, &tg, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
    }
}

/* the type-to-search strip across the panel top. Returns the band it painted so cheap callers
   can blit exactly that area (WM_APP_SEARCH's fast path). */
static void RenderSearchBand(const Overlay* o, RECT* band)
{
    HDC hdc = o->hdc;
    WCHAR bar[MAX_SEARCH + 288];      /* the Tr() label can be long: never truncate the key */
    RECT sr;
    sr.left = Sc(MARGIN_X_D, o->dpi);
    sr.top = Sc(8, o->dpi);
    sr.right = o->bw - Sc(MARGIN_X_D, o->dpi);
    sr.bottom = Sc(STRIP_D, o->dpi);
    FillRect(hdc, &sr, g_brKey);
    wsprintfW(bar, L"%s: %s", Tr(L"Search"), g_szSearch);
    SelectObject(hdc, o->fSearch);
    SetTextColor(hdc, g_th.text);
    DrawTextW(hdc, bar, -1, &sr, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
    *band = sr;
}

static void RenderFull(const Overlay* o)
{
    HDC hdc = o->hdc;
    RECT all = { 0, 0, o->bw, o->bh };
    int j;
    SetBkMode(hdc, TRANSPARENT);                      /* once for the whole panel (tiles inherit) */
    FillRect(hdc, &all, g_brKey);
    if (g_szSearch[0]) RenderSearchBand(o, &all);     /* band rect reused as the out param */
    if (!o->cnt) {
        RECT mr = { 0, g_szSearch[0] ? Sc(STRIP_D, o->dpi) : 0, o->bw, o->bh };
        SelectObject(hdc, o->fSearch);
        SetTextColor(hdc, g_th.textDim);
        DrawTextW(hdc, g_szSearch[0] ? Tr(L"No windows match") : Tr(L"No windows on this monitor"), -1, &mr,
            DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
        return;
    }
    for (j = 0; j < o->cnt; j++) PaintTile(o, j, 0);
}

static void RenderDirty(Overlay* o)
{
    int j;
    for (j = 0; j < o->cnt; j++)
        if (o->dirty[j]) { PaintTile(o, j, 1); o->dirty[j] = 0; }
}

/* repaint the given tile positions and blit each overlay's changed area exactly once: one
   critical-section pass and one BitBlt per overlay instead of one per tile, so cycling stays
   instant even on busy machines. Callers hold g_csWin. */
static void RepaintTiles(const int* ps, int n)
{
    int k, i;
    for (k = 0; k < g_cOv; k++) {
        Overlay* o = &g_ov[k];
        RECT u = { 0, 0, 0, 0 }, rs[4];
        int any = 0, nr = 0;
        for (i = 0; i < n; i++) {
            int p = ps[i], j;
            RECT r;
            if (p < 0 || p >= g_cTile) continue;
            j = o->jOf[p];
            if (j < 0 || j >= o->cnt) continue;
            r = o->tr[j];
            InflateRect(&r, RING_INFLATE(o->dpi), RING_INFLATE(o->dpi));
            if (o->hbm && g_bVisible) {                /* paint now: cycling stays instant */
                o->dirty[j] = 0;
                PaintTile(o, j, 1);
                if (nr < 4) rs[nr] = r;
                nr++;
                if (!any) { u = r; any = 1; } else UnionRect(&u, &u, &r);
            } else {
                o->dirty[j] = 1;
                InvalidateRect(o->hFront, &r, FALSE);
            }
        }
        if (!any) continue;
        if (nr <= 4) {                                /* two far-apart tiles (first/last, row wrap) used to blit the */
            HDC wdc = GetDC(o->hFront);               /* whole union — nearly the entire panel — for two small tiles */
            if (wdc) {
                for (i = 0; i < nr; i++)
                    BitBlt(wdc, rs[i].left, rs[i].top, rs[i].right - rs[i].left, rs[i].bottom - rs[i].top,
                           o->hdc, rs[i].left, rs[i].top, SRCCOPY);
                ReleaseDC(o->hFront, wdc);
            }
        } else BltOverlay(o, &u);                     /* many tiles (collector batch): one union blit */
    }
}

/* repaint every visible tile a snapshot or the collector flagged dirty (retitled, new icon):
   one critical-section pass, one blit per overlay */
static void RepaintDirtyTiles(void)
{
    static int dirtyP[MAX_WINDOWS];
    int p, nd = 0;
    EnterCriticalSection(&g_csWin);
    for (p = 0; p < g_cTile; p++)
        if (g_win[g_tile[p]].dirty) { g_win[g_tile[p]].dirty = 0; dirtyP[nd++] = p; }
    if (nd) RepaintTiles(dirtyP, nd);
    LeaveCriticalSection(&g_csWin);
}

/* compact duplicate tile positions out of a small repaint list (hot/selection overlaps) */
static int DedupPos(int* v, int n)
{
    int i, k, m = 0;
    for (i = 0; i < n; i++) {
        for (k = 0; k < m && v[k] != v[i]; k++) {}
        if (k == m) v[m++] = v[i];
    }
    return m;
}

/* hover and selection change together: one CS pass, one blit per overlay for up to four tiles */
static void SetHotSel(int hot, int onX, int sel)
{
    int ps[4], n = 0;
    int oldHot = g_iHot, oldSel = g_iSelected;
    if (hot != oldHot || onX != g_bHotX) { g_iHot = hot; g_bHotX = onX; ps[n++] = oldHot; ps[n++] = hot; }
    if (sel != oldSel) { g_iSelected = sel; ps[n++] = oldSel; ps[n++] = sel; }
    if (!n) return;
    n = DedupPos(ps, n);
    EnterCriticalSection(&g_csWin);
    RepaintTiles(ps, n);
    LeaveCriticalSection(&g_csWin);
}

static void SetSel(int p) { SetHotSel(g_iHot, g_bHotX, p); }

/* dir: 0 next, 1 prev, 2 down (same column), 3 up — grid columns from the overlay that holds the selection */
static int MoveSelection(int dir)
{
    int m, j, cols, cnt, rows, col, row, nj;
    const Overlay* o = NULL;
    if (g_cTile <= 0 || g_iSelected < 0) return 0;
    if (dir <= 1)
        return dir == 0 ? (g_iSelected + 1) % g_cTile : (g_iSelected - 1 + g_cTile) % g_cTile;
    for (m = 0; m < g_cOv; m++)
        if (g_ov[m].jOf[g_iSelected] >= 0) { o = &g_ov[m]; break; }
    if (!o || o->cnt <= 0)
        return dir == 2 ? (g_iSelected + 1) % g_cTile : (g_iSelected - 1 + g_cTile) % g_cTile;
    j = o->jOf[g_iSelected];
    cols = o->L.cols > 0 ? o->L.cols : 1;
    cnt = o->cnt;
    rows = (cnt + cols - 1) / cols;
    col = j % cols;
    row = j / cols;
    if (dir == 2) { if (++row >= rows) row = 0; }
    else          { if (--row < 0) row = rows - 1; }
    nj = row * cols + col;
    if (nj >= cnt) {
        nj = col;
        while (nj + cols < cnt) nj += cols;
    }
    return o->list[nj];
}

static int HitTest(const Overlay* o, int x, int y, int* onX)
{
    int j, hdr = Sc(HDR_H_D, o->dpi);
    *onX = 0;
    for (j = 0; j < o->cnt; j++) {
        const RECT* r = &o->tr[j];
        if (x >= r->left && x < r->right && y >= r->top && y < r->bottom) {
            *onX = x >= r->right - hdr && y < r->top + hdr;
            return o->list[j];
        }
    }
    return -1;
}

/* ---- window actions ---- */
static int IsInFront(HWND hwnd)
{
    HWND fg = GetForegroundWindow();
    if (fg == hwnd) return 1;
    if (!fg) return 0;
    return GetAncestor(fg, GA_ROOTOWNER) == GetAncestor(hwnd, GA_ROOTOWNER);
}

static void WaitFront(HWND hwnd, int ms, DWORD dl)
{
    DWORD t0 = GetTickCount();
    int n = 0;
    if (IsInFront(hwnd)) return;
    if (dl && (int)(dl - t0) < ms) ms = (int)(dl - t0);   /* every commit wait shares one 200 ms
                                                             deadline: this runs on the hook's thread */
    if (ms <= 0) return;
    while (!IsInFront(hwnd) && GetTickCount() - t0 < (DWORD)ms) {
        Sleep(n++ < 8 ? 0 : 1);                       /* yield first: most switches land in <5 ms */
        if (n > 32) break;                            /* hard cap on iterations (ARM64 coarse timers) */
    }
}

/* a synthetic key tap; both events carry HK_MAGIC so our own hook lets them through untouched.
   VK_MENU grants this process the right to SetForegroundWindow; the unassigned VK_NONAME-range
   code 0xE8 is the "another key was pressed" mask that stops the Start menu opening when a
   swallowed Win+Tab is followed by the Win release */
static void SendKeyTap(WORD vk)
{
    INPUT in[2];
    ZeroMemory(in, sizeof(in));
    in[0].type = INPUT_KEYBOARD; in[0].ki.wVk = vk; in[0].ki.dwExtraInfo = HK_MAGIC;
    in[1].type = INPUT_KEYBOARD; in[1].ki.wVk = vk; in[1].ki.dwFlags = KEYEVENTF_KEYUP; in[1].ki.dwExtraInfo = HK_MAGIC;
    SendInput(2, in, sizeof(INPUT));
}

/* restore the system Alt state. When our hook commits by swallowing the physical Alt-up, the
   OS keeps believing Alt is held: an event eaten by a low-level hook never updates the system
   key state, and the app we just switched to would treat every key as an Alt combination (the
   keyboard "stops working"). The swallowed up is then synthesized here. The g_hkAteUp gate is
   essential: on a mouse-click or Esc commit the user may still be HOLDING Alt — injecting an
   up then would desync the state, and the next Tab would no longer reach our hook as Alt+Tab
   (the panel never re-appeared until Alt was released). Only a swallowed up is ever repaired. */
static void RepairAltState(void)
{
    INPUT in;
    if (!g_hkAteUp) return;                           /* nothing swallowed: Alt (if down) is genuinely held */
    if (!(GetAsyncKeyState(VK_MENU) & 0x8000)) { g_hkAteUp = 0; return; }
    ZeroMemory(&in, sizeof(in));
    in.type = INPUT_KEYBOARD; in.ki.wVk = VK_MENU; in.ki.dwFlags = KEYEVENTF_KEYUP; in.ki.dwExtraInfo = HK_MAGIC;
    SendInput(1, &in, sizeof(INPUT));
    g_hkAteUp = 0;
}

/* ---- chord ledger: formal exit semantics ----
   What the hook consumed must come back out exactly balanced, in reverse consumption order
   (LIFO), and nothing else is ever synthesized: a Shift that entered before the chord, or an
   AltGr, went through untouched and stays that way (suppression by entry order).
   - commit (Alt-up / Enter / tile click): consumed Tabs are suppressed on purpose — the switch
     already happened, and replaying them into the freshly activated app would double-fire.
   - quarantine (a foreign switcher won the race): consumed Tabs are handed back down+up with
     HK_MAGIC, so Windows' own view advances as the user intended.
   The swallowed Alt-up is not in the ledger: its balance is the g_hkAteUp flag, and
   RepairAltState synthesizes it once, only while the system still believes Alt is down. */
static void LedgerAdd(BYTE ev, WORD vk)
{
    if (g_cLedg < (int)(sizeof(g_ledg) / sizeof(g_ledg[0]))) {
        g_ledg[g_cLedg].ev = ev;
        g_ledg[g_cLedg].vk = vk;
        g_cLedg++;
    }                                     /* full: Tabs keep cycling the panel; only the quarantine
                                             replay is capped at the recorded ones */
}
static void LedgerDrain(int replayTabs)
{
    int i;
    for (i = g_cLedg - 1; i >= 0; i--)    /* LIFO: balanced replay in reverse consumption order */
        if (replayTabs && g_ledg[i].ev == LED_TAB) SendKeyTap(g_ledg[i].vk);
    g_cLedg = 0;
}
static void SessionEnd(void)
{
    LedgerDrain(0);                       /* commit/cancel: consumed Tabs are dropped, not replayed */
    RepairAltState();
    g_session = SESSION_IDLE;
}
/* our hook claimed a Tab, but a foreign switcher is foreground — ours arrived late and Windows
   already showed its own (MultitaskingViewFrame: the Alt+Tab overlay and Task View, or the Win11
   XAML host). Hand the swallowed Tabs back and leave Alt alone: its physical up was never
   consumed, so there is nothing to repair and the release passes through untouched. */
static void SessionQuarantine(void)
{
    LedgerDrain(1);
    g_hkActive = 0;
    g_session = SESSION_IDLE;
}
/* Windows' own switcher on top? Two kernel queries, no message pump — cheap enough for a hook. */
static BOOL IsSystemSwitcherFg(void)
{
    WCHAR cls[64];
    HWND fg = GetForegroundWindow();
    return fg && GetClassNameW(fg, cls, 64) &&
        (!lstrcmpW(cls, L"MultitaskingViewFrame") || !lstrcmpW(cls, L"XamlExplorerHostIslandWindow"));
}

/* A minimized window must come back exactly as it was: maximized if it was maximized when it
   was minimized (the system remembers that in WPF_RESTORETOMAXIMIZED), restored otherwise.
   The restore is posted to the target's own thread, so the switch waits (bounded) until it has
   fully landed — no longer minimized AND, when it was maximized, maximized again: activating
   a half-restored window was flattening the remembered state. */
static int RestoreMinimized(HWND hwnd, DWORD dl)
{
    WINDOWPLACEMENT wp = { sizeof(wp) };
    int max = (GetWindowPlacement(hwnd, &wp) && (wp.flags & WPF_RESTORETOMAXIMIZED)) || IsZoomed(hwnd);
    if (ShowWindowAsync(hwnd, max ? SW_SHOWMAXIMIZED : SW_RESTORE) && !IsHungAppWindow(hwnd)) {
        DWORD t0 = GetTickCount();
        int n = 0, budget = 150;
        if (dl && (int)(dl - t0) < budget) budget = (int)(dl - t0);   /* shared commit deadline */
        if (budget > 0)
            while ((IsIconic(hwnd) || (max && !IsZoomed(hwnd))) && GetTickCount() - t0 < (DWORD)budget)
                Sleep(n++ < 16 ? 0 : 1);              /* yield first: the restore usually lands within a few ms */
    }
    return max;
}

static void SwitchToWindow(HWND hwnd)
{
    /* Fast Alt+Tab path (AltTabio #77): unlock FG once; never inject synthetic Alt while the
       hook holds physical Alt; prefer SwitchToThisWindow; acquire FG permission via our own
       tool window first when the panel is up so SetForegroundWindow on the target does not
       flash its taskbar button; AttachThreadInput only to a responsive *foreground* thread. */
    DWORD dl = GetTickCount() + HOOK_BUDGET_MS;
    if (IsWindow(hwnd)) {
        int max = IsIconic(hwnd) ? RestoreMinimized(hwnd, dl) : 0;
        int altHeld = (GetAsyncKeyState(VK_MENU) & 0x8000) || g_hkAlt;
        LockSetForegroundWindow(LSFW_UNLOCK);
        /* 0) when the overlay is up, pull FG onto our process first (NOACTIVATE surfaces cannot
           keep it, but the attempt still grants the process the right to set it next). */
        if (g_bVisible && g_hMsgWnd && GetForegroundWindow() != hwnd) {
            SetForegroundWindow(g_hMsgWnd);
        }
        /* 1) historical fast path */
        if (pSwitchToThisWindow) {
            pSwitchToThisWindow(hwnd, TRUE);
            if (!IsInFront(hwnd)) WaitFront(hwnd, 40, dl);
        }
        /* 2) SetForegroundWindow; synthetic Alt only when nothing holds the real one */
        if (!IsInFront(hwnd)) {
            if (!altHeld) SendKeyTap(VK_MENU);
            BringWindowToTop(hwnd);
            SetForegroundWindow(hwnd);
            WaitFront(hwnd, 50, dl);
        }
        /* 3) AttachThreadInput only as last resort, only to a responsive foreground thread —
           never the target's thread (a hung target would park us past LowLevelHooksTimeout). */
        if (!IsInFront(hwnd)) {
            HWND fgw = GetForegroundWindow();
            DWORD fg = 0, tgt = 0, us = GetCurrentThreadId();
            if (fgw) GetWindowThreadProcessId(fgw, &fg);
            GetWindowThreadProcessId(hwnd, &tgt);
            if (fg && fg != us && fg != tgt && fgw && !IsHungAppWindow(fgw)) {
                BOOL ok = AttachThreadInput(us, fg, TRUE);
                BringWindowToTop(hwnd);
                SetForegroundWindow(hwnd);
                if (ok) AttachThreadInput(us, fg, FALSE);
                WaitFront(hwnd, 40, dl);
            }
        }
        if (max && IsWindow(hwnd) && !IsIconic(hwnd) && !IsZoomed(hwnd)) ShowWindowAsync(hwnd, SW_SHOWMAXIMIZED);
    }
    RepairAltState();
}

static void DoWindowAction(HWND hwnd, DWORD pid, int act)
{
    if (!IsWindow(hwnd)) return;
    switch (act) {
    case ACT_CLOSE: PostMessageW(hwnd, WM_SYSCOMMAND, SC_CLOSE, 0); break;
    case ACT_MIN:   ShowWindowAsync(hwnd, SW_MINIMIZE); break;
    case ACT_MAX:   ShowWindowAsync(hwnd, IsZoomed(hwnd) ? SW_RESTORE : SW_MAXIMIZE); break;
    case ACT_ENDTASK:
        if (pid) {
            HANDLE hp = OpenProcess(PROCESS_TERMINATE, FALSE, pid);
            if (hp) { TerminateProcess(hp, 1); CloseHandle(hp); }
        }
        break;
    }
    g_nRefresh = 4;                                   /* closing is asynchronous: poll the list a few times */
    SetTimer(g_hMsgWnd, TM_REFRESH, 200, NULL);
}

static void ActionOnTile(int p, int act)
{
    if (p < 0 || p >= g_cTile) return;
    DoWindowAction(g_win[g_tile[p]].hwnd, g_win[g_tile[p]].pid, act);
}

/* ---- live session: the panel is not a photo ----
   While the panel is visible the world keeps moving: a window closes itself or is closed by
   another app, a new one opens, titles change, a monitor is unplugged or lands in a foreign
   mode. This reconcile keeps the user in place: survivors keep their display order (stable
   numbers), additions go to the end, and the selection follows IDENTITY (hwnd + pid — Windows
   reuses HWND values), to the moved position, else to the nearest previous neighbour. Sources:
   the ~256 ms poll while visible, the out-of-context WinEvents, and the display-change debounce.
   Hung windows cannot stall it — FastCollect is strictly message-free. */
static void RefreshList(void)
{
    static WinIdent oldId[MAX_WINDOWS], newId[MAX_WINDOWS];
    static int order[MAX_WINDOWS], idx[MAX_WINDOWS];
    int i, nOld, oldSel, nNew, nOut, sel, fchg, same;
    if (!g_bVisible) return;
    EnterCriticalSection(&g_csWin);
    nOld = g_cTile;
    for (i = 0; i < nOld; i++) { oldId[i].hwnd = g_win[g_tile[i]].hwnd; oldId[i].pid = g_win[g_tile[i]].pid; }
    oldSel = g_iSelected;
    LeaveCriticalSection(&g_csWin);
    FastCollect();
    fchg = FsModeRefresh();
    nNew = FilterList(idx, newId);
    sel = ReconcileSession(oldId, nOld, oldSel, newId, nNew, order, &nOut);
    EnterCriticalSection(&g_csWin);
    for (i = 0; i < nOut; i++) g_tile[i] = idx[order[i]];
    g_cTile = nOut;
    g_iSelected = sel;
    g_iHot = -1; g_bHotX = 0;
    fchg |= FsClassRefresh();
    same = (nOut == nOld);
    for (i = 0; same && i < nOut; i++)
        same = oldId[i].hwnd == g_win[g_tile[i]].hwnd && oldId[i].pid == g_win[g_tile[i]].pid;
    LeaveCriticalSection(&g_csWin);
    if (!nOut) { HideSwitcher(0); return; }           /* the session emptied itself */
    if (same && sel == oldSel && !fchg) { RepaintDirtyTiles(); return; }   /* no layout change: only retitled tiles repaint */
    RelayoutAll();
    SetEvent(g_hColWake);                             /* panel open: collector only completes fields */
}

static void TileMenu(HWND owner, int p)
{
    POINT pt;
    HMENU m;
    int cmd;
    WCHAR label[128];
    WinInfo* w;
    HWND target;
    DWORD pid;
    if (p < 0 || p >= g_cTile) return;
    w = &g_win[g_tile[p]];
    target = w->hwnd; pid = w->pid;
    SetSel(p);
    GetCursorPos(&pt);
    m = CreatePopupMenu();
    wsprintfW(label, L"%s\tDel", Tr(L"Close"));
    AppendMenuW(m, MF_STRING, ACT_CLOSE, label);
    wsprintfW(label, L"%s\tF5", Tr(L"Minimize"));
    AppendMenuW(m, MF_STRING, ACT_MIN, label);
    wsprintfW(label, L"%s\tF6", Tr(L"Maximize"));
    AppendMenuW(m, MF_STRING, ACT_MAX, label);
    AppendMenuW(m, MF_SEPARATOR, 0, NULL);
    wsprintfW(label, L"%s\tF9", Tr(L"End Task"));
    AppendMenuW(m, MF_STRING, ACT_ENDTASK, label);
    InterlockedExchange(&g_hkMenu, 1);
    g_sessionBase = g_session;
    g_session = SESSION_MENU;                         /* Alt-up means nothing while the menu is open */
    cmd = TrackPopupMenu(m, TPM_RETURNCMD | TPM_RIGHTBUTTON, pt.x, pt.y, 0, owner, NULL);
    g_session = g_sessionBase;
    InterlockedExchange(&g_hkMenu, 0);
    DestroyMenu(m);
    if (cmd && g_bVisible) DoWindowAction(target, pid, cmd);
}

/* ---- switcher ---- */
/* dir: 0 = next/Tab, 1 = prev/Shift+Tab, 2 = ↓ row, 3 = ↑ row. how: the chord owner —
   0 Alt+Tab (transient: commits on the Alt release), 1 no chord (tray Open),
   2 Ctrl+Alt+Tab sticky, 3 Win+Tab sticky (both stay up until Enter / click / Esc). */
static void ShowSwitcher(int dir, int how)
{
    int m, n;
    if (IsSystemSwitcherFg()) {                       /* a foreign switcher owns the screen: ours
                                                         would stack on top of it (our hook arrived
                                                         late); consumed Tabs go back to it */
        if (g_bVisible) HideSwitcher(0);
        SessionQuarantine();
        return;
    }
    if (g_cfg.paused) return;
    if (g_bVisible) {
        if (g_hkMenu) EndMenu();                      /* another Tab closes an open context menu */
        if (!g_cTile) return;
        SetSel(MoveSelection(dir));
        return;
    }
    g_szSearch[0] = 0; g_hkSearch = 0; g_iHot = -1; g_bHotX = 0;
    if (g_monDirty || !g_cMon) {
        g_cMon = 0; EnumDisplayMonitors(NULL, NULL, EnumMonCb, 0);
        g_monDirty = 0;
    }
    if (!g_cMon) { g_hkActive = 0; g_session = SESSION_IDLE; return; }
    {
        HMONITOR act = g_cfg.activeIsCursor ? MonitorFromCursor() : MonitorFromForeground();
        g_iActiveMon = 0;
        for (m = 0; m < g_cMon; m++) if (g_mons[m].hMon == act) { g_iActiveMon = m; break; }
    }
    g_bBigIcons = g_mons[g_iActiveMon].dpi >= 120;
    InterlockedIncrement(&g_colGen);                  /* new generation BEFORE the snapshot: the titles it reads count as fresh */
    {
        LARGE_INTEGER tShow;                          /* µs chronometer: show = snapshot to first painted frame */
        PerfBegin(&tShow);
        FastCollect();                                /* message-free snapshot from the persistent cache */
        RebuildTiles();
        FsModeRefresh();                              /* fullscreen classification for this session */
        FsClassRefresh();
        if (!g_cWin) { g_hkActive = 0; g_session = SESSION_IDLE; return; }
        n = g_cTile;
        g_iSelected = n > 1 ? (dir == 1 ? n - 1 : 1) : (n ? 0 : -1);
        /* quick tap: switch without ever showing the panel. Alt-chord only — the sticky owners stay
           panels by definition. The hook's belief (g_hkAlt) is checked too: it saw the Alt-up even
           if the system key state has not caught up yet. */
        if (how == 0 && n && (!(GetAsyncKeyState(VK_MENU) & 0x8000) || !g_hkAlt)) {
            SwitchToWindow(g_win[g_tile[g_iSelected]].hwnd);
            g_hkActive = 0;
            g_session = SESSION_IDLE;
            return;
        }
        if (!g_th.bPanel || g_themeDirty || SystemThemeChanged()) { BuildTheme(); g_themeDirty = 0; }
        g_hkVis = 1;                                  /* hook, poll and collector see a consistent state */
        g_bVisible = 1;
        g_bAltShown = (how == 0);
        g_hFgAtShow = how ? GetForegroundWindow() : NULL;
        g_cOv = 0;
        for (m = 0; m < g_cMon; m++) {
            Overlay* o;
            if (!g_cfg.showOnAllMonitors && m != g_iActiveMon) continue;
            o = &g_ov[g_cOv];
            if (!o->hFront && !CreateOverlayWindows(o)) continue;
            o->hMon = g_mons[m].hMon; o->rcWork = g_mons[m].rcWork; o->dpi = g_mons[m].dpi;
            EnsureFonts(o);
            PrepareBackdrop(o);
            g_cOv++;
        }
        if (!g_cOv) { g_hkVis = 0; g_bVisible = 0; g_hkActive = 0; g_bAltShown = 0; g_session = SESSION_IDLE; return; }
        /* all chrome first (every monitor). Live DWM previews land on the next pump tick
           (WM_APP_THUMBS) so the user sees icons/titles one frame earlier on large sets. */
        for (m = 0; m < g_cOv; m++) LayoutOverlay(&g_ov[m]);
        PostMessageW(g_hMsgWnd, WM_APP_THUMBS, 0, 0);
        PerfEnd(&g_perfShow, &tShow);
    }
    UpdateAllTooltips();                              /* off the measured show path */
    SetEvent(g_hColWake);                             /* icons/titles complete asynchronously */
    GetCursorPos(&g_ptMouse);
    g_session = how == 0 ? SESSION_ALT_TAB_LATCHED :
                how == 2 ? SESSION_CTRL_ALT_TAB_STICKY :
                how == 3 ? SESSION_WIN_TAB_STICKY : g_session;   /* tray open: no chord at all */
    SetTimer(g_hMsgWnd, TM_POLL, 16, NULL);           /* ~60 Hz: Alt-up / click-away feel snappier than 30 ms */
    if (!g_hWinEvtD) g_hWinEvtD = SetWinEventHook(EVENT_OBJECT_DESTROY, EVENT_OBJECT_DESTROY,
        NULL, WinEvtCb, 0, 0, WINEVENT_OUTOFCONTEXT | WINEVENT_SKIPOWNPROCESS);
    if (!g_hWinEvtN) g_hWinEvtN = SetWinEventHook(EVENT_OBJECT_NAMECHANGE, EVENT_OBJECT_NAMECHANGE,
        NULL, WinEvtCb, 0, 0, WINEVENT_OUTOFCONTEXT | WINEVENT_SKIPOWNPROCESS);
    ClipGuardTick();                                  /* a game that forgot to release the cursor */
}

static void HideSwitcher(int doSwitch)
{
    int i;
    if (!g_bVisible) { g_hkActive = 0; SessionEnd(); return; }   /* a queued second commit still repairs */
    if (g_hkMenu) EndMenu();
    {                                                 /* release any tile click-capture so the next */
        HWND cap = GetCapture();                      /* foreground window gets the mouse (one query
                                                         for every overlay, not one per overlay) */
        for (i = 0; i < g_cOv; i++)
            if (cap == g_ov[i].hFront) { ReleaseCapture(); break; }
    }
    KillTimer(g_hMsgWnd, TM_POLL);
    KillTimer(g_hMsgWnd, TM_REFRESH);
    g_nRefresh = 0;
    KillTimer(g_hMsgWnd, TM_DISPDEB);
    if (g_hWinEvtD) { UnhookWinEvent(g_hWinEvtD); g_hWinEvtD = NULL; }
    if (g_hWinEvtN) { UnhookWinEvent(g_hWinEvtN); g_hWinEvtN = NULL; }
    FsFrameFree();                                    /* the frame cache is a session thing */
    g_bVisible = 0;
    g_bAltShown = 0;
    g_hkVis = 0;
    g_hkActive = 0; g_hkSearch = 0;
    for (i = 0; i < g_cOv; i++) {                     /* dismiss first: panel gone before any switch work */
        if (g_ov[i].hTip) SendMessageW(g_ov[i].hTip, TTM_POP, 0, 0);
        ShowWindow(g_ov[i].hFront, SW_HIDE);
        ShowWindow(g_ov[i].hBack, SW_HIDE);
    }
    if (doSwitch && g_iSelected >= 0 && g_iSelected < g_cTile)
        SwitchToWindow(g_win[g_tile[g_iSelected]].hwnd);
    HideThumbs();                                     /* park DWM thumbs; registrations stay warm. AFTER the
                                                         switch: these per-thumbnail DWM calls (a few ms on
                                                         busy sets) must not delay the target coming forward */
    for (i = 0; i < g_cOv; i++) FreeBackbuffer(&g_ov[i], 0);
    DibPoolAge(0);                                    /* panel closed: drop free DIBs past the keep budget / idle age */
    g_szSearch[0] = 0; g_iHot = -1; g_bHotX = 0; g_pressP = -1;
    SessionEnd();
}

/* ---- overlay window procedures ---- */
static LRESULT CALLBACK BackdropProc(HWND hWnd, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_CREATE:
        SetWindowLongPtrW(hWnd, GWLP_USERDATA, (LONG_PTR)((CREATESTRUCTW*)lp)->lpCreateParams);
        return 0;
    case WM_ERASEBKGND: {
        Overlay* o = (Overlay*)GetWindowLongPtrW(hWnd, GWLP_USERDATA);
        RECT rc; GetClientRect(hWnd, &rc);
        if (o && o->backKind >= 2) FillRect((HDC)wp, &rc, (HBRUSH)GetStockObject(BLACK_BRUSH));   /* black = glass */
        else if (g_th.bPanel) FillRect((HDC)wp, &rc, g_th.bPanel);
        return 1;
    }
    case WM_PAINT: ValidateRect(hWnd, NULL); return 0;
    case WM_MOUSEACTIVATE: return MA_NOACTIVATE;
    case WM_DPICHANGED: return 0;
    }
    return DefWindowProcW(hWnd, msg, wp, lp);
}

static LRESULT CALLBACK OverlayProc(HWND hWnd, UINT msg, WPARAM wp, LPARAM lp)
{
    Overlay* o = (Overlay*)GetWindowLongPtrW(hWnd, GWLP_USERDATA);
    switch (msg) {
    case WM_CREATE:
        SetWindowLongPtrW(hWnd, GWLP_USERDATA, (LONG_PTR)((CREATESTRUCTW*)lp)->lpCreateParams);
        return 0;
    case WM_ERASEBKGND: return 1;
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hWnd, &ps);
        if (o && g_bVisible && o->hbm) {
            EnterCriticalSection(&g_csWin);
            RenderDirty(o);
            LeaveCriticalSection(&g_csWin);
            BitBlt(hdc, ps.rcPaint.left, ps.rcPaint.top, ps.rcPaint.right - ps.rcPaint.left,
                ps.rcPaint.bottom - ps.rcPaint.top, o->hdc, ps.rcPaint.left, ps.rcPaint.top, SRCCOPY);
        }
        EndPaint(hWnd, &ps);
        return 0;
    }
    case WM_NOTIFY: {
        NMTTDISPINFOW* di = (NMTTDISPINFOW*)lp;
        if (di->hdr.code == TTN_GETDISPINFO && o && g_bVisible && di->hdr.idFrom < (UINT_PTR)o->cnt) {
            int p = o->list[(int)di->hdr.idFrom];
            if (p >= 0 && p < g_cTile) {
                di->hinst = NULL;
                di->lpszText = (LPWSTR)TileTipText(&g_win[g_tile[p]]);
            }
        }
        return 0;
    }
    case WM_MOUSEMOVE: {
        POINT pt, sp;
        int onX, p;
        if (!o || !g_bVisible) return 0;
        pt.x = GET_X_LPARAM(lp); pt.y = GET_Y_LPARAM(lp);
        sp = pt; ClientToScreen(hWnd, &sp);
        if (!o->tracking) {
            TRACKMOUSEEVENT te = { sizeof(te), TME_LEAVE, hWnd, 0 };
            TrackMouseEvent(&te);
            o->tracking = 1;
        }
        if (sp.x == g_ptMouse.x && sp.y == g_ptMouse.y) return 0;   /* synthetic move when the panel appears */
        g_ptMouse = sp;
        p = HitTest(o, pt.x, pt.y, &onX);
        /* Select on hover mirrors Windows 11; when off only the close-button highlight moves */
        SetHotSel(p, onX, (g_cfg.selectOnHover && p >= 0) ? p : g_iSelected);
        return 0;
    }
    case WM_MOUSELEAVE:
        if (o) o->tracking = 0;
        if (g_bVisible) SetHotSel(-1, 0, g_iSelected);
        return 0;
    case WM_MOUSEWHEEL: {
        /* AltTab/AltSnap-style: hover a tile, roll the wheel, the selection walks from there.
           Notch accumulation keeps high-resolution wheels honest; WM_MOUSEWHEEL's lParam carries
           SCREEN coordinates, so the hover hit-test converts them first. */
        static int s_wheelRem;
        int d = GET_WHEEL_DELTA_WPARAM(wp), steps;
        if (!g_bVisible || g_cTile <= 0) { s_wheelRem = 0; return 0; }
        s_wheelRem += d;
        steps = s_wheelRem / WHEEL_DELTA;
        s_wheelRem -= steps * WHEEL_DELTA;
        if (!steps) return 0;
        if (o) {
            POINT pt;
            int onX, p;
            pt.x = GET_X_LPARAM(lp); pt.y = GET_Y_LPARAM(lp);
            ScreenToClient(hWnd, &pt);
            p = HitTest(o, pt.x, pt.y, &onX);
            if (p >= 0 && p != g_iSelected) SetSel(p);    /* start from the hovered tile even when
                                                             select-on-hover is off */
        }
        while (steps > 0) { SetSel(MoveSelection(1)); steps--; }   /* wheel up: previous */
        while (steps < 0) { SetSel(MoveSelection(0)); steps++; }   /* wheel down: next */
        return 0;
    }
    case WM_LBUTTONDOWN:
        if (o && g_bVisible) {
            g_pressP = HitTest(o, GET_X_LPARAM(lp), GET_Y_LPARAM(lp), &g_pressX);
            g_pressId = TileIdentity(g_pressP);       /* bind the action to the window, not the index:
                                                          the AltTabVim-style bug — a reconcile between
                                                          press and release must not close another tile */
            SetCapture(hWnd);
        }
        return 0;
    case WM_LBUTTONUP:
        if (GetCapture() == hWnd) ReleaseCapture();
        if (o && g_bVisible && g_pressP >= 0) {
            int onX, p = HitTest(o, GET_X_LPARAM(lp), GET_Y_LPARAM(lp), &onX);
            int cur = TileIndexOfId(g_pressId);       /* where that window sits NOW */
            if (cur >= 0 && p == cur && onX == g_pressX) {
                if (onX) ActionOnTile(cur, ACT_CLOSE);
                else { g_iSelected = cur; HideSwitcher(1); }
            }
        }
        g_pressP = -1;
        return 0;
    case WM_MBUTTONUP:
        if (o && g_bVisible) {
            int onX, p = HitTest(o, GET_X_LPARAM(lp), GET_Y_LPARAM(lp), &onX);
            if (p >= 0) ActionOnTile(p, ACT_CLOSE);
        }
        return 0;
    case WM_RBUTTONUP:
        if (o && g_bVisible) {
            int onX, p = HitTest(o, GET_X_LPARAM(lp), GET_Y_LPARAM(lp), &onX);
            TileMenu(hWnd, p);
        }
        return 0;
    case WM_MOUSEACTIVATE: return MA_NOACTIVATE;
    case WM_DPICHANGED: return 0;
    }
    return DefWindowProcW(hWnd, msg, wp, lp);
}

/* ---- Find My Mouse ----
   PowerToys' spotlight, rebuilt leaner. Two activations, like PowerToys: two CLEAN left-Ctrl
   presses (the second down only counts after its key-up arrived, so a held key's auto-repeat — a
   stream of downs without an up — can never fire it; both inside the system double-click time, no
   other key touched in between, which also keeps AltGr, sent as Ctrl+RAlt on European layouts,
   and Ctrl+C, Ctrl+C from ever faking it), and — with FindShake=1 — a vigorous mouse shake,
   detected only while the input has been idle for a few seconds so the idle program never pays a
   mouse hook (see the shake module below). Either one dims every monitor except a soft circle
   around the cursor, which zooms in, follows the mouse, and ends at the first key press or mouse
   click, exactly like PowerToys; on entry the spotlight zooms from PowerToys' 200 % initial
   radius down to 100 % over its 500 ms animation, and the wheel resizes the circle live.
   Efficiency: ONE layered window covering the whole virtual screen, so no part of any monitor
   can ever escape the dim (a window that slid with the cursor used to leave bright zones near
   the screen edges — that was the "illumination" bug). The texture is premultiplied per-pixel
   alpha, black everywhere except the circle, so only its alpha byte ever changes; following
   the cursor rewrites the alpha of the band between the previous and the next circle (constant
   restore + radial carve, integer math, no division inside the disk) and pushes one
   UpdateLayeredWindowIndirect with a dirty rect — the compositor only touches what moved.
   An 8 ms timer guarantees smooth tracking even when the moves are coalesced. The window is
   input-transparent (WS_EX_TRANSPARENT) and owns NO input: a WH_MOUSE_LL observer, installed
   only while the spotlight is up or the shake detector is armed and removed afterwards so the
   idle program never pays a mouse-hook hop, sees every move, click and wheel turn system-wide
   and never eats one — the click that dismisses the spotlight still lands on the taskbar or
   the desktop beneath. That is what the old SetCapture design got wrong: capture fed every
   mouse event to the overlay, so the main monitor's taskbar lost hovers, tooltips and clicks
   while the dim was up and looked broken. Moves ride the same FmmTrackTick the timer drives,
   so the circle also follows over the alpha-0 disk and the taskbar, where a layered window's
   WM_MOUSEMOVE never arrives. A queued second trigger can never restart the zoom, and
   everything is freed after a minute unused. */

#define FMM_DIM        128                /* backdrop alpha: PowerToys' 50 % black overlay */
#define FMM_RADIUS_D   100                /* spotlight radius at 96 dpi: PowerToys' default */
#define FMM_ANIM_MS    500                /* PowerToys' AnimationDurationMs */
#define FMM_TRACK_MS   8                  /* zoom / tracking frame: ~125 Hz for smooth circle follow */
#define FMM_TRACK_IDLE_MS 30              /* steady-state follow tick: the mouse hook's move ticks
                                             carry the real work; this is a safety net only */
#define FMM_IDLE_MS    60000              /* per-monitor textures freed after a minute unused */
#define FMM_TEXTURE_KEEP (12 * 1024 * 1024) /* total resident budget across monitors (~one 1440p);
                                             larger sets free on every hide for a lean RSS */

static BYTE    s_rawKbd, s_rawMouse;     /* raw-input sinks registered (see elevated-foreground path) */
static void RawSink(USHORT usage, int on, BYTE* state);
static void FmmRawSync(void);

/* ---- Find My Mouse: one layered window + DIB per monitor (Build 2.17) ----
   The virtual-screen bounding box used to allocate one texture that could span empty gaps
   between monitors (two 4K side-by-side ≈ 66 MB of mostly-empty black). Each monitor now
   owns its own surface sized exactly to that monitor's physical rect: memory ≈ sum of active
   monitors, presents are local, and a circle that crosses a bezel simply appears in both. */
typedef struct {
    HWND     hWnd;
    HBITMAP  bmp, bmpOld;
    void*    bits;
    HDC      dc;
    int      cx, cy;
    RECT     rc;                         /* physical screen rect this surface covers */
} FmmMon;

static FmmMon  g_fmm[MAX_MONITORS];
static int     g_cFmm;
static int     g_rFmmBase;               /* spotlight radius at 100 % (dpi-scaled) */
static int     g_rFmm;                   /* radius currently carved */
static POINT   g_ptFmm;                  /* screen point the circle is carved for */
static DWORD   g_fmmAnimEnd;             /* GetTickCount() when the zoom lands; 0 = done */
static BYTE    g_fmmHiRes;               /* timeBeginPeriod(1) is ours while the entry zoom runs */

typedef struct { RECT r[MAX_MONITORS]; int n; } FmmEnum;

static BOOL CALLBACK FmmMonEnumCb(HMONITOR hMon, HDC hdc, LPRECT prc, LPARAM lp)
{
    FmmEnum* e = (FmmEnum*)lp;
    (void)hMon; (void)hdc;
    if (e->n < MAX_MONITORS) e->r[e->n++] = *prc;
    return TRUE;
}

/* alpha of the feather pixels of one row between xa and xb (clamped to the texture): ramps from
   0 at radius r to the dim level at r + r/3 with one multiply per pixel (K = DIM / den in Q16).
   Black is premultiplied by any alpha, so only the alpha byte matters. */
static void FmmFeather(DWORD* row, int W, int xa, int xb, int cx, int dy2, int R2, unsigned K)
{
    if (xa < 0) xa = 0;
    if (xb >= W) xb = W - 1;
    for (; xa <= xb; xa++) {
        int dx = xa - cx;
        row[xa] = (((unsigned)(dx * dx + dy2 - R2) * K) >> 16) << 24;
    }
}

/* radial carve, one row at a time: the extents of the transparent disk and of the feather ring
   come from a square root per row, so the disk (most of the area) is a plain memset and only
   the ring does per-pixel math */
static void FmmCarve(DWORD* px, int W, int H, int cx, int cy, int r)
{
    int F = r / 3, R2, O2, y, y0, y1;
    unsigned K;
    if (!F) F = 1;
    R2 = r * r; O2 = (r + F) * (r + F);
    K = (((unsigned)FMM_DIM << 16) + (unsigned)(O2 - R2) / 2) / (unsigned)(O2 - R2);
    y0 = cy - r - F > 0 ? cy - r - F : 0;
    y1 = cy + r + F < H ? cy + r + F : H;
    for (y = y0; y < y1; y++) {
        int dy2 = (y - cy) * (y - cy), ro, ri, xl, xr;
        DWORD* row = px + (size_t)y * W;
        if (dy2 >= O2) continue;
        ro = (int)sqrt((double)(O2 - 1 - dy2));       /* outermost feather pixel: dx^2 <= O2 - 1 - dy^2 */
        if (dy2 > R2) { FmmFeather(row, W, cx - ro, cx + ro, cx, dy2, R2, K); continue; }
        ri = (int)sqrt((double)(R2 - dy2));           /* the hole: dx^2 <= R2 - dy^2 */
        FmmFeather(row, W, cx - ro, cx - ri - 1, cx, dy2, R2, K);
        FmmFeather(row, W, cx + ri + 1, cx + ro, cx, dy2, R2, K);
        xl = cx - ri < 0 ? 0 : cx - ri;
        xr = cx + ri >= W ? W - 1 : cx + ri;
        if (xl <= xr) memset(row + xl, 0, (size_t)(xr - xl + 1) * sizeof(DWORD));
    }
}

/* bounding box of a circle's carve (feather included), clamped to a W×H texture */
static void FmmBox(RECT* rc, int cx, int cy, int r, int W, int H)
{
    int e = r + (r / 3 ? r / 3 : 1);
    rc->left   = cx - e < 0 ? 0 : cx - e;
    rc->top    = cy - e < 0 ? 0 : cy - e;
    rc->right  = cx + e > W ? W : cx + e;
    rc->bottom = cy + e > H ? H : cy + e;
}

/* fill a local rect with the constant dim colour inside one monitor's DIB */
static void FmmFillDim(FmmMon* m, const RECT* rc)
{
    DWORD* px = (DWORD*)m->bits;
    DWORD* row0;
    int y, n, W = m->cx, H = m->cy;
    int L, T, R, B;
    DWORD dim = (DWORD)FMM_DIM << 24;
    if (!px) return;
    L = rc->left  < 0 ? 0 : rc->left;
    T = rc->top   < 0 ? 0 : rc->top;
    R = rc->right > W ? W : rc->right;
    B = rc->bottom > H ? H : rc->bottom;
    n = R - L;
    if (n <= 0 || T >= B) return;
    row0 = px + (size_t)T * W + L;
    for (y = 0; y < n; y++) row0[y] = dim;
    for (y = T + 1; y < B; y++)
        memcpy(px + (size_t)y * W + L, row0, (size_t)n * sizeof(DWORD));
}

/* present one monitor's surface; dirty is texture-local (NULL = whole surface) */
static void FmmPresentMon(FmmMon* m, const RECT* dirty)
{
    BLENDFUNCTION bf = { AC_SRC_OVER, 0, 255, AC_SRC_ALPHA };
    POINT src = { 0, 0 }, dst = { m->rc.left, m->rc.top };
    SIZE size = { m->cx, m->cy };
    UPDATELAYEREDWINDOWINFO u;
    if (!m->hWnd || !m->dc) return;
    ZeroMemory(&u, sizeof(u));
    u.cbSize = sizeof(u);
    u.pptDst = &dst; u.psize = &size;
    u.hdcSrc = m->dc; u.pptSrc = &src;
    u.pblend = &bf; u.dwFlags = ULW_ALPHA;
    u.prcDirty = dirty;
    UpdateLayeredWindowIndirect(m->hWnd, &u);
}

/* re-carve the spotlight for a new cursor / radius across every monitor surface.
   Only the monitors that intersect the old∪new circle boxes do work; others stay. */
static void FmmUpdate(POINT pt, int r)
{
    RECT aScr, bScr, uScr;
    int i, eOld, eNew;
    if (!g_cFmm) return;
    if (pt.x == g_ptFmm.x && pt.y == g_ptFmm.y && r == g_rFmm) return;

    /* screen-space boxes (feather included) of the old and new circles */
    eOld = g_rFmm + (g_rFmm / 3 ? g_rFmm / 3 : 1);
    eNew = r + (r / 3 ? r / 3 : 1);
    aScr.left = g_ptFmm.x - eOld; aScr.top = g_ptFmm.y - eOld;
    aScr.right = g_ptFmm.x + eOld + 1; aScr.bottom = g_ptFmm.y + eOld + 1;
    bScr.left = pt.x - eNew; bScr.top = pt.y - eNew;
    bScr.right = pt.x + eNew + 1; bScr.bottom = pt.y + eNew + 1;
    UnionRect(&uScr, &aScr, &bScr);

    for (i = 0; i < g_cFmm; i++) {
        FmmMon* m = &g_fmm[i];
        RECT inter, local, clip;
        int cx, cy;
        if (!m->bits) continue;
        if (!IntersectRect(&inter, &uScr, &m->rc)) continue;   /* this monitor is untouched */
        /* local dirty = inter offset into the monitor texture */
        local.left   = inter.left   - m->rc.left;
        local.top    = inter.top    - m->rc.top;
        local.right  = inter.right  - m->rc.left;
        local.bottom = inter.bottom - m->rc.top;
        clip = local;
        if (clip.left < 0) clip.left = 0;
        if (clip.top < 0) clip.top = 0;
        if (clip.right > m->cx) clip.right = m->cx;
        if (clip.bottom > m->cy) clip.bottom = m->cy;
        if (clip.left >= clip.right || clip.top >= clip.bottom) continue;
        FmmFillDim(m, &clip);
        cx = pt.x - m->rc.left;
        cy = pt.y - m->rc.top;
        FmmCarve((DWORD*)m->bits, m->cx, m->cy, cx, cy, r);
        FmmPresentMon(m, &clip);
    }
    g_ptFmm = pt; g_rFmm = r;
}

/* one zoom / tracking tick — driven by the TM_FMMTRACK timer and by the mouse hook's move ticks */
static void FmmTrackTick(void)
{
    DWORD now;
    POINT pt;
    int r;
    if (!g_bFmmOn) return;
    now = GetTickCount();
    r = g_rFmmBase;
    if (g_fmmAnimEnd) {
        if ((LONG)(now - g_fmmAnimEnd) < 0) {
            DWORD t = (now - (g_fmmAnimEnd - FMM_ANIM_MS)) * 256 / FMM_ANIM_MS;
            int q = 256 - (int)(t > 256 ? 256 : t);
            r = g_rFmmBase * (256 + q * q / 256) / 256;
        } else {
            g_fmmAnimEnd = 0;
            if (g_fmmHiRes) {                     /* the zoom landed: the system's timers go back to
                                                      normal and the follow drops to the 30 ms safety
                                                      tick — the hook's move ticks drive the circle */
                timeEndPeriod(1);
                g_fmmHiRes = 0;
                SetTimer(g_hMsgWnd, TM_FMMTRACK, FMM_TRACK_IDLE_MS, NULL);
            }
        }
    }
    if (GetCursorPos(&pt)) FmmUpdate(pt, r);
}

static LRESULT CALLBACK FmmProc(HWND hWnd, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_ERASEBKGND: return 1;
    case WM_PAINT: ValidateRect(hWnd, NULL); return 0;
    }
    /* no WM_MOUSEACTIVATE here: an input-transparent window is never hit-tested, so it can
       never receive one (and WS_EX_NOACTIVATE would block the activation anyway) */
    return DefWindowProcW(hWnd, msg, wp, lp);
}

/* the shared WH_MOUSE_LL observer. While the spotlight is up: clicks dismiss (and still go
   through), moves feed FmmTrackTick at a bounded rate, the wheel resizes the circle live.
   While the shake detector is armed (FMM hidden, mouse just came back from idle): moves feed
   ShakeMove only. Never eats an event — see the block comment above. */
static HHOOK g_hFmmHook;
static DWORD s_fmmMoveTick;
static BYTE  s_fmmSaved;                  /* the radius changed while up: persist on hide */
static int   s_wheelFmm;                  /* wheel remainder, for high-resolution wheels */
static BYTE  g_bShakeArm;                 /* shake detector armed: the hook exists for it */

static LRESULT CALLBACK FmmMouseProc(int code, WPARAM wp, LPARAM lp)
{
    const MSLLHOOKSTRUCT* m = (const MSLLHOOKSTRUCT*)lp;
    if (code == HC_ACTION && m) {
        if (g_bFmmOn) {
            if (wp == WM_MOUSEMOVE) {
                if ((LONG)(m->time - s_fmmMoveTick) >= FMM_TRACK_MS) {   /* ~125 move ticks a second, at most */
                    s_fmmMoveTick = m->time;
                    PostMessageW(g_hMsgWnd, WM_APP_FMM, 2, 0);
                }
            } else if (wp == WM_MOUSEWHEEL) {
                int d = GET_WHEEL_DELTA_WPARAM((WPARAM)m->mouseData);
                if (d) PostMessageW(g_hMsgWnd, WM_APP_FMM, 3, (LPARAM)d);   /* resize the circle live */
            } else if (wp == WM_LBUTTONDOWN || wp == WM_RBUTTONDOWN || wp == WM_MBUTTONDOWN ||
                       wp == WM_XBUTTONDOWN || wp == WM_NCLBUTTONDOWN || wp == WM_NCRBUTTONDOWN ||
                       wp == WM_NCMBUTTONDOWN || wp == WM_NCXBUTTONDOWN)
                PostMessageW(g_hMsgWnd, WM_APP_FMM, 0, 0);               /* any click dismisses; the click itself
                                                                            still reaches what was clicked */
        } else if (g_bShakeArm && wp == WM_MOUSEMOVE) {
            ShakeMove(m);
        }
    }
    return CallNextHookEx(NULL, code, wp, lp);                       /* observe, never eat */
}

/* one WH_MOUSE_LL observer serves both mouse consumers: the spotlight's tracking feed and the
   idle-armed shake detector. Installed while either needs it, so the idle program — the 99 %
   case — never pays a mouse-hook hop. */
static void MouseHookUpdate(void)
{
    if ((g_bFmmOn || g_bShakeArm) && !g_hFmmHook) {
        s_fmmMoveTick = 0;
        ShakeReset();
        g_hFmmHook = SetWindowsHookExW(WH_MOUSE_LL, FmmMouseProc, g_hInst, 0);
    } else if (!g_bFmmOn && !g_bShakeArm && g_hFmmHook) {
        UnhookWindowsHookEx(g_hFmmHook);
        g_hFmmHook = NULL;
    }
}
/* ---- shake to activate (Build 2.05) ----
   PowerToys' Find My Mouse fires on a mouse shake as well as on its hotkey — this is that
   activation. A resident WH_MOUSE_LL just to watch for shakes would tax every move the system
   ever makes, so the detector is armed ONLY after SHAKE_ARM_IDLE_MS of total input silence
   (GetLastInputInfo is a kernel-cached timestamp one timer poll can read for free) and disarms
   again once movement resumes and stays normal for SHAKE_RESUME_MS. While armed, a small ring
   of recent points defines the shake: a long path inside a short window with many direction
   reversals — physically far more than any gesture a normal resume produces. Observe-only,
   like everything on this hook. */
#define SHAKE_ARM_IDLE_MS  3000   /* arm after this much input silence (any input, kernel-cached) */
#define SHAKE_STROKES      5      /* a shake = this many direction reversals on one axis... */
#define SHAKE_WINDOW_MS    800    /* ...inside this window... */
#define SHAKE_PATH_PX      450    /* ...whose strokes add up to at least this much path */
#define SHAKE_HYST_PX      30     /* a reversal = backing off this far from the stroke's extreme */
#define SHAKE_RESUME_MS    2000   /* moving this long without a shake disarms again */

/* One axis, streaming: no sample ring (the hook sees up to 1000 moves a second, so a ring of
   raw points spans a few milliseconds and never contains a whole shake — the old detector's
   flaw). The axis tracks the extreme of its current stroke; backing off SHAKE_HYST_PX from it
   closes the stroke (amplitude = extreme - origin) and counts one reversal. The last
   SHAKE_STROKES reversals live in a tiny ring of (time, amplitude). */
typedef struct {
    LONG  org, ext;
    int   dir, head, n;
    DWORD t[SHAKE_STROKES];
    LONG  amp[SHAKE_STROKES];
} ShakeAxis;
static ShakeAxis s_shk[2];
static DWORD     s_shakeT0;                         /* first move seen since the detector was armed */
static BYTE      s_shakeSeen;

static void ShakeReset(void)
{
    ZeroMemory(s_shk, sizeof(s_shk));
    s_shakeSeen = 0;
}

/* returns 1 when this sample closed a stroke and the last SHAKE_STROKES strokes make a shake */
static int ShakeAxisFeed(ShakeAxis* a, LONG v, DWORD now)
{
    LONG d;
    if (!a->dir) {                                  /* direction not known yet */
        d = v - a->ext;
        if (d >= SHAKE_HYST_PX || d <= -SHAKE_HYST_PX) { a->dir = d > 0 ? 1 : -1; a->ext = v; }
        return 0;
    }
    d = (v - a->ext) * a->dir;
    if (d > 0) { a->ext = v; return 0; }             /* the stroke keeps going */
    if (-d >= SHAKE_HYST_PX) {                       /* backed off: close the stroke, start the opposite one */
        LONG sum = 0;
        int i;
        a->t[a->head] = now;
        a->amp[a->head] = (a->ext - a->org) * a->dir;
        a->head = (a->head + 1) % SHAKE_STROKES;
        if (a->n < SHAKE_STROKES) a->n++;
        a->org = a->ext; a->ext = v; a->dir = -a->dir;
        if (a->n == SHAKE_STROKES && (LONG)(now - a->t[a->head]) <= SHAKE_WINDOW_MS) {
            for (i = 0; i < SHAKE_STROKES; i++) sum += a->amp[i];
            return sum >= SHAKE_PATH_PX;
        }
    }
    return 0;
}

static void ShakeMove(const MSLLHOOKSTRUCT* m)
{
    if (!s_shakeSeen) {                              /* first move after arming: it is the origin */
        s_shakeSeen = 1;
        s_shakeT0 = m->time;
        s_shk[0].org = s_shk[0].ext = m->pt.x;
        s_shk[1].org = s_shk[1].ext = m->pt.y;
        return;
    }
    if (ShakeAxisFeed(&s_shk[0], m->pt.x, m->time) | ShakeAxisFeed(&s_shk[1], m->pt.y, m->time)) {
        ShakeReset();
        g_bShakeArm = 0;                               /* fire once, then stand down; the timer
                                                          re-arms after the next idle spell */
        MouseHookUpdate();
        PostMessageW(g_hMsgWnd, WM_APP_FMM, 1, 0);
        return;
    }
    if ((LONG)(m->time - s_shakeT0) >= SHAKE_RESUME_MS) {
        g_bShakeArm = 0;                               /* the user is just moving again */
        MouseHookUpdate();
    }
}

/* TM_SHAKEARM: arm the detector only while the input has been silent for a while — exactly the
   window in which a human shakes a mouse to find a lost cursor — and never while the panel,
   the spotlight or a pause already owns the screen. */
static void ShakeArmTick(void)
{
    LASTINPUTINFO li;
    li.cbSize = sizeof(li);
    if (g_bFmmOn || g_bVisible) {                      /* the spotlight or the panel owns the screen */
        if (g_bShakeArm) { g_bShakeArm = 0; MouseHookUpdate(); }
        return;
    }
    /* This poll only ARMS. It must never disarm because input is flowing: the very moment the
       user starts shaking, GetLastInputInfo stops being idle, and a poll landing mid-shake used to
       switch the detector off before it could fire (roughly every other shake was lost). Standing
       down after plain movement is the hook's own job (SHAKE_RESUME_MS in ShakeMove). */
    if (!g_bShakeArm && GetLastInputInfo(&li) && (LONG)(GetTickCount() - li.dwTime) >= SHAKE_ARM_IDLE_MS) {
        ShakeReset();                                  /* a clean detector every time it arms */
        g_bShakeArm = 1;
        MouseHookUpdate();
    }
}

/* the 750 ms idle poll exists only while the feature can fire (Find My Mouse + shake, not
   paused): with the default settings the process now has no recurring timer for it at all */
static void ShakeTimerSync(void)
{
    static BYTE s_on;
    int want = g_cfg.findMouse && g_cfg.findShake && !g_cfg.paused;
    if (want && !s_on) SetTimer(g_hMsgWnd, TM_SHAKEARM, 750, NULL);
    else if (!want && s_on) {
        KillTimer(g_hMsgWnd, TM_SHAKEARM);
        if (g_bShakeArm) { g_bShakeArm = 0; MouseHookUpdate(); }
    }
    s_on = (BYTE)want;
}

/* window and texture go together: the system keeps its own copy of a layered window's bitmap,
   so freeing only the texture would not give the memory back */
/* the wheel size survives restarts. It is written when the spotlight texture is given back (idle
   timer, desktop change, exit, logoff) and never inside FmmHide: a synchronous INI write there —
   tens of milliseconds behind a busy antivirus — would stall the UI thread right after the dismiss */
static void FmmFlushRadius(void)
{
    WCHAR b[16];
    if (!s_fmmSaved) return;
    wsprintfW(b, L"%d", g_fmmUser);
    WritePrivateProfileStringW(L"Settings", L"FmmRadius", b, g_szIniPath);
    s_fmmSaved = 0;
}

static void FmmFree(void)
{
    int i;
    FmmFlushRadius();
    for (i = 0; i < g_cFmm; i++) {
        FmmMon* m = &g_fmm[i];
        if (m->hWnd) { DestroyWindow(m->hWnd); m->hWnd = NULL; }
        if (m->dc) {
            if (m->bmpOld) SelectObject(m->dc, m->bmpOld);
            DeleteDC(m->dc); m->dc = NULL; m->bmpOld = NULL;
        }
        if (m->bmp) { DibDiscard(m->bmp); m->bmp = NULL; }   /* not pooled: multi-MB surfaces */
        m->bits = NULL; m->cx = m->cy = 0;
        SetRectEmpty(&m->rc);
    }
    g_cFmm = 0;
}

/* allocate a fully-dim DIB + DC for one monitor; 0 = failed (caller frees everything) */
static int FmmAllocMon(FmmMon* m, const RECT* rc)
{
    DWORD* px;
    int W = rc->right - rc->left, H = rc->bottom - rc->top, y;
    size_t i;
    m->rc = *rc;
    m->bmp = DibAcquire(W, H, &m->bits);
    m->dc = m->bmp ? CreateCompatibleDC(NULL) : NULL;
    if (!m->dc) {
        if (m->bmp) { DibDiscard(m->bmp); m->bmp = NULL; }
        m->bits = NULL;
        return 0;
    }
    m->bmpOld = (HBITMAP)SelectObject(m->dc, m->bmp);
    m->cx = W; m->cy = H;
    px = (DWORD*)m->bits;
    for (i = 0; i < (size_t)W; i++) px[i] = (DWORD)FMM_DIM << 24;
    for (y = 1; y < H; y++) memcpy(px + (size_t)y * W, px, (size_t)W * sizeof(DWORD));
    return 1;
}

/* ensure one layered window + texture per physical monitor matching current topology */
static int FmmEnsure(void)
{
    FmmEnum en;
    int i, same;
    en.n = 0;
    EnumDisplayMonitors(NULL, NULL, FmmMonEnumCb, (LPARAM)&en);
    if (en.n <= 0) return 0;

    same = (en.n == g_cFmm);
    for (i = 0; same && i < en.n; i++)
        same = EqualRect(&en.r[i], &g_fmm[i].rc) && g_fmm[i].bmp && g_fmm[i].hWnd;
    if (same) return 1;

    FmmFree();                                        /* topology or missing surface: rebuild */

    for (i = 0; i < en.n; i++) {
        FmmMon* m = &g_fmm[i];
        RECT rc = en.r[i];
        m->hWnd = CreateWindowExW(WS_EX_TOPMOST | WS_EX_LAYERED | WS_EX_TRANSPARENT |
                                  WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE,
            APP_FMM, L"", WS_POPUP, rc.left, rc.top, rc.right - rc.left, rc.bottom - rc.top,
            NULL, NULL, g_hInst, NULL);
        if (!m->hWnd || !FmmAllocMon(m, &rc)) { FmmFree(); return 0; }
    }
    g_cFmm = en.n;
    return 1;
}

static LONGLONG FmmTotalBytes(void)
{
    int i;
    LONGLONG t = 0;
    for (i = 0; i < g_cFmm; i++)
        t += (LONGLONG)g_fmm[i].cx * g_fmm[i].cy * 4;
    return t;
}

static void FmmShow(void)
{
    POINT pt;
    int R, i;
    if (g_bFmmOn) return;
    KillTimer(g_hMsgWnd, TM_FMMFREE);
    if (!GetCursorPos(&pt)) return;
    if (!FmmEnsure()) return;

    R = Sc(g_fmmUser ? g_fmmUser : FMM_RADIUS_D,
           (int)MonitorDpi(MonitorFromPoint(pt, MONITOR_DEFAULTTONEAREST)));
    g_rFmmBase = R;
    g_ptFmm = pt;
    g_rFmm = 2 * R;                                   /* entry zoom: 200 % → 100 % */
    s_fmmMoveTick = 0;

    /* carve + present every monitor first, then show them together — avoids one monitor
       lighting up a frame before its neighbour when the circle straddles a bezel */
    for (i = 0; i < g_cFmm; i++) {
        FmmMon* m = &g_fmm[i];
        int cx = pt.x - m->rc.left, cy = pt.y - m->rc.top;
        FmmCarve((DWORD*)m->bits, m->cx, m->cy, cx, cy, g_rFmm);
        FmmPresentMon(m, NULL);
    }
    for (i = 0; i < g_cFmm; i++) {
        FmmMon* m = &g_fmm[i];
        SetWindowPos(m->hWnd, HWND_TOPMOST, m->rc.left, m->rc.top, m->cx, m->cy,
                     SWP_SHOWWINDOW | SWP_NOACTIVATE);
    }

    g_bFmmOn = 1;
    g_fmmAnimEnd = GetTickCount() + FMM_ANIM_MS;
    if (!g_fmmHiRes) { timeBeginPeriod(1); g_fmmHiRes = 1; }
    SetTimer(g_hMsgWnd, TM_FMMTRACK, FMM_TRACK_MS, NULL);
    MouseHookUpdate();
    RawSink(HID_USAGE_GENERIC_MOUSE, 1, &s_rawMouse);
}

static void FmmHide(void)
{
    int i;
    if (!g_bFmmOn) return;
    g_bFmmOn = 0;
    /* perceived speed: every dim gone before any texture work */
    for (i = 0; i < g_cFmm; i++)
        if (g_fmm[i].hWnd) ShowWindow(g_fmm[i].hWnd, SW_HIDE);
    RawSink(HID_USAGE_GENERIC_MOUSE, 0, &s_rawMouse);
    if (g_fmmHiRes) { timeEndPeriod(1); g_fmmHiRes = 0; }
    g_fmmAnimEnd = 0;
    MouseHookUpdate();
    KillTimer(g_hMsgWnd, TM_FMMTRACK);

    /* restore full dim in each texture so a warm re-show is a pure present */
    for (i = 0; i < g_cFmm; i++) {
        FmmMon* m = &g_fmm[i];
        RECT b;
        if (!m->bits) continue;
        FmmBox(&b, g_ptFmm.x - m->rc.left, g_ptFmm.y - m->rc.top, g_rFmm, m->cx, m->cy);
        if (!IsRectEmpty(&b)) FmmFillDim(m, &b);
    }
    /* free aggressively when the resident set exceeds the budget (multi-monitor / 4K) */
    KillTimer(g_hMsgWnd, TM_FMMFREE);
    if (FmmTotalBytes() > FMM_TEXTURE_KEEP)
        FmmFree();
    else
        SetTimer(g_hMsgWnd, TM_FMMFREE, FMM_IDLE_MS, NULL);
}

/* the wheel over the dim resizes the spotlight live; the hook observes only, so the event also
   scrolls whatever is under the cursor. The chosen size persists across shows (FmmRadius). */
static void FmmWheel(int d)
{
    int steps;
    if (!g_bFmmOn) return;
    s_wheelFmm += d;
    steps = s_wheelFmm / WHEEL_DELTA;
    s_wheelFmm -= steps * WHEEL_DELTA;
    if (!steps) return;
    if (!g_fmmUser) g_fmmUser = FMM_RADIUS_D;         /* first touch: from the default, not from 0 */
    g_fmmUser += steps * 12;
    if (g_fmmUser < 30) g_fmmUser = 30;
    if (g_fmmUser > 600) g_fmmUser = 600;
    g_rFmmBase = Sc(g_fmmUser, (int)MonitorDpi(MonitorFromPoint(g_ptFmm, MONITOR_DEFAULTTONEAREST)));
    s_fmmSaved = 1;
    FmmTrackTick();                                   /* re-carve at once; mid-zoom the animation
                                                         picks the new base up on its next pass */
}

/* called from the keyboard hook for every physical key when FMM can matter; never swallows.
   Two CLEAN left-Ctrl presses inside GetDoubleClickTime (and not faster than a fifth of it).
   No other key may intervene — keeps AltGr and Ctrl+C, Ctrl+C from faking a double Ctrl. */
static DWORD s_fmmTick;
static BYTE  s_fmmArm;                                /* saw a clean left-Ctrl press */
static BYTE  s_fmmUp;                                 /* and its release */

static void FmmKey(UINT vk, int down, DWORD t)
{
    if (g_bFmmOn) {
        if (down) PostMessageW(g_hMsgWnd, WM_APP_FMM, 0, 0);   /* any key dismisses */
        return;
    }
    if (!g_cfg.findMouse || vk != VK_LCONTROL) { s_fmmArm = 0; return; }
    if (!down) {
        s_fmmUp = s_fmmArm;                           /* the release arms the next press */
        return;
    }
    if (s_fmmArm && s_fmmUp) {
        DWORD dt = GetDoubleClickTime(), lo = dt / 5, d = t - s_fmmTick;
        if (lo > 100) lo = 100;
        if (d >= lo && d <= dt) {
            s_fmmArm = 0; s_fmmUp = 0;
            PostMessageW(g_hMsgWnd, WM_APP_FMM, 1, 0);
            return;
        }
    }
    s_fmmArm = 1;                                     /* (re)arm with this press */
    s_fmmUp = 0;
    s_fmmTick = t;
}

/* ---- Find My Mouse under an elevated foreground (Build 2.11) ----
   UIPI hides input from a normal process's low-level hooks while an elevated window (Task Manager,
   an admin console) is in front or under the pointer: the double-Ctrl never arrived, and an up
   spotlight could not be dismissed or followed smoothly. Raw Input is not filtered that way, so a
   RIDEV_INPUTSINK sink on the message window is the fallback. The hooks stay primary; every raw
   event a hook already delivered is recognised and dropped, so nothing is ever counted twice.
   - keyboard: registered only while Find My Mouse is enabled. The hook logs each key it passed in a
     tiny ring (vk, state, tick); a raw key that finds its twin there is a duplicate. Injected keys
     (no device handle) are ignored, like the hook ignores 4Tab's own.
   - mouse: registered only while the spotlight is up (moves and clicks). The wheel stays with the
     hook: a second delivery would double the resize step. */
#define FMM_HKRING 8                                  /* power of two */
#define FMM_DUP_MS 300
static struct { WORD vk; BYTE kind; DWORD t; } s_fmmHk[FMM_HKRING];   /* kind 1 down, 2 up, 0 free/consumed */
static BYTE      s_fmmHkN;
static LONGLONG  s_rawMoveQpc;

static void RawSink(USHORT usage, int on, BYTE* state)
{
    RAWINPUTDEVICE rid;
    if ((int)*state == on) return;
    rid.usUsagePage = HID_USAGE_PAGE_GENERIC;
    rid.usUsage = usage;
    rid.dwFlags = on ? RIDEV_INPUTSINK : RIDEV_REMOVE;
    rid.hwndTarget = on ? g_hMsgWnd : NULL;
    if (RegisterRawInputDevices(&rid, 1, sizeof(rid))) *state = (BYTE)on;
}

static void FmmRawSync(void)
{
    RawSink(HID_USAGE_GENERIC_KEYBOARD, g_cfg.findMouse && !g_bShuttingDown, &s_rawKbd);
}

/* the hook's side: log the key, then run the normal detector */
static void FmmHookKey(UINT vk, int down, DWORD t)
{
    BYTE i = s_fmmHkN++ & (FMM_HKRING - 1);
    s_fmmHk[i].vk = (WORD)vk; s_fmmHk[i].kind = (BYTE)(down ? 1 : 2); s_fmmHk[i].t = t;
    FmmKey(vk, down, t);
}

static void FmmRawKey(const RAWINPUT* ri)
{
    const RAWKEYBOARD* k = &ri->data.keyboard;
    UINT vk = k->VKey;
    int down = !(k->Flags & RI_KEY_BREAK), i;
    DWORD now = GetTickCount();
    BYTE kind = (BYTE)(down ? 1 : 2);
    if (!ri->header.hDevice || !vk || vk >= 0xFF) return;   /* injected, or the fake keys numpad sequences prepend */
    if (!g_cfg.findMouse && !g_bFmmOn) return;
    if (vk == VK_CONTROL) vk = (k->Flags & RI_KEY_E0) ? VK_RCONTROL : VK_LCONTROL;
    else if (vk == VK_MENU) vk = (k->Flags & RI_KEY_E0) ? VK_RMENU : VK_LMENU;
    else if (vk == VK_SHIFT) vk = k->MakeCode == 0x36 ? VK_RSHIFT : VK_LSHIFT;
    for (i = 0; i < FMM_HKRING; i++)
        if (s_fmmHk[i].kind == kind && s_fmmHk[i].vk == vk && (LONG)(now - s_fmmHk[i].t) < FMM_DUP_MS) {
            s_fmmHk[i].kind = 0;                      /* the hook already delivered this one */
            return;
        }
    FmmKey(vk, down, now);
}

static void FmmRawMouseMsg(const RAWINPUT* ri)
{
    LARGE_INTEGER t;
    if (!g_bFmmOn) return;
    if (ri->data.mouse.usButtonFlags & (RI_MOUSE_LEFT_BUTTON_DOWN | RI_MOUSE_RIGHT_BUTTON_DOWN |
            RI_MOUSE_MIDDLE_BUTTON_DOWN | RI_MOUSE_BUTTON_4_DOWN | RI_MOUSE_BUTTON_5_DOWN)) {
        FmmHide();                                    /* any click dismisses; the click itself still lands */
        return;
    }
    QueryPerformanceCounter(&t);                      /* at most ~125 ticks a second, like the hook's feed */
    if (t.QuadPart - s_rawMoveQpc >= g_perfQpf.QuadPart * FMM_TRACK_MS / 1000) {
        s_rawMoveQpc = t.QuadPart;
        FmmTrackTick();
    }
}

/* ---- keyboard hook (UI thread: same pump as g_hMsgWnd; keep the callback cheap) ---- */
static UINT KeyChar(UINT vk)
{
    HKL hkl = GetKeyboardLayout(GetWindowThreadProcessId(GetForegroundWindow(), NULL));
    UINT c = MapVirtualKeyExW(vk, MAPVK_VK_TO_CHAR, hkl);
    return (c & 0x80000000u) ? 0 : c;
}

/* Every key system-wide passes through here, so the common case must cost next to nothing: a
   key that is neither Alt, nor Tab, nor typed while the panel is up returns before any
   GetAsyncKeyState (a kernel call) is made. */
static DWORD s_warmTick;                              /* time of the last cache pre-warm on Alt-down */

static LRESULT CALLBACK LLKeyboardProc(int code, WPARAM wp, LPARAM lp)
{
    const KBDLLHOOKSTRUCT* k = (const KBDLLHOOKSTRUCT*)lp;
    UINT vk;
    int ctx, down;
    if (code != HC_ACTION || ((k->flags & LLKHF_INJECTED) && k->dwExtraInfo == HK_MAGIC))
        return CallNextHookEx(NULL, code, wp, lp);
    vk = k->vkCode;
    down = !(k->flags & LLKHF_UP);
    /* Find My Mouse: observes, never eats. One volatile read when it is off and hidden. */
    if (g_cfg.findMouse || g_bFmmOn) FmmHookKey(vk, down, k->time);
    if (g_cfg.paused) return CallNextHookEx(NULL, code, wp, lp);
    ctx = (g_hkActive | g_hkVis) != 0;                /* panel open: own the keyboard (Alt or tray) */

    if (vk == VK_LMENU || vk == VK_RMENU || vk == VK_MENU) {
        if (down) {
            if (!g_hkAlt && !ctx && k->time - s_warmTick > 1000) {   /* first Alt-down: the finger is still on its way to Tab — let */
                HANDLE w = g_hColWake;                /* the collector sync the window cache and fetch new icons right now */
                s_warmTick = k->time;                 /* (at most once a second: AltGr typing must not keep it busy) */
                if (w) SetEvent(w);
                PostMessageW(g_hMsgWnd, WM_APP_ASYNC, 2, 0);   /* and fold the structural refresh in: windows that
                                                                  appeared since the last show enter the cache NOW,
                                                                  while Alt is travelling to Tab — the show path
                                                                  finds the set ready (the resident-switcher trick) */
            }
            g_hkAlt = 1;
            if (g_session == SESSION_IDLE) g_session = SESSION_ALT_ARMED;
        } else {
            g_hkAlt = 0;
            if (g_session == SESSION_ALT_ARMED) g_session = SESSION_IDLE;   /* plain Alt tap / AltGr: no chord happened */
            /* commit on the Alt release — but only an Alt-chord session owns that release. The
               sticky states (Ctrl+Alt / Win+Tab) and the tray panel survive it, exactly like
               Windows' own sticky switcher; a menu blocks it as before. */
            if ((g_session == SESSION_ALT_TAB_TRANSIENT || g_session == SESSION_ALT_TAB_LATCHED) &&
                ctx && !g_hkMenu) {
                g_hkActive = 0;
                g_session = SESSION_REPLAY;           /* teardown balances the ledger */
                g_hkAteUp = 1;      /* commit: swallow the up (no bare Alt tap in the app behind);
                                       RepairAltState synthesizes it after the switch */
                PostMessageW(g_hMsgWnd, WM_APP_HIDE, 1, 0);
                return 1;
            }
            g_hkAteUp = 0;          /* a released Alt the system saw: there is nothing to repair */
        }
        return CallNextHookEx(NULL, code, wp, lp);
    }
    if (!down || (!ctx && vk != VK_TAB)) return CallNextHookEx(NULL, code, wp, lp);

    /* Alt+Tab: the LLKHF_ALTDOWN flag, the hook's own belief and the async Alt state all
       decide. The async check is what revives the second Tab after a mouse-click commit:
       the user is still holding Alt, and after injected key events the flag can lag one
       event behind the physical state. Windows' own switcher keys off the same state.
       The foreign-switcher guard: when Windows' own view is already foreground (Task View
       open, or our hook arrived late and it showed first) the Tab passes through untouched —
       never stack our panel on top of theirs. Ctrl held turns the chord sticky: Ctrl+Alt+Tab
       opens the panel that survives the Alt release, like Windows' own (an AltGr — Ctrl+RAlt
       — decides the same way Windows does: it cannot tell them apart either). */
    if (vk == VK_TAB && ((k->flags & LLKHF_ALTDOWN) || ctx || (GetAsyncKeyState(VK_MENU) & 0x8000)) &&
        !IsSystemSwitcherFg()) {
        int shift = GetAsyncKeyState(VK_SHIFT) < 0;   /* direction only when Tab is Tab */
        int sticky = GetAsyncKeyState(VK_CONTROL) < 0;
        InterlockedExchange(&g_hkActive, 1);
        LedgerAdd(LED_TAB, VK_TAB);
        g_session = SESSION_ALT_TAB_TRANSIENT;        /* owner refined at the pump (Ctrl → sticky) */
        PostMessageW(g_hMsgWnd, WM_APP_HOTKEY, shift, sticky ? 2 : 0);
        return 1;
    }
    /* Win+Tab → 4Tab (optional). Same panel as Alt+Tab; swallow so Task View never opens. */
    if (vk == VK_TAB && g_cfg.replaceWinTab && !ctx && !IsSystemSwitcherFg() &&
        (GetAsyncKeyState(VK_LWIN) < 0 || GetAsyncKeyState(VK_RWIN) < 0) &&
        GetAsyncKeyState(VK_CONTROL) >= 0 && GetAsyncKeyState(VK_MENU) >= 0) {
        int shift = GetAsyncKeyState(VK_SHIFT) < 0;
        InterlockedExchange(&g_hkActive, 1);
        LedgerAdd(LED_TAB, VK_TAB);
        LedgerAdd(LED_WINMASK, 0xE8);                 /* the record of the mask tap below: nothing to
                                                         replay later, the release is masked up front */
        g_session = SESSION_WIN_TAB_STICKY;
        SendKeyTap(0xE8);                             /* the system never saw the Tab: mask the Win release */
        PostMessageW(g_hMsgWnd, WM_APP_HOTKEY, shift, 3);   /* lParam 3: sticky Win chord */
        return 1;
    }
    if (!ctx) return CallNextHookEx(NULL, code, wp, lp);

    if (vk == VK_ESCAPE) {
        if (!g_hkMenu) {                              /* with a menu open Esc only closes the menu */
            g_hkActive = 0;
            g_session = SESSION_REPLAY;               /* teardown balances the ledger */
        }
        PostMessageW(g_hMsgWnd, WM_APP_HIDE, 0, 0);
        return 1;
    }
    if (g_hkMenu) return CallNextHookEx(NULL, code, wp, lp);
    if (vk == VK_RETURN) { g_hkActive = 0; g_session = SESSION_REPLAY; PostMessageW(g_hMsgWnd, WM_APP_HIDE, 1, 0); return 1; }
    if (vk == VK_RIGHT || vk == VK_DOWN || vk == VK_LEFT || vk == VK_UP || vk == VK_TAB) {
        int d = 0;                                    /* 0 next, 1 prev, 2 down, 3 up */
        if (vk == VK_LEFT) d = 1;
        else if (vk == VK_DOWN) d = 2;
        else if (vk == VK_UP) d = 3;
        else if (vk == VK_TAB && GetAsyncKeyState(VK_SHIFT) < 0) d = 1;
        PostMessageW(g_hMsgWnd, WM_APP_HOTKEY, d, 0);
        return 1;
    }
    if (vk == VK_DELETE) { PostMessageW(g_hMsgWnd, WM_APP_ACTION, ACT_CLOSE, 0); return 1; }
    if (vk == VK_F5) { PostMessageW(g_hMsgWnd, WM_APP_ACTION, ACT_MIN, 0); return 1; }
    if (vk == VK_F6) { PostMessageW(g_hMsgWnd, WM_APP_ACTION, ACT_MAX, 0); return 1; }
    if (vk == VK_F9) { PostMessageW(g_hMsgWnd, WM_APP_ACTION, ACT_ENDTASK, 0); return 1; }
    if (!g_hkSearch && ((vk >= '0' && vk <= '9') || (vk >= VK_NUMPAD0 && vk <= VK_NUMPAD9))) {
        UINT d = vk <= '9' ? vk - '0' : vk - VK_NUMPAD0;
        g_hkActive = 0;
        g_session = SESSION_REPLAY;                   /* jump = commit: teardown balances the ledger */
        PostMessageW(g_hMsgWnd, WM_APP_JUMP, d ? d - 1 : 9, 0);   /* 1..9 = tiles 1..9, 0 = the tenth */
        return 1;
    }
    if (vk == VK_BACK) { PostMessageW(g_hMsgWnd, WM_APP_SEARCH, VK_BACK, 0); return 1; }
    /* Letters, digits after the first, space and OEM symbols feed the search. The LLKHF_ALTDOWN
       flag no longer blocks them: typing WHILE Alt is still held is the whole point of the
       Alt+Tab flow (Windows' own switcher and OmniTab do the same). The hook swallows the key,
       so neither the system menu nor the foreground app ever sees it — Alt+Space included.
       Digits before the search has started jump to a window instead (branch above). */
    if ((vk == VK_SPACE || (vk >= 0x30 && vk <= 0x5A) || (vk >= 0x60 && vk <= 0x6F) || (vk >= 0xBA && vk <= 0xE2)) &&
        GetAsyncKeyState(VK_CONTROL) >= 0) {
        UINT c = KeyChar(vk);
        if (c >= 0x20) {
            g_hkSearch = 1;
            PostMessageW(g_hMsgWnd, WM_APP_SEARCH, c, 0);
            return 1;
        }
    }
    return CallNextHookEx(NULL, code, wp, lp);
}

/* watchdog every WATCHDOG_MS on the UI thread; reconciles the hook with physical reality —
   now as a ledger writer, so the session state itself stays truthful:
   - Alt physically up but the hook still believes it down → commit an Alt-chord session
   - Alt physically down but never reported → Windows dropped the hook → reinstall + fold
     the missed Alt into the session */
static BYTE g_altMiss;

static void AltWatchdog(void)
{
    int down, seen;
    if (g_cfg.paused) return;
    down = (GetAsyncKeyState(VK_MENU) & 0x8000) != 0;
    seen = g_hkAlt != 0;
    if (down == seen) { g_altMiss = 0; return; }
    if (!down && seen) {
        g_altMiss = 0;
        g_hkAlt = 0;
        if (!g_hkMenu && (g_hkActive || g_hkVis) &&
            (g_session == SESSION_ALT_TAB_TRANSIENT || g_session == SESSION_ALT_TAB_LATCHED)) {
            g_hkActive = 0;
            g_session = SESSION_REPLAY;
            g_hkAteUp = 1;                            /* the physical up was never seen: balance it */
            PostMessageW(g_hMsgWnd, WM_APP_HIDE, 1, 0);
        }
        return;
    }
    if (++g_altMiss < 2) return;                      /* debounce input-queue races */
    g_altMiss = 0;
    if (g_hHook) UnhookWindowsHookEx(g_hHook);
    g_hHook = SetWindowsHookExW(WH_KEYBOARD_LL, LLKeyboardProc, g_hInst, 0);
    g_hkAlt = 1;                                      /* the hook missed the Alt-down: trust the physical state */
    /* fold the missed modifier into the ledger: the session reconciles with reality */
    if (g_bVisible && g_bAltShown) g_session = SESSION_ALT_TAB_LATCHED;
    else if (g_session == SESSION_IDLE) g_session = SESSION_ALT_ARMED;
}

/* WH_KEYBOARD_LL lives on the UI thread (same message pump as g_hMsgWnd). A dedicated hook
   thread was tried for latency, but it left an orphan worker when UninstallHook timed out —
   Exit from the tray could not end the process until Alt+Tab had once proved the worker was
   pumping. One thread, one pump, deterministic teardown. */
static void InstallHook(void)
{
    if (g_hHook) return;
    g_hHook = SetWindowsHookExW(WH_KEYBOARD_LL, LLKeyboardProc, g_hInst, 0);
    if (g_hMsgWnd) SetTimer(g_hMsgWnd, TM_WATCHDOG, WATCHDOG_MS, NULL);
}

static void UninstallHook(void)
{
    if (g_hMsgWnd) KillTimer(g_hMsgWnd, TM_WATCHDOG);
    if (g_hHook) { UnhookWindowsHookEx(g_hHook); g_hHook = NULL; }
}

/* ---- dialogs ----
   Settings, About and the info TaskDialog (update result, timing) are modal loops that keep pumping the
   message window, so a second tray command used to nest a second copy on top of the first. One of each
   at a time now: a repeated request raises the open one instead. */
static HWND s_hInfo;                  /* the open info TaskDialog */
static HWND s_hTrayDlg;               /* the open Settings or About dialog */
static void RaiseDialog(HWND h);
static HRESULT CALLBACK InfoCb(HWND h, UINT n, WPARAM wp, LPARAM lp, LONG_PTR ref)
{
    (void)wp; (void)lp; (void)ref;
    if (n == TDN_CREATED) s_hInfo = h;
    else if (n == TDN_DESTROYED) s_hInfo = NULL;
    return S_OK;
}
/* TaskDialog form of MessageBoxW (Vista+): themed, one OK button, ESC cancels.
   Never parent to g_hMsgWnd — it is a 1x1 parked at (-32000,-32000) and
   TDF_POSITION_RELATIVE_TO_WINDOW would open the dialog on the wrong monitor. */
static void TaskInfo(HWND owner, LPCWSTR text)
{
    TASKDIALOGCONFIG tc;
    TASKDIALOG_BUTTON btn = { IDOK, Tr(L"OK") };      /* localized; TaskDialogIndirect reads it synchronously */
    int sel = 0;
    if (s_hInfo && IsWindow(s_hInfo)) { RaiseDialog(s_hInfo); return; }   /* already showing one */
    ZeroMemory(&tc, sizeof(tc));
    tc.cbSize = sizeof(tc);
    if (owner && owner != g_hMsgWnd && IsWindow(owner) && IsWindowVisible(owner))
        tc.hwndParent = owner;
    else
        tc.hwndParent = NULL;                         /* centre on the active monitor */
    tc.dwFlags = TDF_ALLOW_DIALOG_CANCELLATION |
                 (tc.hwndParent ? TDF_POSITION_RELATIVE_TO_WINDOW : 0);
    tc.pszWindowTitle = APP_NAME;
    tc.pszMainIcon = TD_INFORMATION_ICON;
    tc.pszContent = text;
    tc.cButtons = 1;
    tc.pButtons = &btn;
    tc.nDefaultButton = IDOK;
    tc.pfCallback = InfoCb;
    LockSetForegroundWindow(LSFW_UNLOCK);
    TaskDialogIndirect(&tc, &sel, NULL, NULL);
}

/* the About dialog's double-click view: last/min/avg/max µs per instrumented phase. wsprintfW
   cannot print floats, so the report rounds to whole microseconds — resolution is not the
   bottleneck when a show costs thousands of them. */
static void PerfReport(HWND owner)
{
    WCHAR b[1024];
    int i, n;
    const struct { LPCWSTR name; PerfRing* r; } ph[] = {
        { L"show", &g_perfShow }, { L"relayout", &g_perfLayout }, { L"paint", &g_perfPaint },
        { L"collector", &g_perfCollect }, { L"snapshot", &g_perfSnap } };
    n = wsprintfW(b, L"4Tab timing (\x00B5s per phase)\r\n\r\n");
    for (i = 0; i < (int)(sizeof(ph) / sizeof(ph[0])); i++) {
        PerfRing* r = ph[i].r;
        if (!r->n) { n += wsprintfW(b + n, L"%s: no samples yet\r\n", ph[i].name); continue; }
        n += wsprintfW(b + n, L"%s: last %lu, min %lu, avg %lu, max %lu, n=%lu\r\n",
            ph[i].name, (ULONG)(r->last + 0.5), (ULONG)(r->min + 0.5),
            (ULONG)(r->sum / (double)r->n + 0.5), (ULONG)(r->max + 0.5), r->n);
    }
    TaskInfo(owner, b);
}

/* Bring a window to the foreground after a tray menu. Never synthesize Alt (hook would treat it
   as a real modifier). AttachThreadInput + TOPMOST flash after the window is already shown. */
static void ForceForeground(HWND h)
{
    HWND fg;
    DWORD fgTid, ourTid;
    if (!h || !IsWindow(h)) return;
    LockSetForegroundWindow(LSFW_UNLOCK);
    fg = GetForegroundWindow();
    ourTid = GetCurrentThreadId();
    fgTid = fg ? GetWindowThreadProcessId(fg, NULL) : 0;
    /* Never attach to a hung FG thread — same rule as SwitchToWindow (LowLevelHooksTimeout). */
    if (fgTid && fgTid != ourTid && fg && !IsHungAppWindow(fg))
        AttachThreadInput(ourTid, fgTid, TRUE);
    else
        fgTid = 0;                                    /* do not detach what we did not attach */
    BringWindowToTop(h);
    SetForegroundWindow(h);
    if (fgTid) AttachThreadInput(ourTid, fgTid, FALSE);
}

/* raise a dialog after INITDIALOG: TOPMOST flash then drop (shared by About + Preferences) */
static void RaiseDialog(HWND h)
{
    if (!h || !IsWindow(h)) return;
    SetWindowPos(h, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_SHOWWINDOW);
    ForceForeground(h);
    SetWindowPos(h, HWND_NOTOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
}

/* Open a modal dialog from the tray. Owner is NULL so the dialog is not tied to the off-screen
   notify window (owned dialogs at -32000 could end up off-screen or unpainted until Alt+Tab).
   RaiseDialog (posted from INITDIALOG) claims foreground after every child exists. */
static void RunTrayDialog(int idd, DLGPROC proc)
{
    HWND open = s_hInfo ? s_hInfo : s_hTrayDlg;
    if (open && IsWindow(open)) { RaiseDialog(open); return; }   /* never a second dialog on top of the first */
    if (g_bVisible) HideSwitcher(0);                  /* panel, thumbnails, timers: one clean teardown */
    g_hkActive = 0; g_hkVis = 0; g_hkSearch = 0; g_hkMenu = 0; g_hkAteUp = 0; g_hkAlt = 0;
    g_session = SESSION_IDLE; g_cLedg = 0;            /* no chord survives a dialog */
    if (g_bFmmOn) FmmHide();
    LockSetForegroundWindow(LSFW_UNLOCK);
    SetForegroundWindow(g_hMsgWnd);
    DialogBoxParamW(g_hInst, MAKEINTRESOURCEW(idd), NULL, proc, 0);
}

/* Visual C++ toolset that built this binary (compile-time) */
#if defined(_MSC_VER)
#if _MSC_VER >= 1950
#define VS_NAME L"Visual Studio 2026"
#elif _MSC_VER >= 1930
#define VS_NAME L"Visual Studio 2022"
#elif _MSC_VER >= 1920
#define VS_NAME L"Visual Studio 2019"
#elif _MSC_VER >= 1910
#define VS_NAME L"Visual Studio 2017"
#else
#define VS_NAME L"Visual Studio 2015"
#endif
#endif

static void AboutText(HWND h)
{
    static const WCHAR built[] = W1(__DATE__) L" " W1(__TIME__);
    WCHAR b[256], host[96] = L"", os[96], cc[128];
    USHORT pm = 0, nm = 0;
    OSVERSIONINFOW vi = { sizeof(vi) };
    PFN_IsWow64Process2 pIW2 = (PFN_IsWow64Process2)GetProcAddress(GetModuleHandleW(L"kernel32.dll"), "IsWow64Process2");
    PFN_RtlGetVersion pRGV = (PFN_RtlGetVersion)GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "RtlGetVersion");

    if (pIW2 && pIW2(GetCurrentProcess(), &pm, &nm)) {
        if (nm == IMAGE_FILE_MACHINE_ARM64 && lstrcmpW(APP_ARCH, L"ARM64")) wsprintfW(host, L" (%s)", Tr(L"emulated on ARM64"));
        else if (pm != IMAGE_FILE_MACHINE_UNKNOWN) wsprintfW(host, L" (%s)", Tr(L"32-bit on 64-bit Windows"));
    }
    wsprintfW(b, L"%s %s \x2014 %s%s", Tr(L"Version"), APP_VERSION, APP_ARCH, host);
    SetDlgItemTextW(h, IDC_ABOUT_VER, b);
    SetDlgItemTextW(h, IDC_ABOUT_DESC, Tr(L"Compact Alt-Tab task switcher"));
    wsprintfW(b, L"Copyright \xA9 %s %s", APP_YEAR, APP_AUTHOR);
    SetDlgItemTextW(h, IDC_ABOUT_COPY, b);
    if (pRGV && pRGV(&vi) == 0)
        wsprintfW(os, L"Windows %d (build %lu)", vi.dwBuildNumber >= 22000 ? 11 : vi.dwMajorVersion, vi.dwBuildNumber);
    else lstrcpyW(os, L"Windows");
#if defined(_MSC_VER)
    wsprintfW(cc, L"Microsoft Visual C++ %d.%02d.%05d (%s)", _MSC_VER / 100, _MSC_VER % 100, _MSC_FULL_VER % 100000, VS_NAME);
#else
    lstrcpyW(cc, W1(__VERSION__));
#endif
    wsprintfW(b, L"%s: %s\r\n%s: %s", Tr(L"Built"), built, Tr(L"Running on"), os);
    SetDlgItemTextW(h, IDC_ABOUT_SYS, b);
    wsprintfW(b, L"%s: %s", Tr(L"Compiler"), cc);
    SetDlgItemTextW(h, IDC_ABOUT_CC, b);
    SetDlgItemTextW(h, IDC_ABOUT_HINT, Tr(L"Double-click here for timing statistics"));
}

static INT_PTR CALLBACK AboutProc(HWND h, UINT msg, WPARAM wp, LPARAM lp)
{
    static HFONT hf;
    (void)lp;
    if (msg == WM_INITDIALOG) {
        LOGFONTW lf;
        BOOL dark;
        s_hTrayDlg = h;
        LangDialog(h);
        AboutText(h);
        if (!g_th.bPanel || g_themeDirty) { BuildTheme(); g_themeDirty = 0; }
        dark = !g_th.light;                           /* Look 2027: the title bar follows the theme */
        DwmSetWindowAttribute(h, K_DWM_DARK, &dark, sizeof(dark));
        GetObjectW((HFONT)SendMessageW(h, WM_GETFONT, 0, 0), sizeof(lf), &lf);
        lf.lfWeight = FW_BOLD; lf.lfHeight = lf.lfHeight * 3 / 2;
        hf = CreateFontIndirectW(&lf);
        SendDlgItemMessageW(h, IDC_ABOUT_TITLE, WM_SETFONT, (WPARAM)hf, TRUE);
        /* after DialogBox has finished creating every child — raise the dialog itself */
        PostMessageW(h, WM_APP_FORCEFG, 0, 0);
        return TRUE;
    }
    if (msg == WM_APP_FORCEFG) { RaiseDialog(h); return TRUE; }
    if (msg == WM_LBUTTONDBLCLK) { PerfReport(h); return TRUE; }   /* µs per phase, no external tooling */
    if (msg == WM_DESTROY) {
        if (s_hTrayDlg == h) s_hTrayDlg = NULL;
        if (hf) {
            SendDlgItemMessageW(h, IDC_ABOUT_TITLE, WM_SETFONT, 0, FALSE);   /* the control lets go before the font dies */
            DeleteObject(hf); hf = NULL;
        }
        return FALSE;
    }
    if (msg == WM_COMMAND && (LOWORD(wp) == IDOK || LOWORD(wp) == IDCANCEL)) { EndDialog(h, 0); return TRUE; }
    return FALSE;
}

static WCHAR s_codes[MAX_LANGS][8];
static int   s_nCodes;
static HWND  g_hPrefs;                /* the Settings dialog while it is open: a finished check refreshes its label */
static HWND  s_hPrefsTip;             /* its tooltip control, destroyed with it */

/* "Last check: <local date> <time>" under the update options; the stored stamp is UTC seconds
   since 1970 and only a real server answer sets it */
static void PrefsShowLastCheck(HWND h)
{
    WCHAR when[96], d[48], t[32], b[192];
    unsigned long last = (unsigned long)UpdLastCheckTime();
    if (last) {
        ULARGE_INTEGER u;
        FILETIME ft;
        SYSTEMTIME su, sl;
        u.QuadPart = ((ULONGLONG)last + 11644473600ULL) * 10000000ULL;
        ft.dwLowDateTime = u.LowPart; ft.dwHighDateTime = u.HighPart;
        FileTimeToSystemTime(&ft, &su);
        if (!SystemTimeToTzSpecificLocalTime(NULL, &su, &sl)) sl = su;
        d[0] = t[0] = 0;
        GetDateFormatEx(LOCALE_NAME_USER_DEFAULT, DATE_SHORTDATE, &sl, NULL, d, 48, NULL);
        GetTimeFormatEx(LOCALE_NAME_USER_DEFAULT, TIME_NOSECONDS, &sl, NULL, t, 32);
        wsprintfW(when, L"%s %s", d, t);
    } else lstrcpynW(when, Tr(L"Never"), 96);
    wsprintfW(b, Tr(L"Last check: %s"), when);
    SetDlgItemTextW(h, IDC_PREF_LASTCHECK, b);
}

static void PrefsFillLang(HWND hDlg)
{
    HWND cb = GetDlgItem(hDlg, IDC_PREF_LANG);
    int i, sel = 0;
    static const struct { LPCWSTR code, label; } names[] = {
        { L"es", L"Espa\xF1ol (es)" }, { L"fr", L"Fran\xE7" L"ais (fr)" }, { L"de", L"Deutsch (de)" },
        { L"it", L"Italiano (it)" }, { L"pt", L"Portugu\xEAs (pt)" }, { L"nl", L"Nederlands (nl)" },
        { L"ru", L"\x420\x443\x441\x441\x43A\x438\x439 (ru)" }, { L"ja", L"\x65E5\x672C\x8A9E (ja)" },
        { L"ko", L"\xD55C\xAD6D\xC5B4 (ko)" }, { L"zh", L"\x4E2D\x6587 (zh)" } };
    SendMessageW(cb, CB_RESETCONTENT, 0, 0);
    SendMessageW(cb, CB_ADDSTRING, 0, (LPARAM)Tr(L"Auto"));
    SendMessageW(cb, CB_ADDSTRING, 0, (LPARAM)Tr(L"English (Builtin)"));
    LangListCatalogs(s_codes, &s_nCodes);
    if (!lstrcmpiW(g_cfg.lang, L"en")) sel = 1;
    for (i = 0; i < s_nCodes; i++) {
        LPCWSTR lab = s_codes[i];
        int k, idx;
        for (k = 0; k < (int)ARRAYSIZE(names); k++) if (!lstrcmpiW(s_codes[i], names[k].code)) { lab = names[k].label; break; }
        idx = (int)SendMessageW(cb, CB_ADDSTRING, 0, (LPARAM)lab);
        SendMessageW(cb, CB_SETITEMDATA, idx, i);
        if (!lstrcmpiW(g_cfg.lang, s_codes[i])) sel = idx;
    }
    SendMessageW(cb, CB_SETCURSEL, sel, 0);
}

/* one tooltip control covers every preference control; the English text is the catalogue key
   so Tr() shows it as-is when no translation is loaded, and language files map it */
static void PrefsInstallTips(HWND hDlg)
{
    static const struct { int id; const WCHAR* key; } tips[] = {
        { IDC_PREF_SHOWALL,    L"Show the switcher panel on every connected monitor at once." },
        { IDC_PREF_SHOWACTIVE, L"Show the switcher only on the active monitor (the one with the mouse or the front window)." },
        { IDC_PREF_CURSOR,     L"Treat the monitor under the mouse pointer as the active one." },
        { IDC_PREF_FOREGROUND, L"Treat the monitor that contains the foreground window as the active one." },
        { IDC_PREF_ONLYTHIS,   L"On each monitor list only the windows that belong to that monitor." },
        { IDC_PREF_BG_SEETHRU, L"Transparent panel background — the desktop shows through." },
        { IDC_PREF_BG_BLUR,    L"Acrylic / blurred panel background (Windows 11 style)." },
        { IDC_PREF_BG_SOLID,   L"Opaque solid panel background." },
        { IDC_PREF_CLR_FOLLOW, L"Follow the Windows light / dark theme automatically." },
        { IDC_PREF_CLR_DARK,   L"Always use the dark theme." },
        { IDC_PREF_CLR_LIGHT,  L"Always use the light theme." },
        { IDC_PREF_LANG,       L"UI language. Auto picks the language of Windows." },
        { IDC_PREF_STARTUP,    L"Launch 4Tab automatically when you sign in to Windows." },
        { IDC_PREF_UPDATES,    L"Periodically check GitHub for a newer build in the background." },
        { IDC_PREF_CHECKNOW,   L"Check for a newer build right now." },
        { IDC_PREF_FMM,        L"Double-press left Ctrl to dim the screen and highlight the mouse cursor." },
        { IDC_PREF_HOVER,      L"Select a window when the pointer moves over its tile (Windows 11 behaviour)." },
        { IDC_PREF_WINTAB,     L"Intercept Win+Tab and show 4Tab instead of the Windows Task View." },
        { IDC_PREF_FRAMES,     L"Capture a small in-memory preview frame of fullscreen apps so their tiles can show a real picture instead of a placeholder. Memory only: never saved to disk and dropped when the panel hides." },
        { IDC_PREF_SHAKE,      L"Find My Mouse also fires when you shake the mouse, like PowerToys' other activation. The detector is only armed after a few seconds without input, so the idle program never pays a mouse hook." },
        { IDC_PREF_VD,         L"Alt+Tab lists windows from every virtual desktop, each labelled like Task View. When off, only the windows of the current desktop are listed — the Windows 11 default." },
        { IDC_PREF_ANCHOR,     L"Pin the switcher panel to the edge that faces away from the taskbar, instead of centring it in the work area. Works with the taskbar on any edge of any monitor." },
    };
    HWND tip;
    TOOLINFOW ti;
    int i;
    if (s_hPrefsTip) { DestroyWindow(s_hPrefsTip); s_hPrefsTip = NULL; }   /* never two per open */
    tip = CreateWindowExW(0, TOOLTIPS_CLASSW, NULL, WS_POPUP | TTS_ALWAYSTIP | TTS_NOPREFIX,
                          0, 0, 0, 0, hDlg, NULL, g_hInst, NULL);
    if (!tip) return;
    s_hPrefsTip = tip;
    SendMessageW(tip, TTM_SETMAXTIPWIDTH, 0, 320);
    ZeroMemory(&ti, sizeof(ti));
    ti.cbSize = sizeof(ti);
    ti.uFlags = TTF_IDISHWND | TTF_SUBCLASS;
    ti.hwnd = hDlg;
    for (i = 0; i < (int)(sizeof(tips) / sizeof(tips[0])); i++) {
        HWND ctl = GetDlgItem(hDlg, tips[i].id);
        if (!ctl) continue;
        ti.uId = (UINT_PTR)ctl;
        ti.lpszText = (LPWSTR)Tr(tips[i].key);
        SendMessageW(tip, TTM_ADDTOOLW, 0, (LPARAM)&ti);
    }
}

/* the Preferences Apply button: reads every control into g_cfg and makes the changes take
   effect immediately WITHOUT writing the INI — the user watches them live (panel, theme,
   language, autostart, the Find My Mouse teardown) while the dialog stays open. OK calls the
   same helper and additionally persists; Cancel rolls everything back to the snapshot taken
   at WM_INITDIALOG, including the registry autostart and the recreated overlay windows. */
static Settings s_prefsSnap;                      /* config as it was when the dialog opened */
static int s_prefsSt0;                            /* autostart state at dialog open */
static int s_prefsBg;                             /* background kind actually on screen right now */

static void PrefsApply(HWND h)
{
    HWND cb = GetDlgItem(h, IDC_PREF_LANG);
    int sel = (int)SendMessageW(cb, CB_GETCURSEL, 0, 0), st, oldBg = g_cfg.background;
    int oldVd = g_cfg.vdMode, oldAnchor = g_cfg.panelAnchor;
    g_cfg.showOnAllMonitors = IsDlgButtonChecked(h, IDC_PREF_SHOWALL) == BST_CHECKED;
    g_cfg.activeIsCursor    = IsDlgButtonChecked(h, IDC_PREF_CURSOR) == BST_CHECKED;
    g_cfg.onlyOnThisMonitor = IsDlgButtonChecked(h, IDC_PREF_ONLYTHIS) == BST_CHECKED;
    g_cfg.background = IsDlgButtonChecked(h, IDC_PREF_BG_BLUR) == BST_CHECKED ? 1
                     : IsDlgButtonChecked(h, IDC_PREF_BG_SOLID) == BST_CHECKED ? 2 : 0;
    g_cfg.colours = IsDlgButtonChecked(h, IDC_PREF_CLR_DARK) == BST_CHECKED ? 1
                  : IsDlgButtonChecked(h, IDC_PREF_CLR_LIGHT) == BST_CHECKED ? 2 : 0;
    g_cfg.updates = IsDlgButtonChecked(h, IDC_PREF_UPDATES) == BST_CHECKED;
    g_cfg.findMouse = IsDlgButtonChecked(h, IDC_PREF_FMM) == BST_CHECKED;
    g_cfg.selectOnHover = IsDlgButtonChecked(h, IDC_PREF_HOVER) == BST_CHECKED;
    g_cfg.replaceWinTab = IsDlgButtonChecked(h, IDC_PREF_WINTAB) == BST_CHECKED;
    g_cfg.fullFrames = IsDlgButtonChecked(h, IDC_PREF_FRAMES) == BST_CHECKED;
    g_cfg.findShake = IsDlgButtonChecked(h, IDC_PREF_SHAKE) == BST_CHECKED;
    g_cfg.vdMode = IsDlgButtonChecked(h, IDC_PREF_VD) == BST_CHECKED;
    g_cfg.panelAnchor = IsDlgButtonChecked(h, IDC_PREF_ANCHOR) == BST_CHECKED;
    if (!g_cfg.findMouse) { FmmHide(); FmmFree(); }   /* a just-disabled spotlight leaves the screen and memory */
    if (!g_cfg.fullFrames) FsFrameFree();             /* a just-disabled cache drops its resident frame at once */
    st = IsDlgButtonChecked(h, IDC_PREF_STARTUP) == BST_CHECKED;
    /* always reconcile Run + StartupApproved with the checkbox (not only when they differ) */
    if (st != IsAutostart()) ApplyAutostart(st);
    else { g_cfg.startWithWindows = st; }     /* keep INI in sync even if registry already matches */
    if (sel <= 0) lstrcpyW(g_cfg.lang, L"auto");
    else if (sel == 1) lstrcpyW(g_cfg.lang, L"en");
    else {
        int i = (int)SendMessageW(cb, CB_GETITEMDATA, sel, 0);
        lstrcpynW(g_cfg.lang, s_codes[i < s_nCodes ? i : 0], 16);
    }
    LangReload();                             /* in-memory only: the panel speaks the new language at once */
    g_themeDirty = 1;                         /* colours / theme apply on next show */
    if (g_cfg.background != oldBg) DestroyOverlayWindows(); /* recreate layered vs acrylic vs solid */
    if (g_bVisible && (oldVd != g_cfg.vdMode || oldAnchor != g_cfg.panelAnchor)) {
        RebuildTiles();                       /* the desktop filter may have changed the tile set */
        if (g_iSelected >= g_cTile) g_iSelected = g_cTile ? g_cTile - 1 : -1;
        RelayoutAll();                        /* the panel moves / relists live */
    }
    ShakeTimerSync();
    FmmRawSync();
    PostMessageW(g_hMsgWnd, WM_APP_WARM, 0, 0);
}

static INT_PTR CALLBACK PrefsProc(HWND h, UINT msg, WPARAM wp, LPARAM lp)
{
    (void)lp;
    if (msg == WM_DESTROY) {
        if (s_hPrefsTip) { DestroyWindow(s_hPrefsTip); s_hPrefsTip = NULL; }   /* owned popups die with the owner, but do not rely on it */
        g_hPrefs = NULL;
        if (s_hTrayDlg == h) s_hTrayDlg = NULL;
        return FALSE;
    }
    if (msg == WM_INITDIALOG) {
        g_hPrefs = h;
        s_hTrayDlg = h;
        s_prefsSnap = g_cfg;
        s_prefsSt0 = IsAutostart();
        s_prefsBg = g_cfg.background;
        CheckRadioButton(h, IDC_PREF_SHOWALL, IDC_PREF_SHOWACTIVE, g_cfg.showOnAllMonitors ? IDC_PREF_SHOWALL : IDC_PREF_SHOWACTIVE);
        CheckRadioButton(h, IDC_PREF_CURSOR, IDC_PREF_FOREGROUND, g_cfg.activeIsCursor ? IDC_PREF_CURSOR : IDC_PREF_FOREGROUND);
        CheckDlgButton(h, IDC_PREF_ONLYTHIS, g_cfg.onlyOnThisMonitor ? BST_CHECKED : BST_UNCHECKED);
        CheckDlgButton(h, IDC_PREF_STARTUP, IsAutostart() ? BST_CHECKED : BST_UNCHECKED);
        CheckRadioButton(h, IDC_PREF_BG_SEETHRU, IDC_PREF_BG_SOLID, IDC_PREF_BG_SEETHRU + g_cfg.background);
        CheckRadioButton(h, IDC_PREF_CLR_FOLLOW, IDC_PREF_CLR_LIGHT, IDC_PREF_CLR_FOLLOW + g_cfg.colours);
        CheckDlgButton(h, IDC_PREF_UPDATES, g_cfg.updates ? BST_CHECKED : BST_UNCHECKED);
        CheckDlgButton(h, IDC_PREF_FMM, g_cfg.findMouse ? BST_CHECKED : BST_UNCHECKED);
        CheckDlgButton(h, IDC_PREF_HOVER, g_cfg.selectOnHover ? BST_CHECKED : BST_UNCHECKED);
        CheckDlgButton(h, IDC_PREF_WINTAB, g_cfg.replaceWinTab ? BST_CHECKED : BST_UNCHECKED);
        CheckDlgButton(h, IDC_PREF_FRAMES, g_cfg.fullFrames ? BST_CHECKED : BST_UNCHECKED);
        CheckDlgButton(h, IDC_PREF_SHAKE, g_cfg.findShake ? BST_CHECKED : BST_UNCHECKED);
        EnableWindow(GetDlgItem(h, IDC_PREF_SHAKE), g_cfg.findMouse);   /* shake is a Find My Mouse activation */
        if (g_bPackaged) {                        /* the Store owns updates and sign-in launch */
            EnableWindow(GetDlgItem(h, IDC_PREF_UPDATES), FALSE);
            EnableWindow(GetDlgItem(h, IDC_PREF_CHECKNOW), FALSE);
            EnableWindow(GetDlgItem(h, IDC_PREF_STARTUP), FALSE);
        }
        CheckDlgButton(h, IDC_PREF_VD, g_cfg.vdMode ? BST_CHECKED : BST_UNCHECKED);
        CheckDlgButton(h, IDC_PREF_ANCHOR, g_cfg.panelAnchor ? BST_CHECKED : BST_UNCHECKED);
        {
            BOOL dark;
            if (!g_th.bPanel || g_themeDirty) { BuildTheme(); g_themeDirty = 0; }
            dark = !g_th.light;                   /* Look 2027: the title bar follows the theme */
            DwmSetWindowAttribute(h, K_DWM_DARK, &dark, sizeof(dark));
        }
        PrefsFillLang(h);
        LangDialog(h);
        PrefsShowLastCheck(h);
        PrefsInstallTips(h);
        PostMessageW(h, WM_APP_FORCEFG, 0, 0);
        return TRUE;
    }
    if (msg == WM_APP_FORCEFG) { RaiseDialog(h); return TRUE; }
    if (msg == WM_COMMAND) {
        if (LOWORD(wp) == IDOK) { PrefsApply(h); SaveSettings(); EndDialog(h, 1); return TRUE; }
        if (LOWORD(wp) == IDCANCEL) {
            if (IsAutostart() != s_prefsSt0) ApplyAutostart(s_prefsSt0);   /* undo an applied checkbox */
            g_cfg = s_prefsSnap;
            ShakeTimerSync();
            FmmRawSync();
            if (!g_cfg.fullFrames) FsFrameFree();   /* an applied enable rolls back: nothing stays resident */
            LangReload();
            g_themeDirty = 1;
            if (g_cfg.background != s_prefsBg) DestroyOverlayWindows();
            PostMessageW(g_hMsgWnd, WM_APP_WARM, 0, 0);
            EndDialog(h, 0); return TRUE;
        }
        if (LOWORD(wp) == IDC_PREF_APPLY) {
            PrefsApply(h);
            s_prefsBg = g_cfg.background;
            LangDialog(h);                    /* an applied language change relabels this dialog too */
            return TRUE;
        }
        if (LOWORD(wp) == IDC_PREF_CHECKNOW) UpdStart(1);
        if (LOWORD(wp) == IDC_PREF_FMM && HIWORD(wp) == BN_CLICKED)
            EnableWindow(GetDlgItem(h, IDC_PREF_SHAKE), IsDlgButtonChecked(h, IDC_PREF_FMM) == BST_CHECKED);
    }
    return FALSE;
}

/* ---- start-up warm-up ----
   The theme, the overlay windows of the slots the first show will use, and the fonts (realized
   in GDI by measuring a sample string) are built while idle, right after start and after a
   background change: the first Alt+Tab no longer pays for window creation and font mapping. */
static void WarmUp(void)
{
    int m, n;
    if (g_bVisible) return;
    if (!g_th.bPanel || g_themeDirty) { BuildTheme(); g_themeDirty = 0; }
    g_cMon = 0; EnumDisplayMonitors(NULL, NULL, EnumMonCb, 0);
    if (!g_cMon) return;
    n = g_cfg.showOnAllMonitors ? g_cMon : 1;
    for (m = 0; m < n; m++) {
        Overlay* o = &g_ov[m];
        HDC dc;
        SIZE sz;
        if (!o->hFront && !CreateOverlayWindows(o)) break;
        o->dpi = g_mons[m].dpi;
        EnsureFonts(o);
        if ((dc = GetDC(NULL)) != NULL) {
            HGDIOBJ old = SelectObject(dc, o->fTitle);
            GetTextExtentPoint32W(dc, L"Ag1", 3, &sz);
            SelectObject(dc, o->fSmall);  GetTextExtentPoint32W(dc, L"Ag1", 3, &sz);
            SelectObject(dc, o->fSearch); GetTextExtentPoint32W(dc, L"Ag1", 3, &sz);
            SelectObject(dc, o->fGlyph);  GetTextExtentPoint32W(dc, CloseGlyph(), 1, &sz);
            SelectObject(dc, old);
            ReleaseDC(NULL, dc);
        }
        /* prime DWM composition for this process: a brief show of a TOPMOST layered surface
           so the first FMM / dialog does not hit a cold compositor path */
        if (o->hBack) {
            SetWindowPos(o->hBack, HWND_TOPMOST, -32000, -32000, 1, 1, SWP_NOACTIVATE | SWP_SHOWWINDOW);
            ShowWindow(o->hBack, SW_HIDE);
        }
        if (o->hFront) {
            SetWindowPos(o->hFront, HWND_TOPMOST, -32000, -32000, 1, 1, SWP_NOACTIVATE | SWP_SHOWWINDOW);
            ShowWindow(o->hFront, SW_HIDE);
        }
    }
    /* pre-build per-monitor Find My Mouse surfaces while idle so the first double-Ctrl is
       instant — only when the total stays under FMM_TEXTURE_KEEP (multi-4K skips the warm-up
       and allocates on demand under the 500 ms entry zoom). */
    if (g_cfg.findMouse && !g_cFmm && !g_bFmmOn) {
        if (FmmEnsure() && FmmTotalBytes() <= FMM_TEXTURE_KEEP)
            SetTimer(g_hMsgWnd, TM_FMMFREE, FMM_IDLE_MS, NULL);
        else if (FmmTotalBytes() > FMM_TEXTURE_KEEP)
            FmmFree();                                /* topology too large: do not keep it warm */
    }
}

/* ---- gamepad (RawInput, Build 2.05) ----
   A controller opens and drives the panel — Windows handhelds (ROG Xbox Ally, Legion Go, MSI
   Claw) live on Win+Tab gestures, and Task View is clunky with a stick. RawInput with
   RIDEV_INPUTSINK delivers WM_INPUT to the message window even while a fullscreen game owns
   the foreground; HidP_* (hid.dll, shipped since XP) reads the standard HID usages so any
   Xbox-layout pad works without a vendor SDK: buttons 1-8 are A/B/X/Y/LB/RB/View/Menu, the
   hat switch and the left stick navigate. Buttons act on rising edges here; the D-pad and the
   stick repeat through TM_GAMEPAD while held, mirroring the keyboard's feel. Everything runs
   on the UI thread — WM_INPUT lands there — so no gamepad state is ever shared across threads. */
#define GP_BTN_A      0x0001
#define GP_BTN_B      0x0002
#define GP_BTN_X      0x0004
#define GP_BTN_Y      0x0008
#define GP_BTN_LB     0x0010
#define GP_BTN_RB     0x0020
#define GP_BTN_START  0x0040
#define GP_STICK_DZ   8                   /* stick deadzone: 1/8 of the axis range */
#define GP_REPEAT_MS  150                 /* stick / D-pad auto-repeat cadence */
#define GP_JUMP       8                   /* tiles a shoulder press jumps */
#define GP_MAX_DEVICES 8

typedef struct {
    HANDLE dev;
    PHIDP_PREPARSED_DATA pp;
    LONG xMin, xMax, yMin, yMax;              /* stick axis ranges from the device's value caps */
} GpDev;

static GpDev s_gp[GP_MAX_DEVICES];
static int   s_cGp;
static UINT  s_gpButtons;                     /* last report: only rising edges act */
static int   s_gpDir;                         /* held direction (0 none, else MoveSelection dir) */
static DWORD s_gpTick;                        /* last report seen: the repeat timer stops without fresh input */

/* one navigation step; the repeat rides TM_GAMEPAD while the direction stays held */
static void GamepadNav(int dir)
{
    if (g_bFmmOn) return;
    if (!g_bVisible) {                        /* a D-pad press opens the sticky panel too */
        ShowSwitcher(0, 2);
        return;
    }
    if (g_iSelected < 0 && g_cTile > 0) g_iSelected = 0;
    SetSel(MoveSelection(dir));
}

static GpDev* GpDevice(HANDLE hDev)
{
    GpDev* d = NULL;
    HIDP_CAPS caps;
    HIDP_VALUE_CAPS vc[16];
    USHORT n = 16;                           /* HidP_GetValueCaps takes a PUSHORT length */
    UINT sz = 0;
    int i;
    for (i = 0; i < s_cGp; i++)
        if (s_gp[i].dev == hDev) return &s_gp[i];
    if (s_cGp == GP_MAX_DEVICES) return NULL;
    GetRawInputDeviceInfoW(hDev, RIDI_PREPARSEDDATA, NULL, &sz);   /* required size (return varies) */
    if (!sz || sz > (1u << 16)) return NULL;
    d = &s_gp[s_cGp];
    ZeroMemory(d, sizeof(*d));
    d->pp = (PHIDP_PREPARSED_DATA)HeapAlloc(GetProcessHeap(), 0, sz);
    if (!d->pp) return NULL;
    if (GetRawInputDeviceInfoW(hDev, RIDI_PREPARSEDDATA, d->pp, &sz) != sz ||
        HidP_GetCaps(d->pp, &caps) != HIDP_STATUS_SUCCESS) {
        HeapFree(GetProcessHeap(), 0, d->pp);
        d->pp = NULL;
        return NULL;
    }
    d->xMin = 0; d->xMax = 65535; d->yMin = 0; d->yMax = 65535;    /* sane defaults if caps lack axes */
    if (HidP_GetValueCaps(HidP_Input, vc, &n, d->pp) == HIDP_STATUS_SUCCESS) {
        for (i = 0; i < (int)n && i < 16; i++) {
            if (vc[i].UsagePage != HID_USAGE_PAGE_GENERIC) continue;
            if (vc[i].Range.UsageMin == HID_USAGE_GENERIC_X) { d->xMin = vc[i].LogicalMin; d->xMax = vc[i].LogicalMax; }
            else if (vc[i].Range.UsageMin == HID_USAGE_GENERIC_Y) { d->yMin = vc[i].LogicalMin; d->yMax = vc[i].LogicalMax; }
        }
    }
    d->dev = hDev;
    s_cGp++;
    return d;
}

static void GamepadRegister(void)
{
    RAWINPUTDEVICE rid[2];
    rid[0].usUsagePage = HID_USAGE_PAGE_GENERIC;
    rid[0].usUsage = 4;                           /* joystick */
    rid[0].dwFlags = RIDEV_INPUTSINK;             /* WM_INPUT even without focus */
    rid[0].hwndTarget = g_hMsgWnd;
    rid[1] = rid[0];
    rid[1].usUsage = 5;                           /* gamepad */
    RegisterRawInputDevices(rid, 2, sizeof(RAWINPUTDEVICE));
}

static void GamepadShutdown(void)
{
    int i;
    for (i = 0; i < s_cGp; i++)
        if (s_gp[i].pp) { HeapFree(GetProcessHeap(), 0, s_gp[i].pp); s_gp[i].pp = NULL; }
    s_cGp = 0;
    s_gpButtons = 0;
    s_gpDir = 0;
}

/* WM_INPUT: one HID report → panel actions. The standard Xbox layout: usage 1-4 = A/B/X/Y,
   5-6 = LB/RB, 8 = Start/Menu, hat 0-7 = N/NE/E/SE/S/SW/W/NW. */
static void GamepadInput(const RAWINPUT* ri)
{
    UINT cur = 0, rise, i;
    GpDev* d;
    USAGE btn[16];                           /* HidP_GetUsages writes USAGE (USHORT) entries, not ULONGs:
                                                a ULONG array would pair two usages into one value and
                                                every button decode would read 0x00050004-style garbage */
    ULONG nBtn = 16, vx, vy, vhat;
    int haveX, haveY, haveHat, dir = 0;
    static const int hatDir[8] = { 3, 0, 0, 2, 2, 1, 1, 3 };   /* diagonal → primary axis */
    d = GpDevice(ri->header.hDevice);
    if (!d) return;
    for (i = 0; i < 16; i++) btn[i] = 0;
    if (HidP_GetUsages(HidP_Input, HID_USAGE_PAGE_BUTTON, 0, btn, &nBtn, d->pp,
                       (PCHAR)ri->data.hid.bRawData, ri->data.hid.dwSizeHid) == HIDP_STATUS_SUCCESS)
        for (i = 0; i < nBtn && i < 16; i++)
            if (btn[i] >= 1 && btn[i] <= 16) cur |= 1u << (btn[i] - 1);
    haveX = HidP_GetUsageValue(HidP_Input, HID_USAGE_PAGE_GENERIC, 0, HID_USAGE_GENERIC_X, &vx, d->pp,
                               (PCHAR)ri->data.hid.bRawData, ri->data.hid.dwSizeHid) == HIDP_STATUS_SUCCESS;
    haveY = HidP_GetUsageValue(HidP_Input, HID_USAGE_PAGE_GENERIC, 0, HID_USAGE_GENERIC_Y, &vy, d->pp,
                               (PCHAR)ri->data.hid.bRawData, ri->data.hid.dwSizeHid) == HIDP_STATUS_SUCCESS;
    haveHat = HidP_GetUsageValue(HidP_Input, HID_USAGE_PAGE_GENERIC, 0, HID_USAGE_GENERIC_HATSWITCH, &vhat, d->pp,
                                 (PCHAR)ri->data.hid.bRawData, ri->data.hid.dwSizeHid) == HIDP_STATUS_SUCCESS;
    rise = cur & ~s_gpButtons;
    s_gpButtons = cur;
    if (g_bFmmOn) {                               /* any gamepad press dismisses the spotlight */
        if (cur) PostMessageW(g_hMsgWnd, WM_APP_FMM, 0, 0);
        return;
    }
    if (!g_bVisible) {
        if (rise & (GP_BTN_A | GP_BTN_START)) ShowSwitcher(0, 2);   /* sticky: no Alt to release */
        s_gpDir = 0;
        KillTimer(g_hMsgWnd, TM_GAMEPAD);
        return;
    }
    if (rise & GP_BTN_A) { HideSwitcher(1); s_gpDir = 0; KillTimer(g_hMsgWnd, TM_GAMEPAD); return; }
    if (rise & (GP_BTN_B | GP_BTN_START)) { HideSwitcher(0); s_gpDir = 0; KillTimer(g_hMsgWnd, TM_GAMEPAD); return; }
    if (rise & GP_BTN_X) { if (g_iSelected >= 0) ActionOnTile(g_iSelected, ACT_CLOSE); return; }
    if (rise & GP_BTN_Y) { if (g_iSelected >= 0) ActionOnTile(g_iSelected, ACT_MIN); return; }
    if (rise & (GP_BTN_LB | GP_BTN_RB)) {
        int step = (rise & GP_BTN_RB) ? GP_JUMP : -GP_JUMP;
        if (g_cTile > 0 && g_iSelected >= 0)
            SetSel((g_iSelected + step + g_cTile) % g_cTile);
        return;
    }
    /* direction from the hat, else the left stick beyond its deadzone */
    if (haveHat && vhat <= 7) dir = hatDir[vhat];
    else if (haveX && haveY) {
        LONG cx = (d->xMin + d->xMax) / 2, cy = (d->yMin + d->yMax) / 2;
        LONG dx = vx - cx, dy = vy - cy;
        LONG ax = dx < 0 ? -dx : dx, ay = dy < 0 ? -dy : dy;
        LONG dzx = (d->xMax - d->xMin) / GP_STICK_DZ, dzy = (d->yMax - d->yMin) / GP_STICK_DZ;
        if (ax > dzx || ay > dzy) {
            LONGLONG wx = (LONGLONG)ax * (d->yMax - d->yMin), wy = (LONGLONG)ay * (d->xMax - d->xMin);
            if (wx >= wy) dir = dx > 0 ? 0 : 1;   /* horizontal dominates: E next, W prev */
            else          dir = dy > 0 ? 2 : 3;   /* vertical dominates: S down, N up */
        }
    }
    if (dir && dir != s_gpDir) {
        s_gpDir = dir;
        s_gpTick = GetTickCount();
        GamepadNav(dir);
        SetTimer(g_hMsgWnd, TM_GAMEPAD, GP_REPEAT_MS, NULL);   /* armed ONCE per direction: re-arming it
                                                                  on every ~8 ms report would starve it */
    } else if (!dir && s_gpDir) {
        s_gpDir = 0;
        KillTimer(g_hMsgWnd, TM_GAMEPAD);
    } else if (dir) {
        s_gpTick = GetTickCount();             /* same direction still held: fresh report */
    }
}

/* WM_INPUT: one raw event → its consumer (gamepad report, Find My Mouse fallback key / mouse) */
static void RawInputMsg(HRAWINPUT hIn)
{
    ULONGLONG bufA[64];                      /* 512 bytes, 8-aligned: RAWINPUT needs it on x64/ARM64 */
    RAWINPUT* ri = (RAWINPUT*)bufA;
    UINT sz = sizeof(bufA);
    if (GetRawInputData(hIn, RID_INPUT, ri, &sz, sizeof(RAWINPUTHEADER)) == (UINT)-1) return;
    switch (ri->header.dwType) {
    case RIM_TYPEHID:      GamepadInput(ri); break;
    case RIM_TYPEKEYBOARD: FmmRawKey(ri); break;
    case RIM_TYPEMOUSE:    FmmRawMouseMsg(ri); break;
    }
}

/* ---- message window ---- */
static LRESULT CALLBACK MsgWndProc(HWND hWnd, UINT msg, WPARAM wp, LPARAM lp)
{
    if (msg == g_uTaskbarCreated) { g_bTray = 0; TrayAdd(); return 0; }   /* explorer (re)started — also when the first add failed */
    if (msg == WM_SETTINGCHANGE) {
        if (wp == SPI_SETHIGHCONTRAST || (lp && !lstrcmpiW((LPCWSTR)lp, L"ImmersiveColorSet"))) g_themeDirty = 1;
        return 0;
    }
    if (msg == WM_DISPLAYCHANGE) {
        g_monDirty = 1;
        FsFrameFree();                                /* the screen changed under the cached frame */
        if (g_bFmmOn) FmmHide();                      /* dismiss first: wrong-size surfaces must not stay up */
        if (g_cFmm) FmmFree();                        /* per-monitor DIBs match the old topology */
        if (g_bVisible) {
            SetTimer(g_hMsgWnd, TM_DISPDEB, 400, NULL);
            return 0;
        }
        PostMessageW(hWnd, WM_APP_WARM, 0, 0);        /* rebuild monitor slots / fonts when idle */
        return 0;
    }
    if (msg == WM_WTSSESSION_CHANGE &&                /* the session was locked or switched away:
                                                         the frame cache is resident screen content */
        (wp == WTS_SESSION_LOCK || wp == WTS_CONSOLE_DISCONNECT || wp == WTS_REMOTE_DISCONNECT)) {
        FsFrameFree();
        return 0;
    }
    if (msg == WM_INPUT) {                            /* gamepad reports (RIDEV_INPUTSINK); DefWindowProc
                                                         releases the raw-input buffer behind the call */
        RawInputMsg((HRAWINPUT)lp);
        return DefWindowProcW(hWnd, msg, wp, lp);
    }
    if (msg == WM_POWERBROADCAST && wp == PBT_APMSUSPEND) { FsFrameFree(); return TRUE; }
    if (msg == WM_THEMECHANGED || msg == WM_SYSCOLORCHANGE || msg == WM_DWMCOLORIZATIONCOLORCHANGED) { g_themeDirty = 1; return 0; }
    switch (msg) {
    case WM_APP_TRAY:
        if (lp == WM_LBUTTONDBLCLK) { PostMessageW(hWnd, WM_APP_PREFS, 0, 0); return 0; }
        if (lp == WM_RBUTTONUP || lp == WM_LBUTTONUP) {
            POINT pt; HMENU m = CreatePopupMenu();
            GetCursorPos(&pt);
            AppendMenuW(m, MF_STRING, ID_OPEN, Tr(L"Open..."));
            AppendMenuW(m, MF_STRING, ID_PREFS, Tr(L"Settings..."));
            AppendMenuW(m, MF_STRING, ID_ABOUT, Tr(L"About 4Tab"));
            if (!g_bPackaged) AppendMenuW(m, MF_STRING, ID_UPDATE, Tr(L"Check for updates..."));
            AppendMenuW(m, MF_STRING | (g_cfg.paused ? MF_CHECKED : 0), ID_PAUSE, Tr(L"Pause 4Tab"));
            AppendMenuW(m, MF_SEPARATOR, 0, NULL);
            AppendMenuW(m, MF_STRING, ID_EXIT, Tr(L"Exit"));
            SetMenuDefaultItem(m, ID_OPEN, FALSE);     /* bold: opens the Alt-Tab panel */
            /* owner is already a stable 1x1 off-screen window — just claim FG for the menu */
            SetForegroundWindow(hWnd);
            TrackPopupMenu(m, TPM_RIGHTBUTTON, pt.x, pt.y, 0, hWnd, NULL);
            DestroyMenu(m);
            PostMessageW(hWnd, WM_NULL, 0, 0);
        }
        return 0;
    case WM_APP_HOTKEY: ShowSwitcher((int)wp, (int)lp); return 0;
    case WM_APP_HIDE:
        if (wp == 0 && g_hkMenu) { EndMenu(); return 0; }
        HideSwitcher((int)wp);
        return 0;
    case WM_APP_ACTION:
        if (g_bVisible) ActionOnTile(g_iSelected, (int)wp);
        return 0;
    case WM_APP_JUMP:
        if (g_bVisible && (int)wp < g_cTile) { g_iSelected = (int)wp; HideSwitcher(1); }
        else HideSwitcher(0);
        return 0;
    case WM_APP_UPDATEDONE:
        UpdNoteCheckDone((int)lp == 1);
        if (g_hPrefs) PrefsShowLastCheck(g_hPrefs);   /* the Settings dialog is open: show the new stamp now */
        if (g_szUpdResult[0]) {
            WCHAR b[512];
            wsprintfW(b, Tr(g_szUpdResult), g_szUpdVer);
            if ((int)wp == 2) TaskInfo(g_hPrefs, b);   /* g_hPrefs if Settings is open, else NULL → active monitor */
            else if (g_szUpdVer[0]) TrayBalloon(b, APP_NAME);   /* auto: only real news surfaces */
        }
        return 0;
    case WM_APP_THUMBS:
        if (g_bVisible) RevealAllThumbs();            /* deferred from ShowSwitcher: first frame already up */
        return 0;
    case WM_APP_FMM:
        if (wp == 1) FmmShow();
        else if (wp == 2) FmmTrackTick();             /* hook-delivered move: the same math as the timer tick */
        else if (wp == 3) FmmWheel((int)lp);          /* hook-delivered wheel: the circle resizes live */
        else FmmHide();
        return 0;
    case WM_APP_WARM: WarmUp(); return 0;
    case WM_APP_PREFS: RunTrayDialog(IDD_PREFERENCES, PrefsProc); return 0;   /* deferred from tray: Settings */
    case WM_APP_ABOUT: RunTrayDialog(IDD_ABOUTBOX, AboutProc); return 0;      /* deferred from tray: About */
    case WM_APP_SEARCH:
        if (!g_bVisible) return 0;
        {
            int n = lstrlenW(g_szSearch), stripWas = n != 0;
            int prev[MAX_WINDOWS], prevCnt, ps[3], np = 0, i, k;
            int same, oldSel = g_iSelected, oldHot = g_iHot;
            if (wp == VK_BACK) {
                if (n) g_szSearch[n - 1] = 0;
            } else if (n < MAX_SEARCH - 1) {          /* StrStrIW matches case-insensitively */
                g_szSearch[n] = (WCHAR)wp;
                g_szSearch[n + 1] = 0;
            }
            g_hkSearch = g_szSearch[0] != 0;
            prevCnt = g_cTile;
            for (i = 0; i < g_cTile; i++) prev[i] = g_tile[i];
            RebuildTiles();
            /* same strip state and the very same tiles in the very same places? then typing
               costs one band + the moved selection per overlay instead of a full relayout with
               its ComputeLayout, SetWindowPos pair, full repaint and DWM thumbnail pass */
            same = stripWas && g_hkSearch && prevCnt == g_cTile &&
                   !memcmp(prev, g_tile, (size_t)g_cTile * sizeof(int));
            g_iSelected = g_cTile ? 0 : -1;
            g_iHot = -1; g_bHotX = 0;
            if (!same) { RelayoutAll(); return 0; }
            /* selection state to refresh: the old and the new selected tile when it moved, and
               the tile whose hover highlight is being cleared. When the selection already sat
               on tile 0 (the common case while typing) no tile is touched at all. */
            if (oldSel != g_iSelected) { ps[np++] = oldSel; ps[np++] = g_iSelected; }
            if (oldHot >= 0) ps[np++] = oldHot;
            np = DedupPos(ps, np);
            EnterCriticalSection(&g_csWin);
            if (np) RepaintTiles(ps, np);
            for (k = 0; k < g_cOv; k++) {
                RECT band;
                RenderSearchBand(&g_ov[k], &band);
                BltOverlay(&g_ov[k], &band);
            }
            LeaveCriticalSection(&g_csWin);
        }
        return 0;
    case WM_APP_RECONCILE:
        InterlockedExchange(&g_reconQ, 0);            /* a burst of WinEvents reconciles once */
        if (g_bVisible && !g_hkMenu) RefreshList();
        return 0;
    case WM_APP_ASYNC: {
        int chg = 0;
        if (g_bShuttingDown) return 0;
        if (wp & 2) {                                 /* the window set may have changed: snapshot it on this thread */
            chg = FastCollect();
            SetEvent(g_hColWake);                     /* and let the collector complete the new entries */
        }
        if (!g_bVisible) return 0;
        if (g_szSearch[0] || chg) {                   /* a retitle under a search, or a real new/quit window: re-filter */
            int prev[MAX_WINDOWS], prevCnt = g_cTile, i, same;
            for (i = 0; i < g_cTile; i++) prev[i] = g_tile[i];
            RebuildTiles();
            same = g_szSearch[0] && !chg && prevCnt == g_cTile &&
                   !memcmp(prev, g_tile, (size_t)g_cTile * sizeof(int));
            if (g_iSelected >= g_cTile) g_iSelected = g_cTile ? g_cTile - 1 : -1;
            if (!same) { RelayoutAll(); return 0; }
        }
        RepaintDirtyTiles();                          /* one blit per overlay for all dirty tiles */
        return 0;
    }
    case WM_TIMER:
        if (wp == TM_POLL) {
            if (g_bVisible && !g_hkMenu) {
                if (g_bAltShown && (!(GetAsyncKeyState(VK_MENU) & 0x8000) || !g_hkAlt)) {
                    g_hkAlt = 0;
                    HideSwitcher(1);                  /* safety net: release Alt always commits */
                } else if (!g_bAltShown) {
                    HWND fg = GetForegroundWindow();
                    if (fg && fg != g_hFgAtShow) HideSwitcher(0);   /* tray panel: click-away dismisses */
                }
                if ((++g_pollTicks & 15) == 0) {      /* the live session, ~4×/s: the poll is bounded
                                                          to our own tile list, never the desktop */
                    FsFrameRequestTick();
                    ClipGuardTick();
                    RefreshList();
                }
            }
        } else if (wp == TM_DISPDEB) {
            int mo, ov, gone = 0;
            KillTimer(hWnd, TM_DISPDEB);
            g_cMon = 0; EnumDisplayMonitors(NULL, NULL, EnumMonCb, 0);
            g_monDirty = 0;
            if (!g_cMon) gone = 1;
            for (ov = 0; ov < g_cOv && !gone; ov++) { /* overlays follow their monitors in place */
                int f = -1;
                for (mo = 0; mo < g_cMon; mo++) if (g_mons[mo].hMon == g_ov[ov].hMon) { f = mo; break; }
                if (f < 0) { gone = 1; break; }       /* this monitor disappeared mid-session */
                g_ov[ov].rcWork = g_mons[f].rcWork;
                if (g_ov[ov].dpi != g_mons[f].dpi) { g_ov[ov].dpi = g_mons[f].dpi; EnsureFonts(&g_ov[ov]); }
            }
            if (gone || !g_bVisible) { HideSwitcher(0); PostMessageW(hWnd, WM_APP_WARM, 0, 0); return 0; }
            FsFrameFree();                            /* the cached frame shows the old world */
            RefreshList();                            /* identity-based selection survives the relayout */
            PostMessageW(hWnd, WM_APP_WARM, 0, 0);    /* fonts/backdrops rebuild when idle */
            return 0;
        } else if (wp == TM_REFRESH) {
            if (--g_nRefresh <= 0) KillTimer(hWnd, TM_REFRESH);
            RefreshList();
        } else if (wp == TM_FMMFREE) {
            KillTimer(hWnd, TM_FMMFREE);
            if (!g_bFmmOn) FmmFree();                 /* the spotlight went unused: give the memory back */
        } else if (wp == TM_FMMTRACK) {
            FmmTrackTick();                           /* reliable path: msg window always pumps */
        } else if (wp == TM_SHAKEARM) {
            ShakeArmTick();                           /* arm the shake detector on input silence */
        } else if (wp == TM_GAMEPAD) {
            if (s_gpDir && g_bVisible && (LONG)(GetTickCount() - s_gpTick) < 300)
                GamepadNav(s_gpDir);                  /* stick / D-pad auto-repeat; a device that stopped
                                                         sending reports releases the direction */
            else { s_gpDir = 0; KillTimer(hWnd, TM_GAMEPAD); }
        } else if (wp == TM_WATCHDOG) {
            DibPoolAge(0);                            /* stale free surfaces go back to the system */
            AltWatchdog();
        }
        return 0;
    case WM_CLOSE:
        DestroyWindow(hWnd);
        return 0;
    case WM_COMMAND:
        switch (LOWORD(wp)) {
        case ID_OPEN:  ShowSwitcher(0, 1); break;
        case ID_EXIT:  PostMessageW(hWnd, WM_CLOSE, 0, 0); break;
        /* defer dialog open past the tray-menu message so Windows grants us foreground rights */
        case ID_PREFS: PostMessageW(hWnd, WM_APP_PREFS, 0, 0); break;
        case ID_ABOUT: PostMessageW(hWnd, WM_APP_ABOUT, 0, 0); break;
        case ID_UPDATE: if (s_hInfo && IsWindow(s_hInfo)) RaiseDialog(s_hInfo); else UpdStart(1); break;
        case ID_PAUSE:
            g_cfg.paused = !g_cfg.paused;
            ShakeTimerSync();
            g_session = SESSION_IDLE; g_cLedg = 0;    /* paused: no chord may outlive the flag */
            TrayRefresh();                            /* grey icon + tooltip reflect the pause */
            if (g_cfg.paused && g_bVisible) HideSwitcher(0);
            break;
        }
        return 0;
    case WM_ENDSESSION:
        if (wp) FmmFlushRadius();                     /* logoff / shutdown: the process may be killed without WM_DESTROY */
        return 0;
    case WM_DESTROY:
        g_bShuttingDown = 1;
        UninstallHook();                  /* unhook on this same thread — no orphan worker */
        g_bShakeArm = 0; MouseHookUpdate(); /* the shake detector's mouse hook goes too */
        FmmRawSync();                     /* findMouse is moot now: the keyboard sink is released */
        StopCollector();
        GamepadShutdown();
        FmmHide();
        FmmFree();
        HideSwitcher(0);
        DestroyOverlayWindows();          /* also unregisters the thumbnails */
        FsFrameFree();
        DibPoolAge(1);                    /* every pooled surface is free by now: the pool empties */
        FreeWinCache();                   /* the grown window cache and scratch buffers */
        DeleteTheme();
        TrayRemove();
        DeleteCriticalSection(&g_csWin);
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hWnd, msg, wp, lp);
}

/* A tray switcher lives in the background, and Windows 11 may park such a process on the efficiency
   cores (EcoQoS) or coarsen its timers: exactly the latency that makes a switcher feel sluggish,
   worst on ARM64 laptops. Opt out explicitly (ProcessPowerThrottling = 4; control bits set, state
   bits clear = "never throttle"), and let the UI thread preempt ordinary work. Silently ignored
   where the API does not exist. */
static void TuneProcess(void)
{
    struct { ULONG Version, ControlMask, StateMask; } pt = { 1, 0x1 | 0x4, 0 };   /* EXECUTION_SPEED | IGNORE_TIMER_RESOLUTION */
    PFN_SetProcessInformation f = (PFN_SetProcessInformation)GetProcAddress(GetModuleHandleW(L"kernel32.dll"), "SetProcessInformation");
    if (f) f(GetCurrentProcess(), 4, &pt, sizeof(pt));
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_ABOVE_NORMAL);
}

int WINAPI wWinMain(HINSTANCE hi, HINSTANCE hp, LPWSTR cmd, int show)
{
    HANDLE mx;
    MSG msg = { 0 };                                  /* wParam 0 if GetMessage ever fails (-1) */
    int updated = cmd && wcsstr(cmd, L"/updated") != NULL;   /* relaunched by the previous build after an update */
    (void)hp; (void)show;
    g_hInst = hi;
    g_dwPid = GetCurrentProcessId();

    mx = CreateMutexW(NULL, TRUE, L"Global\\4Tab_SingleInstance");
    if (GetLastError() == ERROR_ALREADY_EXISTS) {
        /* a relaunch starts while its parent is still exiting: wait for the mutex instead of giving up */
        DWORD w = updated && mx ? WaitForSingleObject(mx, 5000) : WAIT_TIMEOUT;
        if (w != WAIT_OBJECT_0 && w != WAIT_ABANDONED) { if (mx) CloseHandle(mx); return 0; }
    }

    {
        INITCOMMONCONTROLSEX icc = { sizeof(icc), ICC_WIN95_CLASSES | ICC_STANDARD_CLASSES };
        InitCommonControlsEx(&icc);                   /* tooltips, TaskDialog, combo — before any UI */
    }

    UpdApplyStaged();                                 /* swap a staged update before anything reads it */
    if (UpdSwappedThisStart() && UpdRelaunch(L"/updated")) {
        /* the swap replaced the EXE on disk, but this process still runs the old image: hand over */
        ReleaseMutex(mx); CloseHandle(mx);
        return 0;
    }
    TuneProcess();

    pSwitchToThisWindow = (PFN_SwitchToThisWindow)GetProcAddress(GetModuleHandleW(L"user32.dll"), "SwitchToThisWindow");
    pSetWCA = (PFN_SetWCA)GetProcAddress(GetModuleHandleW(L"user32.dll"), "SetWindowCompositionAttribute");
    pSHGetPropStore = (PFN_SHGetPropStore)GetProcAddress(GetModuleHandleW(L"shell32.dll"), "SHGetPropertyStoreForWindow");
    pIntTitle = (PFN_InternalGetWindowText)GetProcAddress(GetModuleHandleW(L"user32.dll"), "InternalGetWindowText");
    pGetAumidProc = (PFN_GetAppUserModelId)GetProcAddress(GetModuleHandleW(L"kernel32.dll"), "GetApplicationUserModelId");
    {
        g_hShcore = LoadLibraryExW(L"shcore.dll", NULL, 0x800 /* LOAD_LIBRARY_SEARCH_SYSTEM32: never the app folder */);
        pGetDpiMon = g_hShcore ? (PFN_GetDpiForMon)GetProcAddress(g_hShcore, "GetDpiForMonitor") : NULL;   /* NULL before 8.1: MonitorDpi falls back */
    }

    BuildIniPath(); LoadSettings(); LangReload();
    /* reconcile Run + StartupApproved with the INI preference (Task Manager may have disabled us) */
    if (g_cfg.startWithWindows != IsAutostart())
        ApplyAutostart(g_cfg.startWithWindows);
    g_brKey = CreateSolidBrush(KEY_COLOR);
    InitializeCriticalSection(&g_csWin);
    EnsureWinCap(64);                     /* the window cache starts small and grows to the real count */

    {
        static const struct { LPCWSTR name; WNDPROC proc; } cls[] = {
            { APP_CLASS, MsgWndProc }, { APP_OVERLAY, OverlayProc },
            { APP_BACKDROP, BackdropProc }, { APP_FMM, FmmProc } };
        int i;
        for (i = 0; i < (int)(sizeof(cls) / sizeof(cls[0])); i++) {
            WNDCLASSEXW w = { sizeof(w) };
            w.lpfnWndProc = cls[i].proc;
            w.hInstance = hi;
            w.lpszClassName = cls[i].name;
            w.hCursor = LoadCursorW(NULL, IDC_ARROW);
            if (!i) w.hIcon = LoadIconW(hi, MAKEINTRESOURCEW(IDI_4TAB));   /* class icon: only the message window ever shows one */
            RegisterClassExW(&w);
        }
    }

    g_uTaskbarCreated = RegisterWindowMessageW(L"TaskbarCreated");
    /* TOP-LEVEL 1x1 off-screen (not HWND_MESSAGE: must receive TaskbarCreated / WM_SETTINGCHANGE).
       Size must never be 0x0: Windows refuses SetForegroundWindow on a zero-area window, which
       is exactly why tray dialogs and the first FMM session failed until Alt+Tab. */
    g_hMsgWnd = CreateWindowExW(WS_EX_TOOLWINDOW, APP_CLASS, APP_NAME, WS_POPUP,
        -32000, -32000, 1, 1, NULL, NULL, hi, NULL);
    if (!g_hMsgWnd) { DeleteCriticalSection(&g_csWin); if (mx) CloseHandle(mx); return 1; }
    ShowWindow(g_hMsgWnd, SW_SHOWNOACTIVATE);         /* real HWND for FG / timers; stays off-screen */
    WTSRegisterSessionNotification(g_hMsgWnd, NOTIFY_FOR_THIS_SESSION);   /* lock/switch → drop the frame cache */

    TrayAdd(); InstallHook(); StartCollector();
    GamepadRegister();                    /* RawInput sink: A opens the panel, D-pad/stick navigate */
    FmmRawSync();                         /* keyboard sink for Find My Mouse under an elevated foreground */
    ShakeTimerSync();                                /* polls input idleness to arm the shake detector, only when enabled */
    QueryPerformanceFrequency(&g_perfQpf);           /* µs chronometer: one read, no lazy races */
    SetEvent(g_hColWake);                             /* prime the window cache for the first show */
    PostMessageW(g_hMsgWnd, WM_APP_WARM, 0, 0);       /* theme, overlays, fonts, DWM prime — once, while idle */
    UpdSetNotifyWindow(g_hMsgWnd);
    if (updated) {
        WCHAR b[320];                     /* the Tr() template can be long: wsprintfW does not clamp */
        wsprintfW(b, Tr(L"4Tab updated to %s."), APP_VERSION);
        TrayBalloon(b, APP_NAME);
    }
    if (!g_bPackaged && UpdAutoDue()) UpdStart(0);                    /* throttled background check */

    while (GetMessageW(&msg, NULL, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    if (g_brKey) DeleteObject(g_brKey);                /* the window's WM_DESTROY already tore everything else down */
    if (g_hShcore) { FreeLibrary(g_hShcore); g_hShcore = NULL; pGetDpiMon = NULL; }
    if (mx) { ReleaseMutex(mx); CloseHandle(mx); }
    return (int)msg.wParam;
}
