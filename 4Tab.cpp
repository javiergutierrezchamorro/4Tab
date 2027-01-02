/* 4Tab.cpp — Build 4.50
   Build 4.50: a GDI full rescan that finds the applied shape no longer builds an HRGN only to
   delete it. /timing adds "of it, init code" under "settings: create", which separates
   WM_INITDIALOG from the creation of the Settings controls.
   Build 4.49: /timing, which is also the PGO training run, now reaches the collector thread, a
   scrolling list, the keyboard and mouse hook procedures, hover, wheel and the switch to the
   chosen window; it reports three new lines. The earlier measurements run first, as before.
   Build 4.48: the manifest's assemblyIdentity version follows the build again (it had stayed at
   4.0.46.0), and CI now stops a release whose manifest, resource script or APP_VERSION disagree.
   No change in behaviour.
   Build 4.47: ARM64 gets hand-written NEON for the two pixel loops that so far were SSE2 only —
   the GDI window-shape scan (four pixels per pass) and the Find My Mouse feather ramp, no longer
   left to auto-vectorization. The x86/x64 ramp steps its |dx| vector instead of rebuilding it on
   every pass and squares it with one _mm_madd_epi16 instead of two multiplies. Output is bit-identical to 4.46.
   Build 4.46: 4TabZip.h and 4TabSpans.h are folded back into 4TabUpdate.cpp and this file, and the
   core-tests CI job is gone (it ran a tests/ folder that is not in the tree, so it blocked the
   release). No change in behaviour.
   Build 4.45: DLL search limited to System32 (run-time SetDefaultDllDirectories plus
   /DEPENDENTLOADFLAG), so a DLL planted beside a portable 4Tab.exe is never loaded; the
   single-instance mutex is per session (Local\\), so a second user or RDP session gets its own
   switcher; "Animation effects" off skips the Find My Mouse zoom and the scroll glide; the
   spotlight follow is paced by the display's refresh period above ~125 Hz. The idle working-set
   trim is gone (the first Alt+Tab after a pause no longer pages 4Tab back in). The entry zoom
   ticks on a high-resolution waitable timer aligned to the vertical blank (Windows 10 1803+;
   older systems keep the SetTimer path). The GDI window shape scans four pixels per pass on
   x86/x64 and no longer scans twice when a visible panel changes size. RegisterApplicationRestart.
   The updater core moved to 4TabZip.h so tests/ compiles the shipped code. With Virtual Desktops on,
   hidden zero-size windows are rejected before the DWM query. /timing splits Settings and collect. Owned windows that cannot be their group's tile are no longer asked for their cloak state.
   Build 4.44: the unification pass — nine copy-paste families collapsed into named helpers
   so the paired sites can never drift; behaviour is unchanged everywhere (the duplicate
   scanner's clusters went from seven to zero at a six-line window).
   In 4Tab.cpp: WinResourcesFree (the per-window icon/pixel/snapshot/thumbnail teardown was
   spelled out in both FreeWinCache and the collector's drop of dead entries),
   IconPixelsStageReset (the staging DC teardown lived in both StageFree and StageEnsure),
   OverlaysReveal (the visible-state reveal ran in RelayoutAll and the settings apply path),
   RingDraw (the dual pen RoundRect ring in PaintTile and PaintSelRingGdi), GdiCommitRects
   (the sparse-vs-union BitBlt commit in RepaintTiles and RepaintSelRingsGdi — its nSparse
   parameter keeps RepaintTiles' "more rects counted than stored" union-only rule, which the
   duplicate had already lost).
   In 4TabD2D.cpp: BrushesFree (the brush-block teardown in D2dReleaseOverlay and EnsureRt),
   DrawLabel (one label painter for all seven text sites: cached layout at the box origin,
   fresh-layout DrawText fallback — the old DrawCached was its single-character case),
   GpuPaintPrepare (fonts → metrics → brushes with failure staging in both GPU panel paths),
   D2dDeviceFromD3d (the QI DXGI → QI Factory1 → CreateDevice sequence in GpuPanelDeviceEnsure
   and FmmD2dWarm; the panel's separate D2D_GPU_FAIL_DXGI_DEVICE stage folds into
   D2D_GPU_FAIL_D2D_DEVICE — the IDXGIDevice QI cannot fail on a live D3D11 device, and the
   stage name stays in the enum for old logs).
   Build 4.43: the line-by-line pass the 4.42 sweep deferred — all 1910 lines of 4TabD2D.cpp
   (with 4TabD2D.h) and the whole audio module (AudioTick's session enumeration included).
   Two findings, both the same class: the slot-miss clocks g_titleLayoutClock and fsClock
   were signed ints feeding `% N` slot selection, so at 2^31 misses the index could wrap
   negative and write behind the cache arrays. Both counters are unsigned now (the icon and
   snapshot clocks already were). Verified clean everywhere else: the device/swapchain chains
   release partials and tear down half-built state; EndDraw/BeginDraw pair on every path; the
   upload caches release their victim; the audio session loop releases ctl/c2/meter/sv and se
   on every path, rebinds a dead session manager, and the queued mute toggle is TTL-consumed
   with bounded buffers and wrap-safe tick arithmetic.
   Build 4.42: the publish-readiness sweep — two resource corners fixed (DeleteTheme's brushes
   now die under per-object guards; the excluded-tile 1x1 wash DC moved to file scope and
   GdiSharedShutdown frees it), everything else verified clean across errors, dead code,
   leaks, memory and performance.
   Build 4.41: the perceived-speed audit — the settings dialog's "Last check:" label reads an
   in-memory mirror of the update stamp instead of opening 4Tab.ini on every open (UpdAutoDue
   shares the mirror; the INI stays authoritative across restarts), and the audit confirmed
   UpdStart already async, the search keystroke path already skipping the DWM round-trip and
   the whole relayout when nothing changed, FetchOne's timeouts collector-thread only, and
   RaiseDialog's TOPMOST flash staying (removing it risks a behind-everything dialog).
   Build 4.40: a Settings Apply that changed nothing owed nothing — PrefsApply snapshots the
   committed config at entry and returns whether it moved (the second Apply after a change is a
   true no-op instead of re-committing the whole settings epoch, and a tray-toggled filter
   compares against its real current state; the dialog-open snapshot stays untouched for
   Cancel), Apply and OK call SaveSettings only on a real change (no INI open-read-flush for
   zero keys), and the dialog's control tooltips install on a 250 ms one-shot timer instead of
   the next pump tick. The /timing collect (one DWMWA_CLOAKED RPC per candidate) was confirmed
   uncacheable without risking a stale list across virtual-desktop switches.
   Build 4.39: the confirmation raise queued instead of waiting on the target's thread —
   SwitchToWindow's two fallback raises and ForceForeground use RaiseTopAsync
   (SetWindowPos HWND_TOP + SWP_ASYNCWINDOWPOS) so a hung chosen window can no longer park the
   hook thread with the panel still on screen, while SetForegroundWindow + the bounded WaitFront
   tolerate the late arrival (pattern proven in rustyfiles 1.3.5-beta.2); the 4.38 /timing
   re-run was audited — move selection, type-and-erase, chrome paint, shape, thumbnails, collect
   and the GPU dirty passes are all at their floors, the remaining GDI↔D2D gap being the reason
   the GPU panel exists.
   Build 4.38: the Settings dialog stopped paying for work an unchanged Apply does not owe —
   SaveSettings reads the [Settings] section once and writes only keys whose stored text differs
   (18 open-write-flush cycles became 0-18), a no-op Apply skips the whole settings epoch so the
   next Alt+Tab stays warm, the ~3 ms re-enumeration runs only when a filter setting changed,
   WM_INITDIALOG reads IsAutostart once and installs its control tooltips one pump tick after the
   dialog is visible (WM_APP_PREFSTIPS), RenderFull skips the pre-tile search band when a
   scrolled layout repaints it over the tiles, and the GDI/D2D paint/thumbnail/shape audit found
   only floors (the pixel scan is load-bearing: the search label's glyphs are part of the
   click-through region).
   Build 4.37: three copies of the same paint decisions became one function each (PanelEmptyMsg,
   D2dScenePrep, D2dDirtyPrep); the CI now trains PGO for ARM64 on GitHub's GA windows-11-arm
   runner with one build step for the three platforms; the GPU/VRAM audit confirmed the panel
   swapchains, upload rings and idle aging leave no safe cost to remove.
   Build 4.36: the Alt-down's collection answers the show (a snapshot younger than
   COLLECT_FRESH_MS skips the second full walk), tiles leaving the list keep their DWM
   registration parked (the three park copies are one ThumbPark), WM_APP_SHOWEXCL without a set
   change repaints nothing and every relayout follows the selection with the viewport; the Shift
   state reads the hook event instead of the lagging async table, GDI move-selection touches only
   the ring band, /timing reproduces the real Alt-down prepaint; the resource audit found zero
   leaks, the release checks now really parse the UTF-16 catalogues (five normalized to LF), and
   APP_VERSION/VERSIONINFO/manifest/README moved together to 4.36 (the manifest had drifted to
   4.0.34.0).
   Build 4.35: Exclude / Remove-from-Exclusion (F10 + context menu); Shift lists excluded tiles
   in gray; new preference "Use Windows Alt-Tab in full screen games" (off by default); session-
   only exclusion flag on WinInfo. Hot-path: folded MatchSearch (no StrStrIW), skip GdiFlush on
   partial region updates, cached search-band label, D2D dirty paints skip search-strip clip and
   label when the dirty rects do not touch the strip. GDI keyboard selection: ring-only erase/
   draw (RepaintSelRingsGdi) without full tile icon/title redraw.
   Build 4.34: the GDI window shape is rescanned only where repainted; hidden and tool windows
   are rejected before asking DWM; the D2D pre-paint texture is gone (no measured gain);
   "/timing" breaks the cost down.
   Build 4.33: the GPU panel is pre-painted off screen on Alt-down and copied at show; "/timing"
   also covers that, Find My Mouse and the dialogs; updates come from the CI release again.
   Build 4.32: GDI always uses the plain shaped window (identical rows are compared, not
   rescanned); "/timing" benchmarks the real paths and trains PGO.
   Build 4.31: the plain GDI front window is now the default: its region is built from the
   painted pixels, so it looks and clicks like the colour key with every background.
   Build 4.30: opaque, region-shaped GDI front window (INI GdiOpaque) against black previews;
   Polish, Ukrainian, Traditional Chinese and Brazilian Portuguese; sorted translation table
   pointing into the loaded section.
   Build 4.29: the commit switches before releasing captured frames; tooltips stop at the
   search strip.
   Build 4.28: shifts for power-of-two arithmetic; the audio device list is read once a second
   instead of every tick; Release builds drop unused C++ exception support.
   Build 4.27: updates come from the 4Tab.zip at the repository root; scrolled tiles no longer
   cover the search strip; a failed INI save is reported; one D3D11 device factory and one
   Apply/Cancel commit; audio badges watch every active output device.
   Build 4.26: with several panels all scroll to the selection and arrows follow the active one;
   captures flush GDI before reading pixels; a stale staged update can no longer downgrade.
   Build 4.25: audio badges are no longer lent to the parent of an app that has its own window (or
   to Explorer); they clear without an output device and recover after an audio service restart.
   Build 4.24: gamepad right (D-pad and stick) works again; GDI and D2D share metrics, tile
   rectangles and glyphs (4TabD2D.h); the 64 px icon is made only for tiles without a thumbnail.
   Build 4.23: a Direct2D/GPU fallback is no longer permanent: display change, resume, unlock or
   reconnect, and then the idle trim (3 tries), rebuild the accelerated path. Small cleanups.
   Build 4.22: the About box drops the dead "timing statistics" double-click hint; the D2D text
   layout cache holds 256 entries, so large sessions stop rebuilding layouts on every full paint.
   Build 4.21: speed and memory. The quick tap switches before the fullscreen classification;
   the working-set trim waits 60 s; d2d1, dwrite, hid and winmm are delay-loaded; the process
   asks for the segment heap; Debug links delayimp.lib. Settings, About and the info dialog now
   appear in the switcher.
   Build 4.20: hot-path tuning. Mouse tile hit-testing derives grid row/column in O(1), including
   scroll and the centred last row; GDI tile clipping avoids zero-distance region moves and the
   scrollbar reuses rounded HRGNs across animation frames; pressed-tile lookup takes an
   identity-verified O(1) fast path; Direct2D icon and snapshot uploads use a last-hit cache
   before the bounded fallback scan. Rendering, input and collector invariants
   are unchanged. Release preserves the original /GS- and /guard:cf- codegen policy.
   Build 4.19: security and lifecycle maintenance. The updater validates ZIP directory bounds,
   member names, duplicates, expanded-size limits and CRC before publishing files; language IDs
   and translated format markers are checked; icon conversion uses an owned HICON copy and
   revalidates HWND/PID/handle identity; shared D3D/DComp module references and failed-startup
   cleanup are balanced. Release preserves the original /GS- and /guard:cf- codegen policy.
   Build 4.18: VirtualDesktops=1 after a desktop switch (tentative OTHER). Gamepad Menu/Start
   (HID usage 8) cancels/opens. Paint path: one TilePressedIndex per pass; shared Desktop-N
   label cache (GDI+D2D); D2dTileDesc borrows pointers instead of WCHAR[48]×2; glyph font
   selected once for audio+close; D2D title-layout MRU slot.
   Build 4.17: hot paths. Direct2D caches digit and glyph layouts; tiles scrolled out of the
   panel are not painted; no tooltip or region work between scroll steps; the GDI spotlight
   writes each pixel of a move once; ordinal string compares; hover survives the live poll.
   Build 4.16: hot paths. The audio tick reuses the process tree; Direct2D keeps the text
   formats of two DPIs and 128 text layouts; SnapDraw looks its window up without a map.
   Build 4.15: more Direct2D memory. Snapshots are uploaded at tile size; Find My Mouse builds
   its sprite only on touched monitors and sizes it to the resting radius; D3D devices are
   created without the driver's internal worker threads.
   Build 4.14: Direct2D VRAM/GPU. Find My Mouse composes a small sprite plus scaled dim tiles
   instead of one monitor-sized surface per monitor; GPU copies of snapshots die with the
   session; 32 snapshot upload slots; D2D/DXGI caches trimmed once the panel goes idle.
   Build 4.13: black tiles and blank splash tiles. Ghost windows that Windows' own Alt-Tab
   never lists were eligible through the "pure app cloak is always fine" rule (untitled
   explorer.exe, prelaunched Settings frames, Input Experience). CanBeTile and FilterList now
   reject them; a UWP splash snapshot is replaced by the centred app icon.
   Build 4.12: real previews for foreign-desktop tiles (VirtualDesktops=1).
   - With "list every desktop" on, tiles for windows on OTHER virtual desktops showed a black
     rectangle or a frozen splash frame: a shell-cloaked window is not composed on the current
     desktop, so its live DWM thumbnail paints nothing new — the black explorer tile, the flat
     blue Settings tiles. Like the exclusive-fullscreen case (fsClass 2), the live thumbnail is
     now PARKED for foreign tiles (UpdateThumbs/WarmThumbs) and the painters draw a snapshot
     instead: the collector captures ONE small PrintWindow (PW_RENDERFULLCONTENT) frame per
     foreign window per session, rejects all-black results, skips minimized/hung windows and
     caps its tries. No snapshot yet (or a source that cannot be printed) keeps Windows 11's
     own fallback: the centred app icon on the tile. The drag ghost refuses a foreign source
     for the same reason. Snapshot DIBs are memory-only and die with the session — hide, lock/
     disconnect, suspend, display change, TM_DISPDEB rebuild, F5 and shutdown free them, the
     same discipline as the fullscreen frame cache.
   - Field fixes after real-use screenshots: (1) APP-cloaked windows (screenshot protection,
     RDP sessions, shell chrome) kept a LIVE thumbnail — the desktop API reports them as
     "on the current desktop", but DWM does not compose them, so the tile stayed black. The
     cloak class is now fetched per window and parks those tiles exactly like foreign
     desktops (cloakCls in WinInfo; parked, snapshot, icon fallback — same three-way ladder).
     (2) A splash frame caught by the one-shot capture froze forever (Settings' blue tile
     with the gear). Commits are now uniformity-scored on the same 64 spread samples: a
     near-flat commit is flagged and refreshed (budgeted, paced 1.5 s, capped at 6 tries)
     until real content arrives; the black test also demands a sampled-sum floor so a
     handful of stray bright pixels on garbage no longer passes as content.
     (3) The collector used to sleep INFINITE while the panel was hidden, so captures and
     splash refreshes only advanced during the seconds Alt was held — a splash never resolved
     and foreign previews stayed cold until the first press. While capturable snapshot work
     remains (fresh sources, splash refreshes), the hidden collector now polls every 2 s and
     drains back to the old sleep when done; and minimized windows are captured at their
     RESTORE size instead of being skipped forever (a source that still prints black caps out
     at 3 tries and keeps the icon fallback, as before).
   - Paint/D2D/FMM hand-review: in-cap windows capture straight into the final snapshot DIB
     (no full-size temp, no 1:1 StretchBlt), and the DirectWrite layout cache (24 → 48 slots,
     alignment in the key) now also carries the search band, empty state, "Desktop N" strips
     and the fullscreen label — every DrawText used to pay a layout analysis per full paint,
     and a scroll glide runs a full paint per 16 ms step.
   - VRAM: the fullscreen frame's D2D upload is scaled to the tile's draw size through a
     compatible render target and cached per (frame generation, draw size) in a 3-slot ring —
     the resident bitmap is a fraction of the panel instead of the whole monitor (33 MB →
     ~3 MB at 2160p), and every tile draw is 1:1. The full-res source lives only inside the
     rebuild; the visual is the same one-step bilinear downscale the per-paint draw used.
   - Build fix: the snapshot capture's local DIB was named `small` — a Windows rpcndr.h
     macro (small = char) that turned it into `char` at compile time. Renamed snapDib; the
     repo's own rule ("Names avoid Windows rpcndr.h macros") now has a third enforcer. A
     second compile fix: FsBitmapFor read pf.pixelFormat off a D2D1_PIXEL_FORMAT — its fields
     are format/alphaMode — corrected to pf.format.
   Build 4.11:
   - "First Alt+Tab after Preferences lists every monitor": it was the Windows switcher, not
     our filter. Windows skips a process's own WH_KEYBOARD_LL hook while that process is
     registered for raw keyboard input and owns the foreground (Find My Mouse enabled). The
     sink is now dropped whenever the foreground is ours (FmmRawSync).
   - Find My Mouse also answers to a double right Ctrl (both taps on the same key).
   - The hidden About double-click timing report and its instrumentation are gone.
   Build 4.10: the GDI cross-monitor drop works in every window model, the D2D scroll no
   longer flickers, and the drag/scroll state machines lost their duplicated paths.
   - Drag-to-monitor: the drop now also runs from the LL mouse hook (WM_APP_DRAGUP) — the
     hook sees the physical release on any monitor even when a layered (GDI/D2D-DC) host
     never delivers the captured mouse across monitors. One DragDropFinish, deduped.
   - Scroll glide: ONE wide input region covers the whole glide (PanelGpuWideRegion); the
     per-tile SetWindowRgn churn per 16 ms step — the D2D flicker — is gone, and the
     per-tile click-through gaps return at the land. Rapid rolling extends the target and
     keeps the ease phase instead of restarting it.
   - Sweep: ScrollbarBand unifies the strip band (paint, repaint, hit tolerance); the drop
     state machine is one function; ForceRefresh uses GpuStampInvalidateAll.
   - The press-shrink is the native amount: scale 0.954 (measured on a Windows 11 capture:
     pressed card 354 px vs 371 px neighbours), not 4.08's 20 %.
   - The UseScrollbar thumb is a 3 dp capsule right-aligned 2 dp off the panel edge, and
     the wheel GLIDES to its target with an ease-out cubic (~160 ms); rapid rolling
     re-targets from the current offset as one continuous motion; keyboard walks, thumb
     drags and hides land instantly (they cancel the glide).
   - MonitorFromForeground never answers with one of 4Tab's own windows: right after
     Preferences closes the foreground can still be our dialog or the message window at
     (-32000,-32000), and the old resolution then filtered the first show for the monitor
     nearest that point. Own-process foregrounds fall back to the cursor, which is where
     the user is. An Apply is also a settings epoch: pre-painted frames, per-slot GPU
     stamps and per-overlay layouts die at Apply, so the first show derives cold.
   - Idle warm swapchains stay on the GPU a full minute (was 15 s): more VRAM residency,
     re-shows within the minute skip swapchain re-creation. RAM untouched.
   Build 4.08: the press is a button, the scrollbar is Windows 11's, drags show a preview.
   - The click-press shrinks the whole card ~20% (thumbnail, frame, header and name), like a
     button being pushed; the selection ring and hit-testing stay put.
   - The UseScrollbar strip is Windows 11's overlay scrollbar: a thin capsule at rest, track
     + full width only while the pointer is on it or a drag is in flight; no arrows, no bar.
   - With the scrollbar the mouse wheel scrolls the list one row per notch (Windows 11), it
     never walks the selection.
   - Drag-to-monitor shows a topmost live DWM-thumbnail preview following the pointer; the
     cursor says drop/no-drop as before.
   - Paused 4Tab keeps the Alt ledger truthful and a resumed session clears the old
     "Keyboard input missed" tray fault by itself.
   - SelectOnHover now defaults OFF (Windows 11 never selects on hover).
   - GPU panel budget 64 → 256 MiB: two 4K monitors no longer trip the old cap into the
     CPU-renderer fallback.
   Build 4.07: the sound badge hears every process, and the defaults mimic Windows 11.
   - Audio attribution: a WASAPI session answers with the pid that opened the stream, and
     that pid often owns no window. Chromium (Chrome, Opera, Edge) renders through a child
     "Audio Service" process, and packaged apps (Windows 11's own Media Player among them)
     own no top-level window at all — ApplicationFrameHost.exe does. The old direct pid match
     therefore lit foobar2000 but never Chrome/Opera/Media Player. AudioTick now credits a
     session to a window three ways: the window's own pid, the nearest ancestor in the
     process tree that owns a window (one Toolhelp snapshot per tick, 8 generations deep),
     or an equal AppUserModelID for packaged windows (the window's AUMID comes from its
     property store via the existing GetWindowAumid, the session pid's from
     GetApplicationUserModelId, both cached). The Mute toggle sends exactly the sessions the
     clicked window attributes — two packaged apps hosted by one ApplicationFrameHost pid no
     longer mute each other.
   - Preference defaults now reproduce the native Windows 11 switcher out of the box: the
     panel follows the foreground window's monitor (ActiveIsCursor=0), the single panel lists
     every window (OnlyOnThisMonitor=0), tiles keep the Windows 11 size with the vertical
     scrollbar (UseScrollbar=1), the backdrop is the acrylic blur (Background=1) and Win+Tab
     keeps Task View (ReplaceWinTab=0). Users upgrading keep their INI; only a missing key
     falls back to the new default. The shipped 4Tab.ini carries the same values.
   - The per-monitor filter honours OnlyOnThisMonitor in the single-panel mode too. The old
     FilterList restricted the tile list to the active monitor whenever the panel showed on
     one monitor only, so the "Each monitor shows only its own windows" checkbox did nothing
     in that mode — the panel always listed the active monitor's windows "regardless of the
     setting". The checkbox now governs: checked keeps the per-monitor restriction, unchecked
     lists every window on the one panel (exactly what Windows 11's own switcher shows).
     And right after Apply/Save a stale empty monitor table let the same filter drop out
     entirely (every monitor's windows at once): PrefsApplyLive now re-enumerates the
     topology before rebuilding the hidden panel's tiles.
   - Ghost panels fixed: when the overlay set shrank (Apply switching from "every monitor"
     to "active monitor", or a monitor disappearing), BuildOverlaySlots never hid the slots
     beyond the new count — the retired panels stayed on screen showing their last window
     set, so "all monitors' windows" seemed stuck until a renderer reset destroyed them.
     BuildOverlaySlots now hides and cloaks every slot it did not build.
   - Both monitor settings and UseScrollbar fold into the paint fingerprints (PaintHash) and
     the layout hash (LayoutInputHash), so a Preferences change can never reuse a frame or a
     geometry computed under the previous values (the same class of stale-frame bug 3.08
     fixed for g_iActiveMon).
   - UseScrollbar (new Preferences checkbox, INI UseScrollbar, default off = classic 4Tab):
     when checked, tiles NEVER shrink — every tile stays at the full Windows 11 size, the
     grid caps at four columns like Windows, and a taller list scrolls vertically with a
     real scrollbar (track + pill thumb, wheel-follow, drag the thumb, click jumps it).
     The panel is the size of the visible viewport exactly like Windows' own switcher, and
     the thumbnails keep the size the user liked while 4Tab otherwise shrinks them.
     Implemented across BOTH renderers: the layout (ComputeLayout viewport + scrollMax,
     LayoutCompute applies the offset to every tile rect), the GDI paint (RenderFull draws
     the strip), the Direct2D paints (the D2dTheme carries the track/thumb rects, PaintScene
     draws them; dirty passes never cross the strip), the GPU input region (the track joins
     the click region, the scroll offset keys it), DWM thumbnail destinations (UpdateThumbs),
     hit-testing and dragging (ScrollbarRects/ScrollbarHit/PanelScrollTo), keyboard
     navigation (PanelEnsureVisible follows the selection) and tooltips.
   - Keyboard: PgUp / PgDn / Home / End navigate the selection exactly like Windows' Alt+Tab
     (page = the visible rows of the panel that draws the selection; Home/End jump to the
     first/last tile). The hook maps them to the new directions 4-7 and MoveSelection walks
     them; every selection change keeps the selection visible (PanelEnsureVisible scrolls).
   Build 4.05: the 4.04 review pass — one new interaction, two defect fixes, one latency fix.
   - Click-to-mute: the speaker badge is a button. A press+release inside the badge rect
     toggles every audio session of the tile's process (ISimpleAudioVolume — answered by the
     same session object the meter came from). The toggle runs on the collector, which owns
     the audio COM objects; the UI thread queues the request and wakes it with the shared
     event, and a 1 s TTL keeps a stale request from firing a surprise mute on some later
     show. Muted tiles draw the MDL2 mute glyph (U+E74F) or a struck-through note, and a
     muted window keeps its badge lit so the unmute click stays put. The fold now tracks
     every session PID (not only the loud ones) and flips the glyph only when ALL of a
     process's sessions are muted; un-muting mutes nothing but that process.
   - D2D icon uploads: fixed two 4.04 defects. The upload used the DRAW size as the bitmap
     size, so icons were cropped to their top-left corner instead of scaled, and at high dpi
     (draw size > source size) CreateBitmap read past the end of the pixel block. Uploads
     now happen at the native block size (32/64 px) and cache per render target keyed by
     (block pointer, commit serial): hover, selection and audio repaints reuse the bitmaps
     instead of re-uploading every visible icon on every repaint, and a heap-recycled block
     address can never serve a stale bitmap (the serial changes on every conversion).
   - The working-set trim left the hide path: the watchdog fires it three seconds after the
     LAST hide, so repeat Alt+Tab bursts — which re-show within a second — never pay the
     page-in tax. Idle 4Tab still trims; the next show re-arms it.
   - The badge rect is one shared helper in 4TabD2D.h (AudioBadgeRect) used by the GDI
     paint, the D2D paint and the click hit-test, so the three can never drift.
   - F8 / context menu: Mute/Unmute joins the tile menu with the F8 shortcut and is GRAYED
     while the badge is dark — a window that is not emitting sound and holds no muted
     session offers nothing to toggle (enabled == badge lit, exactly like the click).
   - F5 (unpublished, deliberately in no menu): force-refresh — every paint stamp (GDI/
     D2D-DC and per-monitor GPU), the fullscreen frame cache and every tile's collector
     fields are dropped, and all panels repaint from scratch. It replaces F5 = Minimize
     (Minimize stays in the context menu); DoWindowAction skips the close-poll for mute.
   - Build fixes so 4.05 actually compiles: IAudioMeterInformation moved to endpointvolume.h
     in the Windows 10+ SDK (mmdeviceapi.h no longer declares it — 4.04 shipped C2065s);
     the icon-pixel statics and the drag statics were declared after their first uses in
     FreeWinCache/HideSwitcher; a SelectObject return needed the HBITMAP cast in C++; and
     WarmThumbs referenced its neighbour's local rect pointer (thrc).
   Build 4.04: the 4.03-stable closure's follow-up — latency, memory and two features.
   - GPU paint stamp (the fingerprint PaintHash/PaintStamp already guards the GDI/D2D-DC
     backbuffers with): the per-monitor DComp swapchains now stay warm across a hide (aged
     out by the watchdog after 15 idle seconds instead of being freed at hide), and every
     fully synced surface is stamped with PaintHash under g_csWin. A show whose fingerprint
     still matches — and whose tiles carry no dirty flags, theme is clean, and the surfaces
     are alive — skips the render AND the post-reveal re-present entirely: the committed
     visual already holds exactly that frame. Repeat Alt+Tab bursts (the common case) now
     pay zero chrome CPU on the default renderer; a changed set re-renders into the warm
     surface without recreating it. The stamp folds the same complete input set PaintHash
     always folded (geometry, dpi, theme epoch, tile set, titles via dirty, icons via dirty,
     search, fullscreen-frame identity, audio badge) — anything else would be a stale frame.
   - Icons as collector pixels: the collector converts every tile icon ONCE into a
     premultiplied BGRA block ([32 px header][64 px fallback], one heap allocation per
     window, GDI DrawIconEx + alpha-mask rebuild exactly like the old staging path) and the
     D2D painters upload from those pixels — the conversion LRU, its hash map, the LRU
     invalidation queue, the RT-bound eviction and the 4.03 icon prefetch are all gone
     (~310 lines of machinery removed). HICON-handle-reuse hazards die with the cache; the
     GDI painter keeps DrawIconEx on the HICON and is untouched. Quality note: DrawIconEx
     at 32/64 px picks the best source frame at conversion time, so the header icon at any
     dpi matches what DrawIconEx-at-size produced, and the no-thumbnail fallback icon is
     identical up to 133 % and mildly softer above (rare: exclusive-fullscreen fallback at
     high dpi only).
   - Audio badge: the collector owns a small WASAPI meter (runtime-bound COM only — no new
     load-time import): default render endpoint, its session enumerator, IAudioMeterInformation
     per session, peaks folded per PID with a 750 ms silence hold. While the panel is visible
     it polls every 250 ms on the collector's wait timeout; a flip sets the window dirty and
     rides the existing WM_APP_ASYNC burst. Tiles draw a small speaker glyph left of the
     close box (MDL2 U+E768, U+266A fallback on pre-MDL2 Windows) in both painters; the
     number/title shift left to make room. No translatable string is added.
   - Thumbnail pool: the DWM thumbnail handles and their parked destination rects left
     WinInfo (sixteen pairs per window, almost all unused) for a shared pool sized by the
     REAL overlay count, grown with the cache and with topology changes; registrations are
     released before any pool resize.
   - Working-set trim: SetProcessWorkingSetSize(-1,-1) once, sixty idle seconds after the
     last hide (Build 4.05).
   - Drag a tile out of the panel onto another monitor to move that window there (reuses
     MoveWindowToMonitor, the ACT_MOVE_MON engine: restore if zoomed/iconic, preserve
     relative placement, re-maximize). No panel is needed on the destination.
     Gestures still bind to the identity captured at press.
   - The thumbnail warm-up (WarmThumbs) was verified to already register off the show path;
     no change was needed there.
   Build 4.03: perceived-latency pass on the default (GPU) renderer.
   - The GPU panel converted every tile's icons (DrawIconEx + staging DIB + alpha scan +
     CreateBitmap) inside the show's first PaintPanelGpu: the ALT-down prepaint cannot paint
     a hidden DComp swapchain, so — unlike the GDI/D2D-DC sessions, whose prepaint absorbed
     these conversions off-screen — the first Alt+Tab after launch paid them on the
     latency-critical path. PrePaintIdle now prefetches the shared icon LRU off the show
     path (D2dGpuPanelPrefetchIcons: device chain + shared context, both panel sizes, no
     render target, no present, message-free). Misses land while Alt travels; the show's
     PaintTile lookups hit. The conversions run under g_csWin, exactly like the paint they
     stand in for.
   - Typing in the search box on the GPU renderer repainted the WHOLE panel per keystroke:
     PaintBandD2D fell back to PaintChromeFull on that path. Its band is now a one-rect
     D2dGpuPanelRenderDirty pass (clear to transparent + search label + dirty Present1),
     parity with the D2D-DC band the fast path already used; BltOverlay stays a no-op on
     the ready DComp visual and a failed band pass still falls back to the full paint.
   - Manifest: the assembly identity rides the build again (4.0.3.0 — it had drifted back
     to 4.0.0.0) and longPathAware is declared; PerMonitorV2 and the Win10/11 supportedOS
     GUIDs were verified correct and stay untouched.
   - 4TabUpdate.cpp and the Find My Mouse paths re-walked handle by handle: no new findings.
   Build 4.02: interaction pass — the mouse wheel anchored the selection at the hovered tile
   on EVERY wheel message, so with the pointer resting on a tile the ring oscillated between
   that tile and its neighbour instead of walking the row; the hovered tile now anchors the
   walk once (s_wheelPin) and select-on-hover stays out of the way until the pointer moves.
   Up/Down followed the logical grid column, but a partial last row is drawn centred — its
   visual column is offset, so the ring skipped tiles not drawn directly above/below; the
   step now picks the drawn tile of the target row whose centre x is nearest. Next/Prev walk
   the panel that draws the selection instead of the global tile order (OnlyThisMonitor=1
   could otherwise park the ring on a window no visible panel shows). The tray tooltip carries
   only "4Tab <version> (GDI|Direct2D)" plus "(Paused)"/"(Error <fault>)" when the icon is gray;
   the Panel/FMM internals moved to the About dialog long ago. GDI/D2D resource audit: GPU
   mode allocates no DIB, no GDI fonts/pens and no key brush per session (theme brushes are
   shared with the backdrop window in every mode; g_brKey stays resident as the instant
   fallback); GDI mode never loads d2d1.dll/dwrite.dll and never creates a D2D object.
   Build 4.01: maintenance pass — the GPU panel no longer unloads d3d11.dll/dcomp.dll while
   Find My Mouse still borrows the panel's device stack (a device-loss recovery with the
   spotlight on screen could fault the next COM call); FmmD2dShutdown unloads them when it is
   the last user. Dead code removed (unused CACHEALIGN macro, redundant SnapshotIcon wrapper,
   unreachable third cloak check in CanBeTile, stale comment); FreePaintFonts/FreePaintPens
   merged into FreeFontsPens; TM_DISPDEB reuses EnsureMonitorTopology; WarmUp zero-inits the
   D2D tile descriptor it hands the renderer.
   Build 4.00: unified PanelRebuildLayout, shorter FilterList lock, search cache,
   GPU Present dirty rects, no GDI on GPU path, stable monitor topology, D2D title
   layout cache, skip redundant cloak/SetWindowPos.
   Build 3.52: stability pass — EqualRect fix, GDI font slot names (rpcndr), memory trims,
   selection-only reconcile without RelayoutAll, WarmThumbs, shared GPU/FMM device.
   Build 3.51: DirectComposition GPU panel is the default whenever UseDirect2D is on
   (DirectCompositionPanel INI key removed). Shared ID2D1DeviceContext across monitors
   (fonts, brushes, icon cache). Idle warm only brings up the device chain; per-monitor
   swapchains are created at real size on first paint. D2D-DC remains the automatic
   fallback, then GDI.
   Build 3.50: GPU panel fixed (E_INVALIDARG on the second swapchain buffer) and every
   NOREDIRECTIONBITMAP host is now recreated on fallback: a warm-up failure left them in
   place, so the D2D-DC/GDI chrome (title, number, close cross, ring) was invisible.
   Build 3.49: release identity and GPU-panel correctness/performance hardening.
   - Bumped APP_VERSION, VERSIONINFO and the Win32 assembly manifest together to 3.49.
   - GPU panel partial rendering now treats a new/resized surface as a full frame and records
     full-buffer history; a first partial request can no longer poison the next flip-buffer sync.
   - Empty/out-of-bounds GPU dirty updates exit before device, bitmap, font, brush or Present1 work.
   - The GPU renderer reuses the already canonical dirty-pass plan for drawing, damage copies and
     Present1 instead of clipping/merging the same rectangles twice.
   - About renderer labels describe backend types rather than presenting implementation milestones
     3.47/3.48 as if they were product versions.
   - DComp failure now destroys/recreates NOREDIRECTIONBITMAP host HWNDs as layered fallback
     windows; it also rebuilds tooltip owners and DWM thumbnail destinations instead of toggling
     WS_EX_LAYERED on an HWND whose redirection surface was created under a different style.
   - A partial fallback-host recreation failure closes the visible switcher rather than painting
     through a missing HWND; the next open retries the missing slot before reusing any host.
   - Tray/About diagnostics retain the exact DComp failure stage and HRESULT, including GPU budget
     exhaustion, and still report it if the final fallback is GDI.
   - DXGI swapchain buffers now use the documented D2D bitmap flags TARGET | CANNOT_DRAW;
     the previous packaged build omitted CANNOT_DRAW and failed CreateBitmapFromDxgiSurface
     with E_INVALIDARG (0x80070057) before the shared chrome painter could run.
   - On the first GPU reveal, the cloaked overlay pair is positioned/sized TOPMOST with
     SWP_NOACTIVATE before creating/binding the composition swapchain and painting; GDI/DC-D2D
     retain their original ordering and target application activation is unchanged.
   Post-3.46 follow-up:
   - FastCollect builds its PID→entry map after the new HWND+PID snapshot exists; the map's
     storage and hash helper live through enrichment, so the first show can reuse cached
     executable names across same-process windows without an out-of-scope access.
   - FastCollect swaps its two aligned cache buffers at commit instead of copying every WinInfo
     record on each snapshot; both buffers retain their capacity and all ownership stays singular.
   - PaintTile keeps dense GDI tiles clipped even if the cached rounded HRGN cannot be created,
     offset or selected: a rectangular fallback prevents neighbouring tiles from being overwritten;
     if even that clip fails, the tile content is skipped rather than drawn outside its bounds.
   - RawInputDispatch validates and consumes each bounded HID report in a packet (up to 128 per
     UI dispatch); HidP_* receives that report's own pointer/length instead of parsing only report 0.
   - ApplyAutostart rejects truncated module paths and persists the setting only after the Run-key
     operation succeeds; 4Tab.ini is shipped with LoadSettings' actual defaults, not user state.
   Post-3.46 performance / memory review:
   - GDI tiles use FillRgn directly on the normal layout and enable a region clip only when
     a dense tile can overflow; aggregate warm panel DIBs are capped across every monitor slot.
   - Direct2D partial binds retain the backing-DC association, avoiding a redundant full BindDC
     before the next dirty pass; D2D dirty tile filtering uses the matching DPI-scaled ring pad.
   - FastCollect reuses one executable-name query per PID and carries EnumWindows' class snapshot
     into the collector. CollectStep no longer repeats GetClassName/GetClassLongPtr lookups for
     every deferred icon fetch; GDI resolves each tile's icon once per paint.
   Post-3.46 GDI freeze / D2D evolution review:
   - FmmCarve validates dimensions/radius and skips monitors whose texture cannot intersect the
     spotlight; FmmBox uses 64-bit bounds and returns an explicit empty rect off-surface.
   - PaintTile keeps a hard clip on all fallback paths; if GDI cannot install one, it skips the
     tile content rather than allowing drawing into a neighbour.
   - Panel GDI/D2D and Find My Mouse follow timings are exposed in About for same-machine
     renderer comparisons; timings exclude final DWM presentation and are not benchmarks by
     themselves.
   Post-3.46 lifecycle / responsiveness review:
   - Raw Input keeps its aligned 512-byte stack fast path; larger HID reports use one bounded,
     reusable buffer and are size-checked before HidP_* sees them. Device-removal notifications
     release preparsed data immediately, so reconnect cycles cannot exhaust the cache.
   - Session notification registration is paired with teardown; a failed collector-thread start
     closes its now-useless wake event immediately.
   Build 3.46 (stable): FmmRuntimeReset on free/hide (timer + timeBeginPeriod + anim); SessionEnd
   clears the language-hotkey mask; FMM recovery no longer leaves hi-res timers armed.
   Build 3.45: FMM zoom uses QPC (smoother on ARM64); move posts skipped during zoom (timer
   samples); Alt-Tab wakes the collector before tooltips so icons arrive on the first frames.
   Build 3.44: PanelD2dUnbind on size change and hide; pens/fonts only lock epoch when complete;
   FMM show clears stale move queue; hook skips UIPI ring for non-Ctrl while spotlight is off.
   Build 3.43: unify D2D panel fallback; reuse overlay ring metrics; tighter FreeBackbuffer /
   BltOverlay / FMM warm path; empty-rect early outs shared with FmmD2dRender.
   Build 3.42: Direct2D partial updates draw the search band in panel space under the BindDC
   transform (was shifted / clipped); one EndDraw per pass, no intermediate search redraws.
   Build 3.41: spotlight follow throttled with QPC and a 16 ms trailing tick; Direct2D partial
   updates bind only the changed rectangles.
   Build 3.40: a renderer change keeps the overlay windows; Find My Mouse is built on the first
   clean Ctrl tap; warm-up prepares the active monitor.
   Build 3.39: GDI and Direct2D memory/CPU pass: shared panel target, one clip region per panel,
   tiny warm-up DIB, borrowed titles, band-only typing repaint, no redundant pre-paint.
   Build 3.38: the Direct2D option covers the Alt-Tab panel again (3.22 renderer, ported);
   unchecked, panel and Find My Mouse are both GDI. Hardware only, the target survives hide.
   Build 3.37: complete first frame, no accidental language switch, faster Direct2D re-activation.
   - The panel is shown DWM-cloaked, painted and given its thumbnails, then uncloaked in one go.
   - Modifier releases after a swallowed key are masked (Alt+Shift / Ctrl+Shift language hotkeys).
   - The Find My Mouse D3D device survives 15 s after hide (was 1 s).
   Build 3.36: effective renderer reporting, complete Preferences translations, common/GDI and D2D hot-path refinement.
   - The systray tooltip reports 4Tab 3.36 and the effective Find My Mouse backend; Pause/fault
     text remains visible. About now distinguishes the always-GDI Alt-Tab panel from the FMM path.
   - The Direct2D Preferences tooltip now uses a key shorter than TrPair.eng; every catalogue
     includes it and both About renderer labels. The obsolete panel-D2D tooltip was removed.
   - GDI full-panel repaint no longer repeats SetBkMode on a persistent DC.
   - FMM Direct2D no longer holds a second, idle device context just to create brushes. Cached
     brushes are created from the current BeginDraw context and shared within the same ID2D1Device.
     FmmD2dRender also no longer probes/warm-checks the device on every cursor frame.
   - A D2D failure or a Preferences renderer change refreshes the systray and any open About renderer label immediately.
   Build 3.26: tray single/double-click arbitration and regression review.
   - A single left tray click now defers its context menu until the system double-click interval
     after button-up expires. A double-click cancels that pending menu and posts the same ID_OPEN
     command used by the menu's Open item. APP_CLASS opts into CS_DBLCLKS. Right-click remains
     immediate; the pending click is canceled on shutdown
     and Explorer restart.
   - Audited the 3.25 icon snapshot changes: borrowed HICONs are copied, HWND+PID is revalidated
     before collector results are committed, and owned icon snapshots are destroyed on replacement,
     cache removal and shutdown. No further ownership changes were required.
   Build 3.25: stable per-window icon snapshots and ownership audit.
   - WM_GETICON and class-icon handles belong to the providing window/class and may be destroyed
     when an application changes its icon. The cache now stores CopyIcon snapshots instead of
     borrowing those handles; class placeholders are snapshots too, while the stock application
     icon remains one shared system resource. Every owned snapshot is released on replacement,
     window removal or shutdown. A late collector result is committed only to the same HWND+PID.
   - Fixed two compile blockers in the fullscreen-frame and keyboard-hook paths: the frame-bits
     comment is now a single valid comment, and the low-level hook tests LLKHF_EXTENDED, the
     documented KBDLLHOOKSTRUCT extended-key flag.
   Build 3.24: Direct2D memory/latency and exact modifier-state repair.
   - The Alt-Tab panel stays on native GDI. The former D2D DC-target drew into the same CPU DIB
     and then copied it to the layered HWND, so it added per-overlay D2D state without a GPU
     presentation advantage. The optional D2D path is now only the Find My Mouse spotlight.
   - Find My Mouse creates its hardware D3D/D2D/DirectComposition chain only after the actual
     double-Ctrl gesture is confirmed; ordinary Ctrl use never warms a GPU device. Full-monitor
     surfaces are dropped immediately on hide and the small device chain is released after 1 s.
     WARP is not used; the established GDI path remains the faster/leaner fallback here.
   - Removed the synthetic Alt tap formerly sent during window activation. It could combine
     with a physically held modifier and trigger Windows' language-switch chord.
   - Alt-left and Alt-right are tracked independently. If the hook swallows the final Alt-up,
     repair injects a KEYUP for that exact side (including the extended-key flag for right Alt).
     A release of one Alt side no longer commits while the other side remains held.
   - Synthetic replay taps now balance a partially accepted SendInput pair with an explicit up.
   Build 3.22: shared critical-path and D2D icon-cache performance pass.
   - The shared DIB pool removes bitmap deletion from its SRW-locked section; UI and collector
     no longer wait behind GDI teardown while acquiring or releasing unrelated surfaces.
   - FastCollect resolves a minimized window's work-area offset once per pass and no longer
     queries its monitor twice when the window is first seen.
   - DWM thumbnail reconciliation clears only the live portion of its per-window scratch map.
   - See 4TabD2D.cpp for a grow-only dual-size icon staging DIB, a bounded hash index for the
     icon LRU, a smaller invalidation queue and an atomic no-work check that skips its SRW lock
     on ordinary frames.
   Build 3.21: tray behaviour, fault diagnostics and shared hot-path reductions.
   - A tray double-click posts the same ID_OPEN command as the menu's Open item. Gray tray
     tooltips distinguish user Pause from keyboard, collector, display, overlay and missed-input
     faults; the text follows the active language catalogue.
   - CollectStep builds one HWND index map per locked phase instead of repeatedly scanning the
     complete window cache for each z-order entry and fetched result.
   - See 4TabD2D.cpp for the reusable icon staging DIB and per-session render-mode rejection cache.
   Build 3.20: stable-release correctness, lifetime and hot-path audit.
   - Collector shutdown now distinguishes a completed join from a timeout. If a slow shell
     handler outlives the bounded join, its fetch scratch/event handles remain valid until
     process exit; the UI frees the shared window cache under its lock without racing the worker.
   - Find My Mouse counts DirectComposition render and Commit failures per complete frame, not
     per monitor. Commit failures now trigger bounded retries and the same session-wide GDI
     fallback as failed surface draws; the initial frame is never shown uncommitted.
   - GDI DIB selection is checked before any capture/present work. Fullscreen frame capture and
     blit now reject failed SelectObject/StretchBlt operations safely; layered-window updates
     retry once with a full-surface present when a dirty update fails.
   - A resized panel backbuffer releases its D2D target before the old DIB returns to the shared
     pool. This prevents a live DC render target retaining a bitmap that another overlay can reuse.
   - Tray icon shutdown is idempotent even when Shell_NotifyIcon(NIM_ADD) failed. Gray-icon
     conversion checks dimensions and the DIB bits pointer before touching its fixed buffer.
   - COM teardown is paired only with a successful CoInitializeEx. Resource paths now check
     selection/creation results before publishing handles or pixels.
   - The keyboard watchdog reinstalls a low-level hook even if Windows removed it while idle;
     Find My Mouse and shake retry a missing mouse observer at the same bounded watchdog rate.
   - A fullscreen frame capture carries a session epoch. Hide, display change or shutdown
     invalidates in-flight work, so a late collector result cannot resurrect a stale screen frame.
   - A timed-out collector keeps its critical section alive through process teardown; D2D icon
     conversion restores the selected GDI object exactly once on its failure path.
   - Find My Mouse coalesces mouse-hook movement into one queued UI update. The 8 ms timer
     alone drives the entry zoom; once it lands, the hook follows the latest cursor without
     accumulating stale WM_APP messages. D2D hidden monitor targets are warmed while idle,
     but their large composition surfaces are still allocated only while the spotlight is up.
   - ALT-down prepaint stores a geometry fingerprint. The following show reuses the computed
     grid and rounded regions when monitor, DPI, work area, tile membership/order and filter
     strip are unchanged.
   - Alt+Tab selection/hover paints keep up to four independent dirty rectangles through
     D2D tile filtering and the final BitBlt. Distant previous/new selections no longer force
     a repaint or transfer of the large area between them.
   - SwitchToThisWindow no longer incurs a 40 ms wait before SetForegroundWindow is attempted;
     the useful fallback runs immediately when the first API did not synchronously activate.
   - D2D panel DC targets prefer HARDWARE, then DEFAULT, then SOFTWARE. A hardware/default
     EndDraw failure retries once in software and pins that safe backend for the session.
     Find My Mouse D3D creation retries without feature level 11_1 on E_INVALIDARG.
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
   (4TabUpdate.c) checks the 4Tab.zip at the repository root in the background and stages the new EXE
   and language INIs; they are swapped in before anything runs at next start. Its one manual
   notification is a TaskDialog (ESC closes it even though it has no Cancel button).
   Find My Mouse (optional, off by default): PowerToys-style spotlight — two clean Ctrl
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
   Build 3.00: optional Direct2D chrome (Preferences → Use Direct2D Experimental).
   - ID2D1Factory + IDWriteFactory warmed at startup; per-overlay ID2D1DCRenderTarget.
   - Direct2D (optional): paints chrome into the same panel DIB via ID2D1DCRenderTarget; present is
     always COLORKEY+BitBlt (DWM thumbs, tooltips). Factories stay while the option is on; RT/icons
     drop with the DIB on hide. Hover/selection uses dirty-tile invalidation.

   - FmmMon.surf removed (write-only; never read).
   - StopCollector always CloseHandle's the collector thread (timeout path no longer leaks
     the HANDLE).
   Build 3.01: dead-code, duplication and drift sweep — no behaviour changes.
   - The stale pure-C tree (4Tab.c / 4TabUpdate.c) is gone: the project builds 4Tab.cpp /
     4TabUpdate.cpp / 4TabD2D.cpp as C++23 and CI rejects the .c twins. One source of truth.
   - The Win11 geometry constants now live once, in 4TabD2D.h, included by both paint paths
     (the D2D module's private copy had already drifted risk with every edit).
   - GetWinIcon's anyOk could only be read after every icon route had already returned, so
     it was always 0 there: the timeout flag is now set unconditionally at that point.
   - PaintChromeDirty's D2D-fallback loop was a byte-for-byte copy of the shared GDI tail —
     one loop again; RepaintTiles calls PaintChromeDirty from one place; FmmAllocMon reuses
     FmmFillDim instead of re-rolling the row-fill; EnsureTooltip cleared tipTools twice;
     EnsureBrushes zeroed its HEAP_ZERO_MEMORY allocation a second time; TaskInfo passed a
     selected-button out-param nobody reads; PrefsApply posted WM_APP_WARM twice on a
     renderer change (the unconditional tail already posts it); the snapshot-and-compare
     logic of WM_APP_SEARCH and WM_APP_ASYNC is one TilesUnchanged helper.
   - Sc() in the D2D module uses the same bounded inline integer formula as the rest (was
     MulDiv, a library call). After a D2D failure mid-repaint the GDI path blits exactly the
     painted tile rects instead of the whole union.
   - The shipped default 4Tab.ini is back in sync with the code defaults (it had drifted
     into a personal config: StartWithWindows=1, FindMyMouse=1, UseDirect2D=1, Language=es)
     and back to the documented UTF-16LE + LF form. README/AGENTS describe the C++23 build.
   Build 3.02: drawing-path performance pass (GDI, Direct2D, DWM thumbnails, frame cache).
   - ALT-down pre-paint: the hook's existing throttled warm-up (≤1 Hz) now also paints the
     full chrome into the hidden backbuffers while Alt travels to Tab — the same PaintChromeFull
     the show uses, strictly message-free, nothing moved or shown. The painted frame is stamped
     with a fingerprint of every paint input; a show whose fingerprint still matches skips its
     own paint, so the first visible frame is one present away. Tab never comes → one off-screen
     paint per Alt press and a one-shot idle timer (TM_PREPAINT) returns the D2D surfaces to the
     post-hide state. The collector's follow-up burst re-paints off-screen with the fetched
     icons/titles (coalesced WM_APP_PREPAINT) so the show still hits the stamp.
   - GDI: per-dpi paint metrics cached on the overlay (one Sc() per metric per DPI change, not
     per tile per paint) and each tile's rounded clip region built once per layout instead of
     CreateRoundRectRgn/DeleteObject per painted tile.
   - Show: the second full-panel present after SetWindowPos only happens when the layered size
     actually changed — repeat shows over the same tile count skip a full-panel BitBlt.
   - DWM thumbnails: the source size round trip per tile per show is cached per window and
     re-queried only on (re)registration or window resize (rcWin decides, message-free);
     tiles whose thumbnail fell back repaint in the same reveal tick, so the centred-icon /
     "Fullscreen app" fallback is on the first frame instead of appearing at first hover.
   - Search typing under Direct2D repaints the search band plus the moved tiles (partial
     present) instead of the whole chrome per keystroke; D2dRenderDirty carries the band label.
   - The opt-in fullscreen frame returns to the cache after its blit (hover no longer flickers
     to the fallback) and is captured once per covering identity instead of ~4×/s while visible.
   - FsFrameDraw/UpdateThumbs/PaintTile/RepaintTiles no longer rescale design pixels per call.
   Build 3.03: SIMD, the spotlight joins the D2D path, fullscreen parity, no packer.
   - Find My Mouse rides DirectComposition when the D2D option is on (Build 3.03): one DComp
     visual per monitor whose surface D2D paints — the solid dim plus the radial hole as a
     five-stop gradient placed exactly on the carve's own quadratic ramp (alpha =
     DIM·(d²−r²)/((r+f)²−r²)). No CPU dim DIB, no per-pixel carve, no win32k layered copy
     while the spotlight is up, and zero resident once it hides (the GDI path kept its
     textures until the idle timer). The zoom, the wheel resize, the follow tick and the
     input-transparent observe-only hook behave exactly as before; the present updates the
     same union band, just on the GPU. d3d11.dll and dcomp.dll bind at run time (WARP picks
     up where a GPU driver is missing), so the load-time import set stays Vista-clean; any
     failure — an old d2d1.dll without D2D 1.1, no dcomp.dll — falls back to the classic
     layered windows for the whole session, one decision per FMM rebuild.
   - The D2D panel path reaches parity on the exclusive-fullscreen tile: the cached frame is
     drawn like FsFrameDraw does on GDI (the bits ride the tile descriptor, the bitmap is
     cached per frame generation and released on every RT recreate), and without a frame the
     tile shows the black "Fullscreen app" fallback with the app icon centred.
   - SIMD: the feather ramp of the GDI spotlight — the one CPU-bound pixel loop in the
     program (up to ~125 passes/s while the circle follows) — is hand-vectorized in SSE2 on
     x86/x64: four pixels per pass, |dx| squares through _mm_mul_epu32 and one 64-bit exact
     multiply, bit-identical to the scalar body. No CPUID dispatch and no per-arch fork: SSE2
     is the architectural baseline of x86 and x64 alike; ARM64 compiles the same plain C and
     the compiler emits NEON on its own.
   - AVX stays out on purpose (documented in the Release|x64 vcxproj comment): a flat
     /arch:AVX image refuses to start on pre-2011 x64 CPUs and on VMs without AVX passthrough,
     while the vector loop already saturates that path's memory bandwidth; ARM64 has no AVX —
     NEON is the baseline and is used automatically.
   - Leak/robustness sweep: FreeFontsPens deletes each font and pen on its own guard (a
     failed MkFont used to strand the rest on the next rebuild); the D2D overlay state
     releases the fullscreen-frame bitmap on every render-target recreate path; the DComp
     target is released before its window is destroyed; FmmTotalBytes counts only GDI
     textures, so the budget logic stays honest on the D2D path.
   - No packer: UPX is gone from _DoIt.bat, the CI workflow (no download, no pack step — the
     built EXEs are staged straight into the ZIP) and every document.
   Build 3.04: the D2D spotlight carves for real; 4TabD2D.cpp compiles clean again.
   - 4TabD2D.cpp had four compile errors (invented D2D1_FACTORY_VERSION_2_0/2_1 factory
     "versions", a D2D1_SIZE_F written into the radial gradient's origin-offset slot with the
     radii left at 0 and 1, and the nonexistent D2D1_GAMMA_2): the factory now requests its
     version the way the API actually works — D2D1CreateFactory(..., __uuidof(ID2D1Factory1),
     ...) with a 1.0-IID retry for old d2d1.dll — and the brush properties and the gamma are
     fixed (D2D1_GAMMA_2_2).
   - The spotlight also rendered inverted: dim rectangle first, gradient ellipse on top, and
     SourceOver only ever adds darkness, so the hole stayed dimmed and the ring looked darker
     than the rest. ONE FillRectangle with the radial gradient now does the whole carve, and
     the five stops sit at (r + f·x)/(r+f) on the carve's own curve instead of 0..1: CLAMP
     keeps the hole transparent and the dim constant beyond r+f — the same pixels FmmFillDim
     + FmmCarve produce on the GDI path (FmmUpdate's "the gradient does the whole carve"
     comment is finally true). The solid-dim brush and its cache became dead code and are
     gone.
   - The D2D virtual-desktop tag used a hardcoded English "Desktop %d"; the tile descriptor
     now carries the label pre-formatted with the same translated string the GDI paint uses.
   Build 3.05: the DirectComposition spotlight actually tracks the cursor; D2D audit.
   - FindMyMouse on the D2D path froze after the first frame and laid the dim in the wrong
     place. Two independent protocol violations against IDCompositionSurface::BeginDraw in
     FmmD2dRender, both fixed:
     * The context BeginDraw returns is ALREADY inside its draw session — the API forbids
       calling its own BeginDraw/EndDraw, and 3.04 called EndDraw on it before the surface's
       EndDraw. The doc is explicit about the result: until the surface's EndDraw succeeds,
       "the surface continues to display the contents it had prior to BeginDraw" — every
       update after the first was dropped, so the circle never moved. Only the surface's
       EndDraw closes the session now.
     * The gradient brush sat at raw (cx, cy) while the update rect must be painted AT the
       offset BeginDraw reports — which the docs warn "is not necessarily the same as the
       top-left corner of the requested update rectangle" and which can even be non-(0,0)
       for a full-surface update. The hole therefore drifted by (offset − rect origin) the
       moment the follow ticks started. The brush now rides the same anchor as the fill
       rectangle: when the offset matches the request the translation is exactly (cx, cy),
       and when dcomp.dll shifts the anchor the spotlight stays under the cursor.
   - A lost D3D device (TDR, driver update, RDP) used to freeze the spotlight for the rest
     of the activation: every BeginDraw failed and nothing fell back. FmmUpdate/FmmShow now
     count consecutive frames that failed to land — three in a row rebuild the running
     spotlight on the layered path immediately (the monitors' targets freed before the
     device chain, FmmFree's exact order) and the session stays on GDI from then on, like
     every other one-shot fallback.
   - BeginDraw's contract ("the application must update every pixel... failing to update
     every pixel leads to undefined behavior") was unmet when the gradient brush failed to
     build: the locked region kept garbage. The fallback now Clears the update rect to the
     plain dim — degraded, never corrupt.
   - Memory: the D2D host windows now carry WS_EX_NOREDIRECTIONBITMAP. The window is never
     GDI-painted, so DWM's monitor-sized redirection surface (8 MB at 1440p, 33 MB per 4K
     monitor, held for the lifetime of the hidden window) is simply not allocated anymore.
     The path is Win8+ already (ID2D1Factory1 + dcomp.dll), so nothing older regresses.
   - Full D2D audit, rest of the path: the panel renderer's teardowns (device-lost, RT
     recreate, overlay release, shutdown) release brushes, fonts, icon bitmaps and the
     fullscreen bitmap correctly and stay as they are; the icon LRU releases its bitmaps on
     RT switch and evicts at 96 entries; FmmD2dWarm's failure paths release the factory on
     every exit; FmmFree and WM_DESTROY release targets-then-chain in the right order; the
     spotlight surfaces are dropped at hide followed by a commit, so nothing stays resident
     while idle.
   Build 3.06: the FindMyMouse D2D branch never recorded the monitor rect (FmmEnsure's D2D
     path skipped FmmAllocMon), so every D2D session opened with m->rc empty — the misplaced
     layer and the dead hole; the language-change combos lost their keyboard window (the Alt
     repair now injects the moment the hook swallows the up, and the FG-granting Alt tap is
     vetoed while Shift/Ctrl is held); handle accounting on the FmmEnsure failure paths.
   Build 3.07: the D2D spotlight's trails and wrong-shade backdrop were one word — SourceOver
     (the carve composites instead of writing; now D2D1_PRIMITIVE_BLEND_COPY + aliased, the
     fill rect integer-aligned); the feather ramp is the GDI quadratic at 65 GAMMA_1_0 stops
     and r-independent, so the zoom no longer rebuilds the brush 125 times a second; the
     surface protocol lost its premature Commits and its partial first BeginDraw; tracking
     state only advances when a pass lands.
   Build 3.08: the prewarn (ALT-down pre-paint) can no longer deliver a first frame the show
     would not have painted, and both pipelines got the remaining cheap wins.
   - The per-monitor filter can never widen again: FilterList clamped a stale g_iActiveMon to
     monitor 0. The old fallback (index >= count) dropped the restriction entirely, so one
     out-of-range rebuild listed every monitor's windows — the "all windows on the first open"
     report. Restricting to monitor 0 is always the conservative side of the same mistake.
   - The pre-paint's fingerprint (PaintHash) now covers g_iActiveMon, g_cMon and g_cWin: the
     ALT-down pre-paint and the show resolve the active monitor independently, and a topology
     change or a fresh snapshot re-filters the set without moving any stamped tile. Both
     call sites share one helper (ActiveMonitorIndex), so the two monitor decisions cannot
     drift the way two hand-copied loops can.
   - The pre-painted frame now stands in for a show for 10 s instead of 2: with the
     fingerprint complete (monitor + snapshot folded in above), a long TTL is safe, and the
     common "wrong window, one more Tab" flow stops paying a full chrome repaint every time.
     TM_PREPAINT still returns the surfaces at 20 s, so the frame is always younger than the
     surfaces that hold it.
   - The D2D factories drop 5 s after a hide (TM_D2DFREE) instead of inside it: the repeat
     chords the prewarn's ≤1 Hz throttle misses re-create them off the show path; idle RSS
     still settles when no chord comes back. ShowSwitcher, PrePaintIdle and WarmUp cancel
     the timer the moment a paint is about to happen.
   - OverlayProc's WM_PAINT on the D2D path repaints only the invalid band (the same
     dirty-region discipline GDI's RenderDirty has always had) instead of Clear + full chrome
     on every stray invalidation; the one-shot D2D→GDI fallback there rebuilds the whole
     panel, because the clipped pass painted nothing.
   - A relayout that lands the very same tile rects keeps the cached clip regions
     (TileRgnsRebuild compares against the rects they were built for) instead of a
     DeleteObject + CreateRoundRectRgn pair per tile per relayout.
   - The hidden backdrop's erase is only repainted when the geometry or the theme actually
     changed (g_themeEpoch decides): the same unchanged-geometry persistence the second
     present after SetWindowPos already trusts, now applied to the fill that backs the
     panel's transparent gaps.
   Build 3.08b: maintenance sweep — no behaviour change except where noted.
   - TrPair.eng grew to 224 chars: LangReload copied catalogue keys with a hardcoded 128,
     the four longest preference-tooltip keys (Frame cache / Shake / Virtual desktops /
     Panel anchor, 160-191 chars) were truncated at load and Tr() then never matched them
     again — those four tooltips silently stayed English in all ten languages. The copy
     sizes now ride the struct.
   - The shipped 4Tab.ini is back in sync with the code defaults (it had drifted into a
     personal config again: StartWithWindows/FindMyMouse/FullscreenFrames/UseDirect2D on,
     SelectOnHover/ReplaceWinTab/FindShake/VirtualDesktops flipped, a stale LastUpdateCheck
     and no FmmRadius), back to UTF-16LE + BOM + LF.
   - The manifest's assembly version said 3.07 while the build is 3.08 — aligned.
   - QueryPerformanceFrequency runs before the raw-input sinks are registered: a WM_INPUT
     delivered in between used to threshold on QPF == 0 and run the FMM track tick on every
     raw mouse event.
   - Unification: FillD2dTheme (three hand-copied theme blocks), MakeSearchLabel (four
     hand-copied "Search: …" formats), WinIndexByHwnd (two hand-copied cache scans in
     CollectStep), FmmUpdate's one shared clip computation (the D2D and GDI branches copied
     it, and the write-only local RECT is gone), PresentOverlay removed (BltOverlay is the
     present). The D2D tile descriptors live in one static array instead of a ~190 KB stack
     array per paint call.
   - UpdateThumbs sends DWM no call when a repeat pass moved nothing: HideThumbs empties the
     parked destination rect, so the first pass after a show restores visibility and the old
     per-tile-per-pass VISIBLE touch is gone.
   - Dead weight removed: the stdio.h include in 4TabD2D.cpp (nothing from stdio) and the
     ole32.lib pragma in 4TabUpdate.cpp (the module makes no COM calls; 4Tab.cpp links it).
   Build 3.08c: user-reported fixes — Apply, keyboard, the D2D memory growth.
   - Preferences' Apply really applies now: the open panel rebuilt itself only for the
     desktops/anchor pair, so every other change waited for the next Alt+Tab. PrefsApplyLive
     (theme → slot set → tile set → layout) runs for Apply AND for Cancel's rollback, and
     Cancel persists its rollback too — Apply had already written the INI, so backing out
     used to resurrect the applied values on the next start.
   - Verified: every MessageBox-class dialog is TaskDialogIndirect with
     TDF_ALLOW_DIALOG_CANCELLATION (ESC closes it with the single OK button); the code base
     has no MessageBoxW calls at all.
   - Keyboard: a plain Tab in any app paid six to eight syscalls in the LL hook (async Alt
     state + a foreground query + two Win keys). The async-Alt revive is now gated on
     g_hkAteUp — only live while a swallowed commit is being balanced — and the Win+Tab
     branch tests the Win keys before the foreground query, so a plain Tab costs next to
     nothing. KeyChar no longer resolves the foreground thread per keystroke when the show
     already captured the layout. AltGr (Ctrl+RAlt) is no longer mistaken for a real Ctrl:
     AltGr characters reach the search, and AltGr+digit types instead of jumping.
   - The 14→16 MB private-bytes climb over an hour: the D2D factories (and with them
     DWrite's font caches) were dropped five seconds after every hide and rebuilt on the
     next show — a full D2D stack create/release cycle per use. The factories stay warm now
     (only the per-overlay RTs/fonts/brushes/icon bitmaps still drop at hide, which is what
     keeps idle RSS low), and the icon LRU is per-RT: the old single global "current RT" key
     made the two overlays thrash each other on multimon, recreating every icon bitmap
     (DrawIconEx + CreateDIBSection + CreateBitmap per tile) on every paint pass.
   - C++23: Settings' defaults ride the struct as default member initializers — the
     17-field positional aggregate at g_cfg (one wrong index from flipped defaults) is gone.
     The code stays C-style Win32 on purpose: no STL containers, no exceptions, no
     std::format — the project's own rule.
   - Tr() carries a one-entry cache (LangReload clears it): the paint loops asked for the
     same few keys per frame and paid up to 98 lstrcmpW each time.
   - BuildOverlaySlots() unifies the three hand-written overlay slot loops (show, pre-paint
     and the new live-apply) that had already started to drift.
   Build 3.09: compile fixes for the 3.08c round, a performance pass, and the D2D/GDI
   parity audit.
   - C7626: MSVC rejects default member initializers inside an unnamed class used in a
     typedef name — Settings carries a tag now; the initializers were fine all along.
   - C3861: BuildOverlaySlots called PrepareBackdrop before its definition; the missing
     forward declaration is in place, and the verification battery gained a use-before-
     declaration checker so this error class cannot come back silently.
   - D2D parity (audited feature by feature against the GDI paint: selection ring, tile
     fill, thumbnail frame, fullscreen fallback frame/label/icon, close hover, glyphs,
     number, title, VD tag, search band — all match): the EMPTY session did not. The band
     was never drawn with zero tiles (GDI draws it whenever a filter is active), and the
     "No windows match" message centred over the whole panel instead of below the band.
     D2dRenderPanel now takes the band label and the empty message separately.
   - D2D optimization: D2dFillTiles zeroed every ~800-byte tile descriptor before filling
     it (~190 KB of memset traffic per full paint on a 256-window session); every field a
     paint reads is written under the same guard its reader uses, so only the label and
     fullscreen fields get explicit small resets now.
   - Show path: PaintHit caches the fingerprint it folds on a miss and the PaintStamp that
     follows reuses it — one tile fold per show instead of two.
   - Known accepted deviation: the thumbnail hairline's corner pixels may paint ~1 dp
     outside the tile's rounded corner on the D2D path (GDI clips them with the region);
     everything inside the inset area is verified inside the rounded shape, and a geometry
     mask per tile to clip one hairline corner would cost more than the deviation shows.
   - Version 3.09 across 4Tab.h (APP_VERSION), the manifest and the VERSIONINFO block.
   Build 3.10: the full code audit (every file, every function), the user's checklist —
   errors, dead code, dead variables, unused code, simplification, leaks, per-arch
   performance and perceived responsiveness.
   - The audit battery came out CLEAN on the dead-code side: no write-only variable (the
     sweep's g_fmmBrDim hit is a false positive — it is read as the FMM brush cache key
     in 4TabD2D.cpp), no unused parameter, no unreferenced static, no unreferenced define
     beyond include guards, no new leak (the three DC-creates the leak scanner flags are
     the intentional backbuffer/FMM caches, released by their owners). 4TabUpdate.cpp was
     re-walked handle by handle and buffer by buffer: clean.
   - ShowSwitcher's four early-outs (no monitors / no windows / no slot / quick tap) reset
     the hook's view but left the chord ledger loaded; they call SessionEnd() now, so the
     consumed Tabs are always balanced exactly once.
   - HitTest (every WM_MOUSEMOVE / wheel / click) scaled the header metric per call; it
     reads the overlay's cached per-dpi metric now.
   - The D2D icon cache evicted FIFO (the comment said LRU): on multimon two overlays x
     two sizes per icon outgrew the 96 entries and the tiles the user was looking at were
     the ones being recreated. A hit now rides its entry to the end — a true LRU for one
     3 KB memmove, still an order below the DrawIconEx+CreateBitmap it avoids.
   - AboutProc's LOGFONTW was uninitialized when GetObjectW failed; zero-initialized.
   - Version 3.10 across 4Tab.h (APP_VERSION), the manifest and the VERSIONINFO block.
   Build 3.11: the stable-release qualification pass — the keyboard / Alt+Tab session core,
   Find My Mouse and the gamepad block read end to end, plus tray, prefs, search, startup.
   - The keyboard core (LLKeyboardProc, AltWatchdog, the chord ledger, RepairAltState,
     SessionEnd/SessionQuarantine, the four commit paths) came out clean: the Alt-up commit,
     the swallowed-up gate, the 3.08c sticky/AltGr refinements and the watchdog's
     hook-reinstall all hold; no change needed.
   - Gamepad shoulder-button page jumps wrapped with C's signed remainder: with fewer tiles
     than a jump (e.g. 5 tiles, jump 8, LB from tile 0) the index went negative and CLEARED
     the selection instead of landing where the wrap should place it. Normalized explicitly.
   - GamepadNav's hidden-panel branch was unreachable (both callers — GamepadInput and the
     TM_GAMEPAD repeat — run only while the panel is visible, and the hidden case is
     handled in GamepadInput itself); removed.
   - Find My Mouse re-walked (FmmUpdate's restore-union, FmmShow's pre-show carve, FmmHide's
     warm restore band, FmmKey's clean double-Ctrl, the raw-input dedup, the shake detector's
     stroke streaming): the 3.06/3.07 fixes hold, the hide restore exactly matches the state
     the screen shows; no change needed.
   - wWinMain, tray icon lifecycle (both icons freed on remove), the WM_APP_SEARCH fast path
     and RawInputMsg's aligned 512-byte fast path re-verified; larger reports now have a bounded fallback.
   - Version 3.11 across 4Tab.h (APP_VERSION), the manifest and the VERSIONINFO block.
   Build 3.12: regressions since 3.07.
   - Tr()'s cache matched by pointer: every dialog control after the first got its text.
   - 3.13: the panel's D2D target is software (no GPU driver in the process); 3.12's idle
     release of the factories is gone (rebuilding them stalled the keyboard hook's thread).
   - Show-on-all-monitors could leave secondary panels unpainted; Cancel now switches the
     renderer back; Apply re-translates the dialog; RC FILEVERSION matched APP_VERSION.
   Build 3.14: capture health, single-instance hardening, and a smoother Preferences path.
   - A failed low-level hook install/reinstall, collector startup, missing monitor, or failed
     overlay creation now desaturates the tray icon without changing the saved Pause setting.
     A complete show clears a recoverable UI fault; hook/collector failures remain visible.
   - A second launch is silently ignored. If the Global mutex cannot be opened, a Local
     per-session mutex is used; if neither can be created, startup fails closed.
   - Preferences Apply now translates first and asks DWM for one ordinary child redraw; the
     forced FRAMECHANGED + duplicate synchronous invalidations caused flicker and wasted work.
   - Find My Mouse's D2D warm-up now tears down every partially acquired device/module on
     failure; composition target/visual pairs are published only after all COM steps succeed.
   - Keep the panel's D2D render target on software for now: its hardware predecessor had no
     measured latency win and carried driver/private-memory cost. Find My Mouse already uses
     the hardware D3D/DComp path when available and falls back to GDI on failure.
   Build 3.15: D2D hot-path and Preferences polish.
   - D2D dirty paints now build descriptors only for tiles touched by the dirty region; text
     lengths are captured once while building descriptors instead of rescanned during every draw.
   - D2D icon bitmaps are invalidated per render target, so releasing one monitor no longer
     throws away the other monitor's cache. Icon conversion also avoids a redundant screen DC.
   - Dropping the fullscreen frame immediately releases each overlay's D2D bitmap copy.
   - Preferences skips the translate→English→translate round trip when the selected language
     has not changed. A real language change is applied with redraw disabled and one deferred
     redraw; OK/Cancel do not repaint a dialog they are about to close. Apply no longer steals
     focus or manually toggles push-button state.
   Build 3.17: latency-first FMM / Alt+Tab and hardware-capable D2D.
   - Find My Mouse warms hidden per-monitor targets for D2D as well as GDI, but deliberately
     does not allocate the large D2D composition surfaces until the spotlight is shown.
     Mouse-hook move posts are coalesced to one queued UI update; the 8 ms animation timer
     alone drives the entry zoom, so stale WM_APP_FMM movement messages cannot build up.
   - ALT-down prepaint now leaves a geometry fingerprint on each overlay. If the monitor,
     DPI, work area, tile membership/order and search-strip state are unchanged, the first
     Alt+Tab reuses the already computed grid and rounded regions instead of recomputing them.
   - Selection/hover D2D repaints carry up to four independent dirty rectangles through tile
     filtering, D2D clips and the final BitBlt. Moving between distant tasks no longer paints
     or transfers the entire rectangle between them.
   - SwitchToThisWindow is no longer followed by a 40 ms wait before SetForegroundWindow is
     tried. The fallback runs immediately when the first API did not synchronously activate.
   - The D2D panel DC target tries the hardware render type first, then DEFAULT, then SOFTWARE.
     An EndDraw failure on a non-software target retries once in software and pins that safe
     mode for the session. FMM D3D creation retries without feature level 11_1 on E_INVALIDARG,
     preserving hardware/WARP compatibility with older runtimes.
*/


#include "4Tab.h"
#include "4TabUpdate.h"
#include <commctrl.h>                /* tile tooltips: TOOLTIPS_CLASS, TTN_GETDISPINFO */
#include <strsafe.h>                 /* bounded tray tooltip formatting */
#include <math.h>                   /* sqrt: one seed extent per FMM carve; later rows update incrementally */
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
#include <mmdeviceapi.h>             /* Build 4.04: the audio badge's device/session enumeration —
                                          COM through CoCreateInstance only, so the load-time
                                          import set stays exactly what it was */
#include <endpointvolume.h>          /* Build 4.05 FIX: IAudioMeterInformation is declared HERE in
                                          the Windows 10+ SDK — mmdeviceapi.h no longer declares it
                                          (it moved to endpointvolume.idl), so the 4.04/4.05 sources
                                          failed with C2065 on every modern toolset */
#include <audiopolicy.h>             /* IAudioSessionManager2 / IAudioSessionEnumerator */
#include <tlhelp32.h>                /* Build 4.07: the process tree (TH32CS_SNAPPROCESS) the
                                          audio badge's child-process attribution walks */
#include <malloc.h>                  /* _aligned_malloc/_aligned_realloc: the grown window cache */
#include <string.h>                  /* memcpy/memmove/memset: explicit CRT declarations */
#if defined(_M_IX86) || defined(_M_X64)
#include <emmintrin.h>               /* SSE2: the feather ramp's 4-pixel vector fill (baseline on
                                          x86 and x64 alike; ARM64 uses <arm_neon.h>) */
#endif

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
     aligned by _aligned_malloc(…, 64) so the snapshot copy walks whole cache lines.
     On x86 it buys nothing and is skipped.
   - all architectures: Sc() replaces the MulDiv library call with bounded 32-bit math, the
     flags shared with the keyboard hook go through volatile/Interlocked accesses, and no struct
     is packed in a way that would create unaligned 64-bit accesses.
   - SIMD: the CPU-bound pixel loops (the Find My Mouse feather ramp and the GDI window-shape
     scan) are hand-vectorized in SSE2 on x86/x64 and NEON on ARM64 (the baseline of each, so
     every CPU runs them). The toolset covers the rest:
     /O2 + /GL + /LTCG per platform, SSE2 baseline on x86. There is no /arch:AVX: see the
     Release|x64 comment in 4Tab.vcxproj — an AVX image would refuse to start on pre-2011
     x64 CPUs, and nothing here is worth that trade. */

#define TM_POLL         1
#define TM_REFRESH      2
#define TM_FMMFREE      3                  /* frees the Find My Mouse texture after an idle spell */
#define TM_FMMTRACK     4                  /* FMM circle follow: on the msg window so it always pumps */
#define TM_WATCHDOG     5                  /* Alt state / hook-alive check (was on the old hook thread) */
#define TM_DISPDEB      6                  /* display-change burst: one relayout once it settles */
#define TM_SHAKEARM     7                  /* arms/disarms the shake detector from input-idle polls */
#define TM_GAMEPAD      8                  /* stick / D-pad auto-repeat while the panel is open */
#define TM_PREPAINT     9                  /* one-shot: the ALT-down pre-paint's surfaces idle out */
#define TM_TRAYCLICK   10                  /* defer a single-click menu until the double-click interval expires */
#define TM_TOOLTIPS    11                  /* low-priority, one-overlay-per-tick tooltip registration */
#define TM_GPU_PRESENT_RETRY 12             /* bounded retries after DComp hosts are uncloaked */
#define TM_SCROLL      13                  /* Build 4.09: the wheel's eased glide toward its target */
#define PREPAINT_TTL_MS  10000             /* a pre-painted frame may stand in for a show this long
                                              (the fingerprint covers every paint input now, so a
                                              long TTL is safe: the 2 s limit predates the monitor/
                                              snapshot folding and cost a full repaint on the
                                              "wrong window, one more Tab" flow every time) */
#define PREPAINT_IDLE_MS 10000             /* Tab never came / post-hide: drop panel surfaces sooner */
#define WATCHDOG_MS     500                /* hook-thread watchdog: Alt state check interval */
#define HOOK_BUDGET_MS  200                /* everything on the hook's thread parks it at most this
                                              long: since Windows 7 a LL callback over
                                              LowLevelHooksTimeout is silently removed, and joins
                                              on the hook thread count too (the PowerToys rule) */
#define KEY_COLOR       RGB(255, 0, 255)   /* transparent colour of the front window */
#define COLLECT_BUDGET_MS 150              /* collector-thread budget per pass (ms) */
#define COLLECT_FRESH_MS 50                /* a snapshot this young answers the show as-is (Build 4.36) */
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
typedef BOOL (WINAPI *PFN_IsHungAppWindow)(HWND);   /* exported by user32 since XP, not in the
                                                       headers: the snapshot pass skips windows
                                                       that could not answer a message anyway */
typedef BOOL (WINAPI *PFN_SetProcessInformation)(HANDLE, int, LPVOID, DWORD);
typedef HRESULT (WINAPI *PFN_GetDpiForMon)(HMONITOR, UINT, UINT*, UINT*);   /* shcore.dll, Windows 8.1+: run-time bound */
static PFN_GetDpiForMon pGetDpiMon;
static HMODULE g_hShcore;                 /* LoadLibraryEx of shcore.dll — FreeLibrary on exit */

/* Build 4.06: used = content width of the tile field; visRows = the FULL rows the viewport
   shows (the keyboard page); scrollMax = pixels hidden below the viewport (0 = everything
   fits, no scrollbar). scrollPx lives on the Overlay — it survives a relayout but never a
   fresh session. */
typedef struct { int cw, ch, cols, rows, pw, ph, ox, oy, gap, used, visRows, scrollMax; } Layout;

/* ---- OS-version compatibility (the binaries run from Windows Vista SP2 up) ----
   The load-time import set must stay free of anything newer than Vista; every later API is
   bound at run time with a graceful fallback (the PFN_* + GetProcAddress pattern above). The
   two remaining culprits were shcore.dll's GetDpiForMonitor (8.1+) — now run-time bound — and
   the PSAPI_VERSION=2 import of K32GetProcessMemoryInfo from kernel32 (Windows 7+); the
   project now sets PSAPI_VERSION=1, so the very same call imports GetProcessMemoryInfo from
   psapi.dll, present since Windows XP. What older systems lose is deliberate and small:
   per-monitor DPI (system DPI answers instead), Store app icons and the Acrylic/Mica/DWM-
   attribute calls that fail SUCCEEDED() guards, and the Segoe MDL2 Assets glyph font. */

/* Force-inline hot helpers on MSVC (/Ob3 already inlines aggressively; __forceinline removes
   residual call sites on the filter/paint/hook paths). Clang falls back to plain inline. */
#if defined(_MSC_VER) && !defined(__clang__)
#define SC_INLINE __forceinline
#else
#define SC_INLINE inline
#endif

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
static SC_INLINE LPCWSTR CloseGlyph(void) { return OsBuild() >= 10240 ? s_glyphMdl : s_glyphPlain; }
static SC_INLINE int CloseGlyphIsMdl(void) { return OsBuild() >= 10240; }

typedef struct {
    HWND hBack, hFront;
    HMONITOR hMon;
    RECT rcWork;
    int dpi, backKind;          /* backKind: 0 alpha, 1 opaque, 2 system backdrop, 3 accent */
    ULONGLONG layoutHash;       /* exact geometry/filter inputs last computed by LayoutCompute */
    BYTE layoutValid;
    int cnt, tracking;
    Layout L;
    short list[MAX_WINDOWS];    /* position -> index into g_tile */
    short jOf[MAX_WINDOWS];     /* index into g_tile -> position, or -1 */
    RECT  tr[MAX_WINDOWS];
    BYTE  dirty[MAX_WINDOWS];
    BYTE  noThumb[MAX_WINDOWS]; /* DWM gave no thumbnail: draw the app icon centred */
    HDC hdc; HBITMAP hbm, hbmOld; int bw, bh;
    HFONT fTitle, fSmall, fSearch, fGlyph; int fontDpi;
    HGDIOBJ paintFont;                  /* last font selected into hdc (GDI hot-path cache) */
    COLORREF paintText; BYTE paintTextValid;
    HPEN penAccent, penDark;            /* cached selection ring, rebuilt with the theme */
    int penEpoch;
    int eraseEpoch;                     /* theme epoch the backdrop erase was painted for */
    HWND hTip; int tipTools;            /* one tooltip tool per tile, text via TTN_GETDISPINFO */
    /* per-dpi paint metrics (Build 3.02): one Sc() per metric per DPI change, never per tile
       per paint — PaintTile, RepaintTiles and UpdateThumbs read them straight away */
    int mDpi;
    TileMetrics tm;
    int mMy, mTileGap;
    int mSbW, mSbGap, mSbMin;           /* Build 4.06: the UseScrollbar strip's scaled sizes */
    int mSbRest;                        /* Build 4.08: the capsule's at-rest width (SB_THUMB_REST_D) */
    /* Build 4.06: vertical scroll of a scrollable layout (UseScrollbar, L.scrollMax > 0),
       in panel pixels — 0 = the grid's top. Reset at every fresh session, clamped by every
       LayoutCompute, applied to every tile rect inside LayoutCompute. */
    int scrollPx;
    /* ONE rounded clip region per panel (every tile has the same size), moved with OffsetRgn:
       no per-tile GDI object or rect array. Build 4.08: a second cache for the press-shrunk
       tile — while a press shrinks the tile every other paint still uses the full-size one,
       so one shared cache would rebuild the region on every alternating paint. */
    HRGN rgn;
    int  rgnW, rgnH, rgnR, rgnX, rgnY;
    HRGN rgnP;                          /* the press-shrunk tile's own rounded region */
    int  rgnPW, rgnPH, rgnPR, rgnPX, rgnPY;
    /* Scrollbar capsules are painted on every animation step. Keep their two HRGNs alive
       per overlay and move them instead of creating/deleting GDI regions every frame. */
    HRGN rgnSbTrack, rgnSbThumb;
    int  rgnSbTrackW, rgnSbTrackH, rgnSbTrackX, rgnSbTrackY;
    int  rgnSbThumbW, rgnSbThumbH, rgnSbThumbX, rgnSbThumbY;
    ULONGLONG gpuRegionHash;         /* region used by the non-layered DComp host for click-through gaps */
    BYTE noRegionUpdate;             /* Build 4.10: a scroll glide owns the region — one wide region at
                                        glide start, the per-tile region rebuilt at land; per-step
                                        SetWindowRgn churn was the D2D scroll flicker */
    BYTE dwmCloaked;                 /* 0xFF unknown, 0 shown, 1 cloaked — skip redundant DWMWA_CLOAK */
    /* Last geometry applied to the overlay pair by PositionOverlayPair. Avoids GetWindowRect
       on the steady Alt+Tab path when tile count and panel size are unchanged. */
    BYTE posValid;
    int  posX, posY, posW, posH;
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
    COLORREF sbThumb, sbTrack;          /* Build 4.08: the Windows 11 overlay-scrollbar capsule and,
                                           while hovered/dragged, its subtle track (pre-blended solids:
                                           GDI has no per-primitive alpha on the keyed panel DIB) */
    HBRUSH bPanel, bSel, bUnsel, bClose, bThumb;
    HBRUSH bSbThumb, bSbTrack;
} Theme;

static HINSTANCE g_hInst;
static HWND      g_hMsgWnd;
static BYTE       s_wtsRegistered;            /* pair WTSRegisterSessionNotification with teardown */
static int       g_bTiming;             /* "/timing": benchmark run, our own test windows are tiles */
static DWORD     g_dwPid;               /* our own process id, read once: CanBeTile runs for every window */
/* /timing only: where an operation's time goes. Outside a benchmark a scope is one test. */
enum { TIMED_FILTER, TIMED_PAINT, TIMED_SHAPE, TIMED_THUMBS, TIMED_CLOAK, TIMED_ENUM, TIMED_DLGINIT, TIMED_COUNT };
static LONGLONG s_timedTicks[TIMED_COUNT];
static int      s_timedCalls[TIMED_COUNT];
struct TimingScope {
    int slot;
    LARGE_INTEGER from;
    TimingScope(int s) : slot(s) { if (g_bTiming) QueryPerformanceCounter(&from); }
    ~TimingScope()
    {
        LARGE_INTEGER to;
        if (!g_bTiming) return;
        QueryPerformanceCounter(&to);
        s_timedTicks[slot] += to.QuadPart - from.QuadPart;
        s_timedCalls[slot]++;
    }
};
static HWND  g_hPrefs;                /* the Settings dialog while it is open: a finished check refreshes its label */
static HWND      s_hInfo;               /* the open info TaskDialog */
static HWND      s_hTrayDlg;            /* the open Settings or About dialog */
static int       g_fmmUser;             /* Find My Mouse spotlight radius, 96-dpi px (FmmRadius; 0 = default) */
static Settings  g_cfg;                           /* defaults ride the struct (3.08c); the INI overrides */
static WCHAR     g_szIniPath[MAX_PATH], g_szExeDir[MAX_PATH];
static NOTIFYICONDATAW g_nid;
static HICON     g_hIconNrm, g_hIconGray;   /* tray icon and its desaturated paused twin */
static int       g_bTray;
static POINT     s_trayClickPt;           /* click point retained while a possible double-click is pending */
static int       s_trayClickPending, s_trayIgnoreLeftUp;
enum {
    TRAY_FAULT_NONE = 0,
    TRAY_FAULT_KEYBOARD_HOOK,
    TRAY_FAULT_COLLECTOR,
    TRAY_FAULT_DISPLAY,
    TRAY_FAULT_OVERLAY,
    TRAY_FAULT_KEYBOARD_MISSED
};
static int       g_iTrayFault;        /* precise cause of the gray icon; pause remains a separate setting */
static int       g_bCollectorAttempted;
static UINT      g_uTaskbarCreated;
static PFN_SwitchToThisWindow pSwitchToThisWindow;
static PFN_SetWCA pSetWCA;
static PFN_InternalGetWindowText pIntTitle;   /* user32, undocumented but stable since NT: message-free caption */
static PFN_GetAppUserModelId pGetAumidProc;   /* kernel32: AUMID of a packaged process */

static volatile LONG g_bVisible;
static int       g_iSelected, g_iHot, g_bHotX, g_iActiveMon, g_bBigIcons, g_nRefresh;
static int       s_wheelPin = -1;      /* Build 4.02: tile the wheel last anchored at (-1 none).
                                          While the pointer rests on it the wheel owns the selection:
                                          hover may not drag the ring back (the old handler re-anchored
                                          to the hovered tile on EVERY wheel message, so the ring could
                                          never walk past that tile's neighbour). Cleared when the panel
                                          hides, the pointer moves elsewhere or the tile set rebuilds. */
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
    DWORD  pid;                         /* prevent a reused HWND receiving another process's icon */
    int    need, tOk, ownIcon, aumidMiss, iconTimed;
    BYTE   valid;                       /* FetchOne confirmed HWND+PID before reading remote state */
    WCHAR  title[MAX_TITLE];
    HICON  icon;
    BYTE   vd;                         /* 0 query failed / API absent, else VD_CURRENT/VD_OTHER */
    BYTE   vdOk;                       /* the desktop id came with it */
    GUID   vdId;
    BYTE   cloak;                      /* 0 uncloaked, 1 = DWM_CLOAKED_APP, 2 = shell/inherited,
                                          0xFF not fetched or query failed (retry while unknown) */
} FetchRes;

/* ---- window cache: heap, grown on demand to the real window count (Build 2.05) ----
   g_win and its FastCollect rebuild buffer used to be fixed MAX_WINDOWS arrays (~560 KB of
   always-resident statics for a machine with twenty windows open). Both now grow lazily —
   start at 64, double up to MAX_WINDOWS, aligned 64 so the cache-line walk the snapshot does
   on x64/ARM64 keeps its alignment — and the collector's fetch scratch grows the same way.
   Capacity never shrinks mid-session (no realloc on the hot path); FreeWinCache returns it
   all at shutdown. */
static WinInfo*  g_win;                 /* _aligned_malloc(64): the base stays 64-aligned on x64/ARM64 */
static WinInfo*  s_nwScratch;           /* FastCollect's rebuild buffer, same capacity as g_win */
static FetchRes* s_resScratch;          /* CollectStep's fetch buffer, grows with the work list */
static int       g_capWin, s_capRes;
/* Build 4.04: the DWM thumbnails left WinInfo. One pool sized capWin × REAL overlay slots:
   WinThumbs(wi)[s] is window wi's registration on overlay s, WinThumbRc(wi)[s] its parked
   destination rect. Typical sessions ran 1–2 overlays, so this replaces sixteen handle+rect
   pairs per window with two. Slots only ever GROW (no shrink churn): a topology change that
   needs more overlays releases every registration first and then widens the pool. */
static HTHUMBNAIL* s_thumbs;
static RECT*       s_thumbRc;
static int         s_thumbPer = 1;
static SC_INLINE HTHUMBNAIL* WinThumbs(int wi)   { return s_thumbs  + (SIZE_T)wi * (SIZE_T)s_thumbPer; }
static SC_INLINE RECT*       WinThumbRc(int wi)  { return s_thumbRc + (SIZE_T)wi * (SIZE_T)s_thumbPer; }
static int       g_tile[MAX_WINDOWS];


/* grow the cache + rebuild buffer to hold n entries (max MAX_WINDOWS); the callers hold
   g_csWin or run before the collector starts, so the realloc never races a reader */
static void EnsureWinCap(int n)
{
    int nc;
    if (n <= g_capWin) return;
    nc = g_capWin ? g_capWin << 1 : 64;
    while (nc < n) nc *= 2;
    if (nc > MAX_WINDOWS) nc = MAX_WINDOWS;
    {                                             /* temporaries: a failed realloc must never drop the old block */
        WinInfo* a = (WinInfo*)_aligned_realloc(g_win, sizeof(WinInfo) * (size_t)nc, 64);
        WinInfo* b;
        HTHUMBNAIL* t;
        RECT* rc;
        if (a) g_win = a;
        else return;                              /* old buffers stay valid at the old capacity */
        b = (WinInfo*)_aligned_realloc(s_nwScratch, sizeof(WinInfo) * (size_t)nc, 64);
        if (!b) return;
        s_nwScratch = b;
        /* the thumbnail pool rides the same growth: capacity only moves when all four buffers did.
           HeapReAlloc does not accept NULL (unlike realloc), and new slots must be empty */
        {
            size_t cbT = sizeof(HTHUMBNAIL) * (size_t)nc * (size_t)s_thumbPer;
            size_t cbR = sizeof(RECT) * (size_t)nc * (size_t)s_thumbPer;
            t = (HTHUMBNAIL*)(s_thumbs ? HeapReAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, s_thumbs, cbT) : HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, cbT));
            if (!t) return;
            s_thumbs = t;
            rc = (RECT*)(s_thumbRc ? HeapReAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, s_thumbRc, cbR) : HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, cbR));
            if (!rc) return;
            s_thumbRc = rc;
        }
        g_capWin = nc;
    }
}

static void EnsureResCap(int n)
{
    int nc;
    if (n <= s_capRes) return;
    nc = s_capRes ? s_capRes << 1 : 64;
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
/* Search caches (folded needle + "Search: …" label). LangReload clears the ready flags. */
static WCHAR     s_searchNeedle[MAX_SEARCH];
static WCHAR     s_searchFold[MAX_SEARCH];
static int       s_searchNeedleReady;
static int       s_searchFoldLen;
static WCHAR     s_searchLabel[MAX_SEARCH + 288];
static WCHAR     s_labelNeedle[MAX_SEARCH];
static int       s_searchLabelReady;
static POINT     g_ptMouse;
static Theme     g_th;
static int       g_themeEpoch;          /* bumped by BuildTheme: pens tied to the epoch */
/* ---- ALT-down pre-paint stamp (Build 3.02) ----
   After a full chrome paint (pre-paint or show) the fingerprint of every input the frame
   depends on is stored here; a later layout whose fingerprint still matches skips its paint.
   All fields are UI-thread only (both writers run on the message pump). */
static ULONGLONG g_preHash;             /* PaintHash() of the frame currently held by the DIBs */
static DWORD     g_preTick;             /* when that frame was painted (PREPAINT_TTL_MS window) */
static BYTE      g_preValid;            /* a stamped frame is standing by at all */
static int       g_sysLight, g_sysHc, g_sysCp;   /* the system theme BuildTheme saw: a change is detected at every show */
static COLORREF  g_sysAcc1, g_sysAcc2;
static HBRUSH    g_brKey;
static int       g_pressP = -1, g_pressX, g_pressA;
static int       g_themeDirty = 1;      /* rebuild the theme at the next show */
static int       g_bAltShown;           /* panel was opened by the Alt+Tab hotkey */
static HWND      g_hFgAtShow;           /* foreground window when the tray opened the panel */
static HKL       g_hklShow;             /* Build 3.06: the foreground thread's keyboard layout when the
                                           panel opened. With the panel up, the foreground window is
                                           ours, so KeyChar must not ask OUR thread for the layout:
                                           Windows layouts are per-thread, and the search box would
                                           silently map characters with a different alphabet than the
                                           one the user was typing in. Captured at show, reset at hide. */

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
static volatile LONG g_prePaintQ;                /* a WM_APP_PREPAINT is already queued */
static int s_tipNext, s_tipTarget;                /* UI-thread cursor for low-priority tooltip setup */
static HWINEVENTHOOK g_hWinEvtD, g_hWinEvtN;     /* destroy / name-change watchers, registered while visible */
static WinIdent  g_pressId;                     /* the pressed tile's window: actions bind to identity */
static WinIdent  g_fsReq;                       /* UI → collector: capture this fullscreen foreground */
static WinIdent  g_fsId;                        /* identity of the cached frame */
static HBITMAP   g_fsHbm;                       /* the frame itself: a small 32-bpp DIB section */
static UINT      g_fsGen;                       /* bumped on every frame capture/drop: keys the D2D bitmap */
static D2dOverlayState s_panelD2d;             /* shared DC target for the D2D-DC renderer */
static BYTE      s_panelD2dOff;                 /* the D2D-DC renderer failed once: GDI carries the session */
static D2dGpuPanelState s_panelGpu[MAX_MONITORS]; /* per-monitor DComp swapchain/visual; shared D2D context */
static BYTE      s_panelGpuOff;                 /* GPU backend failed: use D2D-DC, then GDI */
static BYTE      s_panelGpuRelayoutPending;    /* coalesced post-failure rebuild after the current paint/lock */
static BYTE      s_panelGpuHostsPending;       /* NOREDIRECTIONBITMAP HWNDs must be recreated for a layered fallback */
static BYTE      s_panelGpuRetryCount;         /* short, bounded retries while DWM exposes the host */
static void*     g_fsBits;                      /* frame painter reads under g_csWin; the D2D tile bitmap cache keys on it */
static UINT      g_fsEpoch;                     /* invalidates an in-flight collector capture at session end */
static int       g_fsW, g_fsH;
#define FS_FRAME_MAX_W  480                     /* cached frame width cap: ≈ 500 KB of resident memory */

/* Build 4.12: foreign-desktop snapshot cache (one PrintWindow DIB per VD_OTHER window).
   PW_RENDERFULLCONTENT (Windows 8.1+, value from winuser.h) makes DWM hand over the window's
   real rendered surface — including DirectX content and windows that never answer WM_PRINT —
   which is exactly what a shell-cloaked window needs. The flag is guarded like the cloak
   values above so an older SDK cannot break the build. */
#ifndef PW_RENDERFULLCONTENT
#define PW_RENDERFULLCONTENT 0x00000002
#endif
#define SNAP_MAX_W      640                     /* snapshot caps: ≈ 1 MB per window (2 × the
                                                   fullscreen frame, sized for 200 % dpi tiles) */
#define SNAP_MAX_H      400
#define SNAP_PER_PASS   2                       /* captures per collector wake (budgeted like
                                                   IconPixelsEnsure's four conversions) */
#define SNAP_MAX_TRIES  3                       /* failed/black attempts before a source is
                                                   parked on the icon fallback for the session */
#define SNAP_FLAT_SPREAD  12                    /* max per-channel spread over the 64 spread
                                                   samples for a commit to count as a splash
                                                   frame (one flat colour behind a small glyph) */
#define SNAP_FLAT_MAX_TRIES 6                   /* splash refreshes before the snapshot is
                                                   accepted as the window's real look */
#define SNAP_FLAT_RETRY_MS 1500                 /* pacing between splash refreshes of one window */
#define SNAP_HIDDEN_POLL_MS 2000                /* collector cadence while the panel is hidden and
                                                   snapshot work (fresh captures, splash refreshes)
                                                   is still capturable — previews warm up and splashes
                                                   resolve without a single Alt press; drains to the
                                                   old INFINITE sleep as soon as no work remains */
static DWORD     s_snapSer;                     /* bumped on every capture commit: keys the D2D
                                                   upload cache (pointer alone is not enough —
                                                   DibDiscard recycles addresses into the pool) */
static UINT      s_snapEpoch;                   /* invalidates an in-flight snapshot capture at
                                                   session end, same role as g_fsEpoch */
static volatile LONG s_snapPending = 1;         /* captureable snapshot work exists (collector
                                                   thread writes it each pass, its own wait reads
                                                   it; SnapFreeAll clears it at session end): while
                                                   set, the hidden collector polls every
                                                   SNAP_HIDDEN_POLL_MS instead of sleeping forever */
static PFN_IsHungAppWindow pIsHungAppWindow;

/* the UseScrollbar strip's drag/hover owners (Build 4.06/4.08): the overlay whose strip holds a
   pressed thumb drag and the one whose strip the pointer is over — ScrollbarStripHot widens the
   capsule while either is set, so both must exist before D2dThemeScrollbar's first use */
static Overlay* s_sbDragO;
static Overlay* s_sbHotO;
/* Build 4.04: the drag-to-monitor gesture is live (press moved past the system drag threshold).
   Declared up here because TilePressedIndex (the press-shrink paint state) reads it. */
static int   s_dragActive;
static Overlay* s_dragSrc;              /* Build 4.10: the panel the drag started on (the LL hook's
                                           drop path resolves the target from it) */
static int   s_dropDone;                /* Build 4.10: the drop ran once (panel UP or the hook's) */
static volatile LONG s_dragUpQ;         /* Build 4.10: one WM_APP_DRAGUP drop may wait in the queue */

/* collector thread: titles/icons/exe are fetched off the critical path */
static CRITICAL_SECTION g_csWin;
static HANDLE    g_hColThread, g_hColWake;
static BYTE      s_colDetached;              /* collector outlived bounded shutdown join; scratch stays valid */
static volatile LONG g_bRun = 1;
static volatile LONG g_bShuttingDown;
static volatile LONG g_colGen = 1;      /* bumped before every snapshot: titles fetched under an older generation are refreshed */

static TrPair    g_tr[MAX_TR];
static int       g_cTr;                           /* entries loaded, sorted by eng */

/* state shared with the keyboard hook (read from the LL callback, written from UI) */
static volatile LONG g_hkActive, g_hkSearch, g_hkMenu, g_hkAlt, g_hkAteUp;
static int g_showExcl;                /* Build 4.35: Shift held while panel open → list excluded tiles in gray */
static volatile LONG g_hkAltMask;       /* bit 0 = left Alt, bit 1 = right Alt */
static volatile LONG g_hkAteVk;         /* exact Alt side whose up the hook swallowed */
                                  /* g_hkAteUp: our hook consumed an Alt-up the system never saw */
static int AltPhysicallyDown(void);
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
static SESSION_STATE g_sessionBase;
static BYTE s_maskMods;                   /* swallowed a key of this chord: mask the modifier release */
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
static void BuildOverlaySlots(int withBackdrop);
static void EnsureMonitorTopology(void);
static void PanelRebuildLayout(int withBackdrop, int retile);
static void LayoutOverlay(Overlay* o);
static void OverlaySetCloak(Overlay* o, BOOL cloak);
static void PrepareBackdrop(Overlay* o);           /* per-show backdrop tweaks (the helper calls it) */
static int  CreateOverlayWindows(Overlay* o);       /* recreate GPU hosts as proper layered HWNDs on fallback */
static void ShowSwitcher(int dir, int how);
static void RenderFull(Overlay* o);
static LPCWSTR FmmRendererName(void);
static void AboutRendererRefresh(void);
static void FsFrameCapture(void);                 /* collector's fullscreen frame step */
static void SnapFreeAll(void);                    /* Build 4.12: foreign-desktop snapshot wipe (session end) */
static BOOL SnapDraw(HDC hdc, const RECT* br, const WinInfo* w);   /* paint one snapshot */
static int  SnapCapturePass(void);                /* collector: budgeted PrintWindow captures */
static HBITMAP DibAcquire(int w, int h, void** bits);   /* shared 32-bpp DIB pool (Build 2.05) */
static void DibRelease(HBITMAP hbm);
static void DibDiscard(HBITMAP hbm);
static void DibPoolAge(int all);
static void EnsureWinCap(int n);                  /* window cache grows to the real window count */
static void FreeWinCache(void);
static void ClearThumbs(WinInfo* w);
static int  TaskbarEdgeFor(int m);                /* which edge of a monitor hosts its taskbar */
static int  ActiveMonitorIndex(void);             /* cursor/foreground monitor: pre-paint and show share it */
static void MouseHookUpdate(void);                /* one WH_MOUSE_LL for FMM tracking + shake */
static void ShakeMove(const MSLLHOOKSTRUCT* m);   /* shake detector: one observed move tick */
static void ShakeArmTick(void);                   /* arm the shake detector on input silence */
static void ShakeReset(void);
static void ShakeTimerSync(void);                 /* run the idle poll only while the shake feature can fire */
static int  TileVdTag(const WinInfo* w);          /* does this tile carry the "Desktop N" strip */
static HICON TileIcon(const WinInfo* w);
static LPCWSTR TileTitle(const WinInfo* w);
static int  TileTitleLen(const WinInfo* w);
static void PaintTile(Overlay* o, int j, int clear, int pressedP);
static void VdLabelCacheClear(void);              /* 4.18: Desktop-N string cache (LangReload) */
static LPCWSTR VdLabel(int ordinal, int* outLen);
static int  PanelUseD2D(void);
static int  PanelUseGpuD2D(void);
static void PanelGdiShape(Overlay* o, const RECT* dirty, int nDirty);
static void PanelGpuFail(void);
static void PanelGpuRebuildFallbackHosts(void);
static void GpuRearm(int event);                    /* give Direct2D/GPU another chance after a fallback */
static int  PanelGpuSetInputRegion(Overlay* o);
static int  PaintPanelGpu(Overlay* o);
static void PanelGpuPresentPending(int retry);
static void PanelGpuScheduleVisiblePresent(void);
static void PaintBandD2D(Overlay* o, RECT* band);
static void PaintChromeFull(Overlay* o);
static LPCWSTR PanelEmptyMsg(void);                /* the empty-panel text, shared by all three painters */
static int  D2dScenePrep(Overlay* o, D2dTheme* th, LPCWSTR* empty);
static int  D2dDirtyPrep(Overlay* o, D2dTheme* th, const RECT* d, int nd, WCHAR* band, LPCWSTR* label);
static void RenderSearchBand(Overlay* o, RECT* band);
static void PaintChromeDirty(Overlay* o, const int* ps, int n);
static void RequestTooltipUpdate(void);
static void ScrollDragEnd(void);
static void RepaintDirtyTiles(void);
static void SnapForeignTransition(WinInfo* w, int was, int now);
static void RepaintTiles(const int* ps, int n);   /* repaint tile positions, one blit per overlay */
static void OverlayMetrics(Overlay* o);           /* per-dpi paint metrics, cached on the overlay */
static void PaintSelectFont(Overlay* o, HFONT font);
static void PaintTextColor(Overlay* o, COLORREF color);
static ULONGLONG LayoutInputHash(const Overlay* o);
static void LayoutCompute(Overlay* o);             /* pure half of a relayout (show + pre-paint share it) */
static void ScrollbarRects(const Overlay* o, RECT* track, RECT* thumb);   /* Build 4.06: the UseScrollbar strip */
static int  ScrollbarHit(const Overlay* o, int x, int y);          /* press inside the scrollbar strip */
static void ScrollbarDrawRects(const Overlay* o, RECT* track, RECT* thumb);  /* Build 4.08: the Win11 capsule draw geometry */
static int  ScrollbarStripHot(const Overlay* o);                   /* Build 4.08: pointer on the strip / drag in flight */
static void ScrollbarPaintGdi(Overlay* o, HDC hdc, int clear);     /* Build 4.08: the strip's GDI painter */
static void ScrollbarRepaint(Overlay* o);                          /* Build 4.08: repaint just the strip */
static int  TilePressedIndex(void);                                /* Build 4.08: the tile a press holds down */
static void PanelScrollTo(Overlay* o, int px);                     /* scroll one panel's viewport */
static void PanelEnsureVisible(int p);             /* keep the selected tile inside the viewport */
static void TileRgnsFree(Overlay* o);
static LPCWSTR MakeSearchLabel(WCHAR* buf);        /* "Search: …" band text, NULL when empty */
static void TraySetFault(int fault);
static void TrayShowMenu(HWND hWnd, const POINT* pt);
static void TrayCancelClick(void);
enum { WIN_INDEX_MAP_N = 512 };                  /* power-of-two, at least 2× MAX_WINDOWS */
static unsigned WinIndexMapSlot(HWND h);
static unsigned PidIndexMapSlot(DWORD pid);         /* open-addressed PID→entry map */
static void WinIndexMapBuild(int* map);             /* open-addressed HWND→index map (caller holds g_csWin) */
static int  WinIndexMapFind(const int* map, HWND h); /* lookup in a map built under g_csWin */
static ULONGLONG PaintHash(void);                  /* fingerprint of everything a chrome paint depends on */
static void PaintStamp(void);                      /* remember the fingerprint after a full chrome paint */
static int  PaintHit(void);                        /* the pre-painted frame already holds this exact state */
static int  TabQueued(void);                       /* a WM_APP_HOTKEY (Tab) is already in this queue */
static void PrePaintIdle(void);                    /* ALT-down: paint the chrome off-screen while Alt travels */
static void RequestPrePaint(void);                 /* coalesced re-paint after the collector's burst */
static void PanelGpuSlotFree(int slot);            /* frees one GPU slot and invalidates its paint stamp */
static void PanelGpuAge(void);                     /* watchdog: return swapchains idle past 15 s to the GPU */
static void GpuStampSync(void);                    /* stamp every warm GPU surface with the current fingerprint */
static void GpuStampInvalidate(int slot);          /* a slot's surface died: its frame cannot be reused */
static int  GpuPaintHit(const Overlay* o);         /* the warm GPU surface already holds exactly this frame */
static void* IconPixelsMake(HICON h, int px);      /* one HICON → premultiplied px × px block */
static void  IconPixelsFree(void* px);             /* the block is plain heap: no GDI/COM object inside */
static int   AudioTick(void);                      /* collector: WASAPI peaks → per-window audio badges */
static void  AudioShutdown(void);                  /* collector apartment teardown (same thread as creation) */
static int   IconPixelsEnsure(void);               /* collector: budgeted pixel conversions for tile icons */
static void GamepadRegister(void);                /* RawInput sink on the message window */
static void GamepadShutdown(void);
static void GamepadDeviceRemove(HANDLE hDev);     /* WM_INPUT_DEVICE_CHANGE: release HID cache */
static void GamepadInput(const RAWINPUT* ri, const BYTE* report, UINT reportBytes); /* WM_INPUT HID report */
static void RawInputDispatch(const RAWINPUT* ri, UINT cb);
static void GamepadNav(int dir);

/* Scale a design-pixel length by the monitor DPI. MulDiv's 64-bit intermediate is not needed:
   every input is bounded (<= ~500 dp, dpi <= 480), so one 32-bit imul plus a rounded division
   is exact — a single instruction sequence on x86, x64 and ARM64, no library call. */

static LARGE_INTEGER g_perfQpf;                    /* QPC frequency (Find My Mouse timing), read once */
/* ---- i18n ---- */
static int LangCodeValid(LPCWSTR code);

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
        WCHAR code[8];
        if (n < 2 || n > 6 || *pCount >= MAX_LANGS) continue;
        lstrcpynW(code, p + 5, n + 1);
        if (!LangCodeValid(code)) continue;
        lstrcpynW(codes[*pCount], code, ARRAYSIZE(codes[*pCount]));
        (*pCount)++;
    } while (FindNextFileW(h, &fd));
    FindClose(h);
}

/* Catalogue identifiers are filename fragments, not paths. Keep the accepted alphabet
   deliberately small so a malformed Settings\Language value cannot escape the executable
   directory when LangReload builds the catalogue path. The current catalogues use two-letter
   codes; 2–6 ASCII letters with internal hyphens keeps room for regional codes. */
static int LangCodeValid(LPCWSTR code)
{
    int i, n;
    if (!code || (n = lstrlenW(code)) < 2 || n > 6 || code[0] == L'-' || code[n - 1] == L'-') return 0;
    for (i = 0; i < n; i++) {
        WCHAR c = code[i];
        if (!((c >= L'a' && c <= L'z') || (c >= L'A' && c <= L'Z') ||
              (c == L'-' && i > 0 && code[i - 1] != L'-' && i + 1 < n))) return 0;
    }
    return 1;
}

/* Tr() results are also used as wnsprintfW format strings at four call sites. Catalogue
   content is editable and must never be allowed to introduce a new conversion (notably %n),
   remove an expected argument, or change its type. The shipped templates use only %s and %d.
   Reject the whole translation entry on any mismatch; the English key is the safe fallback. */
static int LangFormatMatches(LPCWSTR eng, LPCWSTR tr)
{
    const WCHAR* e = eng;
    const WCHAR* t = tr;
    for (;;) {
        e = wcschr(e, L'%');
        if (!e) return wcschr(t, L'%') == NULL;
        if (e[1] != L's' && e[1] != L'd') return 0;
        t = wcschr(t, L'%');
        if (!t || t[1] != e[1]) return 0;
        e += 2;
        t += 2;
    }
}

static int __cdecl TrCompare(const void* a, const void* b)
{
    return wcscmp(((const TrPair*)a)->eng, ((const TrPair*)b)->eng);
}

static void LangReload(void)
{
    WCHAR lang[16] = L"", path[MAX_PATH];
    static WCHAR buf[16384];                        /* g_tr points into it until the next reload */
    WCHAR* p;
    WCHAR* next;
    g_cTr = 0;
    VdLabelCacheClear();                              /* 4.18: Desktop-N strings follow the UI language */
    s_searchLabelReady = 0;                           /* "Search: …" carries a translated prefix */
    s_searchNeedleReady = 0;
    if (!lstrcmpiW(g_cfg.lang, L"en")) return;
    if (g_cfg.lang[0] && lstrcmpiW(g_cfg.lang, L"auto"))
        lstrcpynW(lang, g_cfg.lang, 16);
    else {
        switch (PRIMARYLANGID(GetUserDefaultUILanguage())) {
        case LANG_SPANISH:    lstrcpyW(lang, L"es"); break;
        case LANG_FRENCH:     lstrcpyW(lang, L"fr"); break;
        case LANG_GERMAN:     lstrcpyW(lang, L"de"); break;
        case LANG_ITALIAN:    lstrcpyW(lang, L"it"); break;
        case LANG_PORTUGUESE: lstrcpyW(lang, SUBLANGID(GetUserDefaultUILanguage()) == SUBLANG_PORTUGUESE_BRAZILIAN ? L"pt-BR" : L"pt"); break;
        case LANG_DUTCH:      lstrcpyW(lang, L"nl"); break;
        case LANG_RUSSIAN:    lstrcpyW(lang, L"ru"); break;
        case LANG_JAPANESE:   lstrcpyW(lang, L"ja"); break;
        case LANG_KOREAN:     lstrcpyW(lang, L"ko"); break;
        case LANG_CHINESE: {                          /* Taiwan, Hong Kong and Macau write Traditional */
            WORD sl = SUBLANGID(GetUserDefaultUILanguage());
            lstrcpyW(lang, sl == SUBLANG_CHINESE_TRADITIONAL || sl == SUBLANG_CHINESE_HONGKONG || sl == SUBLANG_CHINESE_MACAU ? L"zh-TW" : L"zh");
            break;
        }
        case LANG_POLISH:     lstrcpyW(lang, L"pl"); break;
        case LANG_UKRAINIAN:  lstrcpyW(lang, L"uk"); break;
        }
    }
    if (!LangCodeValid(lang)) return;
    /* Fixed format: never lstrcatW onto a PathCombineW result near MAX_PATH. */
    for (;;) {
        if (wnsprintfW(path, MAX_PATH, L"%s\\4Tab-%s.ini", g_szExeDir, lang) < 0) return;
        if (GetPrivateProfileSectionW(L"UI", buf, 16384, path)) break;
        if (lang[0] && lang[1] && lang[2] == L'-') lang[2] = 0;   /* no pt-BR / zh-TW file: the base one */
        else return;
    }
    for (p = buf; *p && g_cTr < MAX_TR; p = next) {
        WCHAR* eq;
        next = p + lstrlenW(p) + 1;                  /* before the line is split at '=' */
        eq = wcschr(p, L'=');
        if (!eq || eq == p) continue;
        *eq = 0;
        /* the sizes ride the struct (3.08b): a hardcoded 128 here used to truncate the four
           160-191-char tooltip keys at load, and Tr() then never matched them again */
        if (!LangFormatMatches(p, eq + 1)) continue;
        g_tr[g_cTr].eng = p;
        g_tr[g_cTr].tr = eq + 1;
        g_cTr++;
    }
    qsort(g_tr, (size_t)g_cTr, sizeof(g_tr[0]), TrCompare);   /* Tr() runs per tile: binary search */
}

static LPCWSTR Tr(LPCWSTR eng)
{
    TrPair key = { eng, NULL };
    const TrPair* hit = g_cTr ? (const TrPair*)bsearch(&key, g_tr, (size_t)g_cTr, sizeof(g_tr[0]), TrCompare) : NULL;
    return hit ? hit->tr : eng;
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

/* puts the English keys back on a translated dialog, so Apply can switch from one language to
   another without reopening it (call with the OLD catalogue still loaded) */
static void LangRevert(HWND hDlg)
{
    WCHAR t[256];
    HWND c = hDlg;
    int i;
    do {
        if (GetWindowTextW(c, t, 256) > 0)
            for (i = 0; i < g_cTr; i++)
                if (!wcscmp(g_tr[i].tr, t)) { SetWindowTextW(c, g_tr[i].eng); break; }
        c = c == hDlg ? GetWindow(hDlg, GW_CHILD) : GetWindow(c, GW_HWNDNEXT);
    } while (c);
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
    /* Build 4.07: the defaults below reproduce the native Windows 11 switcher — the panel
       follows the foreground window's monitor, the one panel lists every window, tiles keep
       the Windows 11 size behind a vertical scrollbar, the backdrop is acrylic and Win+Tab
       keeps Task View. A key present in the user's INI still wins over any of these. */
    g_cfg.showOnAllMonitors = IniInt(L"ShowOnAllMonitors", 0, 1);
    g_cfg.activeIsCursor    = IniInt(L"ActiveIsCursor", 0, 1);
    g_cfg.onlyOnThisMonitor = IniInt(L"OnlyOnThisMonitor", 0, 1);
    g_cfg.useScrollbar      = IniInt(L"UseScrollbar", 1, 1);   /* Build 4.07 default: Windows 11 tiles + scroll */
    g_cfg.startWithWindows  = IniInt(L"StartWithWindows", 0, 1);
    g_cfg.background        = IniInt(L"Background", 1, 2);
    g_cfg.colours           = IniInt(L"Colours", 0, 2);
    g_cfg.updates           = IniInt(L"UpdateCheck", 1, 1);
    g_cfg.findMouse         = IniInt(L"FindMyMouse", 0, 1);
    g_cfg.selectOnHover     = IniInt(L"SelectOnHover", 0, 1);  /* Build 4.08 default: Windows 11 never selects on hover */
    g_cfg.replaceWinTab     = IniInt(L"ReplaceWinTab", 0, 1);
    g_cfg.fullFrames        = IniInt(L"FullscreenFrames", 0, 1);   /* opt-in: resident frame of a fullscreen foreground */
    g_cfg.findShake         = IniInt(L"FindShake", 1, 1);          /* PowerToys' other activation: shake the mouse */
    g_cfg.vdMode            = IniInt(L"VirtualDesktops", 0, 1);    /* 0 = current desktop only, like Windows 11's Alt+Tab */
    g_cfg.panelAnchor       = IniInt(L"PanelAnchor", 0, 1);        /* 1 = pin the panel opposite the taskbar */
    g_cfg.fmmD2D            = IniInt(L"UseDirect2D", 1, 1);         /* Direct2D default; missing key => on */
    g_cfg.useWinAltTabFs    = IniInt(L"UseWinAltTabFs", 0, 1);      /* Build 4.35: native Alt-Tab in FS games */
    g_fmmUser               = IniInt(L"FmmRadius", 0, 600);        /* 0 = PowerToys' default spotlight size */
    GetPrivateProfileStringW(L"Settings", L"Language", L"auto", g_cfg.lang, 16, g_szIniPath);
}

static void TaskInfo(HWND owner, LPCWSTR text);

/* the raw value of one key inside a [section] buffer as GetPrivateProfileSectionW laid it out
   ("key=value" strings, NUL separated, the section ends with an empty string). Case-insensitive
   key match, the value runs to the string's end; a missing key returns NULL. */
static LPCWSTR IniSectionFind(const WCHAR* sec, LPCWSTR key)
{
    size_t n;
    if (!sec) return NULL;
    n = lstrlenW(key);
    while (*sec) {
        const WCHAR* eq = wcschr(sec, L'=');
        if (eq && (size_t)(eq - sec) == n && !_wcsnicmp(sec, key, n)) return eq + 1;
        sec += lstrlenW(sec) + 1;
    }
    return NULL;
}

static void SaveSettings(void)
{
    WCHAR sec[8192], b[16];
    int ok = 1;
    if (g_bTiming) return;                            /* a benchmark changes nothing */
    /* One section read, then only the keys whose stored text differs. Apply/OK/Cancel used to
       rewrite all 18 values unconditionally — 18 open-write-flush cycles over 4Tab.ini, which
       real-time antivirus scanning turns into the dominant cost of every Apply. The write keeps
       WritePrivateProfileString's merge semantics: unknown keys and comments in the user's INI
       are still untouched. A value stored in a non-canonical spelling (" 1", "+1") is rewritten
       once into the canonical decimal and is stable from then on. */
    GetPrivateProfileSectionW(L"Settings", sec, (DWORD)(sizeof(sec) / sizeof(sec[0])), g_szIniPath);
#define WINT(k,v) { LPCWSTR cur_; wnsprintfW(b, 16, L"%d", (int)(v)); \
                    cur_ = IniSectionFind(sec, k); \
                    if (!cur_ || lstrcmpW(cur_, b) != 0) \
                        ok &= WritePrivateProfileStringW(L"Settings", k, b, g_szIniPath) != 0; }
    WINT(L"ShowOnAllMonitors", g_cfg.showOnAllMonitors);
    WINT(L"ActiveIsCursor",    g_cfg.activeIsCursor);
    WINT(L"OnlyOnThisMonitor", g_cfg.onlyOnThisMonitor);
    WINT(L"UseScrollbar",      g_cfg.useScrollbar);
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
    WINT(L"UseDirect2D",       g_cfg.fmmD2D);
    WINT(L"UseWinAltTabFs",    g_cfg.useWinAltTabFs);
#undef WINT
    {
        LPCWSTR want = g_cfg.lang[0] ? g_cfg.lang : L"auto";
        LPCWSTR cur = IniSectionFind(sec, L"Language");
        if (!cur || lstrcmpW(cur, want) != 0)
            ok &= WritePrivateProfileStringW(L"Settings", L"Language", want, g_szIniPath) != 0;
    }
    /* DirectCompositionPanel removed: GPU-resident DComp is the default path whenever UseDirect2D is on. */
    if (!ok) TaskInfo(g_hPrefs ? g_hPrefs : g_hMsgWnd, Tr(L"Settings could not be saved. Check that 4Tab.ini and its folder are not read-only."));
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
    DWORD cbValue = 0, cbBuf = sizeof(buf);
    /* RegGetValueW requires pcbData when pvData is NULL, even though only existence matters. */
    if (RegGetValueW(HKEY_CURRENT_USER, RUN_KEY, APP_NAME, RRF_RT_REG_SZ, NULL, NULL, &cbValue) != ERROR_SUCCESS)
        return 0;
    if (RegGetValueW(HKEY_CURRENT_USER, STARTUP_APPROVED_KEY, APP_NAME, RRF_RT_REG_BINARY, NULL, buf, &cbBuf) == ERROR_SUCCESS
        && cbBuf >= 1 && (buf[0] & 1))
        return 0;                                     /* odd first byte: disabled in Task Manager */
    return 1;
}

static void ApplyAutostart(int on)
{
    HKEY k;
    if (g_bTiming) return;                            /* a benchmark changes nothing */
    if (RegOpenKeyExW(HKEY_CURRENT_USER, RUN_KEY, 0, KEY_SET_VALUE, &k) != ERROR_SUCCESS) return;
    if (on) {
        WCHAR path[MAX_PATH + 3];
        DWORD cch = GetModuleFileNameW(NULL, path + 1, MAX_PATH);
        LONG rc;
        if (!cch || cch >= MAX_PATH) {                 /* do not concatenate onto a truncated path */
            RegCloseKey(k);
            return;
        }
        path[0] = L'"';
        path[cch + 1] = L'"';
        path[cch + 2] = 0;
        rc = RegSetValueExW(k, APP_NAME, 0, REG_SZ, (BYTE*)path, (DWORD)((cch + 3) * sizeof(WCHAR)));
        RegCloseKey(k);
        if (rc != ERROR_SUCCESS) return;              /* do not persist a preference the registry rejected */
        ClearStartupApproved();                       /* re-enable if Task Manager had disabled it */
    } else {
        LONG rc = RegDeleteValueW(k, APP_NAME);
        RegCloseKey(k);
        if (rc != ERROR_SUCCESS && rc != ERROR_FILE_NOT_FOUND) return;
        ClearStartupApproved();
    }
    g_cfg.startWithWindows = on;
    if (!g_hPrefs) SaveSettings();                /* the open dialog saves once, on Apply / OK / Cancel */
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
#define DIB_POOL_SLOTS 16
#define DIB_POOL_KEEP  (8u * 1024 * 1024)         /* free (unused) bytes kept resident — enough for one warm panel reuse, not a multi-size museum */
#define DIB_IDLE_MS    12000                      /* free surface idle this long is deleted (was 20 s) */
static DibSlot s_dib[DIB_POOL_SLOTS];
static SRWLOCK s_dibLock = SRWLOCK_INIT;

static ULONGLONG DibFreeBytes(void)               /* lock held */
{
    ULONGLONG b = 0;
    int i;
    for (i = 0; i < DIB_POOL_SLOTS; i++)
        if (s_dib[i].hbm && !s_dib[i].used)
            b += ((ULONGLONG)(unsigned)s_dib[i].w * (unsigned)s_dib[i].h) << 2;
    return b;
}

static HBITMAP DibAcquire(int w, int h, void** bits)
{
    BITMAPINFO bi;
    HBITMAP hbm, fresh;
    void* p = NULL;
    int i, slot = -1;
    if (bits) *bits = NULL;
    if (w <= 0 || h <= 0) return NULL;

    /* Warm hit: only the short table lookup is inside the shared lock. Creating a DIB can
       fault/allocate pages and used to hold up the other thread (UI vs collector) for that
       entire call. */
    AcquireSRWLockExclusive(&s_dibLock);
    for (i = 0; i < DIB_POOL_SLOTS; i++)
        if (s_dib[i].hbm && !s_dib[i].used && s_dib[i].w == w && s_dib[i].h == h) {
            s_dib[i].used = 1;
            if (bits) *bits = s_dib[i].bits;
            hbm = s_dib[i].hbm;
            ReleaseSRWLockExclusive(&s_dibLock);
            return hbm;
        }
    ReleaseSRWLockExclusive(&s_dibLock);

    InitBmi32(&bi, w, h);
    fresh = CreateDIBSection(NULL, &bi, DIB_RGB_COLORS, &p, NULL, 0);
    if (!fresh) return NULL;

    /* A matching DIB may have been released while this thread allocated. Prefer that warm
       surface and discard the redundant fresh allocation. The recheck and slot insertion are
       atomic, so two simultaneous allocators can never publish one bitmap to two callers. */
    AcquireSRWLockExclusive(&s_dibLock);
    for (i = 0; i < DIB_POOL_SLOTS; i++)
        if (s_dib[i].hbm && !s_dib[i].used && s_dib[i].w == w && s_dib[i].h == h) {
            s_dib[i].used = 1;
            hbm = s_dib[i].hbm;
            if (bits) *bits = s_dib[i].bits;
            ReleaseSRWLockExclusive(&s_dibLock);
            DeleteObject(fresh);
            return hbm;
        }
    for (i = 0; i < DIB_POOL_SLOTS; i++)
        if (!s_dib[i].hbm) { slot = i; break; }
    if (slot >= 0) {
        s_dib[slot].hbm = fresh; s_dib[slot].bits = p; s_dib[slot].w = w; s_dib[slot].h = h;
        s_dib[slot].used = 1;
    }                                             /* no slot: untracked, deletes on release */
    ReleaseSRWLockExclusive(&s_dibLock);
    if (bits) *bits = p;
    return fresh;
}

/* keep=1: back to the pool (warm reuse, aged out by DibPoolAge); keep=0: gone now */
static void DibDrop(HBITMAP hbm, int keep)
{
    int i;
    HBITMAP discard = NULL;
    if (!hbm) return;
    AcquireSRWLockExclusive(&s_dibLock);
    for (i = 0; i < DIB_POOL_SLOTS; i++)
        if (s_dib[i].hbm == hbm) {
            s_dib[i].used = 0;
            s_dib[i].rel = GetTickCount();
            if (!keep || DibFreeBytes() > DIB_POOL_KEEP) {
                discard = s_dib[i].hbm;
                ZeroMemory(&s_dib[i], sizeof(s_dib[i]));
            }
            ReleaseSRWLockExclusive(&s_dibLock);
            /* DeleteObject can enter GDI and take its own global locks; never hold the shared
               pool lock across that call (the collector and UI both acquire this pool). */
            if (discard) DeleteObject(discard);
            return;
        }
    ReleaseSRWLockExclusive(&s_dibLock);
    DeleteObject(hbm);                            /* never tracked: the plain old free path */
}

static SC_INLINE void DibRelease(HBITMAP hbm) { DibDrop(hbm, 1); }
static SC_INLINE void DibDiscard(HBITMAP hbm) { DibDrop(hbm, 0); }

/* watchdog tick: a free surface idle past DIB_IDLE_MS goes back to the system (all = shutdown) */
static void DibPoolAge(int all)
{
    DWORD now = GetTickCount();
    HBITMAP drop[DIB_POOL_SLOTS];
    int i, n = 0;
    AcquireSRWLockExclusive(&s_dibLock);
    for (i = 0; i < DIB_POOL_SLOTS; i++)
        if (s_dib[i].hbm && !s_dib[i].used && (all || now - s_dib[i].rel >= DIB_IDLE_MS)) {
            drop[n++] = s_dib[i].hbm;
            ZeroMemory(&s_dib[i], sizeof(s_dib[i]));
        }
    ReleaseSRWLockExclusive(&s_dibLock);
    /* Keep the critical section short even when a topology change ages many large DIBs. */
    for (i = 0; i < n; i++) DeleteObject(drop[i]);
}

/* a desaturated copy of the tray icon, shown while 4Tab is paused. The colour bitmaps of a
   modern icon are 32 bpp ARGB; luminance replaces the RGB channels and the alpha stays
   untouched, so the shape is identical. Anything not 32 bpp keeps the normal icon. */
static HICON MakeGrayIcon(HICON src)
{
    static BYTE s_px[64 * (64 << 2)];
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
        bm.bmWidth > 0 && bm.bmHeight > 0 &&
        (ULONGLONG)(UINT)bm.bmWidth * (ULONGLONG)(UINT)bm.bmHeight <= 64u * 64u) {
        InitBmi32(&bi, bm.bmWidth, bm.bmHeight);
        hdc = CreateCompatibleDC(NULL);
        n = bm.bmWidth * bm.bmHeight;                 /* dimensions are bounded to 64 × 64 above */
        if (hdc && GetDIBits(hdc, ii.hbmColor, 0, bm.bmHeight, s_px, &bi, DIB_RGB_COLORS) == bm.bmHeight) {
            for (i = 0; i < n; i++) {
                BYTE* p = s_px + (i << 2);
                if (p[3]) p[0] = p[1] = p[2] = (BYTE)((p[2] * 77 + p[1] * 151 + p[0] * 28) >> 8);
            }
            hbm = CreateDIBSection(hdc, &bi, DIB_RGB_COLORS, &bits, NULL, 0);
            if (hbm && bits) {
                memcpy(bits, s_px, (size_t)n << 2);
                gi = ii; gi.hbmColor = hbm;
                hIcon = CreateIconIndirect(&gi);
                DeleteObject(hbm);
            } else if (hbm) DeleteObject(hbm);
        }
        if (hdc) DeleteDC(hdc);
    }
    if (ii.hbmColor) DeleteObject(ii.hbmColor);
    DeleteObject(ii.hbmMask);
    return hIcon;
}

static LPCWSTR TrayFaultText(void)
{
    switch (g_iTrayFault) {
    case TRAY_FAULT_KEYBOARD_HOOK:   return Tr(L"Keyboard hook unavailable");
    case TRAY_FAULT_COLLECTOR:       return Tr(L"Window collector unavailable");
    case TRAY_FAULT_DISPLAY:         return Tr(L"No usable display");
    case TRAY_FAULT_OVERLAY:         return Tr(L"Switcher window unavailable");
    case TRAY_FAULT_KEYBOARD_MISSED: return Tr(L"Keyboard input missed");
    default:                         return NULL;
    }
}

/* Build 4.02: the tooltip carries only what the user sees: the app identity, the panel
   renderer in use (GDI or Direct2D — both D2D variants count as Direct2D) and, only when the
   icon is gray, the reason: "(Paused)" or "(Error <fault>)". The Panel/FMM internals (DComp,
   D2D-DC fallback stages, failure HRESULTs) stay in the About dialog. Pause outranks a fault
   in the wording, exactly like the gray icon itself does (TrayRefresh). */
static void TrayTipText(WCHAR tip[128])
{
    LPCWSTR renderer = PanelUseD2D() ? L"Direct2D" : L"GDI";
    if (g_cfg.paused)
        StringCchPrintfW(tip, 128, L"%s %s (%s) (Paused)", APP_NAME, APP_VERSION, renderer);
    else {
        LPCWSTR fault = TrayFaultText();
        if (fault && fault[0])
            StringCchPrintfW(tip, 128, L"%s %s (%s) (Error %s)", APP_NAME, APP_VERSION, renderer, fault);
        else
            StringCchPrintfW(tip, 128, L"%s %s (%s)", APP_NAME, APP_VERSION, renderer);
    }
}

/* push the icon for the current pause state plus the tooltip text; called at every re-add
   (explorer restart) and on every pause toggle */
static void TrayRefresh(void)
{
    if (!g_hIconNrm) return;
    if (g_cfg.paused || g_iTrayFault != TRAY_FAULT_NONE) {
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

/* Critical-path failures are visible in the tray exactly like Pause, without changing the
   user's persisted pause preference. A later successful hook install or switcher show clears it. */
static void TraySetFault(int fault)
{
    /* Actual startup/recovery state takes priority over a transient display/overlay failure.
       A successful hook retry cannot hide a still-missing collector, and vice versa. */
    if (g_hMsgWnd && !g_hHook) fault = TRAY_FAULT_KEYBOARD_HOOK;
    else if (g_bCollectorAttempted && !g_hColThread) fault = TRAY_FAULT_COLLECTOR;
    if (fault < TRAY_FAULT_NONE || fault > TRAY_FAULT_KEYBOARD_MISSED)
        fault = TRAY_FAULT_NONE;
    if (g_iTrayFault == fault) return;
    g_iTrayFault = fault;
    TrayRefresh();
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

/* Cancel a deferred left-click menu. A double-click, right-click, Explorer restart or shutdown
   must not leave a timer able to open a stale menu later. */
static void TrayCancelClick(void)
{
    if (g_hMsgWnd) KillTimer(g_hMsgWnd, TM_TRAYCLICK);
    s_trayClickPending = 0;
}

/* Keep the single-click and right-click menu construction in one place. The left-click caller
   waits one system double-click interval so a second click can select the default Open action. */
static void TrayShowMenu(HWND hWnd, const POINT* pt)
{
    HMENU m = CreatePopupMenu();
    if (!m || !pt) { if (m) DestroyMenu(m); return; }
    AppendMenuW(m, MF_STRING, ID_OPEN, Tr(L"Open..."));
    AppendMenuW(m, MF_STRING, ID_PREFS, Tr(L"Settings..."));
    AppendMenuW(m, MF_STRING, ID_ABOUT, Tr(L"About 4Tab"));
    if (!g_bPackaged) AppendMenuW(m, MF_STRING, ID_UPDATE, Tr(L"Check for updates..."));
    AppendMenuW(m, MF_STRING | (g_cfg.paused ? MF_CHECKED : 0), ID_PAUSE, Tr(L"Pause 4Tab"));
    AppendMenuW(m, MF_SEPARATOR, 0, NULL);
    AppendMenuW(m, MF_STRING, ID_EXIT, Tr(L"Exit"));
    SetMenuDefaultItem(m, ID_OPEN, FALSE);
    /* owner is already a stable 1x1 off-screen window — just claim FG for the menu */
    SetForegroundWindow(hWnd);
    TrackPopupMenu(m, TPM_RIGHTBUTTON, pt->x, pt->y, 0, hWnd, NULL);
    DestroyMenu(m);
    PostMessageW(hWnd, WM_NULL, 0, 0);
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
    TrayCancelClick();
    s_trayIgnoreLeftUp = 0;
    if (g_bTray) Shell_NotifyIconW(NIM_DELETE, &g_nid);
    /* LoadImage/MakeGrayIcon can succeed even when NIM_ADD fails; always release those icons. */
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
        if (!wcscmp(cls, barCls[i])) break;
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
    HMONITOR m;
    DWORD pid = 0;
    /* Build 4.09: our OWN foreground — the message window parked at (-32000,-32000), a tray
       dialog, the panel itself — answers no monitor the user means. Right after Preferences
       closes (the exact moment of the "first Alt+Tab shows the wrong set" report) the
       foreground can still be our dialog or message window, and MonitorFromWindow then
       resolves the monitor NEAREST TO -32000 instead of where the user actually is; the
       first show filters for that wrong monitor and the next one (a real app foreground)
       finally answers right. The cursor never lies: fall back to it. */
    if (fg && !(GetWindowThreadProcessId(fg, &pid) && pid == g_dwPid)) {
        m = MonitorFromWindow(fg, MONITOR_DEFAULTTONEAREST);
        if (m) return m;
    }
    return MonitorFromCursor();
}

/* the monitor the chord answers to: the cursor's (default) or the foreground window's.
   Message-free — the ALT-down pre-paint and the show both call it, so the monitor the
   pre-paint filtered for and the monitor the show filters for can never drift apart.
   An answer that matches no enumerated monitor resolves to index 0 (the enumeration is
   the truth; a foreign handle can never win an index). */
static int ActiveMonitorIndex(void)
{
    HMONITOR act = g_cfg.activeIsCursor ? MonitorFromCursor() : MonitorFromForeground();
    int m;
    for (m = 0; m < g_cMon; m++) if (g_mons[m].hMon == act) return m;
    return 0;
}

/* The monitor a window belongs to. MonitorFromWindow answers the frame's current position,
   which for a minimized window is the parked spot at (-32000,-32000) — the wrong monitor, so
   the per-monitor filter used to drop whole groups of real windows ("no windows on this
   monitor" with tiles plainly on screen). For minimized windows the restore position decides:
   GetWindowPlacement reports workspace coordinates, offset from the screen by the primary
   work area origin. Every call here is message-free, so it stays safe in the show path. */
static HMONITOR MonitorOfWindow(HWND h, RECT* workArea, int* haveWorkArea)
{
    if (IsIconic(h)) {
        WINDOWPLACEMENT wp = { sizeof(wp) };
        POINT pt;
        if (GetWindowPlacement(h, &wp)) {
            /* One SPI_GETWORKAREA per FastCollect pass, not one per minimized window. */
            if (workArea && haveWorkArea && !*haveWorkArea) {
                SetRectEmpty(workArea);
                SystemParametersInfoW(SPI_GETWORKAREA, 0, workArea, 0);
                *haveWorkArea = 1;
            }
            pt.x = (wp.rcNormalPosition.left + wp.rcNormalPosition.right) / 2 +
                   (workArea ? workArea->left : 0);
            pt.y = (wp.rcNormalPosition.top + wp.rcNormalPosition.bottom) / 2 +
                   (workArea ? workArea->top : 0);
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
   elevated (UIPI) windows. Untitled windows stay candidates; the exe name is shown as fallback.

   Virtual-desktop cloaking — numeric values from dwmapi.h, hardcoded so a missing SDK define
   cannot collapse the mask to zero and reject every cloaked HWND:
     1 = DWM_CLOAKED_APP       app self-cloak (keep only titled Win32 windows: Telegram after
                               RDP, etc. Untitled shell windows and UWP hosts are ghosts)
     2 = DWM_CLOAKED_SHELL     shell cloak = other virtual desktop (or shell chrome)
     4 = DWM_CLOAKED_INHERITED inherited from an owner
   Windows on another virtual desktop stay WS_VISIBLE and are shell-cloaked (Raymond Chen /
   Chromium). Some builds also clear WS_VISIBLE; with VirtualDesktops=1 we still accept a
   shell-cloaked HWND so EnumWindows can feed the collector and FilterList can show it with
   the "Desktop N" tag. The per-monitor filter (onlyOnThisMonitor / showOnAllMonitors) still
   applies via each window's MonitorFromWindow position. */
enum { kDwmCloakApp = 0x1, kDwmCloakShell = 0x2, kDwmCloakInh = 0x4,
       kDwmCloakKnown = kDwmCloakApp | kDwmCloakShell | kDwmCloakInh };

static int CanBeTile(HWND h, DWORD* outPid, BYTE* outCloak)
{
    LONG_PTR ex;
    DWORD cloaked = 0;
    DWORD pid = 0;
    int visible = IsWindowVisible(h);
    int shellCloak = 0;
    /* cheap rejections first: most top-level windows are hidden, and only Virtual Desktop mode
       can still list one of those */
    if (!visible && !g_cfg.vdMode) return 0;
    if (!visible) {                                   /* Virtual Desktop mode: most hidden windows are
                                                         zero-size helpers — drop them before asking DWM */
        RECT rc;
        if (!GetWindowRect(h, &rc) || IsRectEmpty(&rc)) return 0;
    }
    ex = GetWindowLongPtrW(h, GWL_EXSTYLE);
    if (!(ex & WS_EX_APPWINDOW) && (ex & (WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE))) return 0;
    {
        TimingScope timed(TIMED_CLOAK);
        if (FAILED(DwmGetWindowAttribute(h, DWMWA_CLOAKED, &cloaked, sizeof(cloaked)))) cloaked = 0;
    }
    if (cloaked) {
        if (cloaked & ~kDwmCloakKnown) return 0;      /* unknown cloak reason: fail closed */
        shellCloak = (cloaked & (kDwmCloakShell | kDwmCloakInh)) != 0;
        if (shellCloak && !g_cfg.vdMode) return 0;    /* current-desktop-only mode */
        /* Build 4.13: ghosts the real Alt-Tab never lists — a cloaked top-level CoreWindow
           (Input Experience and friends; a real UWP app is its ApplicationFrameWindow), an
           app-cloaked frame (prelaunched or suspended Settings) and an app-cloaked untitled
           window (the black explorer.exe tile). All three calls are message-free. */
        {
            WCHAR cls[40], t[2];
            cls[0] = 0;
            GetClassNameW(h, cls, ARRAYSIZE(cls));
            if (!wcscmp(cls, L"Windows.UI.Core.CoreWindow")) return 0;
            if ((cloaked & kDwmCloakApp) &&
                (!wcscmp(cls, L"ApplicationFrameWindow") || InternalGetWindowText(h, t, 2) <= 0)) return 0;
        }
    }
    if (outCloak)                                     /* same classes FetchOne reports */
        *outCloak = (cloaked & kDwmCloakShell) ? 2 : ((cloaked & kDwmCloakApp) ? 1 : 0);
    /* Not visible and not a shell-cloaked other-desktop candidate → skip. */
    if (!visible && !(g_cfg.vdMode && shellCloak)) return 0;
    GetWindowThreadProcessId(h, &pid);
    if (outPid) *outPid = pid;
    if (!pid || (pid == g_dwPid && h != s_hTrayDlg && h != s_hInfo && !g_bTiming)) return 0;   /* our dialogs are tiles, like in Windows' Alt-Tab */
    return 1;
}

static int IsTile(HWND h, DWORD* outPid, BYTE* outCloak)
{
    HWND g, p;
    if (!g_cfg.vdMode && !IsWindowVisible(h)) return 0;
    g = GroupOf(h);
    p = GetLastActivePopup(g);
    /* only a group's head or its last active popup can be the tile: reject the rest before
       CanBeTile's DWM query, which is ~90% of the enumeration time */
    if (h != g && h != p) return 0;
    if (!CanBeTile(h, outPid, outCloak)) return 0;
    if (p != g && CanBeTile(p, NULL, NULL) && GroupOf(p) == g) return h == p;
    return h == g;
}

/* One shared system fallback; LoadIcon returns a shared resource that must not be destroyed. */
static HICON StockAppIcon(void)
{
    static HICON stock;
    if (!stock) stock = LoadIconW(NULL, IDI_APPLICATION);
    return stock;
}

/* The class icon is borrowed from the window class. Callers must copy it before caching. */
static HICON ClassIconOf(HWND h, int big)
{
    ULONG_PTR r = GetClassLongPtrW(h, big ? GCLP_HICON : GCLP_HICONSM);
    if (!r) r = GetClassLongPtrW(h, big ? GCLP_HICONSM : GCLP_HICON);
    return r ? (HICON)r : StockAppIcon();
}

/* message-free: does the window class publish a non-null icon? AltTabio #81 prioritises windows
   without one so their WM_SETICON-only icons are not starved by slow class-icon peers. */
/* *pTimedOut: 1 if every WM_GETICON attempt timed out / failed and only a class/stock fallback
   remains. Caller may leave haveIcon clear so a later pass can recover (AltTabio #81). */
static HICON GetWinIcon(HWND h, int* pTimedOut, int* pOwned)
{
    static const WPARAM bigFirst[3] = { ICON_BIG, ICON_SMALL2, ICON_SMALL };
    static const WPARAM smallFirst[3] = { ICON_SMALL2, ICON_SMALL, ICON_BIG };
    const WPARAM* o = g_bBigIcons ? bigFirst : smallFirst;
    HICON stock = StockAppIcon();
    DWORD_PTR r = 0;
    int i;
    if (pTimedOut) *pTimedOut = 0;
    if (pOwned) *pOwned = 0;
    for (i = 0; i < 3; i++) {
        if (SendMessageTimeoutW(h, WM_GETICON, o[i], 0, SMTO_ABORTIFHUNG | SMTO_BLOCK, ICON_TIMEOUT_MS, &r) && r) {
            HICON copy = CopyIcon((HICON)(ULONG_PTR)r);   /* foreign handle: snapshot before caching */
            if (copy) { if (pOwned) *pOwned = 1; return copy; }
            /* The owner may be changing/destroying this handle. Never cache the borrowed value;
               try another size and then the class snapshot instead. */
        }
        if (i == 0) {
            HICON cls = ClassIconOf(h, g_bBigIcons);
            if (cls && cls != stock) {
                HICON copy = CopyIcon(cls);
                if (copy) { if (pOwned) *pOwned = 1; return copy; }
            }
        }
    }
    /* Keep a stable class snapshot where possible. If every icon source was unavailable or
       could not be copied, use the shared stock resource and let the normal retry/cooldown apply. */
    {
        HICON cls = ClassIconOf(h, g_bBigIcons);
        if (cls && cls != stock) {
            HICON copy = CopyIcon(cls);
            if (copy) { if (pOwned) *pOwned = 1; return copy; }
        }
    }
    if (pTimedOut) *pTimedOut = 1;
    return stock;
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
    if (pSHGetPropStore && SUCCEEDED(pSHGetPropStore(h, IID_IPropertyStore, (void**)&ps))) {
        PROPVARIANT v;
        PropVariantInit(&v);
        if (SUCCEEDED(ps->GetValue(kAumidKey, &v)) && v.vt == VT_LPWSTR && v.pwszVal)
            lstrcpynW(aumid, v.pwszVal, cch);
        PropVariantClear(&v);                       /* frees the CoTaskMemAlloc'ed string */
        ps->Release();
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
    void* bits = NULL;
    if (!hbm || !GetObjectW(hbm, sizeof(bm), &bm) || bm.bmWidth < 1 || bm.bmHeight < 1 ||
        bm.bmWidth > 256 || bm.bmHeight > 256) return NULL;
    InitBmi32(&bi, bm.bmWidth, bm.bmHeight);
    ZeroMemory(&ii, sizeof(ii));
    ii.fIcon = TRUE;
    ii.hbmColor = CreateDIBSection(NULL, &bi, DIB_RGB_COLORS, &bits, NULL, 0);
    if (!ii.hbmColor || !bits) {
        if (ii.hbmColor) DeleteObject(ii.hbmColor);
        return NULL;
    }
    hdc = GetDC(NULL);
    if (hdc && GetDIBits(hdc, hbm, 0, bm.bmHeight, bits, &bi, DIB_RGB_COLORS) == bm.bmHeight &&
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
    if (FAILED(SHCreateItemFromParsingName(item, NULL, IID_IShellItem, (void**)&psi)))
        return NULL;
    if (SUCCEEDED(psi->QueryInterface(IID_IShellItemImageFactory, (void**)&f))) {
        HBITMAP hbm = NULL;
        SIZE sz;
        sz.cx = cx; sz.cy = cx;
        if (SUCCEEDED(f->GetImage(sz, SIIGBF_ICONONLY, &hbm)) && hbm) {
            hIcon = IconFromAlphaBitmap(hbm);
            DeleteObject(hbm);
        }
        f->Release();
    }
    psi->Release();
    return hIcon;
}

/* ---- window collection ----
   g_win is a persistent cache. A cheap message-free filter (visibility, styles, cloaked state,
   owner groups) runs at every show; titles/icons/exe are reused from the cache and only fetched
   for unknown windows, within a small time budget. A collector thread does the rest in the
   background, so hung or elevated (UIPI) apps can never delay the panel. */
typedef struct { HWND* v; DWORD pid[MAX_WINDOWS]; BYTE cloak[MAX_WINDOWS]; WCHAR cls[MAX_WINDOWS][40]; int n, cap; } EnumCtx;

static BOOL CALLBACK FastEnumCb(HWND hwnd, LPARAM lp)
{
    EnumCtx* c = (EnumCtx*)lp;
    WCHAR* cls;
    DWORD pid = 0;
    BYTE cloak = 0;
    int n;
    if (c->n >= c->cap) return FALSE;
    {                                                 /* CanBeTile rejects our own non-dialog windows */
        TimingScope timed(TIMED_FILTER);
        if (!IsTile(hwnd, &pid, &cloak)) return TRUE;
    }
    cls = c->cls[c->n];
    cls[0] = 0;
    n = GetClassNameW(hwnd, cls, ARRAYSIZE(c->cls[c->n]));
    if (n && !wcscmp(cls, L"Progman")) return TRUE;
    c->v[c->n] = hwnd;
    c->cloak[c->n] = cloak;
    c->pid[c->n++] = pid;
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
    if (FAILED(CoCreateInstance(s_vdCls, NULL, CLSCTX_INPROC_SERVER | CLSCTX_LOCAL_SERVER, s_vdIid, (void**)&g_pVdm)))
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

/* 4.18: "Desktop N" labels are formatted once per ordinal+language and shared by GDI + D2D.
   D2dTileDesc borrows the pointer (no per-tile WCHAR[48] copy). Cleared on LangReload. */
static WCHAR s_vdLab[17][48];                      /* index = ordinal 1..16 */
static BYTE  s_vdLabLen[17];

static void VdLabelCacheClear(void)
{
    ZeroMemory(s_vdLab, sizeof(s_vdLab));
    ZeroMemory(s_vdLabLen, sizeof(s_vdLabLen));
}

static LPCWSTR VdLabel(int ordinal, int* outLen)
{
    int n;
    if (ordinal < 1 || ordinal > 16) { if (outLen) *outLen = 0; return L""; }
    if (!s_vdLab[ordinal][0]) {
        n = wnsprintfW(s_vdLab[ordinal], 48, Tr(L"Desktop %d"), ordinal);
        if (n < 0) n = 0;
        s_vdLabLen[ordinal] = (BYTE)n;
    }
    if (outLen) *outLen = s_vdLabLen[ordinal];
    return s_vdLab[ordinal];
}

/* messaging part: runs on the collector thread only — never on the UI thread. Fetches only
   what the cache still lacks (the exe name never needs messages: FastCollect already has it) */
static void FetchOne(HWND h, DWORD pid, int need, LPCWSTR className, FetchRes* r)
{
    DWORD actualPid = 0;
    r->h = h; r->pid = pid; r->need = need; r->tOk = 0; r->ownIcon = 0; r->aumidMiss = 0; r->iconTimed = 0; r->icon = NULL; r->valid = 0;
    if (!IsWindow(h) || !GetWindowThreadProcessId(h, &actualPid) || actualPid != pid) return;
    r->valid = 1;
    r->vd = 0; r->vdOk = 0; r->cloak = 0xFF; ZeroMemory(&r->vdId, sizeof(r->vdId));
    if (need & NEED_VD && g_pVdm) {               /* shell RPC: collector thread only (see above) */
        BOOL onCur = FALSE;
        DWORD cloaked = 0;
        const HRESULT hrVd = g_pVdm->lpVtbl->IsWindowOnCurrentVirtualDesktop(g_pVdm, h, &onCur);
        if (SUCCEEDED(hrVd)) {
            r->vd = onCur ? VD_CURRENT : VD_OTHER;
            r->vdOk = SUCCEEDED(g_pVdm->lpVtbl->GetWindowDesktopId(g_pVdm, h, &r->vdId));
            /* Build 4.13: an all-zero id is no desktop at all */
            if (r->vdOk && !(r->vdId.Data1 | r->vdId.Data2 | r->vdId.Data3)) r->vdOk = 0;
        }
        /* One DWM round trip rides the same fetch: the desktop API reports app-cloaked
           windows as "on the current desktop", so the cloak class is the only honest signal
           that DWM is not composing the window at all (the black explorer/shell tiles). */
        if (SUCCEEDED(DwmGetWindowAttribute(h, DWMWA_CLOAKED, &cloaked, sizeof(cloaked))))
            r->cloak = (cloaked & kDwmCloakShell) ? 2 : ((cloaked & kDwmCloakApp) ? 1 : 0);
        /* 4.17: Explorer restarted: drop the dead proxy, the next wake makes a new one */
        if (hrVd == RPC_E_DISCONNECTED || hrVd == HRESULT_FROM_WIN32(RPC_S_SERVER_UNAVAILABLE)) VdShutdown();
    }
    if (need & NEED_TITLE) {
        DWORD_PTR got = 0;
        if (SendMessageTimeoutW(h, WM_GETTEXT, MAX_TITLE, (LPARAM)r->title, SMTO_ABORTIFHUNG | SMTO_BLOCK, TITLE_TIMEOUT_MS, &got) && got > 0) {
            r->title[got < MAX_TITLE ? got : MAX_TITLE - 1] = 0;
            r->tOk = 1;
        }
    }
    if (need & NEED_ICON) {
        WCHAR clsFallback[40];
        LPCWSTR cls = className;
        int timed = 0;
        /* FastCollect already saved the class name without a message. Reuse that snapshot on
           the collector instead of asking the kernel a second time for every icon fetch; retry
           only if the original query did not yield a class string. */
        if (!cls || !cls[0]) {
            if (GetClassNameW(h, clsFallback, ARRAYSIZE(clsFallback))) cls = clsFallback;
            else cls = L"";
        }
        /* Store apps: skip the classic chain (it only answers the frame host's generic icon) */
        if (!wcscmp(cls, L"ApplicationFrameWindow") || !wcscmp(cls, L"Windows.UI.Core.CoreWindow")) {
            r->icon = GetAumidIcon(h, g_bBigIcons ? 64 : AUMID_ICON_PX);
            r->aumidMiss = r->icon == NULL;          /* the shell was not ready, or the app has no AUMID yet */
        }
        if (r->icon) r->ownIcon = 1;             /* GetAumidIcon returns a newly-created HICON */
        else r->icon = GetWinIcon(h, &timed, &r->ownIcon);
        r->iconTimed = timed;
    }
}

/* unregister every DWM thumbnail of one window (any overlay slot) */
static void ClearThumbs(WinInfo* w)
{
    int s, wi;
    if (!w || !s_thumbs) return;
    wi = (int)(w - g_win);
    if (wi < 0 || wi >= g_capWin) return;
    for (s = 0; s < s_thumbPer; s++) {
        HTHUMBNAIL* t = WinThumbs(wi);
        if (t[s]) { DwmUnregisterThumbnail(t[s]); t[s] = NULL; SetRectEmpty(&WinThumbRc(wi)[s]); }
    }
}

/* ---- Build 4.04: tile icons as premultiplied pixel blocks ----
   The collector converts every icon ONCE into one heap block ([32 px header][64 px
   fallback], top-down BGRA premultiplied, stride = px*4) with the exact DrawIconEx +
   alpha-scan + AND-mask-rebuild sequence the old D2D staging path used, so pixel output is
   identical. The D2D painters upload from the block directly: no DrawIconEx on the UI
   thread, no conversion LRU, no RT-bound eviction, no HICON-reuse invalidation queue. The
   blocks are plain heap — IconPixelsFree needs no GDI/COM lock discipline.
   Build 4.05 FIX: declared BEFORE FreeWinCache, which frees the stock block at exit —
   the block used to sit below it and the file did not compile. */
static void* s_stockPx;                 /* the shared stock fallback converted once */
/* Build 4.05: every conversion commit bumps the serial; the D2D upload cache keys on
   (block pointer, serial), so a heap address recycled for a different icon can never
   serve the previous icon's bitmap. DWORD wrap after 4 G conversions is irrelevant: it
   would still require the same pointer AND the same serial to collide. */
static DWORD s_iconPxSerial;
static DWORD s_stockSer;                /* the stock block's serial (it is remade at exit/restart) */
static void IconPixelsStageFree(void);  /* collector staging DIB; defined with IconPixelsMake */

/* one per-window resource teardown, shared by the shutdown sweep and the collector's drop
   of dead entries so the two cannot drift: owned icons, class icons, pixel blocks, the
   snapshot DIB (captured screen content — discarded, never pooled) and the thumbnail mirrors */
static void WinResourcesFree(WinInfo* w)
{
    if (w->icon) {
        if (w->ownIcon) DestroyIcon(w->icon);
        w->icon = NULL;
    }
    if (w->clsIcon) { DestroyIcon(w->clsIcon); w->clsIcon = NULL; }
    IconPixelsFree(w->iconPx); w->iconPx = NULL;
    if (w->snapHbm) { DibDiscard(w->snapHbm); w->snapHbm = NULL; w->snapBits = NULL; }
    ClearThumbs(w);
}

/* shutdown: free the window cache. The collector owns s_resScratch while FetchOne runs
   outside g_csWin; a timed-out worker therefore keeps that one bounded buffer and its wake
   event until process exit. g_win itself remains protected by the CS and is always freed. */
static void FreeWinCache(void)
{
    int i;
    if (s_colDetached && g_hColThread && WaitForSingleObject(g_hColThread, 0) == WAIT_OBJECT_0) {
        /* The worker completed between StopCollector's bounded wait and this cleanup. */
        CloseHandle(g_hColThread); g_hColThread = NULL;
        if (g_hColWake) { CloseHandle(g_hColWake); g_hColWake = NULL; }
        s_colDetached = 0;
    }
    EnterCriticalSection(&g_csWin);
    if (g_win) {
        for (i = 0; i < g_cWin; i++) WinResourcesFree(&g_win[i]);
        _aligned_free(g_win); g_win = NULL;
    }
    g_cWin = 0;
    if (s_nwScratch) { _aligned_free(s_nwScratch); s_nwScratch = NULL; }
    if (!s_colDetached && s_resScratch) { _aligned_free(s_resScratch); s_resScratch = NULL; }
    if (s_thumbs) { HeapFree(GetProcessHeap(), 0, s_thumbs); s_thumbs = NULL; }
    if (s_thumbRc) { HeapFree(GetProcessHeap(), 0, s_thumbRc); s_thumbRc = NULL; }
    s_thumbPer = 1;
    g_capWin = 0;
    if (!s_colDetached) s_capRes = 0;
    IconPixelsFree(s_stockPx); s_stockPx = NULL;
    s_stockSer = 0;
    LeaveCriticalSection(&g_csWin);
    IconPixelsStageFree();                            /* collector staging DIB (after CS: pure GDI) */
}

static void IconPixelsFree(void* px)               /* a header (32 px) block, and its 64 px one if made */
{
    void* big;
    if (!px) return;
    big = *(void**)((BYTE*)px + ICON_PX_OFFB);
    if (big) HeapFree(GetProcessHeap(), 0, big);
    HeapFree(GetProcessHeap(), 0, px);
}

/* Shared staging for IconPixelsMake: one 64×128 DIB + DC reused across conversions.
   Creating them per icon was the dominant cost of the first show with many tiles
   (CreateCompatibleDC + CreateDIBSection + Delete each time). FastCollect (UI) and the
   collector can both convert, so a dedicated CS serialises the stage; the output block is
   plain heap and needs no lock after return. */
static CRITICAL_SECTION s_iconStageCs;
static LONG             s_iconStageCsInit;
static HDC              s_iconStageDc;
static HBITMAP          s_iconStageDib;
static HBITMAP          s_iconStageOld;
static BYTE*            s_iconStageBits;
/* the excluded-tile gray wash: one 1x1 DIB, created on first use, freed with the shared GDI
   cache (it used to live only as PaintTile function statics, which meant the process exit
   reclaimed it instead of our own teardown) */
static HDC              s_exclDc;
static HBITMAP          s_exclBm;
static BYTE*            s_exclBits;
static int              s_exclReady;

static void IconPixelsStageCsOnce(void)
{
    if (InterlockedCompareExchange(&s_iconStageCsInit, 1, 0) == 0) {
        InitializeCriticalSection(&s_iconStageCs);
        InterlockedExchange(&s_iconStageCsInit, 2);
    } else {
        while (InterlockedCompareExchange(&s_iconStageCsInit, 2, 2) != 2)
            SwitchToThread();
    }
}

/* the staging DC teardown — shared by the shutdown path and Ensure's stale-stage rebuild */
static void IconPixelsStageReset(void)               /* caller holds s_iconStageCs */
{
    if (s_iconStageDc) {
        if (s_iconStageOld) SelectObject(s_iconStageDc, s_iconStageOld);
        s_iconStageOld = NULL;
        if (s_iconStageDib) { DeleteObject(s_iconStageDib); s_iconStageDib = NULL; }
        DeleteDC(s_iconStageDc); s_iconStageDc = NULL;
        s_iconStageBits = NULL;
    }
}

static void IconPixelsStageFree(void)
{
    IconPixelsStageCsOnce();
    EnterCriticalSection(&s_iconStageCs);
    IconPixelsStageReset();
    LeaveCriticalSection(&s_iconStageCs);
}

static int IconPixelsStageEnsure(void)               /* caller holds s_iconStageCs */
{
    struct { BITMAPINFOHEADER h; DWORD pal[2]; } bi;
    const int H = ICON_PX_BIG, H2 = H << 1;
    if (s_iconStageDc && s_iconStageDib && s_iconStageBits) return 1;
    IconPixelsStageReset();
    s_iconStageDc = CreateCompatibleDC(NULL);
    if (!s_iconStageDc) return 0;
    ZeroMemory(&bi, sizeof(bi));
    bi.h.biSize = sizeof(BITMAPINFOHEADER);
    bi.h.biWidth = H;
    bi.h.biHeight = -H2;                              /* top-down, lower half for masks */
    bi.h.biPlanes = 1;
    bi.h.biBitCount = 32;
    bi.h.biCompression = BI_RGB;
    s_iconStageDib = CreateDIBSection(s_iconStageDc, (BITMAPINFO*)&bi, DIB_RGB_COLORS,
                                      (void**)&s_iconStageBits, NULL, 0);
    if (!s_iconStageDib || !s_iconStageBits) {
        if (s_iconStageDib) { DeleteObject(s_iconStageDib); s_iconStageDib = NULL; }
        DeleteDC(s_iconStageDc); s_iconStageDc = NULL;
        s_iconStageBits = NULL;
        return 0;
    }
    s_iconStageOld = (HBITMAP)SelectObject(s_iconStageDc, s_iconStageDib);
    if (!s_iconStageOld || s_iconStageOld == HGDI_ERROR) {
        s_iconStageOld = NULL;
        DeleteObject(s_iconStageDib); s_iconStageDib = NULL;
        DeleteDC(s_iconStageDc); s_iconStageDc = NULL;
        s_iconStageBits = NULL;
        return 0;
    }
    return 1;
}

static void* IconPixelsMake(HICON h, int px)
{
    BYTE* bits;
    BYTE* out;
    HDC dc;
    const int H = ICON_PX_BIG;
    int ok = 1;
    if (!h) return NULL;
    /* px is ICON_PX_SMALL (plus the slot for the 64 px pointer) or ICON_PX_BIG */
    out = (BYTE*)HeapAlloc(GetProcessHeap(), 0, (((SIZE_T)px * px) << 2) + (px == ICON_PX_SMALL ? sizeof(void*) : 0));
    if (!out) return NULL;
    if (px == ICON_PX_SMALL) *(void**)(out + ICON_PX_OFFB) = NULL;
    IconPixelsStageCsOnce();
    EnterCriticalSection(&s_iconStageCs);
    if (!IconPixelsStageEnsure()) {
        LeaveCriticalSection(&s_iconStageCs);
        HeapFree(GetProcessHeap(), 0, out);
        return NULL;
    }
    dc = s_iconStageDc;
    bits = s_iconStageBits;
    {
        const int maskY = H + (px == ICON_PX_BIG ? 0 : ICON_PX_SMALL);
        int y, x, haveAlpha = 0;
        /* Clear only the rows we will read (upper half for colour, mask rows on demand). */
        memset(bits, 0, ((SIZE_T)px * (SIZE_T)H) << 2);
        if (!DrawIconEx(dc, 0, 0, h, px, px, 0, NULL, DI_NORMAL)) ok = 0;
        for (y = 0; ok && y < px && !haveAlpha; y++) {
            const DWORD* row = (const DWORD*)(bits + (((SIZE_T)y * (SIZE_T)H) << 2));
            for (x = 0; x < px; x++)
                if (row[x] & 0xFF000000u) { haveAlpha = 1; break; }
        }
        if (ok && !haveAlpha) {
            /* mask-only icon: rebuild alpha from the AND mask (lower half) */
            BYTE* mrow = bits + (((SIZE_T)maskY * (SIZE_T)H) << 2);
            memset(mrow, 0, ((SIZE_T)px * (SIZE_T)H) << 2);
            if (!DrawIconEx(dc, 0, maskY, h, px, px, 0, NULL, DI_MASK)) ok = 0;
            for (y = 0; ok && y < px; y++) {
                DWORD* row = (DWORD*)(bits + (((SIZE_T)y * (SIZE_T)H) << 2));
                const DWORD* mask = (const DWORD*)(mrow + (((SIZE_T)y * (SIZE_T)H) << 2));
                for (x = 0; x < px; x++)
                    row[x] = (mask[x] & 0x00FFFFFFu) ? 0 : (row[x] | 0xFF000000u);
            }
        }
        for (y = 0; ok && y < px; y++)
            memcpy(out + (((SIZE_T)y * (SIZE_T)px) << 2), bits + (((SIZE_T)y * (SIZE_T)H) << 2), (SIZE_T)px << 2);
    }
    LeaveCriticalSection(&s_iconStageCs);
    if (!ok) { HeapFree(GetProcessHeap(), 0, out); return NULL; }
    return out;
}

static void StockPixelsMake(void)
{
    if (!s_stockPx) {
        s_stockPx = IconPixelsMake(StockAppIcon(), ICON_PX_SMALL);
        s_stockSer = ++s_iconPxSerial;    /* a remade stock block gets a fresh identity */
    }
}

/* give tile icons their pixel blocks: budgeted (four conversions per pass), conversions
   outside g_csWin, commits revalidated against HWND+PID AND against the icon still being
   the one that was converted — a replacement that freed the pixels meanwhile cannot be
   poisoned by a reused handle value. One dirty flag rides the next WM_APP_ASYNC burst.
   Visible tiles (g_tile) are converted first so the first Alt+Tab frame gets real icons
   sooner; windows only in the cache (other desktops, other monitors) wait for later passes. */
static int IconPixelsEnsure(void)
{
    /* CopyIcon pins an independent GDI object while conversion runs without g_csWin.
       HWND+PID and the original handle are revalidated before publishing the pixels. */
    struct { int wi; HWND hwnd; DWORD pid; HICON source, copy; void* px; } work[4];
    int nWork = 0, i, changed = 0;
    BYTE seen[MAX_WINDOWS];
    if (!g_win || !PanelUseD2D()) return 0;       /* the GDI painter draws the HICON itself */
    EnterCriticalSection(&g_csWin);
    ZeroMemory(seen, (size_t)g_cWin);
    /* Pass 1: windows currently listed on a panel — these are what the user sees. */
    for (i = 0; i < g_cTile && nWork < 4; i++) {
        int wi = g_tile[i];
        HICON shown, copy;
        if (wi < 0 || wi >= g_cWin || seen[wi] || g_win[wi].iconPx) continue;
        seen[wi] = 1;
        shown = TileIcon(&g_win[wi]);
        if (shown == StockAppIcon()) {
            StockPixelsMake();
            continue;
        }
        copy = shown ? CopyIcon(shown) : NULL;
        if (!copy) continue;
        work[nWork].wi = wi;
        work[nWork].hwnd = g_win[wi].hwnd;
        work[nWork].pid = g_win[wi].pid;
        work[nWork].source = shown;
        work[nWork].copy = copy;
        work[nWork].px = NULL;
        nWork++;
    }
    /* Pass 2: fill remaining budget from the rest of the cache (other desktops, etc.). */
    for (i = 0; i < g_cWin && nWork < 4; i++) {
        HICON shown, copy;
        if (seen[i] || g_win[i].iconPx) continue;
        shown = TileIcon(&g_win[i]);
        if (shown == StockAppIcon()) {
            StockPixelsMake();
            continue;
        }
        copy = shown ? CopyIcon(shown) : NULL;
        if (!copy) continue;
        work[nWork].wi = i;
        work[nWork].hwnd = g_win[i].hwnd;
        work[nWork].pid = g_win[i].pid;
        work[nWork].source = shown;
        work[nWork].copy = copy;
        work[nWork].px = NULL;
        nWork++;
    }
    LeaveCriticalSection(&g_csWin);
    if (!nWork) return 0;
    for (i = 0; i < nWork; i++) {
        work[i].px = IconPixelsMake(work[i].copy, ICON_PX_SMALL);
        DestroyIcon(work[i].copy);
        work[i].copy = NULL;
    }
    EnterCriticalSection(&g_csWin);
    if (!g_win) {                                 /* shutdown won the race */
        for (i = 0; i < nWork; i++) IconPixelsFree(work[i].px);
        LeaveCriticalSection(&g_csWin);
        return 0;
    }
    for (i = 0; i < nWork; i++) {
        WinInfo* w;
        if (work[i].wi >= g_cWin) { IconPixelsFree(work[i].px); continue; }
        w = &g_win[work[i].wi];
        if (work[i].px && w->hwnd == work[i].hwnd && w->pid == work[i].pid &&
            !w->iconPx && TileIcon(w) == work[i].source) {
            w->iconPx = work[i].px;
            w->iconSer = ++s_iconPxSerial;
            w->dirty = 1; changed = 1;
        } else {
            IconPixelsFree(work[i].px);
        }
    }
    LeaveCriticalSection(&g_csWin);
    return changed;
}

/* ---- Build 4.04, extended 4.05: the audio badge's WASAPI meter + click-to-mute ----
   Bound through COM only — no new load-time import. Every object lives on the collector's
   apartment (created lazily here, released by AudioShutdown next to VdShutdown). While the
   panel is visible the collector's wait uses a 250 ms timeout, so the badge updates without
   ever pumping a message to a foreign window. Peaks fold per PID; a 750 ms hold keeps the
   badge from flickering between tracks or during quiet passages.
   Build 4.05: the badge doubles as a mute toggle. Every session also answers
   ISimpleAudioVolume on the same object the meter came from; the fold tracks "ALL sessions
   of the PID muted" next to the peak, a muted window keeps its badge lit (the click that
   unmutes it must stay put), and a queued toggle request is served on the collector — the
   UI thread never touches WASAPI. */
#define AUD_POLL_MS     250
#define AUD_PEAK_ON     0.05f     /* louder than this counts as playing (PowerToys-like) */
#define AUD_HOLD_TICKS  3         /* 3 × 250 ms of silence before the badge clears */
#define AUD_PK_N        128       /* every session PID is tracked now (mute state matters
                                     even when the process is silent) */
#define AUD_TOGGLE_TTL_MS 1000    /* a stale request must never fire a surprise mute */
#define AUD_WALK_DEPTH  8         /* Build 4.07: process-tree generations the child attribution
                                     climbs (Chromium's Audio Service is one hop below the
                                     window's browser process) */
static IMMDeviceEnumerator*   s_audEnum;
#define AUD_DEV_N 8                              /* active output devices watched */
#define AUD_DEVSCAN_MS 1000                      /* how often the device list is re-read */
static DWORD s_audDevTick;                       /* 0 = read it on the next tick */
static IAudioSessionManager2* s_audMgr[AUD_DEV_N];
static WCHAR                  s_audDevId[AUD_DEV_N][128];

/* Build 4.05: click-to-mute. The badge is a button (also F8 and the tile menu). The UI thread
   decides the new state from what the badge shows, paints it at once and queues the request;
   the collector owns the audio COM objects and applies it on its next tick.
   Build 4.07: the request carries the SESSION pids the clicked window attributes (its own
   pid's sessions, a child process's, or a packaged app's) — never "one pid". */
static volatile LONG  s_audToggleN;                 /* pending request: queued sessions, else 0 */
static volatile DWORD s_audTogglePid[AUD_SESS_PER_WIN];
static volatile LONG  s_audToggleMuted;   /* the state it asks for */
static volatile DWORD s_audToggleTick;

/* Build 4.07: attribution helpers. All of them live on the collector's thread only. */
typedef struct { DWORD pid, ppid; } AudProc;      /* one Toolhelp walk of the process tree */
/* session-pid → AppUserModelID cache. Keyed by (pid, create time) so a recycled PID
   never inherits the previous process's packaged identity (the speaker badge / mute
   attribution would otherwise land on the wrong window). */
typedef struct { DWORD pid; FILETIME create; WCHAR id[130]; } AudAumid;
static AudAumid s_audAumid[AUD_PK_N];
static int      s_cAudAumid, s_iAudAumid;

static int AudParentMap(AudProc* procs, int cap)  /* 0 on failure: no child attribution this tick */
{
    HANDLE hs;
    PROCESSENTRY32W pe;
    int n = 0;
    hs = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (hs == INVALID_HANDLE_VALUE) return 0;
    pe.dwSize = sizeof(pe);
    if (Process32FirstW(hs, &pe)) {
        do {
            if (pe.th32ProcessID && n < cap) {
                procs[n].pid = pe.th32ProcessID;
                procs[n].ppid = pe.th32ParentProcessID;
                n++;
            }
        } while (Process32NextW(hs, &pe));
    }
    CloseHandle(hs);
    return n;
}

static DWORD AudParentOf(const AudProc* procs, int cProcs, DWORD pid)
{
    int i;
    for (i = 0; i < cProcs; i++)
        if (procs[i].pid == pid) return procs[i].ppid;
    return 0;
}

/* the AppUserModelID of a session's process, cached per (pid, create time). Chromium
   children never carry one; packaged app processes answer at once. Fills out[130];
   empty string = none. A recycled PID with a different create time is a miss. */
static void AudAumidCached(DWORD pid, WCHAR* out)
{
    int i;
    FILETIME create = { 0, 0 }, exitT, kernelT, userT;
    HANDLE hp = NULL;
    out[0] = 0;
    if (!pid) return;
    hp = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (hp) {
        if (!GetProcessTimes(hp, &create, &exitT, &kernelT, &userT))
            create.dwLowDateTime = create.dwHighDateTime = 0;
    }
    for (i = 0; i < s_cAudAumid; i++) {
        if (s_audAumid[i].pid == pid &&
            s_audAumid[i].create.dwLowDateTime == create.dwLowDateTime &&
            s_audAumid[i].create.dwHighDateTime == create.dwHighDateTime) {
            lstrcpynW(out, s_audAumid[i].id, 130);
            if (hp) CloseHandle(hp);
            return;
        }
    }
    if (hp && pGetAumidProc) {
        UINT32 n = 130;
        if (pGetAumidProc(hp, &n, out) != ERROR_SUCCESS) out[0] = 0;
    }
    if (hp) CloseHandle(hp);
    if (s_cAudAumid < AUD_PK_N) {                 /* append */
        s_audAumid[s_cAudAumid].pid = pid;
        s_audAumid[s_cAudAumid].create = create;
        lstrcpynW(s_audAumid[s_cAudAumid++].id, out, 130);
    } else {                                      /* ring: retire the oldest */
        s_audAumid[s_iAudAumid].pid = pid;
        s_audAumid[s_iAudAumid].create = create;
        lstrcpynW(s_audAumid[s_iAudAumid].id, out, 130);
        s_iAudAumid = (s_iAudAumid + 1) % AUD_PK_N;
    }
}

static void AudioToggleMute(HWND hwnd)
{
    int i, k, n = 0;
    DWORD pid = 0;
    BYTE muted = 0;
    DWORD sess[AUD_SESS_PER_WIN];
    if (!hwnd || !g_hColThread || !g_hColWake) return;
    EnterCriticalSection(&g_csWin);
    for (i = 0; i < g_cWin && g_win[i].hwnd != hwnd; i++) {}
    if (i < g_cWin && g_win[i].audio) {               /* no badge, nothing to toggle (same rule as the menu) */
        WinInfo* w = &g_win[i];
        pid = w->pid;
        muted = !w->audioMuted;
        n = w->audNSess > AUD_SESS_PER_WIN ? AUD_SESS_PER_WIN : w->audNSess;
        if (n) memcpy(sess, w->audSess, (size_t)n * sizeof(DWORD));
        /* the immediate repaint covers the windows that share the pid AND the identity:
           two packaged apps behind one ApplicationFrameHost pid must not mute each other */
        for (k = 0; k < g_cWin; k++)
            if (g_win[k].pid == pid && !lstrcmpiW(g_win[k].aumid, w->aumid))
                { g_win[k].audioMuted = muted; g_win[k].audio = AUD_HOLD_TICKS; g_win[k].dirty = 1; }
    }
    LeaveCriticalSection(&g_csWin);
    if (!pid) return;
    if (!n) { sess[0] = pid; n = 1; }                 /* pre-attribution click: fall back to the pid */
    for (k = 0; k < n; k++) s_audTogglePid[k] = sess[k];
    s_audToggleMuted = muted;
    s_audToggleTick = GetTickCount();
    InterlockedExchange(&s_audToggleN, (LONG)n);
    SetEvent(g_hColWake);
    PostMessageW(g_hMsgWnd, WM_APP_ASYNC, 1, 0);      /* repaint the badge without waiting for WASAPI */
}

static void AudioReset(void)
{
    int d;
    for (d = 0; d < AUD_DEV_N; d++) {
        if (s_audMgr[d]) { s_audMgr[d]->Release(); s_audMgr[d] = NULL; }
        s_audDevId[d][0] = 0;
    }
    s_audDevTick = 0;
    s_cAudAumid = s_iAudAumid = 0;                    /* Build 4.07: identities may follow the device */
}

static void AudioShutdown(void)
{
    AudioReset();
    if (s_audEnum) { s_audEnum->Release(); s_audEnum = NULL; }
}

static int AudioTick(void)
{
    struct { DWORD pid; float peak; BYTE muted; } pk[AUD_PK_N];
    static WCHAR pka[AUD_PK_N][130];          /* Build 4.07: session pids' AppUserModelIDs */
    static AudProc procs[1024];               /* Build 4.07: the process tree; 4.16: cached */
    static int cProcs;
    static DWORD procTick;
    DWORD anchor[AUD_PK_N];                   /* Build 4.07: nearest window-owning ancestor */
    DWORD wpids[MAX_WINDOWS];                 /* Build 4.07: the distinct window pids */
    struct { HWND h; DWORD pid; WCHAR a[130]; } pre[32];   /* Build 4.07: AUMID prefetch */
    IAudioSessionEnumerator* se = NULL;
    int dv;
    int changed = 0, i, count = 0, nPk = 0;
    int toggleN;
    BOOL toggleMuted;
    if (!g_bVisible || !g_bRun || g_bShuttingDown) return 0;
    if (!s_audEnum) {
        if (FAILED(CoCreateInstance(__uuidof(MMDeviceEnumerator), NULL, CLSCTX_ALL,
                __uuidof(IMMDeviceEnumerator), (void**)&s_audEnum)) || !s_audEnum) return 0;
    }
    /* every active output device, not just the default one: apps routed to a headset or a second
       card count too. A slot is rebound when the device in it changes. */
    if (!s_audDevTick || GetTickCount() - s_audDevTick >= AUD_DEVSCAN_MS) {
        IMMDeviceCollection* col = NULL;
        UINT nDev = 0, d;
        s_audDevTick = GetTickCount() | 1;
        if (SUCCEEDED(s_audEnum->EnumAudioEndpoints(eRender, DEVICE_STATE_ACTIVE, &col)) && col) col->GetCount(&nDev);
        for (d = 0; d < AUD_DEV_N; d++) {
            IMMDevice* dev = NULL;
            LPWSTR id = NULL;
            if (d < nDev && SUCCEEDED(col->Item(d, &dev)) && dev && FAILED(dev->GetId(&id))) id = NULL;
            if (!id || !s_audMgr[d] || wcscmp(s_audDevId[d], id)) {
                if (s_audMgr[d]) { s_audMgr[d]->Release(); s_audMgr[d] = NULL; }
                lstrcpynW(s_audDevId[d], id ? id : L"", 128);
                if (id) dev->Activate(__uuidof(IAudioSessionManager2), CLSCTX_ALL, NULL, (void**)&s_audMgr[d]);
            }
            if (id) CoTaskMemFree(id);
            if (dev) dev->Release();
        }
        if (col) col->Release();
    }
    toggleN = (int)InterlockedExchange(&s_audToggleN, 0);
    toggleMuted = s_audToggleMuted;
    if (GetTickCount() - s_audToggleTick > AUD_TOGGLE_TTL_MS) toggleN = 0;
    for (dv = 0; dv < AUD_DEV_N; dv++) {
        if (!s_audMgr[dv]) continue;
        se = NULL;
        /* a manager that stopped answering (audio service restart) is rebuilt on the next tick */
        if (FAILED(s_audMgr[dv]->GetSessionEnumerator(&se)) || !se) {
            s_audMgr[dv]->Release();
            s_audMgr[dv] = NULL;
            s_audDevTick = 0;                         /* rebind on the next tick */
            continue;
        }
        if (SUCCEEDED(se->GetCount(&count))) {
            for (i = 0; i < count && nPk < AUD_PK_N; i++) {
                IAudioSessionControl* ctl = NULL;
                IAudioSessionControl2* c2 = NULL;
                IAudioMeterInformation* meter = NULL;
                ISimpleAudioVolume* sv = NULL;
                DWORD pid = 0;
                float peak = 0.f;
                BYTE muted = 0;
                if (FAILED(se->GetSession(i, &ctl)) || !ctl) continue;
                if (SUCCEEDED(ctl->QueryInterface(__uuidof(IAudioSessionControl2), (void**)&c2)) && c2) {
                    c2->GetProcessId(&pid);
                    if (SUCCEEDED(c2->QueryInterface(__uuidof(IAudioMeterInformation), (void**)&meter)) && meter) {
                        meter->GetPeakValue(&peak);
                        meter->Release();
                    }
                    /* the same system object answers ISimpleAudioVolume (Build 4.05): the badge
                       doubles as a mute toggle, so the fold tracks it next to the peak */
                    if (SUCCEEDED(c2->QueryInterface(__uuidof(ISimpleAudioVolume), (void**)&sv)) && sv) {
                        BOOL m = FALSE;
                        if (toggleN) {                        /* Build 4.07: the queued click lists the
                                                                 window's attributed session pids */
                            int t;
                            for (t = 0; t < toggleN && s_audTogglePid[t] != pid; t++) {}
                            if (t < toggleN) sv->SetMute(toggleMuted, NULL);
                        }
                        if (SUCCEEDED(sv->GetMute(&m))) muted = m ? 1 : 0;
                        sv->Release();
                    }
                    c2->Release();
                }
                ctl->Release();
                if (pid) {
                    int k;
                    for (k = 0; k < nPk && pk[k].pid != pid; k++) {}
                    if (k == nPk && nPk < AUD_PK_N) {   /* every session PID lands here: a silent
                                                           process's mute state still matters */
                        pk[nPk].pid = pid; pk[nPk].peak = peak; pk[nPk].muted = muted; nPk++;
                    } else if (k < nPk) {
                        if (peak > pk[k].peak) pk[k].peak = peak;
                        pk[k].muted &= muted;           /* muted = ALL sessions of the PID */
                    }
                }
            }
        }
        se->Release();
    }
    /* Build 4.07: whose window is each session? The session answers the pid that OPENED the
       stream, which can own no window: Chromium's Audio Service (Chrome, Opera, Edge) is a
       child process, and a packaged app's windows belong to ApplicationFrameHost.exe. A
       session is credited to a window whose (a) pid owns it, (b) pid is the session's nearest
       window-owning ancestor in the process tree, or (c) AppUserModelID equals the session
       process's (packaged windows; the store windows of Windows 11's Media Player among
       them). foobar2000 keeps matching by (a) exactly as before. */
    {
        int cWp = 0, cPre = 0, got = 0;
        /* Build 4.16: a Toolhelp snapshot of every process, four times a second, is the dearest
           call of the tick and a parent never changes. Take it again only for a session pid the
           cached tree does not know, or after 5 s. */
        int stale = !cProcs || GetTickCount() - procTick > 5000;
        for (i = 0; i < nPk && !stale; i++) {
            int j;
            for (j = 0; j < cProcs && procs[j].pid != pk[i].pid; j++) {}
            stale = j == cProcs;
        }
        if (stale && nPk) { cProcs = AudParentMap(procs, 1024); procTick = GetTickCount(); }
        EnterCriticalSection(&g_csWin);
        if (g_win) {
            for (i = 0; i < g_cWin && cWp < MAX_WINDOWS; i++) {
                DWORD p = g_win[i].pid;
                int j;
                for (j = 0; j < cWp && wpids[j] != p; j++) {}
                if (j == cWp) wpids[cWp++] = p;
            }
            for (i = 0; i < g_cWin && cPre < 32; i++)   /* packaged windows still without AUMID */
                if (!g_win[i].aumid[0] && !lstrcmpiW(g_win[i].exe, L"ApplicationFrameHost.exe"))
                    { pre[cPre].h = g_win[i].hwnd; pre[cPre].pid = g_win[i].pid; pre[cPre].a[0] = 0; cPre++; }
        }
        LeaveCriticalSection(&g_csWin);
        for (i = 0; i < nPk; i++) AudAumidCached(pk[i].pid, pka[i]);   /* cached per pid */
        if (cProcs) {
            for (i = 0; i < nPk; i++) {
                DWORD a = AudParentOf(procs, cProcs, pk[i].pid);
                int d;
                anchor[i] = 0;
                for (d = 0; d < cWp && wpids[d] != pk[i].pid; d++) {}
                if (d < cWp) continue;                /* it has its own window: an app launched from Explorer or a terminal is not theirs */
                for (d = 0; d < AUD_WALK_DEPTH && a; d++) {
                    int j;
                    for (j = 0; j < cWp && wpids[j] != a; j++) {}
                    if (j < cWp) { anchor[i] = a; break; }   /* nearest window-owning ancestor wins */
                    a = AudParentOf(procs, cProcs, a);
                }
            }
        } else for (i = 0; i < nPk; i++) anchor[i] = 0;
        /* the window AUMIDs come from the shell's property store — fetched outside the lock,
           committed only while hwnd+pid still match what the prefetch captured */
        for (i = 0; i < cPre; i++)
            if (GetWindowAumid(pre[i].h, pre[i].a, 130)) got++;
        if (got) {
            EnterCriticalSection(&g_csWin);
            if (g_win)
                for (i = 0; i < cPre; i++)
                    if (pre[i].a[0]) {
                        int j;
                        for (j = 0; j < g_cWin; j++)
                            if (g_win[j].hwnd == pre[i].h && g_win[j].pid == pre[i].pid && !g_win[j].aumid[0])
                                { lstrcpynW(g_win[j].aumid, pre[i].a, 130); break; }
                    }
            LeaveCriticalSection(&g_csWin);
        }
    }
    EnterCriticalSection(&g_csWin);
    if (g_win) {
        for (i = 0; i < g_cWin; i++) {
            WinInfo* w = &g_win[i];
            BYTE old = w->audio, oldM = w->audioMuted;
            BYTE nS = 0;
            float peak = 0.f;
            int any = 0, muted = 1, k;
            for (k = 0; k < nPk; k++) {
                int hit = pk[k].pid == w->pid;                       /* (a) the window's own process */
                if (!hit && w->aumid[0] && pka[k][0])                /* (c) the packaged identity */
                    hit = !lstrcmpiW(pka[k], w->aumid);
                if (!hit && anchor[k])                               /* (b) a child process of it */
                    hit = anchor[k] == w->pid && lstrcmpiW(w->exe, L"explorer.exe");   /* the shell parents everything */
                if (!hit) continue;
                any = 1;
                if (pk[k].peak > peak) peak = pk[k].peak;
                muted &= pk[k].muted;
                if (nS < AUD_SESS_PER_WIN) w->audSess[nS++] = pk[k].pid;
            }
            w->audNSess = nS;
            if (any && peak > AUD_PEAK_ON) w->audio = AUD_HOLD_TICKS;
            else if (w->audio) w->audio--;
            w->audioMuted = any ? (BYTE)muted : 0;
            if (w->audioMuted) w->audio = AUD_HOLD_TICKS;  /* muted windows keep their badge:
                                                              the unmute click must stay put */
            if (w->audio != old || w->audioMuted != oldM) { w->dirty = 1; changed = 1; }
        }
    }
    LeaveCriticalSection(&g_csWin);
    return changed;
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
static void FastExeName(DWORD pid, WCHAR* exe)
{
    HANDLE hp;
    exe[0] = 0;
    if (pid && (hp = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid)) != NULL) {
        WCHAR path[MAX_PATH];
        DWORD cch = MAX_PATH;
        if (QueryFullProcessImageNameW(hp, 0, path, &cch))
            lstrcpynW(exe, PathFindFileNameW(path), 64);
        CloseHandle(hp);
    }
}

static void FastClassIcon(HWND h, HICON* cls)
{
    HICON source = ClassIconOf(h, 1);
    *cls = source && source != StockAppIcon() ? CopyIcon(source) : NULL;
}                                                       /* owned placeholder snapshot, never a borrowed class handle */

/* UI thread. Rebuilds g_win in z-order reusing the persistent cache. Strictly message-free:
   the show can never block on a foreign window. New windows get exe name + class icon here;
   titles and real icons arrive from the collector thread, which is woken right after the
   panel becomes visible and repaints the affected tiles. The whole pass holds g_csWin: the
   collector must not interleave between the snapshot and the commit, or its freshly fetched
   fields would be overwritten (and the moved HICONs leaked). */
static DWORD s_collectTick;                           /* when the last FastCollect committed (UI thread) */

static int FastCollect(void)
{
    HWND zlist[MAX_WINDOWS];
    int map[WIN_INDEX_MAP_N];          /* reused: HWND→old index, then PID→current snapshot index */
    unsigned h;
    int nz, nn = 0, i, k, chg, haveWorkArea = 0;
    RECT workArea = { 0, 0, 0, 0 };
    EnumCtx ctx;
    ctx.v = zlist; ctx.n = 0; ctx.cap = MAX_WINDOWS;
    {
        TimingScope timed(TIMED_ENUM);
        EnumWindows(FastEnumCb, (LPARAM)&ctx);
    }
    nz = ctx.n;
    short from[MAX_WINDOWS];                          /* old cache position of each new entry, -1 = new window */
    EnterCriticalSection(&g_csWin);
    if (nz > g_capWin) EnsureWinCap(nz);           /* the cache grows to the real window count */
    if (!g_win || !s_nwScratch) { LeaveCriticalSection(&g_csWin); return 0; }   /* alloc failed: keep the old set */
    if (nz > g_capWin) nz = g_capWin;              /* growth failed: list what fits, never write past the buffers */
    /* O(n) reuse of the persistent cache: open-addressing HWND→index map (was O(n²) nested scans).
       The hash folds pointer-width bits, so x64/ARM64 handles retain entropy as well as x86. */
    {
        BYTE live[MAX_WINDOWS];
        for (h = 0; h < WIN_INDEX_MAP_N; h++) map[h] = -1;
        ZeroMemory(live, (size_t)g_cWin);
        for (k = 0; k < g_cWin; k++) {
            h = WinIndexMapSlot(g_win[k].hwnd);
            while (map[h] >= 0) h = (h + 1) & (WIN_INDEX_MAP_N - 1);
            map[h] = k;
        }
        for (i = 0; i < nz; i++) {
            WinInfo* src = NULL;
            DWORD pid = ctx.pid[i];
            h = WinIndexMapSlot(zlist[i]);
            while (map[h] >= 0) {
                int old = map[h];
                if (g_win[old].hwnd == zlist[i]) {
                    if (g_win[old].pid == pid) { src = &g_win[old]; live[old] = 1; }
                    break;              /* same HWND, different PID = a new window identity */
                }
                h = (h + 1) & (WIN_INDEX_MAP_N - 1);
            }
            from[nn] = src ? (short)(src - g_win) : (short)-1;
            if (src) s_nwScratch[nn++] = *src;
            else {
                WinInfo* w = &s_nwScratch[nn++];
                ZeroMemory(w, sizeof(*w));
                w->hwnd = zlist[i];
                w->pid = pid;
            }
            /* 4.17: the cloak state is current from the first frame. A change means the desktop
               answer is stale too, so the collector asks the shell again at once. */
            {
                WinInfo* w = &s_nwScratch[nn - 1];
                const BYTE cloak = ctx.cloak[i];
                if (cloak != w->cloakCls) {
                    const int was = w->vdCur == VD_OTHER || w->cloakCls == 1 || w->cloakCls == 2;
                    if (w->cloakCls == 2 && w->vdCur == VD_OTHER) w->vdCur = VD_CURRENT;  /* leaving shell cloak: now on current desktop */
                    else if (cloak == 2 && w->vdCur == VD_CURRENT) {  /* entering shell cloak after desktop switch: assume other until collector confirms */
                        w->vdCur = VD_OTHER;
                        w->vdOk = 0;   /* ordinal tag waits for a real desktop id */
                    }
                    w->cloakCls = cloak;
                    w->vdGen = -1;
                    SnapForeignTransition(w, was, w->vdCur == VD_OTHER || cloak == 1 || cloak == 2);
                    w->dirty = 1;
                }
            }
        }
        for (i = 0; i < g_cWin; i++) if (!live[i]) WinResourcesFree(&g_win[i]);  /* drop what the new list does not keep */
        /* Build the PID index only after the current snapshot has been assembled. The old
           placement ran while nn was still zero, so it silently created an empty index. Reuse
           the HWND table's storage and seed it from surviving, already-enriched siblings. */
        for (h = 0; h < WIN_INDEX_MAP_N; h++) map[h] = -1;
        for (i = 0; i < nn; i++) if (s_nwScratch[i].seeded && s_nwScratch[i].pid) {
            DWORD pid = s_nwScratch[i].pid;
            h = PidIndexMapSlot(pid);
            while (map[h] >= 0 && s_nwScratch[map[h]].pid != pid)
                h = (h + 1) & (WIN_INDEX_MAP_N - 1);
            if (map[h] < 0) map[h] = i;
        }
    }
    for (i = 0; i < nn; i++) {                        /* message-free refresh + enrichment */
        s_nwScratch[i].hMon = MonitorOfWindow(s_nwScratch[i].hwnd, &workArea, &haveWorkArea); /* windows move and minimize */
        GetWindowRect(s_nwScratch[i].hwnd, &s_nwScratch[i].rcWin);    /* for the fullscreen classifier (no message) */
        if (!s_nwScratch[i].seeded) {
            int prior = -1;
            DWORD pid = s_nwScratch[i].pid;
            s_nwScratch[i].seeded = 1;
            /* Several top-level windows commonly belong to one process (browsers, IDEs,
               terminals). Reuse any same-PID executable name from the current snapshot,
               including a cached sibling later in z-order. The open-addressed PID index keeps
               this lookup linear overall and avoids repeated OpenProcess/query calls. Empty
               results are indexed too, so access-denied PIDs do not cause repeated failures. */
            if (pid) {
                h = PidIndexMapSlot(pid);
                while (map[h] >= 0 && s_nwScratch[map[h]].pid != pid)
                    h = (h + 1) & (WIN_INDEX_MAP_N - 1);
                prior = map[h];
            }
            if (prior >= 0) {
                lstrcpynW(s_nwScratch[i].exe, s_nwScratch[prior].exe, ARRAYSIZE(s_nwScratch[i].exe));
                s_nwScratch[i].exeLen = s_nwScratch[prior].exeLen;
            } else {
                FastExeName(pid, s_nwScratch[i].exe);
                s_nwScratch[i].exeLen = (WORD)lstrlenW(s_nwScratch[i].exe);
                if (pid) map[h] = i;
            }
            FastClassIcon(s_nwScratch[i].hwnd, &s_nwScratch[i].clsIcon);
            /* Build 4.04: convert the placeholder's pixels here — new windows are rare, so the
               ~0.5 ms DrawIconEx keeps the first frame's header icon without waiting for the
               collector's ensure pass (the 4.03 behaviour, minus the show-path LRU). */
            s_nwScratch[i].iconPx = s_nwScratch[i].clsIcon && PanelUseD2D() ? IconPixelsMake(s_nwScratch[i].clsIcon, ICON_PX_SMALL) : NULL;
            s_nwScratch[i].iconSer = s_nwScratch[i].iconPx ? ++s_iconPxSerial : 0;
            lstrcpynW(s_nwScratch[i].cls, ctx.cls[i], ARRAYSIZE(s_nwScratch[i].cls));
                /* tooltip: reuse the class captured by the EnumWindows pass */
        }
        if (pIntTitle) {                              /* the kernel's own caption: no message, no UIPI limit, */
            WCHAR t[MAX_TITLE];                       /* so the first frame already carries the real titles */
            if (pIntTitle(s_nwScratch[i].hwnd, t, MAX_TITLE) > 0) {
                t[MAX_TITLE - 1] = 0;
                if (wcscmp(s_nwScratch[i].title, t)) {       /* a retitle repaints its tile (live session) */
                    lstrcpyW(s_nwScratch[i].title, t);
                    s_nwScratch[i].titleLen = (WORD)lstrlenW(s_nwScratch[i].title);
                    s_nwScratch[i].dirty = 1;
                }
                s_nwScratch[i].gen = g_colGen;        /* settled: the collector need not ask the window */
            }
        }
    }
    chg = nn != g_cWin;                               /* did the window set or its order change? */
    for (i = 0; !chg && i < nn; i++) chg = s_nwScratch[i].hwnd != g_win[i].hwnd || s_nwScratch[i].pid != g_win[i].pid;
    /* Both arrays have identical capacity and 64-byte alignment. No reader keeps a raw g_win
       pointer beyond g_csWin, so swapping is the commit: it avoids a potentially large copy of
       every WinInfo (including the thumbnail slots) on each structural snapshot. The old cache
       becomes the next rebuild buffer; its duplicate handle values are non-owning scratch data. */
    /* the thumbnail pool is indexed by cache position: registrations must follow their window */
    if (chg && s_thumbs && s_thumbRc) {
        size_t per = (size_t)s_thumbPer;
        HTHUMBNAIL* t = (HTHUMBNAIL*)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(HTHUMBNAIL) * (size_t)g_capWin * per);
        RECT* rc = (RECT*)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(RECT) * (size_t)g_capWin * per);
        if (t && rc) {
            for (i = 0; i < nn; i++) if (from[i] >= 0) {
                memcpy(t + (size_t)i * per, WinThumbs(from[i]), sizeof(HTHUMBNAIL) * per);
                memcpy(rc + (size_t)i * per, WinThumbRc(from[i]), sizeof(RECT) * per);
            }
            HeapFree(GetProcessHeap(), 0, s_thumbs);
            HeapFree(GetProcessHeap(), 0, s_thumbRc);
            s_thumbs = t;
            s_thumbRc = rc;
        } else {                                      /* no memory: release all, they re-register on the next paint */
            for (i = 0; i < g_cWin; i++) ClearThumbs(&g_win[i]);
            if (t) HeapFree(GetProcessHeap(), 0, t);
            if (rc) HeapFree(GetProcessHeap(), 0, rc);
        }
    }
    {
        WinInfo* old = g_win;
        g_win = s_nwScratch;
        s_nwScratch = old;
    }
    g_cWin = nn;
    LeaveCriticalSection(&g_csWin);
    s_collectTick = GetTickCount();                   /* the show's freshness skip reads this */
    return chg;
}

typedef struct { HWND h; DWORD pid; int need; WORD enumIndex; BYTE noCls; } Work; /* class name is borrowed from this pass's EnumCtx */

/* Open-addressed HWND index. CollectStep builds it while holding g_csWin before each
   lookup phase; a fresh map is required after FetchOne because FastCollect may have reordered
   or replaced the cache while the collector was outside the lock. */
static unsigned WinIndexMapSlot(HWND h)
{
    ULONG_PTR v = (ULONG_PTR)h >> 3;
#if defined(_WIN64)
    v ^= v >> 32;                         /* fold the upper handle bits on x64 and ARM64 */
#endif
    v ^= v >> 16;
    v ^= v >> 8;
    return (unsigned)v & (WIN_INDEX_MAP_N - 1);
}
static unsigned PidIndexMapSlot(DWORD pid)
{
    /* DWORD arithmetic is deliberately 32-bit on x86, x64 and ARM64. */
    return (unsigned)((pid * 2654435761u) >> 23) & (WIN_INDEX_MAP_N - 1);
}
static void WinIndexMapBuild(int* map)
{
    int i;
    for (i = 0; i < WIN_INDEX_MAP_N; i++) map[i] = -1;
    if (!g_win) return;
    for (i = 0; i < g_cWin; i++) {
        unsigned slot = WinIndexMapSlot(g_win[i].hwnd);
        while (map[slot] >= 0) slot = (slot + 1) & (WIN_INDEX_MAP_N - 1);
        map[slot] = i;
    }
}
static int WinIndexMapFind(const int* map, HWND h)
{
    unsigned slot = WinIndexMapSlot(h);
    while (map[slot] >= 0) {
        int i = map[slot];
        if (g_win[i].hwnd == h) return i;
        slot = (slot + 1) & (WIN_INDEX_MAP_N - 1);
    }
    return -1;
}

/* collector-thread pass: complete the cached fields of the windows already in g_win — icons once,
   titles once per generation (every show starts a new one). Structural changes (add/drop) are
   left to the UI thread, which runs FastCollect on its own. Returns a bit mask: 1 = fields
   changed, 2 = the window set differs, 4 = the time budget ran out and work is left. */
/* Build 4.12: the snapshot answers to the desktop AND the cloak state. A window that just
   became a snapshot candidate (moved to a foreign desktop, or got cloaked in place — the
   desktop API reports app-cloaked windows as current-desktop, so the cloak class is the
   only honest signal) gets a fresh capture budget; one that came back to the current
   desktop uncloaked drops its snapshot: its live DWM thumbnail works again and the memory
   goes back. */
static void SnapForeignTransition(WinInfo* w, int was, int now)
{
    if (now && !was) {
        w->snapTries = 0;
        w->snapFlat = 0; w->snapFlatTries = 0;
    } else if (!now && was && w->snapHbm) {
        DibDiscard(w->snapHbm);
        w->snapHbm = NULL; w->snapBits = NULL; w->snapW = w->snapH = 0;
        w->snapTries = 0; w->snapFlat = 0; w->snapFlatTries = 0;
    }
}

static int CollectStep(void)
{
    HWND zlist[MAX_WINDOWS];
    Work work[MAX_WINDOWS];
    LONG gen = g_colGen;
    int nz, changed = 0, diff = 0, i, nWork = 0, nDone = 0;
    int map[WIN_INDEX_MAP_N];
    DWORD t0 = GetTickCount();
    EnumCtx ctx;
    ctx.v = zlist; ctx.n = 0; ctx.cap = MAX_WINDOWS;
    EnumWindows(FastEnumCb, (LPARAM)&ctx);
    nz = ctx.n;
    EnterCriticalSection(&g_csWin);
    if (!g_win) { LeaveCriticalSection(&g_csWin); return 0; }  /* shutting down */
    WinIndexMapBuild(map);
    if (g_cWin != nz) diff = 2;
    for (i = 0; i < nz; i++) {                           /* z-order = tile order: front windows first */
        DWORD pid = ctx.pid[i];
        int wi = WinIndexMapFind(map, zlist[i]), need;
        if (wi < 0 || g_win[wi].pid != pid) { diff = 2; continue; } /* missing or reused HWND */
        need = (g_win[wi].gen != gen ? NEED_TITLE : 0) | (g_win[wi].haveIcon ? 0 : NEED_ICON);
        /* the desktop filter and the "Desktop N" labels want fresh classification once
           per generation, plus any window the shell never answered for */
        /* 4.17: its own generation. FastCollect settles the title's, so keying on NEED_TITLE
           never refreshed the desktop of a titled window */
        if (g_pVdm && (g_win[wi].vdGen != gen || g_win[wi].vdCur == VD_UNKNOWN)) need |= NEED_VD;
        if (need) {
            work[nWork].h = zlist[i];
            work[nWork].pid = g_win[wi].pid;
            work[nWork].need = need;
            work[nWork].enumIndex = (WORD)i;
            /* AltTabio #81: windows without a usable class-icon snapshot are queried first so
               a slow class-icon peer cannot exhaust the budget before their WM_SETICON lands.
               clsIcon is the owned snapshot captured by FastCollect, so no extra class-style
               kernel queries are needed here. */
            work[nWork].noCls = (BYTE)((need & NEED_ICON) && !g_win[wi].clsIcon);
            nWork++;
        }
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
        FetchOne(work[i].h, work[i].pid, work[i].need, ctx.cls[work[i].enumIndex], &s_resScratch[i]);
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
    WinIndexMapBuild(map);                               /* cache may have changed while FetchOne ran */
    for (i = 0; i < nDone; i++) {
        const FetchRes* r = &s_resScratch[i];
        int wi = WinIndexMapFind(map, r->h);
        DWORD livePid = 0;
        WinInfo* w;
        if (!r->valid || wi < 0 || g_win[wi].pid != r->pid ||
            !GetWindowThreadProcessId(r->h, &livePid) || livePid != r->pid) { /* stale/reused HWND */
            if (r->ownIcon && r->icon) DestroyIcon(r->icon);
            continue;
        }
        w = &g_win[wi];
        if (r->need & NEED_TITLE) {
            w->gen = gen;                                /* settled, even when blocked (UIPI) */
            if (r->tOk && wcscmp(w->title, r->title)) {
                lstrcpynW(w->title, r->title, MAX_TITLE);
                w->titleLen = (WORD)lstrlenW(w->title);
                w->dirty = 1; changed = 1;
            }
        }
        if ((r->need & NEED_ICON) && !w->haveIcon) {
            if (w->icon) {
                if (w->ownIcon) DestroyIcon(w->icon);
            }
            w->icon = r->icon;
            w->ownIcon = (BYTE)r->ownIcon;
            IconPixelsFree(w->iconPx); w->iconPx = NULL;   /* stale pixels: the ensure pass remakes them */
            if (r->ownIcon && w->clsIcon) { DestroyIcon(w->clsIcon); w->clsIcon = NULL; }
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
        if (r->need & NEED_VD) w->vdGen = gen;
        if (r->vd && (r->vd != w->vdCur || (r->vdOk && !w->vdOk))) {
            int foreignWas = (w->vdCur == VD_OTHER) || w->cloakCls == 1 || w->cloakCls == 2;
            w->vdCur = r->vd;                            /* label repaints via dirty; a tile that left
                                                            the current desktop leaves the panel at
                                                            the next reconcile poll (FilterList) */
            if (r->vdOk) { w->vdId = r->vdId; w->vdOk = 1; }
            SnapForeignTransition(w, foreignWas,
                                  (w->vdCur == VD_OTHER) || w->cloakCls == 1 || w->cloakCls == 2);
            w->dirty = 1; changed = 1;
        }
        if (r->cloak != 0xFF && r->cloak != w->cloakCls) {
            int foreignWas = (w->vdCur == VD_OTHER) || w->cloakCls == 1 || w->cloakCls == 2;
            w->cloakCls = r->cloak;                      /* app-cloak flips at runtime: screenshot
                                                            protection, RDP sessions, shell chrome */
            SnapForeignTransition(w, foreignWas,
                                  (w->vdCur == VD_OTHER) || w->cloakCls == 1 || w->cloakCls == 2);
            w->dirty = 1; changed = 1;
        }
    }
    LeaveCriticalSection(&g_csWin);
    return changed | diff | (nDone < nWork ? 4 : 0);
}

static DWORD WINAPI CollectorThread(LPVOID p)
{
    HRESULT coHr;
    int comReady;
    (void)p;
    coHr = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    comReady = SUCCEEDED(coHr);                       /* S_FALSE is initialized too; failures are not */
    if (comReady) VdInit();                           /* IVirtualDesktopManager on this apartment only */
    for (;;) {
        /* Hidden, the old code slept INFINITE: snapshot captures and splash refreshes only
           advanced during the 1–2 s a user holds Alt, so a splash never resolved and foreign
           previews stayed cold until the first press. While s_snapPending says capturable
           snapshot work remains, the hidden thread polls every SNAP_HIDDEN_POLL_MS; the scan
           clears the flag the moment nothing capturable is left and the old sleep returns. */
        DWORD wr = WaitForSingleObject(g_hColWake,
                                       g_bVisible ? AUD_POLL_MS :
                                       (s_snapPending ? SNAP_HIDDEN_POLL_MS : INFINITE));
        if (!g_bRun || wr == WAIT_FAILED) break;
        if (wr == WAIT_TIMEOUT && g_bVisible) {       /* visible: the audio badge's 4 Hz tick;
                                                         hidden timeouts (snapshot work pending)
                                                         fall through to the full pass below */
            if (AudioTick()) PostMessageW(g_hMsgWnd, WM_APP_ASYNC, 1, 0);
            continue;
        }
        {
            int st;
            if (comReady && !g_pVdm) VdInit();        /* 4.17: the shell may not have been up yet */
            FsFrameCapture();                         /* the fullscreen frame request, if one is pending */
            st = CollectStep();
            if (g_bRun && SnapCapturePass()) st |= 1; /* Build 4.12: foreign-desktop snapshots, 2 per wake */
            if (g_bRun && IconPixelsEnsure()) st |= 5;   /* four per pass: go on until every tile has its pixels */
            if (g_bRun && AudioTick()) st |= 1;
            if (g_bRun && (st & 3)) PostMessageW(g_hMsgWnd, WM_APP_ASYNC, (WPARAM)(st & 3), 0);
            if (g_bRun && (st & 4)) SetEvent(g_hColWake); /* budget ran out: carry on right away */
        }
    }
    if (comReady) {
        VdShutdown();                                 /* released where it was created (same apartment) */
        AudioShutdown();
        CoUninitialize();
    }
    return 0;
}

static void StartCollector(void)
{
    g_bCollectorAttempted = 1;
    g_hColWake = CreateEventW(NULL, FALSE, FALSE, NULL);
    if (g_hColWake)
        g_hColThread = CreateThread(NULL, 0, CollectorThread, NULL, 0, NULL);
    if (g_hColThread) {
        SetThreadPriority(g_hColThread, THREAD_PRIORITY_BELOW_NORMAL);
        TraySetFault(TRAY_FAULT_NONE);
    } else {
        if (g_hColWake) { CloseHandle(g_hColWake); g_hColWake = NULL; }
        TraySetFault(TRAY_FAULT_COLLECTOR); /* snapshots can still work, but titles/icons cannot be completed */
    }
}

static void StopCollector(void)
{
    DWORD wr = WAIT_OBJECT_0;
    g_bRun = 0;
    if (g_hColWake) SetEvent(g_hColWake);
    if (g_hColThread) {
        /* Do not let a shell handler park the UI / low-level hook beyond the shared budget.
           A worker that misses this join may still be using s_resScratch and g_hColWake after
           FetchOne returns. Keep both alive until FreeWinCache can prove it exited; if it is
           still running then, process teardown reclaims this one bounded shutdown remainder. */
        wr = WaitForSingleObject(g_hColThread, HOOK_BUDGET_MS);
        if (wr == WAIT_OBJECT_0) {
            CloseHandle(g_hColThread); g_hColThread = NULL;
            if (g_hColWake) { CloseHandle(g_hColWake); g_hColWake = NULL; }
        } else {
            s_colDetached = 1;
        }
    } else if (g_hColWake) {
        CloseHandle(g_hColWake); g_hColWake = NULL;
    }
}

/* exe names are filled by FastCollect; elevated or blocked titles fall back to them */
/* Folded search needle: updated only when g_szSearch changes. Folding once per keystroke
   replaces per-window StrStrIW (which re-folds every character of every title/exe). */

/* Case-insensitive substring: needle is already lower-folded; hay is folded on the fly.
   ASCII fast path (the common title/exe alphabet) avoids towlower. */
static int MatchFolded(const WCHAR* hay, int hayLen, const WCHAR* needle, int nLen)
{
    int i, j;
    if (!nLen) return 1;
    if (hayLen < nLen) return 0;
    for (i = 0; i <= hayLen - nLen; i++) {
        for (j = 0; j < nLen; j++) {
            WCHAR c = hay[i + j];
            if (c >= L'A' && c <= L'Z') c = (WCHAR)(c + 32);
            else if (c > 127) c = (WCHAR)towlower(c);
            if (c != needle[j]) break;
        }
        if (j == nLen) return 1;
    }
    return 0;
}

static void SearchNeedleSync(void)
{
    int i;
    if (s_searchNeedleReady && !wcscmp(s_searchNeedle, g_szSearch)) return;
    lstrcpynW(s_searchNeedle, g_szSearch, MAX_SEARCH);
    for (i = 0; s_searchNeedle[i] && i < MAX_SEARCH - 1; i++) {
        WCHAR c = s_searchNeedle[i];
        if (c >= L'A' && c <= L'Z') c = (WCHAR)(c + 32);
        else if (c > 127) c = (WCHAR)towlower(c);
        s_searchFold[i] = c;
    }
    s_searchFold[i] = 0;
    s_searchFoldLen = i;
    s_searchNeedleReady = 1;
}

static SC_INLINE int MatchSearch(const WinInfo* w)
{
    /* No active search is the common Alt+Tab path — keep it a predicted-taken early out. */
    if (!s_searchFoldLen) [[likely]] return 1;
    if (MatchFolded(w->title, (int)w->titleLen, s_searchFold, s_searchFoldLen)) return 1;
    return w->exe[0] && MatchFolded(w->exe, (int)w->exeLen, s_searchFold, s_searchFoldLen);
}

/* tiles are the collected windows that pass the monitor restriction and the search filter */
/* the filter+partition rule shared by every rebuild: the per-monitor restriction when the
   panel shows on one monitor AND the user asked each list to carry its own monitor's
   windows (Build 4.06 — the checkbox governs here too: unchecked means the one panel lists
   every window, exactly like Windows 11's own switcher; the old code restricted
   unconditionally, which made the checkbox dead in this mode), plus the search query, over
   the z-order snapshot (message-free). idx[] receives the g_win indices; ids[] optionally
   receives the same entries as identities for the reconciler. */
static int FilterList(int* idx, WinIdent* ids)
{
    int i, n = 0;
    HMONITOR only = NULL;
    /* Search needle outside the lock; mon/vd/match under lock stays short (no heap). */
    SearchNeedleSync();
    if (g_cMon > 0 && !g_cfg.showOnAllMonitors && g_cfg.onlyOnThisMonitor) {
        int am = (g_iActiveMon >= 0 && g_iActiveMon < g_cMon) ? g_iActiveMon : 0;
        only = g_mons[am].hMon;
    }
    EnterCriticalSection(&g_csWin);
    for (i = 0; i < g_cWin; i++) {
        if (only && g_win[i].hMon != only) [[unlikely]] continue;
        if (!g_cfg.vdMode && g_win[i].vdCur == VD_OTHER) [[unlikely]] continue;
        /* Build 4.13: a shell-cloaked window is either on another desktop or a suspended UWP
           ghost frame. 4.17: list only when classified OTHER (unknown kept out so cold-start
           ghosts never appear). 4.18: after a desktop switch FastCollect may tentatively set
           OTHER before the collector confirms the id; vdOk is still required only for the
           "Desktop N" strip, not for listing. */
        if (g_win[i].cloakCls == 2 && g_win[i].vdCur != VD_OTHER) [[unlikely]] continue;
        if (g_win[i].excluded && !g_showExcl) [[unlikely]] continue;   /* Build 4.35: hide excluded unless Shift */
        if (!MatchSearch(&g_win[i])) continue;
        idx[n] = i;
        if (ids) { ids[n].hwnd = g_win[i].hwnd; ids[n].pid = g_win[i].pid; }
        n++;
    }
    LeaveCriticalSection(&g_csWin);
    return n;
}

static SC_INLINE void RebuildTiles(void)
{
    g_cTile = FilterList(g_tile, NULL);
    s_wheelPin = -1;                    /* tile indexes shifted: the wheel anchor is stale */
}

/* did a rebuild leave the very same tiles in the very same places? callers snapshot g_tile
   before the rebuild and pass the copy back (WM_APP_SEARCH and WM_APP_ASYNC share it) */
static SC_INLINE int TilesUnchanged(const int* prev, int prevCnt)
{
    return prevCnt == g_cTile && !memcmp(prev, g_tile, (size_t)g_cTile * sizeof(int));
}

/* ---- theme ---- */
static int RegDword(LPCWSTR sub, LPCWSTR name, DWORD* out)
{
    DWORD cb = sizeof(DWORD), t = 0;
    return RegGetValueW(HKEY_CURRENT_USER, sub, name, RRF_RT_REG_DWORD, &t, out, &cb) == ERROR_SUCCESS;
}

static void DeleteTheme(void)
{
    /* each brush on its own guard: if CreateSolidBrush ran out of GDI handles mid-theme, the
       surviving brushes must still die — the old outer g_th.bPanel guard skipped them all */
    if (g_th.bPanel)   DeleteObject(g_th.bPanel);
    if (g_th.bSel)     DeleteObject(g_th.bSel);
    if (g_th.bUnsel)   DeleteObject(g_th.bUnsel);
    if (g_th.bClose)   DeleteObject(g_th.bClose);
    if (g_th.bThumb)   DeleteObject(g_th.bThumb);
    if (g_th.bSbThumb) DeleteObject(g_th.bSbThumb);   /* Build 4.08: the scrollbar capsule pair */
    if (g_th.bSbTrack) DeleteObject(g_th.bSbTrack);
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
        g_th.sbThumb = RGB(136, 136, 136); g_th.sbTrack = RGB(219, 219, 219);
    } else {
        g_th.panel = RGB(32, 32, 32); g_th.tileSel = RGB(40, 40, 40); g_th.tileUnsel = RGB(11, 11, 11);
        g_th.stroke = RGB(10, 10, 10); g_th.text = RGB(255, 255, 255); g_th.textDim = RGB(197, 197, 197);
        g_th.thumbStroke = RGB(66, 66, 66);
        g_th.accent = light2;
        g_th.sbThumb = RGB(158, 158, 158); g_th.sbTrack = RGB(52, 52, 52);   /* measured on Win11's strip */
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
        g_th.sbThumb = txt; g_th.sbTrack = win;   /* track melts into the tile fill: capsule only */
    }
    g_th.bPanel = CreateSolidBrush(g_th.panel);
    g_th.bSel = CreateSolidBrush(g_th.tileSel);
    g_th.bUnsel = CreateSolidBrush(g_th.tileUnsel);
    g_th.bClose = CreateSolidBrush(RGB(193, 21, 36));
    g_th.bThumb = CreateSolidBrush(g_th.thumbStroke);
    g_th.bSbThumb = CreateSolidBrush(g_th.sbThumb);   /* Build 4.08 */
    g_th.bSbTrack = CreateSolidBrush(g_th.sbTrack);
}

/* ---- layout (pure) ---- */
/* UI thread: tile positions whose thumbnail fell back during the last reveal — they repaint in
   the same tick so the centred-icon / "Fullscreen app" fallback is on the first frame */
static int s_thumbFlip[MAX_WINDOWS];
static int s_thumbFlipN;

/* the fingerprint folds everything a chrome paint reads, in a fixed order: theme epoch,
   renderer, selection/hover/search state, the fullscreen frame identity, and per overlay the
   geometry plus each tile's identity, position, fullscreen class, desktop state and icon
   presence. Collector field changes always ride the dirty flags, which PaintHit checks too. */
static ULONGLONG PaintHash(void)
{
    ULONGLONG h = 1469598103934665603ULL;         /* FNV-1a 64 */
    int i, j;
    #define PH(x) { h ^= (ULONGLONG)(DWORD)(ULONG_PTR)(x); h *= 1099511628211ULL; }
    PH(g_themeEpoch) PH(g_iSelected) PH(g_iHot) PH(g_bHotX)
    PH(g_pressP) PH(g_pressId.hwnd)                   /* Build 4.08: the press-shrunk tile is a paint input */
    PH(g_cTile) PH(g_cOv)
    /* the per-monitor filter and the cache behind g_tile are paint inputs too: the ALT-down
       pre-paint and the show resolve the active monitor independently, and a topology change
       or a fresh snapshot re-filters the set without moving any already-stamped tile. Every
       one of them folded here is a stale first frame that cannot happen. */
    PH(g_iActiveMon) PH(g_cMon) PH(g_cWin)
    /* Build 4.06: the two monitor settings and the scrollbar choice are paint inputs (the
       per-monitor filter decides g_tile, the checkbox decides each overlay's list, and the
       scrollbar decides the panel's size and the tile offset) — folding them makes a frame
       painted under the previous Preferences values impossible to reuse. */
    PH(g_cfg.showOnAllMonitors) PH(g_cfg.onlyOnThisMonitor) PH(g_cfg.useScrollbar)
    PH(g_cfg.vdMode)                                  /* other-desktop tiles / Desktop-N strips */
    PH(g_fsId.hwnd) PH(g_fsId.pid) PH(g_fsW) PH(g_fsH)
    for (const WCHAR* q = g_szSearch; *q; q++) PH(*q)          /* the band's own text */
    for (i = 0; i < g_cOv; i++) {
        const Overlay* o = &g_ov[i];
        PH(o->hMon) PH(o->dpi) PH(o->L.pw) PH(o->L.ph) PH(o->cnt)
        for (j = 0; j < o->cnt; j++) {
            const WinInfo* w = &g_win[g_tile[o->list[j]]];
            PH(o->list[j])
            PH(o->tr[j].left) PH(o->tr[j].top) PH(o->tr[j].right) PH(o->tr[j].bottom)
            PH(w->hwnd) PH(w->pid) PH(w->fsClass) PH(w->vdCur) PH(w->icon != NULL) PH(w->clsIcon != NULL)
            PH(w->audio) PH(w->audioMuted)           /* the badge is paint input: stale badges and
                                                        stale mute glyphs otherwise (Build 4.05) */
        }
    }
    #undef PH
    return h;
}

static ULONGLONG s_phCache;               /* PaintHit's folded fingerprint, reused by the next PaintStamp */
static int       s_phFresh;

/* call under g_csWin right after a full chrome paint: the DIBs now hold exactly this state */
static void PaintStamp(void)
{
    /* PaintHit caches the fingerprint it folded on a miss, and the PaintStamp that follows
       that miss reuses it: one fold over the tiles per show instead of two (Build 3.09).
       Only a MISS marks the cache — a hit leaves nothing behind, so a later stamp (the
       pre-paint's) always folds its own fresh state. Both functions run under g_csWin on
       the UI thread: the cache cannot interleave. */
    if (s_phFresh) { g_preHash = s_phCache; s_phFresh = 0; }
    else g_preHash = PaintHash();
    g_preTick = GetTickCount();
    g_preValid = 1;
}

/* call under g_csWin where PaintChromeFull would run: 1 = the DIBs already hold exactly the
   frame this layout would paint again (the pre-paint's, while it is fresh and nothing —
   geometry, tile set, titles, icons, theme, renderer — has drifted). The dirty scan is what
   makes it safe: every collector change a paint would show sets a dirty flag. */
static int PaintHit(void)
{
    int p;
    s_phFresh = 0;
    if (!g_preValid || g_themeDirty) return 0;
    if (GetTickCount() - g_preTick > PREPAINT_TTL_MS) return 0;
    for (p = 0; p < g_cTile; p++)
        if (g_win[g_tile[p]].dirty) return 0;
    s_phCache = PaintHash();
    if (s_phCache != g_preHash) { s_phFresh = 1; return 0; }
    return 1;
}

/* ---- Build 4.04: the GPU panel's paint stamp ----
   PaintHash/PaintStamp/PaintHit already skip redundant chrome paints for the GDI/D2D-DC
   backbuffers. The GPU panel joins them because its per-monitor swapchains now stay warm
   across a hide: a committed DComp visual keeps showing its last frame while the host HWND
   is cloaked or hidden, so a show whose fingerprint matches the surface's stamp — theme
   clean, no dirty tiles, surfaces alive, inside the TTL — needs NO render and NO Commit:
   the reveal exposes the stored frame as-is. The stamp folds the same complete input set
   PaintHash always folded (geometry, dpi, theme epoch, tile set, identity, fullscreen
   class, desktop state, icon presence, audio badge, search); a paint input that is not
   folded there would be a stale first frame by definition, so the GPU hit is exactly as
   safe as the GDI one. Repeat Alt+Tab bursts — the common case — pay zero chrome CPU. */
static ULONGLONG s_gpuHash[MAX_MONITORS];
static DWORD     s_gpuTick[MAX_MONITORS];
static BYTE      s_gpuValid[MAX_MONITORS];
/* Build 4.09: the watchdog returns warm swapchains after a full MINUTE, not 15 s. Each idle
   chain holds VRAM (two flip buffers per monitor) and buys instant re-shows: every Alt+Tab
   within the minute skips the swapchain re-creation tax entirely — the "more VRAM, snappier
   panel" trade the user asked for. RAM never grows with it: the buffers are GPU-resident
   composition surfaces, and the CPU-side DIB pool keeps its own short idle window. */
#define GPU_PANEL_IDLE_MS 60000              /* watchdog returns warm swapchains after this */

static void GpuStampInvalidate(int slot)
{
    if (slot >= 0 && slot < MAX_MONITORS) s_gpuValid[slot] = 0;
}

/* a settings epoch (Preferences Apply): every warm surface painted under the previous
   values becomes unclaimable, whatever its fingerprint says */
static void GpuStampInvalidateAll(void)
{
    int i;
    for (i = 0; i < MAX_MONITORS; i++) s_gpuValid[i] = 0;
}

/* call under g_csWin once every painted overlay's surface is in sync with the current
   state: full paints (LayoutOverlay's last-overlay point) and complete dirty passes alike */
static void GpuStampSync(void)
{
    int i;
    ULONGLONG h;
    DWORD tick;
    if (!PanelUseGpuD2D() || s_panelGpuOff) return;
    h = PaintHash();
    tick = GetTickCount();
    for (i = 0; i < MAX_MONITORS; i++) {
        if (D2dGpuPanelIsReady(&s_panelGpu[i])) {
            s_gpuHash[i] = h;
            s_gpuTick[i] = tick;
            s_gpuValid[i] = 1;
        } else s_gpuValid[i] = 0;
    }
}

/* the warm GPU surface already holds exactly this frame; s_phCache may carry the fingerprint
   PaintHit folded on its own miss — one fold per show instead of two (Build 3.09's trick) */
static int GpuPaintHit(const Overlay* o)
{
    int slot, p;
    ULONGLONG h;
    if (!o || !PanelUseGpuD2D() || s_panelGpuOff || g_themeDirty) return 0;
    slot = (int)(o - g_ov);
    if (slot < 0 || slot >= MAX_MONITORS || !s_gpuValid[slot]) return 0;
    if (!D2dGpuPanelIsReady(&s_panelGpu[slot])) return 0;
    if (GetTickCount() - s_gpuTick[slot] > PREPAINT_TTL_MS) return 0;
    for (p = 0; p < g_cTile; p++)
        if (g_win[g_tile[p]].dirty) return 0;
    if (s_phFresh) h = s_phCache;
    else h = PaintHash();
    if (h != s_gpuHash[slot]) return 0;
    return 1;
}

static void PanelGpuSlotFree(int slot)
{
    if (slot < 0 || slot >= MAX_MONITORS) return;
    D2dGpuPanelFree(&s_panelGpu[slot]);
    GpuStampInvalidate(slot);
}

/* watchdog: a warm surface nobody re-showed within 15 s returns its VRAM (the DIB pool's
   DibPoolAge philosophy, mirrored for composition swapchains). Only while hidden: freeing a
   visible panel's swapchain would blank it until the next paint. */
static void PanelGpuAge(void)
{
    int i, freed = 0;
    DWORD tick = GetTickCount();
    if (s_panelGpuOff || g_bVisible) return;
    for (i = 0; i < MAX_MONITORS; i++) {
        if (!s_panelGpu[i].bitmap) continue;
        if (!s_gpuValid[i] || tick - s_gpuTick[i] > GPU_PANEL_IDLE_MS) { PanelGpuSlotFree(i); freed = 1; }
    }
    if (freed) D2dGpuPanelTrim();                  /* Build 4.14: D2D and driver caches too */
}

/* ---- idle GPU retry ----
   One retry of a failed GPU path, IDLE_RETRY_MS after the LAST hide. 4Tab no longer empties its
   working set here: paging it all back in was paid by the first Alt+Tab after a pause. */
#define IDLE_RETRY_MS 60000                   /* same keep as the warm GPU swapchains */
static DWORD s_idleTick;                      /* armed by HideSwitcher, 0 = nothing pending */

static void IdleRetryAge(void)
{
    if (g_bVisible || g_bShuttingDown || !s_idleTick) return;
    if (GetTickCount() - s_idleTick < IDLE_RETRY_MS) return;
    GpuRearm(0);                                   /* idle: the safe moment to retry a failed GPU path */
    s_idleTick = 0;
}

static void ComputeLayout(int workW, int workH, int dpi, int count, int strip,
                           int gap, int mx, int my, Layout* L)
{
    int availW = workW * PANEL_MAX_W_PCT / 100 - 2 * mx;
    int availH = workH * PANEL_MAX_H_PCT / 100 - 2 * my - strip;
    int maxW = Sc(TILE_W_D, dpi), minPW = Sc(EMPTY_W_D, dpi);
    int c, bestC = 1, bestW = 0, rows, used, contentH;
    ZeroMemory(L, sizeof(*L));
    L->gap = gap;                                 /* TilePos reads it from here — no rescale per call */
    if (count < 1) {
        L->pw = minPW; L->ph = 2 * my + strip + Sc(EMPTY_H_D, dpi);
        return;
    }
    if (g_cfg.useScrollbar) {
        /* Build 4.06: Windows 11's own switcher — tiles NEVER shrink. The grid runs at the
           full Win11 tile size, caps at four columns, and a taller list scrolls vertically
           (scrollMax > 0 → the panel becomes the viewport's height and the scrollbar rides
           SB_GAP_D right of the tile field). A degenerate work area that cannot even show
           one full-size tile falls back to shrinking that one row instead of overflowing. */
        int fit = (availW + gap) / (maxW + gap);
        int cw, ch;
        c = count < fit ? count : fit;            /* never pad empty columns */
        if (c > SB_MAX_COLS) c = SB_MAX_COLS;
        if (c < 1) c = 1;
        cw = maxW;
        if (cw > availW) cw = availW;             /* a narrow work area still owns the width */
        if (cw < 24) cw = 24;
        ch = cw * TILE_H_D / TILE_W_D;
        if (ch > availH) {                        /* tiny screen: one shrunk row still beats a broken layout */
            cw = availH * TILE_W_D / TILE_H_D;
            if (cw > maxW) cw = maxW;
            if (cw < 24) cw = 24;
            ch = cw * TILE_H_D / TILE_W_D;
        }
        rows = (count + c - 1) / c;
        L->cw = cw; L->ch = ch;
        L->cols = c; L->rows = rows;
        L->used = c * cw + (c - 1) * gap;
        contentH = rows * ch + (rows - 1) * gap;
        L->visRows = (availH + gap) / (ch + gap);
        if (L->visRows < 1) L->visRows = 1;
        if (L->visRows > rows) L->visRows = rows; /* the page never exceeds the grid */
        if (contentH > availH) {
            L->scrollMax = contentH - availH;
            L->pw = 2 * mx + L->used + Sc(SB_GAP_D, dpi) + Sc(SB_W_D, dpi);
            L->ph = 2 * my + strip + availH;
            L->ox = mx;                           /* the strip owns the right edge: no centering */
        } else {
            L->scrollMax = 0;
            L->pw = 2 * mx + L->used;
            L->ph = 2 * my + strip + contentH;
            L->ox = mx;
        }
        L->oy = my + strip;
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
    L->ox = (L->pw - used) >> 1;
    L->oy = my + strip;
    L->used = used;
    L->visRows = rows;                            /* the whole grid is visible: the page is the grid */
}

static void TilePos(const Layout* L, int cnt, int j, int* px, int* py)
{
    int row = j / L->cols, col = j % L->cols, off = 0;
    int last = cnt - (L->rows - 1) * L->cols;
    if (row == L->rows - 1 && last < L->cols) off = ((L->cols - last) * (L->cw + L->gap)) >> 1;
    *px = L->ox + off + col * (L->cw + L->gap);
    *py = L->oy + row * (L->ch + L->gap);
}

/* ---- DWM thumbnails ----
   OmniTab / AltTabio measured pattern: register once, keep across shows, only update the
   destination when the tile moved, and hide (fVisible=FALSE) while the panel is down so DWM
   does not composite dozens of live surfaces in the background. The per-tile source-size
   round trip (Build 3.02) is cached on the window and re-queried only when the thumbnail is
   (re)registered or the window resized — rcWin is refreshed message-free at every snapshot,
   and a minimized window's parked (-32000) rect never invalidates the cached restore size. */
/* widen the pool when a topology change builds more overlays than it ever held: every
   registration dies first (they re-register on the next warm-up; handles cannot survive a
   stride change). Callers hold g_csWin or run before the collector starts. */
static void EnsureThumbSlots(int per)
{
    int i;
    if (per <= s_thumbPer) return;
    for (i = 0; i < g_cWin; i++) ClearThumbs(&g_win[i]);
    {
        HTHUMBNAIL* t;
        RECT* rc;
        if (!s_thumbs || !s_thumbRc) return;      /* no pool: nothing to widen */
        t = (HTHUMBNAIL*)HeapReAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, s_thumbs,
            sizeof(HTHUMBNAIL) * (size_t)g_capWin * (size_t)per);
        if (!t) return;                           /* keep the old stride; extra slots fall back */
        s_thumbs = t;
        rc = (RECT*)HeapReAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, s_thumbRc,
            sizeof(RECT) * (size_t)g_capWin * (size_t)per);
        if (!rc) return;                          /* every handle is already released: the old stride stays valid */
        s_thumbRc = rc;
        s_thumbPer = per;
    }
}

/* Build 4.36: park one live thumbnail in place (fVisible FALSE, empty rect). The three
   former copies — the UpdateThumbs tail, HideThumbs and the fsClass-2 park — did the same
   three lines; the parked state lets UpdateThumbs skip parked thumbs and restore a listed
   one with a single DWM call instead of unregister + register + query-source-size. */
static void ThumbPark(int wi, int s)
{
    RECT* thrc = &WinThumbRc(wi)[s];
    DWM_THUMBNAIL_PROPERTIES pk;
    if (!WinThumbs(wi)[s] || IsRectEmpty(thrc)) return;
    ZeroMemory(&pk, sizeof(pk));
    pk.dwFlags = DWM_TNP_VISIBLE;
    pk.fVisible = FALSE;
    DwmUpdateThumbnailProperties(WinThumbs(wi)[s], &pk);
    SetRectEmpty(thrc);
}

static void UpdateThumbs(Overlay* o)
{
    TimingScope timed(TIMED_THUMBS);
    BYTE on[MAX_WINDOWS];
    int s = (int)(o - g_ov), j, i;
    if (!o->hFront) return;                         /* cnt == 0 still runs the cleanup below */
    OverlayMetrics(o);
    if (g_cWin) ZeroMemory(on, (SIZE_T)g_cWin);
    const int pressed = TilePressedIndex();
    for (j = 0; j < o->cnt; j++) {
        int wi = g_tile[o->list[j]];
        int p = o->list[j];
        BYTE was = o->noThumb[j];
        WinInfo* w = &g_win[wi];
        HTHUMBNAIL* th = WinThumbs(wi);
        RECT* thrc = WinThumbRc(wi);
        const RECT* t = &o->tr[j];
        RECT pressedT;
        int tagH = TileVdTag(w) ? o->tm.tagH : 0;      /* the tag strip shrinks the thumbnail area
                                                          exactly like PaintTile carved it */
        if (p == pressed) {                         /* Build 4.09: the press-shrunk card's live
                                                       thumbnail follows the card's own transform
                                                       (~4.6 %, measured on the native capture) */
            pressedT = *t;
            TilePressShrink(&pressedT);
            t = &pressedT;
        }
        TileBox box;
        TileBoxesAt(t, &o->tm, tagH, 0, 0, &box);
        int bx = box.thumb.left, by = box.thumb.top;
        int bw = box.thumb.right - bx, bh = box.thumb.bottom - by;
        int dw = bw, dh = bh;
        SIZE src = { 0, 0 };
        DWM_THUMBNAIL_PROPERTIES pr;
        on[wi] = 1;
        o->noThumb[j] = 0;
        if (w->fsClass == 2 || w->vdCur == VD_OTHER || w->cloakCls == 1 || w->cloakCls == 2) {
            /* no live thumbnail: an exclusive-fullscreen window has no redirection surface to
               sample, and a foreign-desktop or cloaked window (shell cloak, or app cloak —
               the desktop API still reports the current desktop for those) is not composed
               here, so the registration paints black or a stale frame. Park it and let the
               captured frame / snapshot (collector) or the centred-icon fallback carry the
               tile. */
            if (!was && s_thumbFlipN < MAX_WINDOWS) s_thumbFlip[s_thumbFlipN++] = p;
            o->noThumb[j] = 1;
            ThumbPark(wi, s);                       /* park once: no per-repaint DWM call */
            continue;
        }
        if (!th[s]) {
            SetRectEmpty(&thrc[s]);   /* a new registration knows nothing yet */
            if (FAILED(DwmRegisterThumbnail(o->hFront, w->hwnd, &th[s]))) {
                th[s] = NULL;
                if (!was && s_thumbFlipN < MAX_WINDOWS) s_thumbFlip[s_thumbFlipN++] = p;
                o->noThumb[j] = 1;          /* Windows falls back to the centred app icon */
                continue;
            }
            w->srcOk = 0;                   /* the source size belongs to the new registration */
        }
        {                                   /* cached source size (Build 3.02): one DWM round trip
                                               per tile per show used to sit here */
            int rww = w->rcWin.right - w->rcWin.left, rwh = w->rcWin.bottom - w->rcWin.top;
            if (!w->srcOk || (w->rcWin.left > -30000 && (w->srcRcW != rww || w->srcRcH != rwh))) {
                DwmQueryThumbnailSourceSize(th[s], &src);
                w->srcW = (int)src.cx; w->srcH = (int)src.cy;
                if (w->rcWin.left > -30000 && rww > 0) { w->srcRcW = rww; w->srcRcH = rwh; }
                w->srcOk = 1;
            } else {
                src.cx = w->srcW; src.cy = w->srcH;
            }
        }
        if (src.cx > 0 && src.cy > 0 && bw > 0 && bh > 0) {
            if ((LONGLONG)src.cx * bh > (LONGLONG)src.cy * bw) dh = (int)((LONGLONG)bw * src.cy / src.cx);
            else dw = (int)((LONGLONG)bh * src.cx / src.cy);
        }
        ZeroMemory(&pr, sizeof(pr));
        pr.dwFlags = DWM_TNP_RECTDESTINATION | DWM_TNP_VISIBLE;
        pr.fVisible = TRUE;
        pr.rcDestination.left = bx + ((bw - dw) >> 1);
        pr.rcDestination.top = by + ((bh - dh) >> 1);
        pr.rcDestination.right = pr.rcDestination.left + dw;
        pr.rcDestination.bottom = pr.rcDestination.top + dh;
        /* RECT+VISIBLE only when something moved or the thumb was parked: HideThumbs (hide)
           and the fsClass-2 park above both empty thumbRc, so the first pass after every
           show restores visibility — and a reconcile that moved nothing sends DWM no call
           at all (the old tail re-touched VISIBLE per tile per pass) */
        /* DWM composes thumbnails over the window's own pixels: while searching a scrolled list,
           crop them at the search strip. The full source is restated otherwise, undoing a crop. */
        if (g_cfg.useScrollbar && src.cx > 0 && src.cy > 0 && dh > 0) {
            int cut = (g_szSearch[0] && o->L.scrollMax) ? o->tm.strip - pr.rcDestination.top : 0;
            if (cut < 0) cut = 0;
            if (cut > dh) cut = dh;
            pr.dwFlags |= DWM_TNP_RECTSOURCE;
            SetRect(&pr.rcSource, 0, (int)((LONGLONG)cut * src.cy / dh), src.cx, src.cy);
            pr.rcDestination.top += cut;
            if (cut == dh) pr.fVisible = FALSE;
        }
        if (!EqualRect(&thrc[s], &pr.rcDestination)) {
            DwmUpdateThumbnailProperties(th[s], &pr);
            thrc[s] = pr.rcDestination;
        }
    }
    /* Build 4.36: a tile that merely left the list (search narrowing, Shift hidden, monitor
       filter) keeps its registration parked — fVisible FALSE, empty rect — exactly like
       HideThumbs and the fsClass-2 park above. Re-entering the list is then ONE
       DwmUpdateThumbnailProperties instead of unregister + register + query-source-size:
       the per-keystroke and Shift-toggle DWM churn drops by two round trips per returning
       tile. Registrations still die with the window (ClearThumbs on cache drop), the
       session teardown (DestroyThumbs) and the slot widen (EnsureThumbSlots). */
    for (i = 0; i < g_cWin; i++)
        if (!on[i]) ThumbPark(i, s);
}

/* park live thumbnails while the panel is hidden: keeps registrations warm, stops DWM work.
   The parked destination rect is emptied so UpdateThumbs knows the thumb is invisible —
   the first pass after the next show restores it, and passes that moved nothing send DWM
   no call at all. */
static void HideThumbs(void)
{
    int s, i;
    for (s = 0; s < g_cOv && s < MAX_MONITORS; s++)
        for (i = 0; i < g_cWin; i++)
            ThumbPark(i, s);                  /* thumbs parked by the filter or a previous hide
                                                 are a no-op here: already fVisible FALSE/empty */
}

/* ALT-down / idle: register thumbnails and cache source sizes while the panel is still
   hidden. ShowSwitcher then mostly issues DwmUpdateThumbnailProperties (dest rect + visible)
   instead of paying DwmRegisterThumbnail on the latency-critical path. Safe on a cloaked or
   off-screen HWND — registration is an association, not a present. */
static void WarmThumbs(Overlay* o)
{
    int s, j;
    if (!o || !o->hFront || !o->cnt) return;
    s = (int)(o - g_ov);
    if (s < 0 || s >= MAX_MONITORS) return;
    for (j = 0; j < o->cnt; j++) {
        int wi = g_tile[o->list[j]];
        WinInfo* w = &g_win[wi];
        HTHUMBNAIL* th = WinThumbs(wi);
        RECT* thrc = WinThumbRc(wi);      /* Build 4.05 FIX: was the neighbour function's local —
                                             this file did not compile without it */
        SIZE src;
        int rww, rwh;
        if (w->fsClass == 2 || w->vdCur == VD_OTHER || w->cloakCls == 1 || w->cloakCls == 2)
            continue;                                   /* exclusive fullscreen and cloaked
                                                           sources: never register — all paint
                                                           black (Build 4.12) */
        if (!th[s]) {
            if (FAILED(DwmRegisterThumbnail(o->hFront, w->hwnd, &th[s]))) {
                th[s] = NULL;
                continue;
            }
            w->srcOk = 0;
            SetRectEmpty(&thrc[s]);
        }
        rww = w->rcWin.right - w->rcWin.left;
        rwh = w->rcWin.bottom - w->rcWin.top;
        if (!w->srcOk || (w->rcWin.left > -30000 && (w->srcRcW != rww || w->srcRcH != rwh))) {
            if (SUCCEEDED(DwmQueryThumbnailSourceSize(th[s], &src))) {
                w->srcW = (int)src.cx; w->srcH = (int)src.cy;
                if (w->rcWin.left > -30000 && rww > 0) { w->srcRcW = rww; w->srcRcH = rwh; }
                w->srcOk = 1;
            }
        }
        /* Keep parked until RevealAllThumbs sets the real destination. */
        if (!IsRectEmpty(&thrc[s])) {
            DWM_THUMBNAIL_PROPERTIES pk;
            ZeroMemory(&pk, sizeof(pk));
            pk.dwFlags = DWM_TNP_VISIBLE;
            pk.fVisible = FALSE;
            DwmUpdateThumbnailProperties(th[s], &pk);
            SetRectEmpty(&thrc[s]);
        }
    }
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
    /* Callers pass at least 64 WCHARs (TileTipText num[]). */
    if (w >= 100 || !f) wnsprintfW(psz, 64, L"%u %s", (UINT)w, u);
    else wnsprintfW(psz, 64, L"%u.%u %s", (UINT)w, f, u);
}

static void FmtDuration(DWORD64 sec, WCHAR* psz)
{
    UINT h = (UINT)(sec / 3600), m = (UINT)(sec / 60) % 60, s = (UINT)(sec % 60);
    if (h) wnsprintfW(psz, 64, L"%u:%02u:%02u", h, m, s);
    else wnsprintfW(psz, 64, L"%u:%02u", m, s);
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
    if (!o || !o->hFront) return;
    if (o->hTip && IsWindow(o->hTip)) return;
    o->hTip = NULL;
    o->tipTools = 0;
    o->hTip = CreateWindowExW(WS_EX_TOPMOST | WS_EX_NOACTIVATE, TOOLTIPS_CLASSW, NULL,
        WS_POPUP | TTS_NOPREFIX | TTS_ALWAYSTIP, 0, 0, 0, 0, o->hFront, NULL, g_hInst, NULL);
    if (o->hTip) {
        SendMessageW(o->hTip, TTM_SETMAXTIPWIDTH, 0, 280);
        SendMessageW(o->hTip, TTM_SETDELAYTIME, TTDT_INITIAL, 400);
        SendMessageW(o->hTip, TTM_SETDELAYTIME, TTDT_AUTOPOP, 8000);
        SendMessageW(o->hTip, TTM_ACTIVATE, TRUE, 0);
    }
}

/* keep one tool per tile; scheduled after layout on the low-priority tooltip timer */
static void UpdateTooltipTools(Overlay* o)
{
    TOOLINFOW ti;
    int j;
    if (!o->hTip) EnsureTooltip(o);                   /* mode switch / recreate can leave tip missing */
    if (!o->hTip) return;
    ZeroMemory(&ti, sizeof(ti));
    ti.cbSize = sizeof(ti);
    ti.hwnd = o->hFront;
    ti.uFlags = TTF_SUBCLASS | TTF_TRANSPARENT;   /* layered COLORKEY: tip tracks the tile */
    ti.lpszText = LPSTR_TEXTCALLBACK;
    for (j = 0; j < o->cnt; j++) {
        ti.uId = (UINT_PTR)j;
        ti.rect = o->tr[j];
        if (o->L.scrollMax && g_szSearch[0] && ti.rect.top < o->tm.strip) ti.rect.top = o->tm.strip;   /* as painted and clicked */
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

/* Shared GDI fonts/pens by DPI (and theme for pens). Same idea as D2D's shared paint
   state: N monitors at the same scale share one HFONT set instead of 4×N objects. Mixed-DPI
   topologies keep one slot per distinct dpi (up to GDI_FONT_SLOTS). */
enum { GDI_FONT_SLOTS = 4 };
struct GdiFontSlot {
    int dpi;
    BYTE mdl;
    /* Names avoid Windows rpcndr.h macros: small is typedef char. */
    HFONT fTitle, fSmall, fSearch, fGlyph;
};
struct GdiPenSlot {
    int dpi, epoch;
    HPEN accent, dark;
};
static GdiFontSlot s_gdiFonts[GDI_FONT_SLOTS];
static GdiPenSlot  s_gdiPens[GDI_FONT_SLOTS];

static void GdiSharedShutdown(void)
{
    int i;
    for (i = 0; i < GDI_FONT_SLOTS; i++) {
        if (s_gdiFonts[i].fTitle)  DeleteObject(s_gdiFonts[i].fTitle);
        if (s_gdiFonts[i].fSmall)  DeleteObject(s_gdiFonts[i].fSmall);
        if (s_gdiFonts[i].fSearch) DeleteObject(s_gdiFonts[i].fSearch);
        if (s_gdiFonts[i].fGlyph)  DeleteObject(s_gdiFonts[i].fGlyph);
        ZeroMemory(&s_gdiFonts[i], sizeof(s_gdiFonts[i]));
        if (s_gdiPens[i].accent) DeleteObject(s_gdiPens[i].accent);
        if (s_gdiPens[i].dark)   DeleteObject(s_gdiPens[i].dark);
        ZeroMemory(&s_gdiPens[i], sizeof(s_gdiPens[i]));
    }
    if (s_exclDc) { DeleteDC(s_exclDc); s_exclDc = NULL; }
    if (s_exclBm) { DeleteObject(s_exclBm); s_exclBm = NULL; }
    s_exclBits = NULL;
    s_exclReady = 0;                              /* a repaint after teardown would rebuild it */
}

static GdiFontSlot* GdiFontSlotEnsure(int dpi, BYTE mdl)
{
    int i, freeSlot = -1;
    for (i = 0; i < GDI_FONT_SLOTS; i++) {
        if (s_gdiFonts[i].dpi == dpi && s_gdiFonts[i].fTitle && s_gdiFonts[i].mdl == mdl)
            return &s_gdiFonts[i];
        if (freeSlot < 0 && !s_gdiFonts[i].fTitle) freeSlot = i;
    }
    if (freeSlot < 0) freeSlot = 0; /* rare: more than 4 distinct DPIs — recycle slot 0 */
    if (s_gdiFonts[freeSlot].fTitle) {
        DeleteObject(s_gdiFonts[freeSlot].fTitle);
        DeleteObject(s_gdiFonts[freeSlot].fSmall);
        DeleteObject(s_gdiFonts[freeSlot].fSearch);
        DeleteObject(s_gdiFonts[freeSlot].fGlyph);
        ZeroMemory(&s_gdiFonts[freeSlot], sizeof(s_gdiFonts[freeSlot]));
    }
    s_gdiFonts[freeSlot].fTitle  = MkFont(dpi, 15, L"Segoe UI");
    s_gdiFonts[freeSlot].fSmall  = MkFont(dpi, 11, L"Segoe UI");
    s_gdiFonts[freeSlot].fSearch = MkFont(dpi, 14, L"Segoe UI");
    s_gdiFonts[freeSlot].fGlyph  = MkFont(dpi, 10, mdl ? L"Segoe MDL2 Assets" : L"Segoe UI");
    if (!s_gdiFonts[freeSlot].fTitle || !s_gdiFonts[freeSlot].fSmall ||
        !s_gdiFonts[freeSlot].fSearch || !s_gdiFonts[freeSlot].fGlyph) {
        if (s_gdiFonts[freeSlot].fTitle)  DeleteObject(s_gdiFonts[freeSlot].fTitle);
        if (s_gdiFonts[freeSlot].fSmall)  DeleteObject(s_gdiFonts[freeSlot].fSmall);
        if (s_gdiFonts[freeSlot].fSearch) DeleteObject(s_gdiFonts[freeSlot].fSearch);
        if (s_gdiFonts[freeSlot].fGlyph)  DeleteObject(s_gdiFonts[freeSlot].fGlyph);
        ZeroMemory(&s_gdiFonts[freeSlot], sizeof(s_gdiFonts[freeSlot]));
        return NULL;
    }
    s_gdiFonts[freeSlot].dpi = dpi;
    s_gdiFonts[freeSlot].mdl = mdl;
    return &s_gdiFonts[freeSlot];
}

static GdiPenSlot* GdiPenSlotEnsure(int dpi, int epoch, int rw, int dk, COLORREF ring, COLORREF stroke)
{
    int i, freeSlot = -1;
    for (i = 0; i < GDI_FONT_SLOTS; i++) {
        if (s_gdiPens[i].dpi == dpi && s_gdiPens[i].epoch == epoch && s_gdiPens[i].accent)
            return &s_gdiPens[i];
        if (freeSlot < 0 && !s_gdiPens[i].accent) freeSlot = i;
    }
    if (freeSlot < 0) freeSlot = 0;
    if (s_gdiPens[freeSlot].accent) {
        DeleteObject(s_gdiPens[freeSlot].accent);
        DeleteObject(s_gdiPens[freeSlot].dark);
        ZeroMemory(&s_gdiPens[freeSlot], sizeof(s_gdiPens[freeSlot]));
    }
    s_gdiPens[freeSlot].accent = CreatePen(PS_INSIDEFRAME, rw > 0 ? rw : 1, ring);
    s_gdiPens[freeSlot].dark   = CreatePen(PS_INSIDEFRAME, dk > 0 ? dk : 1, stroke);
    if (!s_gdiPens[freeSlot].accent || !s_gdiPens[freeSlot].dark) {
        if (s_gdiPens[freeSlot].accent) DeleteObject(s_gdiPens[freeSlot].accent);
        if (s_gdiPens[freeSlot].dark)   DeleteObject(s_gdiPens[freeSlot].dark);
        ZeroMemory(&s_gdiPens[freeSlot], sizeof(s_gdiPens[freeSlot]));
        return NULL;
    }
    s_gdiPens[freeSlot].dpi = dpi;
    s_gdiPens[freeSlot].epoch = epoch;
    return &s_gdiPens[freeSlot];
}

static void FreeFontsPens(Overlay* o)
{
    /* The shared font/pen slots keep their objects; only this overlay's bindings go. */
    if (o->hdc) {
        SelectObject(o->hdc, GetStockObject(SYSTEM_FONT));
        o->paintFont = GetStockObject(SYSTEM_FONT);
    } else o->paintFont = NULL;
    o->fTitle = o->fSmall = o->fSearch = o->fGlyph = NULL;
    o->fontDpi = 0;
    o->penAccent = o->penDark = NULL;
    o->penEpoch = -1;
    o->paintTextValid = 0;
}

static void EnsureFonts(Overlay* o)
{
    GdiFontSlot* fs;
    GdiPenSlot* ps;
    OverlayMetrics(o);
    fs = GdiFontSlotEnsure(o->dpi, CloseGlyphIsMdl() ? 1 : 0);
    if (fs) {
        o->fTitle = fs->fTitle; o->fSmall = fs->fSmall;
        o->fSearch = fs->fSearch; o->fGlyph = fs->fGlyph;
        o->fontDpi = o->dpi;
    } else {
        o->fTitle = o->fSmall = o->fSearch = o->fGlyph = NULL;
        o->fontDpi = 0;
    }
    ps = GdiPenSlotEnsure(o->dpi, g_themeEpoch, o->tm.rw, o->tm.dk, g_th.ring, g_th.stroke);
    if (ps) {
        o->penAccent = ps->accent; o->penDark = ps->dark;
        o->penEpoch = g_themeEpoch;
    } else {
        o->penAccent = o->penDark = NULL;
        o->penEpoch = -1;
    }
}

static void PaintSelectFont(Overlay* o, HFONT font)
{
    HGDIOBJ old;
    if (!font || o->paintFont == (HGDIOBJ)font) return;
    old = SelectObject(o->hdc, font);
    if (old && old != HGDI_ERROR) o->paintFont = (HGDIOBJ)font;
}

static void PaintTextColor(Overlay* o, COLORREF color)
{
    if (o->paintTextValid && o->paintText == color) return;
    if (SetTextColor(o->hdc, color) != CLR_INVALID) {
        o->paintText = color;
        o->paintTextValid = 1;
    }
}

/* One place for the session-long D2D panel fallback (device loss / BindDC / EndDraw). */
static void PanelD2dFail(void)
{
    if (s_panelD2dOff) return;
    s_panelD2dOff = 1;
    /* A failed warm-up, BindDC or EndDraw must not leave a half-built target, text format,
       brush set or cached fullscreen bitmap resident for the rest of the session. The release
       routine is idempotent and keeps COM teardown on this UI/render thread. */
    D2dReleaseOverlay(&s_panelD2d);
    TrayRefresh();
    AboutRendererRefresh();
}

/* Drop the shared DC render target's binding without destroying the RT. Any size change or
   DibRelease of a panel surface must clear boundW/boundH too, or the next EnsureRt takes the
   slow "recreate" path instead of a single BindDC. */
static void PanelD2dUnbind(void)
{
    s_panelD2d.boundDc = NULL;
    s_panelD2d.boundW = s_panelD2d.boundH = 0;
    s_panelD2d.boundFull = 0;
}

static void EnsureBackbuffer(Overlay* o)
{
    HBITMAP hbm;
    HGDIOBJ old;
    if (o->hbm && o->bw == o->L.pw && o->bh == o->L.ph) return;
    if (!o->hdc) {
        o->hdc = CreateCompatibleDC(NULL);
        if (!o->hdc) return;
        SetBkMode(o->hdc, TRANSPARENT);
        o->paintFont = GetCurrentObject(o->hdc, OBJ_FONT);
        o->paintTextValid = 0;
    }
    if (o->hbm) {
        PanelD2dUnbind();                             /* size change: force a clean BindDC next paint */
        if (o->hbmOld) SelectObject(o->hdc, o->hbmOld);
        DibRelease(o->hbm);
        o->hbm = NULL; o->hbmOld = NULL;
    }
    /* Equal-size reallocs share the same bounded DIB pool. */
    hbm = DibAcquire(o->L.pw, o->L.ph, NULL);
    if (!hbm) { o->bw = o->bh = 0; return; }
    old = SelectObject(o->hdc, hbm);
    if (!old || old == HGDI_ERROR) {
        DibDiscard(hbm);
        o->bw = o->bh = 0;
        return;
    }
    o->hbm = hbm;
    o->hbmOld = (HBITMAP)old;
    o->bw = o->L.pw; o->bh = o->L.ph;
    o->paintTextValid = 0;                            /* DC survived; colour cache is still valid for
                                                         the stock object only after a full rebuild */
}

#define PANEL_DIB_WARM_KEEP (2u * 1024 * 1024) /* GDI/D2D-DC only; GPU path keeps no panel DIB */

static ULONGLONG PanelBackbufferBytes(void)
{
    ULONGLONG total = 0;
    int i;
    /* Include inactive slots too: topology changes can leave a warm DIB in a slot that
       WM_APP_WARM later visits even though it is outside the current g_cOv range. */
    for (i = 0; i < MAX_MONITORS; i++)
        if (g_ov[i].hbm && g_ov[i].bw > 0 && g_ov[i].bh > 0)
            total += ((ULONGLONG)(unsigned)g_ov[i].bw * (unsigned)g_ov[i].bh) << 2;
    return total;
}

static void FreeBackbuffer(Overlay* o, int force)
{
    if (!o || !o->hbm) return;
    /* Keep small panels warm only while the combined resident panel set stays within 6 MB.
       A per-monitor threshold alone let 16 compact displays pin up to ~64 MB indefinitely. */
    if (!force && (LONGLONG)o->bw * o->bh < 1000000 &&
        PanelBackbufferBytes() <= PANEL_DIB_WARM_KEEP) return;
    PanelD2dUnbind();
    if (o->hdc) {
        if (o->hbmOld) SelectObject(o->hdc, o->hbmOld);
        o->paintTextValid = 0;
    }
    DibRelease(o->hbm);
    o->hbm = NULL; o->hbmOld = NULL; o->bw = o->bh = 0;
}

/* push the backbuffer (or one rect of it) to the screen right now: no WM_PAINT round trip */
static void BltOverlay(const Overlay* o, const RECT* r, int shaped)   /* shaped: the region is current */
{
    HDC wdc;
    int x, y, w, h;
    if (!o || !o->hFront) return;
    if (D2dGpuPanelIsReady(&s_panelGpu[(int)(o - g_ov)])) return; /* already on the DComp visual */
    if (!o->hbm || !o->hdc) return;
    if (r) {
        x = r->left; y = r->top; w = r->right - r->left; h = r->bottom - r->top;
        if (w <= 0 || h <= 0) return;
    } else {
        x = 0; y = 0; w = o->bw; h = o->bh;
        if (w <= 0 || h <= 0) return;
    }
    if (!shaped) PanelGdiShape((Overlay*)o, r, r ? 1 : 0);
    wdc = GetDC(o->hFront);
    if (wdc) {
        BitBlt(wdc, x, y, w, h, o->hdc, x, y, SRCCOPY);
        ReleaseDC(o->hFront, wdc);
    }
}

/* ---- panel chrome: Direct2D GPU (default) → D2D-DC → GDI emergency fallback ----
   GDI and D2D-DC share the color-key DIB. D2D-GPU is separate: it draws into a premultiplied
   DXGI swapchain attached to the non-layered HWND and never allocates/presents the CPU DIB.
   GDI remains the frozen reliable fallback; a GPU failure recreates the incompatible host HWNDs
   as layered windows before the DIB route is used for the rest of the session. */
/* Build the translated search-band label. The translation can be longer than the English key;
   callers reserve MAX_SEARCH + 288 WCHARs, enough for a full Tr() value plus the search text. */
static LPCWSTR MakeSearchLabel(WCHAR* buf)
{
    if (!g_szSearch[0]) { s_searchLabelReady = 0; return NULL; }
    if (!s_searchLabelReady || wcscmp(s_labelNeedle, g_szSearch)) {
        wnsprintfW(s_searchLabel, MAX_SEARCH + 288, L"%s: %s", Tr(L"Search"), g_szSearch);
        lstrcpynW(s_labelNeedle, g_szSearch, MAX_SEARCH);
        s_searchLabelReady = 1;
    }
    if (buf) lstrcpynW(buf, s_searchLabel, MAX_SEARCH + 288);
    return s_searchLabel;
}

static HRESULT PanelLastErrorHr(void)
{
    DWORD e = GetLastError();
    return HRESULT_FROM_WIN32(e ? e : ERROR_GEN_FAILURE);
}

static SC_INLINE int PanelUseD2D(void)
{
    /* This is a policy test, not a warm-up. RenderCore owns the single D2dWarm attempt and
       reports failure through PanelD2dFail; warming here made every paint perform the same
       factory check twice and could retry a permanently unsupported device indefinitely. */
    return g_cfg.fmmD2D && !s_panelD2dOff;
}

/* GPU-resident DComp panel is the default Direct2D path. It requires the non-layered host
   created with WS_EX_NOREDIRECTIONBITMAP; any runtime/device/present failure returns the
   whole session to the layered D2D-DC (or GDI) path rather than mixing window styles. */
static SC_INLINE int PanelUseGpuD2D(void)
{
    return PanelUseD2D() && !s_panelGpuOff;
}

/* The GDI front window is a plain one, like the Direct2D host, because DWM thumbnails of
   accelerated apps could come out black on a colour-keyed layered window. Its region is exactly
   the painted pixels that are not KEY_COLOR, which keeps the colour key's look and click-through. */
#if defined(_M_IX86) || defined(_M_X64)
#include <emmintrin.h>
#define SPAN_SSE2 1
#elif defined(_M_ARM64) || defined(__aarch64__)
#include <arm_neon.h>
#define SPAN_NEON 1
#endif

#define SPAN_IS_KEY(px) (((px) & 0x00FFFFFF) == 0x00FF00FF)    /* KEY_COLOR as BGRA */

#ifdef SPAN_SSE2
/* one bit per pixel of p[0..3], set where it is KEY_COLOR */
static __forceinline int SpanKeyMask(const DWORD* p)
{
    const __m128i v = _mm_and_si128(_mm_loadu_si128((const __m128i*)p), _mm_set1_epi32(0x00FFFFFF));
    return _mm_movemask_ps(_mm_castsi128_ps(_mm_cmpeq_epi32(v, _mm_set1_epi32(0x00FF00FF))));
}
#endif

#ifdef SPAN_NEON
/* all ones in every lane of p[0..3] that is KEY_COLOR */
static __forceinline uint32x4_t SpanKeyLanes(const DWORD* p)
{
    const uint32x4_t v = vandq_u32(vld1q_u32((const uint32_t*)p), vdupq_n_u32(0x00FFFFFF));
    return vceqq_u32(v, vdupq_n_u32(0x00FF00FF));
}
#endif

/* first x in [x, right) that is not KEY_COLOR, else right */
static __forceinline int SpanSkipKey(const DWORD* p, int x, int right)
{
#ifdef SPAN_SSE2
    while (x + 4 <= right && SpanKeyMask(p + x) == 0xF) x += 4;
#elif defined(SPAN_NEON)
    while (x + 4 <= right && vminvq_u32(SpanKeyLanes(p + x))) x += 4;
#endif
    while (x < right && SPAN_IS_KEY(p[x])) x++;
    return x;
}

/* first x in [x, right) that is KEY_COLOR, else right */
static __forceinline int SpanSkipSolid(const DWORD* p, int x, int right)
{
#ifdef SPAN_SSE2
    while (x + 4 <= right && !SpanKeyMask(p + x)) x += 4;
#elif defined(SPAN_NEON)
    while (x + 4 <= right && !vmaxvq_u32(SpanKeyLanes(p + x))) x += 4;
#endif
    while (x < right && !SPAN_IS_KEY(p[x])) x++;
    return x;
}

/* The pixels of clip that are not KEY_COLOR, as a region. Equal consecutive rows share their
   rectangles, so a panel is a few hundred of them. hash (optional) identifies the shape. */
static HRGN GdiSpans(const DIBSECTION* ds, const RECT* clip, ULONGLONG* hash)
{
    static RGNDATA* rgn;
    static int cap;                                   /* rectangles rgn can hold */
    RECT* rc;
    int x, y, n = 0, prev = 0, row, i;

    for (y = clip->top; y < clip->bottom; y++) {
        const DWORD* p = (const DWORD*)((const BYTE*)ds->dsBm.bmBits + (SIZE_T)y * (SIZE_T)ds->dsBm.bmWidthBytes);
        row = n;
        if (y > clip->top && !memcmp(p + clip->left, (const BYTE*)(p + clip->left) - ds->dsBm.bmWidthBytes,
                                     (size_t)(clip->right - clip->left) << 2)) {          /* same pixels, same spans */
            rc = rgn ? (RECT*)rgn->Buffer : NULL;
            for (i = prev; i < n; i++) rc[i].bottom = y + 1;
            continue;
        }
        for (x = clip->left; x < clip->right;) {
            int l;
            x = SpanSkipKey(p, x, clip->right);
            if (x >= clip->right) break;
            l = x;
            x = SpanSkipSolid(p, x, clip->right);
            if (n >= cap) {
                int want = cap ? cap << 1 : 512;
                SIZE_T cb = sizeof(RGNDATAHEADER) + (SIZE_T)want * sizeof(RECT);
                RGNDATA* grown = (RGNDATA*)(rgn ? HeapReAlloc(GetProcessHeap(), 0, rgn, cb) : HeapAlloc(GetProcessHeap(), 0, cb));
                if (!grown) return NULL;
                rgn = grown; cap = want;
            }
            rc = (RECT*)rgn->Buffer;
            rc[n].left = l; rc[n].top = y; rc[n].right = x; rc[n].bottom = y + 1;
            n++;
        }
        /* same spans as the band above: stretch it instead */
        if (n - row == row - prev && n > row) {
            rc = (RECT*)rgn->Buffer;
            for (i = 0; i < n - row && rc[prev + i].bottom == y && rc[prev + i].left == rc[row + i].left && rc[prev + i].right == rc[row + i].right; i++) {}
            if (i == n - row) {
                for (i = 0; i < n - row; i++) rc[prev + i].bottom = y + 1;
                n = row;
                continue;
            }
        }
        prev = row;
    }
    if (!n) {
        if (hash) *hash = 0;
        return CreateRectRgn(0, 0, 0, 0);
    }
    if (hash) {
        ULONGLONG h = 14695981039346656037ULL;
        rc = (RECT*)rgn->Buffer;
        for (i = 0; i < n; i++)
            h = (((h ^ (ULONGLONG)(UINT)(rc[i].left | (rc[i].top << 16))) * 1099511628211ULL) ^ (ULONGLONG)(UINT)(rc[i].right | (rc[i].bottom << 16))) * 1099511628211ULL;
        if (h == *hash) return NULL;                  /* the applied shape: do not build it again */
        *hash = h;
    }
    rgn->rdh.dwSize = sizeof(RGNDATAHEADER);
    rgn->rdh.iType = RDH_RECTANGLES;
    rgn->rdh.nCount = (DWORD)n;
    rgn->rdh.nRgnSize = (DWORD)n * sizeof(RECT);
    rgn->rdh.rcBound = *clip;
    return ExtCreateRegion(NULL, (DWORD)(sizeof(RGNDATAHEADER) + (SIZE_T)n * sizeof(RECT)), rgn);
}

/* Call whenever repainted pixels are about to reach the screen. dirty[nDirty] are the repainted
   rectangles: only those are rescanned and merged into the current region. None = everything. */
static void PanelGdiShape(Overlay* o, const RECT* dirty, int nDirty)
{
    DIBSECTION ds;
    RECT all, r;
    HRGN cur, old, part, box;
    ULONGLONG hash = 0;
    int i;

    if (PanelUseGpuD2D() || !o->hFront || !o->hbm) return;
    TimingScope timed(TIMED_SHAPE);
    if (GetObjectW(o->hbm, sizeof(ds), &ds) != sizeof(ds) || !ds.dsBm.bmBits) return;
    /* Full-surface rescans need GdiFlush so any queued GDI work lands in the DIB. Partial
       dirty updates run right after BitBlt/PaintTile into the same DIB section — those
       writes are already coherent and Flush was a measurable cost on move-selection. */
    if (!(dirty && nDirty > 0)) GdiFlush();
    SetRect(&all, 0, 0, o->bw < ds.dsBm.bmWidth ? o->bw : ds.dsBm.bmWidth, o->bh);

    cur = dirty && nDirty > 0 ? CreateRectRgn(0, 0, 0, 0) : NULL;
    if (cur && GetWindowRgn(o->hFront, cur) != ERROR) {
        old = CreateRectRgn(0, 0, 0, 0);
        if (old) CombineRgn(old, cur, NULL, RGN_COPY);
        for (i = 0; i < nDirty; i++) {
            if (!IntersectRect(&r, &dirty[i], &all)) continue;
            part = GdiSpans(&ds, &r, NULL);
            box = CreateRectRgnIndirect(&r);
            if (part && box) {
                CombineRgn(cur, cur, box, RGN_DIFF);
                CombineRgn(cur, cur, part, RGN_OR);
            }
            if (part) DeleteObject(part);
            if (box) DeleteObject(box);
        }
        if (old && EqualRgn(old, cur)) DeleteObject(cur);
        else {
            o->gpuRegionHash = 0;                     /* the next full scan must apply its own */
            if (!SetWindowRgn(o->hFront, cur, TRUE)) DeleteObject(cur);
        }
        if (old) DeleteObject(old);
        return;
    }
    if (cur) DeleteObject(cur);                       /* no region yet: build the whole one */

    hash = o->gpuRegionHash;                          /* in: applied shape; NULL back if unchanged */
    part = GdiSpans(&ds, &all, &hash);
    if (!part) return;
    o->gpuRegionHash = hash;                          /* before SetWindowRgn: it can re-enter WM_PAINT */
    if (!SetWindowRgn(o->hFront, part, TRUE)) { DeleteObject(part); o->gpuRegionHash = 0; }
}

static void PanelGpuFail(void)
{
    int i, needsHostRebuild = 0;
    UINT stage = D2D_GPU_FAIL_NONE;
    if (s_panelGpuOff) return;
    s_panelGpuOff = 1;
    KillTimer(g_hMsgWnd, TM_GPU_PRESENT_RETRY);
    s_panelGpuRetryCount = 0;

    /* A WS_EX_NOREDIRECTIONBITMAP HWND cannot be reliably converted into a layered-DIB host
       by toggling GWL_EXSTYLE in place. Detach every DComp target first, then recreate the HWNDs
       after the current paint/critical-section unwinds. This also rebuilds their tooltip owners
       and gives DWM thumbnails a fresh destination HWND. */
    for (i = 0; i < MAX_MONITORS; i++) {
        HWND h = g_ov[i].hFront;
        if (h && IsWindow(h) &&
            (GetWindowLongPtrW(h, GWL_EXSTYLE) & WS_EX_NOREDIRECTIONBITMAP))
            needsHostRebuild = 1;
        PanelGpuSlotFree(i);
    }
    D2dGpuPanelShutdown();
    s_panelGpuHostsPending = (BYTE)needsHostRebuild;
    D2dGpuPanelGetFailure(&stage, NULL);
    if (stage == D2D_GPU_FAIL_NONE)
        D2dGpuPanelSetFailure(D2D_GPU_FAIL_WINDOW_STYLE, E_FAIL);

    /* Always defer UI/window surgery: callers include tile paints under g_csWin. If the panel
       is hidden, rebuild now too; otherwise BuildOverlaySlots would reuse an incompatible GPU
       HWND on the next show. */
    if (g_hMsgWnd && !g_bShuttingDown && !s_panelGpuRelayoutPending) {
        s_panelGpuRelayoutPending = 1;
        if (!PostMessageW(g_hMsgWnd, WM_APP_RENDERERFALLBACK, 0, 0)) {
            /* Message-queue pressure is rare. Reuse the retry timer as a non-blocking fallback
               dispatch; never call CreateWindow/DestroyWindow while the paint lock is held. */
            if (!SetTimer(g_hMsgWnd, TM_GPU_PRESENT_RETRY, 1, NULL))
                s_panelGpuRelayoutPending = 0;
        }
    }
    TrayRefresh();
    AboutRendererRefresh();
}

/* The failed GPU hosts must be destroyed, not restyled. DWM thumbnails target hFront, and the
   tooltip control is owned by that HWND, so unregister and rebuild both before the full relayout.
   GDI stays frozen: this only recreates the host window pair and then calls the existing painter. */
static void PanelGpuRebuildFallbackHosts(void)
{
    int i, failed = 0;
    if (g_bShuttingDown || !s_panelGpuHostsPending) return;
    DestroyThumbs();
    g_preValid = 0;
    /* every slot, not only g_cOv: the warm-up creates hosts while g_cOv is still 0 */
    for (i = 0; i < MAX_MONITORS; i++) {
        Overlay* o = &g_ov[i];
        LONG_PTR ex = o->hFront ? GetWindowLongPtrW(o->hFront, GWL_EXSTYLE) : 0;
        if (o->hFront && (ex & WS_EX_NOREDIRECTIONBITMAP)) {
            if (!CreateOverlayWindows(o)) {
                D2dGpuPanelSetFailure(D2D_GPU_FAIL_WINDOW_RECREATE, PanelLastErrorHr());
                failed = 1;
                continue;
            }
            o->layoutValid = 0;
            o->gpuRegionHash = 0;
            o->eraseEpoch = 0;
            PrepareBackdrop(o);
        }
    }
    s_panelGpuHostsPending = 0;
    /* Do not run LayoutOverlay against a partially recreated monitor set. Hide the current
       session on a hard USER resource failure; the next ShowSwitcher rebuilds the missing slot
       before exposing anything. */
    if (failed) {
        if (g_bVisible) HideSwitcher(0);
        TraySetFault(TRAY_FAULT_OVERLAY);
    } else {
        if (g_bVisible) RelayoutAll();
        TraySetFault(TRAY_FAULT_NONE);
    }
    TrayRefresh();
    AboutRendererRefresh();
}

/* A DComp host is not per-pixel hit-test transparent like the old color-key layered window.
   Give it a window region that follows the visible tile union (and selected-ring margin) so
   clicks in the visual gaps still go to the desktop. The region is rebuilt only on layout, not
   on hover/cycling; search and empty-state bands remain rectangular because they contain text. */
static int PanelGpuSetInputRegion(Overlay* o)
{
    HRGN all;
    ULONGLONG key;
    int j, w, h;
    if (!o || !o->hFront || !PanelUseGpuD2D()) return 1;
    w = o->L.pw; h = o->L.ph;
    if (w < 1 || h < 1) { D2dGpuPanelSetFailure(D2D_GPU_FAIL_WINDOW_SIZE, E_INVALIDARG); return 0; }
    key = o->layoutHash ^ ((ULONGLONG)(UINT)o->cnt << 32) ^
          ((ULONGLONG)(UINT)o->tm.pad << 16) ^ (UINT)o->dpi ^
          ((ULONGLONG)(UINT)o->scrollPx << 48) ^   /* Build 4.06: scrolled tiles sit elsewhere */
          (g_szSearch[0] ? 0x9E3779B97F4A7C15ULL : 0ULL);
    if (key == o->gpuRegionHash) return 1;
    all = CreateRectRgn(0, 0, 0, 0);
    if (!all) { D2dGpuPanelSetFailure(D2D_GPU_FAIL_INPUT_REGION, PanelLastErrorHr()); return 0; }
    if (o->cnt <= 0) {
        /* The empty message is centered over the tile field. */
        DeleteObject(all);
        all = CreateRectRgn(0, 0, w, h);
        if (!all) { D2dGpuPanelSetFailure(D2D_GPU_FAIL_INPUT_REGION, PanelLastErrorHr()); return 0; }
    } else {
        for (j = 0; j < o->cnt; j++) {
            RECT r = o->tr[j];
            HRGN one;
            int rad = o->tm.R + o->tm.pad;
            InflateRect(&r, o->tm.pad, o->tm.pad);
            if (r.left < 0) r.left = 0;
            if (r.top < 0) r.top = 0;
            if (r.right > w) r.right = w;
            if (r.bottom > h) r.bottom = h;
            if (r.left >= r.right || r.top >= r.bottom) continue;
            one = CreateRoundRectRgn(r.left, r.top, r.right + 1, r.bottom + 1,
                                     2 * rad, 2 * rad);
            if (!one) { D2dGpuPanelSetFailure(D2D_GPU_FAIL_INPUT_REGION, PanelLastErrorHr()); DeleteObject(all); return 0; }
            if (CombineRgn(all, all, one, RGN_OR) == ERROR) {
                D2dGpuPanelSetFailure(D2D_GPU_FAIL_INPUT_REGION, PanelLastErrorHr());
                DeleteObject(one); DeleteObject(all); return 0;
            }
            DeleteObject(one);
        }
        if (o->L.scrollMax) {                         /* Build 4.06: the scrollbar strip is clickable */
            RECT trk, th;
            HRGN sb;
            ScrollbarRects(o, &trk, &th);
            sb = CreateRoundRectRgn(trk.left, trk.top, trk.right + 1, trk.bottom + 1,
                                    trk.right - trk.left, trk.right - trk.left);
            if (!sb || CombineRgn(all, all, sb, RGN_OR) == ERROR) {
                D2dGpuPanelSetFailure(D2D_GPU_FAIL_INPUT_REGION, PanelLastErrorHr());
                if (sb) DeleteObject(sb);
                DeleteObject(all); return 0;
            }
            DeleteObject(sb);
        }
        if (g_szSearch[0]) {
            HRGN strip = CreateRectRgn(0, 0, w, Sc(STRIP_D, o->dpi));
            if (!strip || CombineRgn(all, all, strip, RGN_OR) == ERROR) {
                D2dGpuPanelSetFailure(D2D_GPU_FAIL_INPUT_REGION, PanelLastErrorHr());
                if (strip) DeleteObject(strip);
                DeleteObject(all); return 0;
            }
            DeleteObject(strip);
        }
    }
    if (!SetWindowRgn(o->hFront, all, TRUE)) {
        D2dGpuPanelSetFailure(D2D_GPU_FAIL_INPUT_REGION, PanelLastErrorHr());
        DeleteObject(all); return 0;
    }
    o->gpuRegionHash = key;
    return 1;                       /* ownership of all transferred to USER */
}

/* Build 4.10: ONE region for a whole scroll glide. A per-step SetWindowRgn (the old path: the
   region key folds scrollPx, so every 16 ms step rebuilt a union of up to 32 rounded regions
   and invalidated DWM's window shape) interleaved region updates with the step's Present1 —
   the D2D scroll flicker. The wide region covers the whole viewport + strip, so no sliding
   tile is ever clipped mid-glide; the per-tile click-through gaps return at the land. */
static int PanelGpuWideRegion(Overlay* o)
{
    HRGN all, sb;
    RECT trk, th;
    int rad;
    if (!o || !o->hFront || !PanelUseGpuD2D()) return 1;
    rad = o->tm.R + o->tm.pad;
    all = CreateRoundRectRgn(o->L.ox, o->L.oy, o->L.ox + o->L.used + 1,
                             o->L.ph - o->mMy + 1, 2 * rad, 2 * rad);
    if (!all) return 0;
    if (o->L.scrollMax) {
        ScrollbarRects(o, &trk, &th);
        sb = CreateRoundRectRgn(trk.left, trk.top, trk.right + 1, trk.bottom + 1,
                                trk.right - trk.left, trk.right - trk.left);
        if (!sb || CombineRgn(all, all, sb, RGN_OR) == ERROR) {
            if (sb) DeleteObject(sb);
            DeleteObject(all);
            return 0;
        }
        DeleteObject(sb);
    }
    if (!SetWindowRgn(o->hFront, all, TRUE)) {
        DeleteObject(all);
        return 0;
    }
    o->gpuRegionHash = 0;           /* the next PanelGpuSetInputRegion must rebuild the per-tile one */
    return 1;
}

/* the cached frame's bits for the D2D tile paint. Caller holds g_csWin, so the collector
   cannot swap the frame while the paint copies it. */
static int FsFrameBits(const WinInfo* w, const void** bits, int* fw, int* fh)
{
    if (!g_fsHbm || !g_fsBits || !g_fsW || !g_fsH ||
        g_fsId.hwnd != w->hwnd || g_fsId.pid != w->pid) return 0;
    *bits = g_fsBits; *fw = g_fsW; *fh = g_fsH;
    return 1;
}

/* the tile descriptors the D2D paint fills: UI thread only (every fill+render runs on the
   message pump), so ONE static array replaces the ~190 KB stack arrays PaintChromeFull
   and PaintChromeDirty allocated per call (Build 3.08b) */
static D2dTileDesc s_d2dTiles[MAX_WINDOWS];

/* the theme block the D2D renderer reads: one copy, four call sites used to hand-maintain it */
static void FillD2dTheme(D2dTheme* th)
{
    th->panel = g_th.panel; th->tileSel = g_th.tileSel; th->tileUnsel = g_th.tileUnsel;
    th->stroke = g_th.stroke; th->text = g_th.text; th->textDim = g_th.textDim;
    th->ring = g_th.ring; th->thumbStroke = g_th.thumbStroke;
    th->sbThumbC = g_th.sbThumb; th->sbTrackC = g_th.sbTrack;   /* Build 4.08: the strip colours */
    th->sbOn = 0; th->sbHot = 0;                  /* no strip unless the caller carries an
                                                     Overlay — dirty passes and warm-up stay clean */
    SetRectEmpty(&th->sbTrack); SetRectEmpty(&th->sbThumb);
}

/* Build 4.06: hand the renderers the scrollbar strip of this overlay. Build 4.08: the DRAW
   rects (the thin capsule, the track only while hot) rather than the hit geometry —
   ScrollbarRects stays the one source the hit-test and the drag read. */
static void D2dThemeScrollbar(const Overlay* o, D2dTheme* th)
{
    if (!o || !o->L.scrollMax) return;
    ScrollbarDrawRects(o, &th->sbTrack, &th->sbThumb);
    th->sbOn = 1;
    th->sbHot = (BYTE)ScrollbarStripHot(o);
}

static int D2dFillTiles(const Overlay* o, D2dTileDesc* tiles, int maxN, const RECT* dirty, int nDirty)
{
    int j, n = 0;
    RECT dirtyUnion = { 0, 0, 0, 0 };
    int haveDirtyUnion = 0;
    /* Same margin as TileMetrics::pad (selection ring + slack). */
    int pad = o->tm.pad;
    const int pressed = TilePressedIndex();       /* 4.17: one lookup, not one per tile */
    if (dirty && nDirty > 0) {
        int d;
        for (d = 0; d < nDirty; d++) {
            if (dirty[d].left >= dirty[d].right || dirty[d].top >= dirty[d].bottom) continue;
            if (!haveDirtyUnion) { dirtyUnion = dirty[d]; haveDirtyUnion = 1; }
            else UnionRect(&dirtyUnion, &dirtyUnion, &dirty[d]);
        }
    }
    for (j = 0; j < o->cnt && n < maxN; j++) {
        int p = o->list[j];
        const WinInfo* w;
        D2dTileDesc* td;
        if (p < 0 || p >= g_cTile) continue;
        /* 4.17: scrolled out of the panel: no descriptor, no text layout, no draw calls */
        if (o->tr[j].bottom + pad <= 0 || o->tr[j].top - pad >= o->bh) continue;
        /* RenderTargetCore may merge nearby dirty rects into their bounding union when one
           clear/draw pass is cheaper. Include every descriptor intersecting that union, not
           only tiles intersecting the original rects; otherwise a tile in the small gap could
           be cleared but omitted from redraw. Separate-pass updates are still clipped there. */
        if (haveDirtyUnion) {
            const RECT* r = &o->tr[j];
            if (r->right + pad <= dirtyUnion.left || r->left - pad >= dirtyUnion.right ||
                r->bottom + pad <= dirtyUnion.top || r->top - pad >= dirtyUnion.bottom)
                continue;
        }
        w = &g_win[g_tile[p]];
        td = &tiles[n++];
        /* no ZeroMemory per tile (Build 3.09: this memset streamed ~190 KB through the cache
           on every full paint of a 256-window session): every field a paint reads is either
           written right here or guarded by the same condition its writer uses. The two label
           strings and the fullscreen borrow get explicit small resets so stale bytes from a
           previous larger fill can never be read. */
        td->tr = o->tr[j];
        if (p == pressed) {                           /* Build 4.09: the click's button feel — the
                                                         whole card shrinks ~4.6 % around its centre
                                                         (measured on the native capture: 0.954) */
            TilePressShrink(&td->tr);
        }
        {
            int cch = TileTitleLen(w);
            td->title = TileTitle(w);
            td->titleLen = (BYTE)(cch > 255 ? 255 : cch);
        }
        /* Build 4.04: icons ride the collector's premultiplied pixel blocks; the stock
           fallback shares one lazily-made block. No HICON crosses into the renderer. */
        if (w->iconPx) {
            td->iconPxS = w->iconPx;
            td->iconSer = w->iconSer;
        } else {
            td->iconPxS = NULL; td->iconPxF = NULL; td->iconSer = 0;
            if (TileIcon(w) == StockAppIcon() && s_stockPx) {
                td->iconPxS = s_stockPx;
                td->iconSer = s_stockSer;
            }
        }
        td->iconPxF = NULL;
        if (o->noThumb[j] && td->iconPxS) {           /* the 64 px icon is made on first need */
            void** big = (void**)((BYTE*)td->iconPxS + ICON_PX_OFFB);
            if (!*big) *big = IconPixelsMake(TileIcon(w), ICON_PX_BIG);
            td->iconPxF = *big;
        }
        td->audio = w->audio;
        td->audioMuted = w->audioMuted;
        td->sel = (BYTE)(p == g_iSelected);
        td->hot = (BYTE)(p == g_iHot);
        td->hotX = (BYTE)g_bHotX;
        td->excluded = w->excluded;                   /* Build 4.35: gray when Shift reveals it */
        td->noThumb = o->noThumb[j];
        td->tileIdx = p;
        td->vdOrdinal = TileVdTag(w) ? VdOrdinal(&w->vdId) : 0;
        td->vdLabel = NULL; td->vdLabelLen = 0;
        td->fsBits = NULL; td->fsW = td->fsH = 0; td->fsGen = 0;
        td->snapBits = NULL; td->snapW = td->snapH = 0; td->snapSer = 0;
        td->fsLabel = NULL; td->fsLabelLen = 0;
        if (td->vdOrdinal > 0) {
            int vlen = 0;
            td->vdLabel = VdLabel(td->vdOrdinal, &vlen);
            td->vdLabelLen = (BYTE)vlen;
        }
        if (td->noThumb && w->fsClass == 2) {
            /* exclusive fullscreen: hand the D2D renderer the cached frame's bits (borrow under
               the CS this paint holds) or the labelled fallback's string */
            td->fsGen = g_fsGen;
            if (FsFrameBits(w, &td->fsBits, &td->fsW, &td->fsH))
                td->fsLabel = NULL;
            else {
                td->fsBits = NULL;
                td->fsLabel = Tr(L"Fullscreen app");
                td->fsLabelLen = (BYTE)lstrlenW(td->fsLabel);
            }
        } else if (td->noThumb && (w->vdCur == VD_OTHER || w->cloakCls == 1 || w->cloakCls == 2)) {
            /* Build 4.12: foreign desktop or cloaked in place — the collector's snapshot,
               borrowed like the fullscreen frame above (the borrow ends when CreateBitmap
               copies it). snapHbm is the liveness test: a GDI paint's SnapDraw borrow nulls
               it while its blit runs, and the bits pointer alone may briefly belong to a
               returned copy. */
            if (w->snapHbm && w->snapBits && w->snapW > 0 && w->snapH > 0) {
                td->snapBits = w->snapBits;
                td->snapW = w->snapW; td->snapH = w->snapH;
                td->snapSer = w->snapSer;
            }
        }
    }
    return n;
}

/* the empty-panel text: ONE choice for the GDI painter and both Direct2D painters */
static LPCWSTR PanelEmptyMsg(void)
{
    return g_szSearch[0] ? Tr(L"No windows match") : Tr(L"No windows on this monitor");
}

/* the full paint's preparation, shared by the D2D-DC and GPU panels: theme + strip, the
   tile descriptors and the empty message. The caller sets o->bw/o->bh (GPU mode keeps no
   CPU DIB) and paints with the returned descriptor count. */
static int D2dScenePrep(Overlay* o, D2dTheme* th, LPCWSTR* empty)
{
    FillD2dTheme(th);
    D2dThemeScrollbar(o, th);                     /* Build 4.06: the strip rides every full paint */
    *empty = o->cnt ? NULL : PanelEmptyMsg();
    return D2dFillTiles(o, s_d2dTiles, MAX_WINDOWS, NULL, 0);
}

/* the dirty pass's preparation, shared by the GPU and D2D-DC branches of PaintChromeDirty:
   theme, only the descriptors touching the dirty rects, and the label work only when a rect
   crosses the search strip (selection/hover rects almost never do) */
static int D2dDirtyPrep(Overlay* o, D2dTheme* th, const RECT* d, int nd, WCHAR* band, LPCWSTR* label)
{
    int touchStrip = 0, di;
    FillD2dTheme(th);
    for (di = 0; di < nd; di++)
        if (d[di].top < o->tm.strip) { touchStrip = 1; break; }
    *label = (touchStrip && g_szSearch[0]) ? MakeSearchLabel(band) : NULL;
    return D2dFillTiles(o, s_d2dTiles, MAX_WINDOWS, d, nd);
}

static int PaintPanelD2D(Overlay* o)
{
    D2dTheme th;
    WCHAR band[MAX_SEARCH + 288];
    int n;
    LPCWSTR empty = NULL;
    n = D2dScenePrep(o, &th, &empty);
    if (D2dRenderPanel(&s_panelD2d, o->hdc, o->bw, o->bh, o->dpi, &th, s_d2dTiles, n, MakeSearchLabel(band), empty))
        return 1;
    PanelD2dFail();
    return 0;
}

static int PaintPanelGpu(Overlay* o)
{
    D2dTheme th;
    WCHAR band[MAX_SEARCH + 288];
    int n, slot;
    LPCWSTR empty = NULL;
    if (!o || !o->hFront || !PanelUseGpuD2D()) return 0;
    slot = (int)(o - g_ov);
    if (slot < 0 || slot >= MAX_MONITORS) return 0;
    /* In GPU mode bw/bh remain the logical panel dimensions; no CPU DIB is allocated. */
    o->bw = o->L.pw; o->bh = o->L.ph;
    n = D2dScenePrep(o, &th, &empty);
    return D2dGpuPanelRender(&s_panelGpu[slot], o->hFront, o->bw, o->bh, o->dpi,
                             &th, s_d2dTiles, n, MakeSearchLabel(band), empty);
}

/* Uncloaking is asynchronous with respect to DWM composition. Do not submit the reveal frame
   in the same UI turn as DwmSetWindowAttribute(FALSE): defer it one message-pump tick so the
   new HWND visibility and SetWindowRgn have reached the compositor. The pending bit was set
   while painting the cloaked host, so the timer will repaint all monitors in one coalesced pass. */
static void PanelGpuScheduleVisiblePresent(void)
{
    if (!g_bVisible || !PanelUseGpuD2D() || !g_hMsgWnd) return;
    s_panelGpuRetryCount = 0;
    KillTimer(g_hMsgWnd, TM_GPU_PRESENT_RETRY);
    if (!SetTimer(g_hMsgWnd, TM_GPU_PRESENT_RETRY, 16, NULL))
        PanelGpuPresentPending(0); /* no timer resource: make the best synchronous attempt */
}

/* Present GPU surfaces only after their host HWNDs have been uncloaked. The flip-model path
   normally does not report DXGI_STATUS_OCCLUDED, but the D2D backend handles it defensively.
   More importantly, a pre-reveal frame is never trusted even when Present1 returned S_OK:
   D2dGpuPanelDeferUntilVisible marks it pending and this coalesced pass performs a full repaint
   after the reveal, for every monitor that needs it. */
static void PanelGpuPresentPending(int retry)
{
    int i, pending = 0, failed = 0;
    if (!g_bVisible || !PanelUseGpuD2D()) {
        KillTimer(g_hMsgWnd, TM_GPU_PRESENT_RETRY);
        s_panelGpuRetryCount = 0;
        return;
    }
    if (!retry) s_panelGpuRetryCount = 0;
    EnterCriticalSection(&g_csWin);
    for (i = 0; i < g_cOv; i++) {
        Overlay* o = &g_ov[i];
        if (!D2dGpuPanelNeedsPresent(&s_panelGpu[i])) continue;
        if (!PaintPanelGpu(o)) { failed = 1; break; }
    }
    if (!failed) {
        for (i = 0; i < g_cOv; i++)
            if (D2dGpuPanelNeedsPresent(&s_panelGpu[i])) { pending = 1; break; }
        if (!pending) GpuStampSync();                 /* every slot presented: the frames are current */
    }
    LeaveCriticalSection(&g_csWin);

    /* Failure recovery changes HWND styles, updates the tray and posts a relayout. Do all
       of that outside g_csWin; a shell notification must never extend the window-cache lock. */
    if (failed) {
        PanelGpuFail();
        return;
    }
    if (pending && g_hMsgWnd) {
        if (s_panelGpuRetryCount < 8) {
            UINT delay;
            s_panelGpuRetryCount++;
            /* DWM can take longer than one refresh to expose a newly uncloaked HWND (notably
               over RDP and during desktop transitions). Retry without blocking the input pump:
               16, 16, 32, 32, then 64 ms intervals, for roughly 350 ms total. */
            delay = s_panelGpuRetryCount <= 2 ? 16u :
                    s_panelGpuRetryCount <= 4 ? 32u : 64u;
            if (SetTimer(g_hMsgWnd, TM_GPU_PRESENT_RETRY, delay, NULL)) return;
        }
        /* Never leave a visible but incomplete switcher indefinitely. If DWM still refuses
           the composition surface after the bounded retry window, revert the whole session to
           the known D2D-DC/GDI path. This runs outside g_csWin. */
        D2dGpuPanelSetFailure(D2D_GPU_FAIL_PRESENT, DXGI_STATUS_OCCLUDED);
        PanelGpuFail();
        return;
    }
    KillTimer(g_hMsgWnd, TM_GPU_PRESENT_RETRY);
    if (!pending) s_panelGpuRetryCount = 0;
}

/* the search band alone; a failed pass rebuilds the whole panel and reports it as the band */
static void PaintBandD2D(Overlay* o, RECT* band)
{
    D2dTheme th;
    WCHAR bar[MAX_SEARCH + 288];
    OverlayMetrics(o);
    if (PanelUseGpuD2D()) { o->bw = o->L.pw; o->bh = o->L.ph; }   /* logical panel size, no CPU DIB */
    band->left = o->tm.mx;
    band->top = o->tm.searchTop;
    band->right = o->bw - o->tm.mx;
    band->bottom = o->tm.strip;
    FillD2dTheme(&th);
    if (PanelUseGpuD2D()) {
        /* Band-only GPU typing (Build 4.03, parity with the D2D-DC band below): clear the
           band to transparent, draw the search label and present exactly that rect via
           Present1's dirty list — the old branch repainted the WHOLE panel per keystroke.
           nTiles = 0: no tile intersects the search strip. The caller's BltOverlay stays a
           no-op while the DComp visual is ready; a failed band pass falls back below. */
        int slot = (int)(o - g_ov);
        if (D2dGpuPanelRenderDirty(&s_panelGpu[slot], o->hFront, o->bw, o->bh, o->dpi,
                &th, s_d2dTiles, 0, MakeSearchLabel(bar), NULL, band, 1))
            return;
        PaintChromeFull(o);
        SetRect(band, 0, 0, o->bw, o->bh);
        return;
    }
    if (D2dRenderDirty(&s_panelD2d, o->hdc, o->bw, o->bh, o->dpi, &th, s_d2dTiles, 0, band, 1, MakeSearchLabel(bar))) {
        return;
    }
    PanelD2dFail();
    PaintChromeFull(o);
    SetRect(band, 0, 0, o->bw, o->bh);
}

static void PaintChromeFull(Overlay* o)
{
    TimingScope timed(TIMED_PAINT);
    if (!o || !o->hFront) return;
    if (PanelUseGpuD2D()) {
        if (PaintPanelGpu(o)) return;
        PanelGpuFail();              /* style + DComp chain are rolled back before any DIB allocation */
    }
    if (!o->hdc || !o->hbm) EnsureBackbuffer(o);
    if (!o->hdc || !o->hbm) return;
    if (PanelUseD2D()) {
        if (PaintPanelD2D(o)) {
            return;
        }
    }
    EnsureFonts(o);
    RenderFull(o);
}

/* Inflated tile rects for a dirty chrome pass. Returns count; >8 means "too many, do full". */
static int CollectDirtyTileRects(const Overlay* o, const int* ps, int n, RECT out[8])
{
    int i, nd = 0;
    for (i = 0; i < n; i++) {
        int p = ps[i], j;
        if (p < 0 || p >= g_cTile) continue;
        j = o->jOf[p];
        if (j < 0 || j >= o->cnt) continue;
        if (nd < 8) {
            out[nd] = o->tr[j];
            InflateRect(&out[nd], o->tm.pad, o->tm.pad);
        }
        nd++;
        if (nd > 8) return nd;
    }
    return nd;
}

static void PaintChromeDirty(Overlay* o, const int* ps, int n)
{
    TimingScope timed(TIMED_PAINT);
    RECT d[8];
    int nd, nt, i;
    WCHAR band[MAX_SEARCH + 288];
    D2dTheme th;
    if (!o || !o->hFront) return;
    if (PanelUseGpuD2D()) {
        /* Prefer a dirty GPU frame; fall back to full if too many regions. */
        nd = (n > 0) ? CollectDirtyTileRects(o, ps, n, d) : 0;
        if (nd > 0 && nd <= 8) {
            int slot = (int)(o - g_ov);
            LPCWSTR label;
            o->bw = o->L.pw; o->bh = o->L.ph;      /* logical panel size, no CPU DIB */
            nt = D2dDirtyPrep(o, &th, d, nd, band, &label);
            if (D2dGpuPanelRenderDirty(&s_panelGpu[slot], o->hFront, o->bw, o->bh, o->dpi,
                    &th, s_d2dTiles, nt, label, NULL, d, nd))
                return;
        }
        PaintChromeFull(o);
        return;
    }
    if (!o->hdc || !o->hbm) return;
    if (PanelUseD2D()) {
        nd = CollectDirtyTileRects(o, ps, n, d);
        if (!nd) return;
        if (nd <= 8) {
            LPCWSTR label;
            nt = D2dDirtyPrep(o, &th, d, nd, band, &label);
            if (D2dRenderDirty(&s_panelD2d, o->hdc, o->bw, o->bh, o->dpi, &th, s_d2dTiles, nt, d, nd, label)) {
                return;
            }
            PanelD2dFail();
        }
        PaintChromeFull(o);                        /* large batch, or a failed D2D pass */
        return;
    }
    EnsureFonts(o);
    {
        const int pressedP = TilePressedIndex();
        for (i = 0; i < n; i++) {
            int p = ps[i], j;
            if (p < 0 || p >= g_cTile) continue;
            j = o->jOf[p];
            if (j >= 0 && j < o->cnt) PaintTile(o, j, 1, pressedP);
        }
        if (g_szSearch[0] && o->L.scrollMax) { RECT sb; RenderSearchBand(o, &sb); }
    }
}

static int CreateOverlayWindows(Overlay* o)
{
    DWORD ex = WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE;
    int off = 1, round = 2;
    if (o->hTip) { DestroyWindow(o->hTip); o->hTip = NULL; }
    o->tipTools = 0;                                            /* new front HWND needs fresh tool IDs */
    o->dwmCloaked = 0xFF;                                       /* force first cloak/uncloak through */
    o->posValid = 0;                                            /* new HWNDs have no applied geometry yet */
    if (o->hBack) { DestroyWindow(o->hBack); o->hBack = NULL; } /* never leak a partial pair */
    if (o->hFront) { DestroyWindow(o->hFront); o->hFront = NULL; }
    o->tracking = 0;    /* TME_LEAVE was armed on the old HWND: re-arm on the new one or hover-leave dies */
    {
        DWORD createError = 0;
        SetLastError(ERROR_SUCCESS);
        o->hBack = CreateWindowExW(ex | (g_cfg.background == 0 ? WS_EX_LAYERED : 0), APP_BACKDROP, L"", WS_POPUP,
            0, 0, 100, 100, NULL, NULL, g_hInst, o);
        if (!o->hBack) createError = GetLastError();
        o->gpuRegionHash = 0;
        SetLastError(ERROR_SUCCESS);
        o->hFront = CreateWindowExW(ex | (PanelUseGpuD2D() ? WS_EX_NOREDIRECTIONBITMAP : 0),
            APP_OVERLAY, L"", WS_POPUP, 0, 0, 100, 100, NULL, NULL, g_hInst, o);
        if (!o->hFront && !createError) createError = GetLastError();
        if (!o->hFront && PanelUseGpuD2D()) {
            DWORD fallbackError;
            /* Unsupported HWND style/runtime: detach earlier slots and retry as layered. */
            D2dGpuPanelSetFailure(D2D_GPU_FAIL_WINDOW_STYLE, PanelLastErrorHr());
            PanelGpuFail();
            SetLastError(ERROR_SUCCESS);
            o->hFront = CreateWindowExW(ex, APP_OVERLAY, L"", WS_POPUP,
                0, 0, 100, 100, NULL, NULL, g_hInst, o);
            fallbackError = o->hFront ? ERROR_SUCCESS : GetLastError();
            if (fallbackError) createError = fallbackError;
        }
        if (!o->hBack || !o->hFront) {
            DWORD err = createError ? createError : ERROR_NOT_ENOUGH_MEMORY;
            if (o->hBack) DestroyWindow(o->hBack);
            if (o->hFront) DestroyWindow(o->hFront);
            o->hBack = o->hFront = NULL;
            SetLastError(err);         /* retain the actual CreateWindowEx error for fallback diagnostics */
            return 0;
        }
    }
    EnsureTooltip(o);
    /* DComp uses premultiplied alpha on a non-layered NOREDIRECTIONBITMAP host. GDI/DC-D2D
       keep the frozen color-key layered host and its exact click-through behaviour. */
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

/* full teardown of every overlay slot: windows, DIBs, GDI fonts and cached regions.
   Call before recreating after a background change. */
static void DestroyOverlayWindows(void)
{
    int i;
    DestroyThumbs();
    g_preValid = 0;                                   /* the surfaces the stamp describes are going away */
    for (i = 0; i < MAX_MONITORS; i++) {
        Overlay* o = &g_ov[i];
        PanelGpuSlotFree(i);
        if (o->hTip) { DestroyWindow(o->hTip); o->hTip = NULL; o->tipTools = 0; }
        if (o->hFront) { DestroyWindow(o->hFront); o->hFront = NULL; }
        if (o->hBack) { DestroyWindow(o->hBack); o->hBack = NULL; }
        D2dReleaseOverlay(&s_panelD2d);             /* idempotent: shared by every slot */
        FreeBackbuffer(o, 1);                         /* release the backing DIB */
        if (o->hdc) { DeleteDC(o->hdc); o->hdc = NULL; }
        TileRgnsFree(o);                              /* the cached per-tile clip regions */
        FreeFontsPens(o);
        o->tracking = 0;
        o->bw = o->bh = 0;
        o->cnt = 0;
        o->posValid = 0;
        o->layoutValid = 0;
    }
    D2dGpuPanelShutdown();                            /* all per-slot composition targets are detached */
    g_cOv = 0;
    DibPoolAge(1);                                    /* drop warm free DIBs — mode switches leak otherwise */
}

/* rebuild the overlay slot set the current monitor filter wants: the show path, the
   ALT-down pre-paint and the preferences live-apply shared the same hand-written loop
   (three copies that had already started to drift). withBackdrop=1 also runs the per-show
   backdrop tweaks (acrylic pulse, accent, dark mode) — the pre-paint leaves the hidden
   backdrop alone so the show's pulse still lands immediately before its composition. */
/* Re-enumerate monitors only when topology is dirty (WM_DISPLAYCHANGE etc.). */
static void EnsureMonitorTopology(void)
{
    if (!g_monDirty && g_cMon > 0) return;
    g_cMon = 0;
    EnumDisplayMonitors(NULL, NULL, EnumMonCb, 0);
    g_monDirty = 0;
}

/* Shared slots+tiles setup used by the show path and ALT-down prepaint.
   Caller owns FastCollect / theme / g_iActiveMon. retile=0 when tiles already rebuilt. */
static void PanelPrepareSlots(int withBackdrop, int retile)
{
    BuildOverlaySlots(withBackdrop);
    if (retile) {
        RebuildTiles();
        if (g_iSelected >= g_cTile) g_iSelected = g_cTile ? g_cTile - 1 : -1;
    }
}

/* Unified layout entry: slots → optional retile → LayoutOverlay. */
static void PanelRebuildLayout(int withBackdrop, int retile)
{
    int m;
    PanelPrepareSlots(withBackdrop, retile);
    for (m = 0; m < g_cOv; m++)
        LayoutOverlay(&g_ov[m]);
}

static void OverlaySetCloak(Overlay* o, BOOL cloak)
{
    BYTE v;
    if (!o || (!o->hBack && !o->hFront)) return;
    v = cloak ? 1 : 0;
    /* Skip only when we already applied this exact cloak state ourselves. */
    if (o->dwmCloaked == v) return;
    if (o->hBack) DwmSetWindowAttribute(o->hBack, DWMWA_CLOAK, &cloak, sizeof(cloak));
    if (o->hFront) DwmSetWindowAttribute(o->hFront, DWMWA_CLOAK, &cloak, sizeof(cloak));
    o->dwmCloaked = v;
}

static void BuildOverlaySlots(int withBackdrop)
{
    int m, c;
    g_iActiveMon = ActiveMonitorIndex();
    g_bBigIcons = g_mons[g_iActiveMon].dpi >= 120;    /* the collector's icon fetches follow */
    /* count first: the thumbnail pool widens BEFORE any new slot registers into it */
    c = 0;
    for (m = 0; m < g_cMon; m++)
        if (g_cfg.showOnAllMonitors || m == g_iActiveMon) c++;
    EnsureThumbSlots(c);
    g_cOv = 0;
    for (m = 0; m < g_cMon; m++) {
        Overlay* o;
        if (!g_cfg.showOnAllMonitors && m != g_iActiveMon) continue;
        o = &g_ov[g_cOv];
        if (!o->hFront && !CreateOverlayWindows(o)) continue;
        o->hMon = g_mons[m].hMon; o->rcWork = g_mons[m].rcWork; o->dpi = g_mons[m].dpi;
        if (!PanelUseGpuD2D()) EnsureFonts(o);      /* GDI fonts only if this session may paint GDI */
        if (withBackdrop) PrepareBackdrop(o);
        g_cOv++;
    }
    /* Build 4.06: retire every slot this set did not build. A shrinking slot set (Apply
       switching "every monitor" → "active monitor", a monitor unplugged) used to leave the
       old panels alive and visible with their last window set — a ghost panel that nothing
       hid again, because HideSwitcher only walks g_cOv. Hide + cloak them here, in every
       caller (show, pre-paint, preferences live-apply). */
    for (m = g_cOv; m < MAX_MONITORS; m++) {
        Overlay* d = &g_ov[m];
        if (!d->hFront && !d->hBack) continue;
        if (d->hFront && IsWindowVisible(d->hFront)) ShowWindow(d->hFront, SW_HIDE);
        if (d->hBack && IsWindowVisible(d->hBack)) ShowWindow(d->hBack, SW_HIDE);
        OverlaySetCloak(d, TRUE);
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
static SC_INLINE BOOL CoversMon(const RECT* rc, int m)
{
    const RECT* mr = &g_mons[m].rcMon;
    return rc->left <= mr->left + 8 && rc->top <= mr->top + 8 &&
           rc->right >= mr->right - 8 && rc->bottom >= mr->bottom - 8;
}

/* which monitor does this rect (nearly) cover, or -1 */
static SC_INLINE int MonCovering(const RECT* rc)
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
    g_fsReq.hwnd = NULL; g_fsReq.pid = 0;
    g_fsEpoch++;                                      /* an older collector capture must not resurrect this cache */
    if (g_fsHbm) { DibDiscard(g_fsHbm); g_fsHbm = NULL; }   /* screen content: never parked in the pool */
    g_fsBits = NULL;
    g_fsW = g_fsH = 0;
    g_fsGen++;
    LeaveCriticalSection(&g_csWin);
    D2dInvalidateFrameBitmap(&s_panelD2d);
    D2dGpuPanelInvalidateFrameBitmap();
}

/* draw the cached frame into a tile's thumbnail area. The DIB moves out of the cache for the
   duration of the blit (the collector may replace it concurrently) and returns afterwards —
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
        BOOL drawn = FALSE;
        if (mdc) {
            HGDIOBJ old = SelectObject(mdc, hb);
            if (old && old != HGDI_ERROR) {
                SetStretchBltMode(hdc, COLORONCOLOR);
                drawn = StretchBlt(hdc, br->left, br->top, br->right - br->left, br->bottom - br->top,
                                   mdc, 0, 0, fw, fh, SRCCOPY);
                SelectObject(mdc, old);
            }
            DeleteDC(mdc);
        }
        /* the frame returns to the cache (Build 3.02): repaints of the same tile — hover, a
           neighbouring tile's dirty blit — keep showing it instead of flickering to the
           labelled fallback until the next capture. The slot may have been refilled meanwhile;
           then this copy is simply dropped. */
        EnterCriticalSection(&g_csWin);
        if (!g_fsHbm) {
            g_fsHbm = hb; g_fsW = fw; g_fsH = fh;     /* the bits pointer g_fsBits already describes
                                                         this same DIB — nothing to update */
            g_fsId.hwnd = w->hwnd; g_fsId.pid = w->pid;
            hb = NULL;
        }
        LeaveCriticalSection(&g_csWin);
        if (hb) DibDiscard(hb);
        return drawn;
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
    DWORD stride, epoch;
    HDC sdc, mdc;
    HBITMAP hb = NULL;
    BYTE* bits = NULL;
    EnterCriticalSection(&g_csWin);
    req = g_fsReq;
    g_fsReq.hwnd = NULL; g_fsReq.pid = 0;
    epoch = g_fsEpoch;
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
        if (hb && bits) {                             /* a DIB section must provide writable bits */
            HGDIOBJ old = SelectObject(mdc, hb);
            if (old && old != HGDI_ERROR) {
                SetStretchBltMode(mdc, COLORONCOLOR);
                if (StretchBlt(mdc, 0, 0, fw, fh, sdc, rc.left, rc.top, w, h, SRCCOPY)) {
                    GdiFlush();                        /* the DIB bits are read directly below */
                    stride = (DWORD)fw << 2;
                    for (i = 0; i < 64 && !lit; i++)  /* spread sample: reject a dead black surface */
                        if (bits[((i * 37) % fh) * stride + (((i * 91) % fw) << 2)] |
                            bits[((i * 37) % fh) * stride + (((i * 91) % fw) << 2) + 1] |
                            bits[((i * 37) % fh) * stride + (((i * 91) % fw) << 2) + 2]) lit = 1;
                }
                SelectObject(mdc, old);
            }
        }
        DeleteDC(mdc);
    }
    ReleaseDC(NULL, sdc);
    if (hb && lit && g_bRun && !g_bShuttingDown) {
        int stored = 0;
        EnterCriticalSection(&g_csWin);
        /* StopCollector may have timed out after the first shutdown check above. Recheck
           under the cache lock so a late capture cannot repopulate freed screen memory. */
        if (g_bRun && !g_bShuttingDown && epoch == g_fsEpoch) {
            if (g_fsHbm) DibDiscard(g_fsHbm);
            g_fsHbm = hb; g_fsW = fw; g_fsH = fh;
            g_fsBits = bits;
            g_fsGen++;
            g_fsId = req;
            for (i = 0; i < g_cWin; i++)              /* the tile shows the frame on the next dirty
                                                         repaint — not on the first hover */
                if (g_win[i].hwnd == req.hwnd && g_win[i].pid == req.pid) { g_win[i].dirty = 1; break; }
            stored = 1;
        }
        LeaveCriticalSection(&g_csWin);
        if (stored) {
            hb = NULL;
            PostMessageW(g_hMsgWnd, WM_APP_ASYNC, 1, 0);  /* visible: RepaintDirtyTiles; hidden: the
                                                             coalesced pre-paint refreshes the stamp */
        }
        if (hb) DibDiscard(hb);
    } else if (hb) {
        DibDiscard(hb);
    }
}

/* ---- Build 4.12: foreign-desktop snapshots ----
   A window on another virtual desktop is shell-cloaked: DWM composes nothing for it on the
   current desktop, so its live DWM thumbnail paints black (no surface yet) or freezes on the
   last frame the window drew before being cloaked (Settings' blue splash). The fullscreen
   classifier already had this exact problem (fsClass 2: "no redirection surface to sample,
   the thumbnail would be black") and parks the thumbnail for a captured frame; foreign tiles
   now do the same, except the capture must come from the WINDOW, not the screen — the window
   is not on screen. PrintWindow + PW_RENDERFULLCONTENT makes DWM hand over the window's real
   rendered surface regardless of cloak, occlusion or DirectX content.

   One snapshot per window per session: the collector captures (budgeted, off the hot path),
   commits under g_csWin after identity + epoch + desktop revalidation, bumps snapSer and
   flags the tile dirty. Sources that print black or fail cap out after SNAP_MAX_TRIES and
   keep Windows 11's own no-thumbnail fallback (the centred app icon). The DIBs are captured
   screen content: memory-only, never pooled on release (DibDiscard), wiped at every session
   end by SnapFreeAll — the same discipline as the fullscreen frame cache. */

static void SnapFreeAll(void)
{
    int i;
    EnterCriticalSection(&g_csWin);
    s_snapEpoch++;                                    /* an older collector capture must not resurrect this cache */
    s_snapPending = 0;                                /* the session's snapshot work is gone */
    if (g_win)
        for (i = 0; i < g_cWin; i++)
            if (g_win[i].snapHbm) {
                DibDiscard(g_win[i].snapHbm);
                g_win[i].snapHbm = NULL; g_win[i].snapBits = NULL;
                g_win[i].snapW = g_win[i].snapH = 0;
                g_win[i].snapTries = 0;               /* the next session captures again */
                g_win[i].snapFlat = 0; g_win[i].snapFlatTries = 0; g_win[i].snapLastTry = 0;
            }
    LeaveCriticalSection(&g_csWin);
    D2dInvalidateFrameBitmap(&s_panelD2d);            /* Build 4.14: their GPU copies go too */
    D2dGpuPanelInvalidateFrameBitmap();
}

/* draw a window's snapshot into the thumbnail area, aspect-fit and centred (UpdateThumbs
   scales a live thumbnail the same way). The borrow goes through g_win by identity — the
   painter's WinInfo* is const, and after a FastCollect swap during the blit it can even
   point at the rebuild twin — so ownership never moves through the caller's pointer. The
   dance itself is FsFrameDraw's: the collector may replace the DIB concurrently, the copy
   returns to its entry only while that entry is still empty, and anything else is discarded. */
static BOOL SnapDraw(HDC hdc, const RECT* br, const WinInfo* w)
{
    HBITMAP hb = NULL;
    int fw, fh, dw, dh, rw, rh;
    if (!w || !w->hwnd) return FALSE;
    EnterCriticalSection(&g_csWin);
    if (g_win) {
        int wi;                                   /* one lookup: a linear scan beats building a map */
        for (wi = 0; wi < g_cWin && g_win[wi].hwnd != w->hwnd; wi++) {}
        if (wi < g_cWin && g_win[wi].pid == w->pid &&
            g_win[wi].snapHbm && g_win[wi].snapW > 0 && g_win[wi].snapH > 0) {
            hb = g_win[wi].snapHbm; fw = g_win[wi].snapW; fh = g_win[wi].snapH;
            g_win[wi].snapHbm = NULL;                 /* ownership moves to this blit */
        }
    }
    LeaveCriticalSection(&g_csWin);
    if (!hb) return FALSE;
    dw = br->right - br->left; dh = br->bottom - br->top;
    rw = fw; rh = fh;
    if (fw > 0 && fh > 0 && dw > 0 && dh > 0) {       /* aspect fit: never distort the window */
        if ((LONGLONG)fw * dh > (LONGLONG)fh * dw) { rw = dw; rh = (int)((LONGLONG)fh * dw / fw); }
        else                                       { rh = dh; rw = (int)((LONGLONG)fw * dh / fh); }
    }
    {
        HDC mdc = CreateCompatibleDC(hdc);
        BOOL drawn = FALSE;
        int restored = 0;
        if (mdc) {
            HGDIOBJ old = SelectObject(mdc, hb);
            if (old && old != HGDI_ERROR) {
                SetStretchBltMode(hdc, COLORONCOLOR);
                drawn = StretchBlt(hdc, br->left + ((dw - rw) >> 1), br->top + ((dh - rh) >> 1), rw, rh,
                                   mdc, 0, 0, fw, fh, SRCCOPY);
                SelectObject(mdc, old);
            }
            DeleteDC(mdc);
        }
        /* the snapshot returns to its entry (identity lookup under the lock); if the entry
           refilled meanwhile or died, this copy is simply discarded — the newer one wins */
        EnterCriticalSection(&g_csWin);
        if (g_win) {
            int wi;
            for (wi = 0; wi < g_cWin && g_win[wi].hwnd != w->hwnd; wi++) {}
            if (wi < g_cWin && g_win[wi].pid == w->pid && !g_win[wi].snapHbm) {
                g_win[wi].snapHbm = hb;
                restored = 1;
            }
        }
        LeaveCriticalSection(&g_csWin);
        if (!restored) DibDiscard(hb);                /* nobody waits for it any more (or shutdown won) */
        return drawn;
    }
}

/* collector thread: up to SNAP_PER_PASS PrintWindow captures for foreign-desktop (or cloaked)
   windows that still lack a snapshot. Runs outside g_csWin (PrintWindow can take a few ms);
   every commit revalidates identity, cloak/desktop state and the session epoch. A hung window
   (IsHungAppWindow) is skipped without burning a try — it can still recover; a minimized one
   prints at its RESTORE size (DWM keeps the surface alive), and a genuinely unprintable source
   caps out after SNAP_MAX_TRIES and keeps the icon fallback. While capturable work remains the
   hidden collector polls every SNAP_HIDDEN_POLL_MS, so previews warm up and splash refreshes
   land without a single Alt press, and drains back to the old INFINITE sleep when done.
   Returns 1 when a tile changed (the caller folds it into the WM_APP_ASYNC bits), and re-wakes
   the collector when captures landed and more candidates remain, so a burst of foreign windows
   fills in without waiting for the visible-tick cadence. */
static int SnapCapturePass(void)
{
    static int s_snapCursor;                          /* rotates the scan start: two minimized
                                                         (or hung) foreign windows are skipped
                                                         without a commit and must never starve
                                                         the rest of the candidates */
    struct { HWND h; DWORD pid; } work[SNAP_PER_PASS];
    int i, n = 0, remaining = 0, committed = 0, pending = 0;
    if (!g_cfg.vdMode) {                              /* current-desktop-only mode never paints
                                                         a snapshot: nothing to capture for —
                                                         release the hidden cadence too */
        s_snapPending = 0;
        return 0;
    }
    if (!pIsHungAppWindow) {                          /* bound missing: do not PrintWindow blind */
        s_snapPending = 0;
        return 0;
    }
    EnterCriticalSection(&g_csWin);
    if (g_cWin > 0) {
        int k, cw = g_cWin;
        for (k = 0; k < cw; k++) {
            i = (s_snapCursor + k) % cw;
            if ((g_win[i].vdCur == VD_OTHER || g_win[i].cloakCls == 1 || g_win[i].cloakCls == 2) &&
                !g_win[i].snapHbm && g_win[i].snapTries < SNAP_MAX_TRIES) {
                /* pending feeds the hidden-cadence wait: only sources this pass would actually
                   attempt count — a hung window, or a minimized one without a restore rect,
                   would otherwise keep the thread polling forever without doing work */
                RECT rcs;
                int capturable = 1;
                if (pIsHungAppWindow(g_win[i].hwnd)) capturable = 0;
                else if (GetWindowRect(g_win[i].hwnd, &rcs) && rcs.left <= -30000) {
                    WINDOWPLACEMENT wpk;
                    wpk.length = sizeof(wpk);
                    capturable = GetWindowPlacement(g_win[i].hwnd, &wpk) &&
                                 !IsRectEmpty(&wpk.rcNormalPosition);
                }
                if (capturable) pending = 1;
                if (n < SNAP_PER_PASS) { work[n].h = g_win[i].hwnd; work[n].pid = g_win[i].pid; n++; }
                else remaining++;
            }
        }
        if (n < SNAP_PER_PASS) {
            /* One splash refresh per pass, leftover budget only: a near-uniform commit (a
               UWP splash caught while the window was still activating) keeps refreshing for
               real content, paced and capped — fresh candidates always outrank refreshes. */
            DWORD now = GetTickCount();
            for (k = 0; k < cw; k++) {
                i = (s_snapCursor + k) % cw;
                WinInfo* c = &g_win[i];
                if ((c->vdCur == VD_OTHER || c->cloakCls == 1 || c->cloakCls == 2) && c->snapHbm &&
                    c->snapFlat && c->snapFlatTries < SNAP_FLAT_MAX_TRIES) {
                    pending = 1;                      /* its 1.5 s gate lands inside the hidden
                                                         cadence: the refresh runs without a
                                                         single Alt press */
                    if ((int)(now - c->snapLastTry) >= SNAP_FLAT_RETRY_MS) {
                        work[n].h = c->hwnd; work[n].pid = c->pid; n++;
                        break;                        /* one refresh per pass */
                    }
                }
            }
        }
        s_snapCursor = n == SNAP_PER_PASS ? (s_snapCursor + n) % cw : 0;
    }
    s_snapPending = pending;
    LeaveCriticalSection(&g_csWin);
    for (i = 0; i < n; i++) {
        HWND h = work[i].h;
        DWORD pid = work[i].pid, livePid = 0;
        RECT rc;
        int w, hgt, fw, fh, y, lit = 0, flat = 0;
        DWORD epoch, stride;
        HDC mdcP, mdcS;
        HBITMAP temp = NULL, snapDib = NULL;
        void* tbits = NULL;
        BYTE* sbits = NULL;
        if (!g_bRun || g_bShuttingDown) break;
        if (!IsWindow(h) || !GetWindowThreadProcessId(h, &livePid) || livePid != pid) continue;
        if (pIsHungAppWindow(h)) continue;            /* a hung source would stall PrintWindow; retry later */
        if (!GetWindowRect(h, &rc)) continue;
        if (rc.left <= -30000) {                      /* minimized: the parked (-32000) rect has
                                                         no usable surface, so print at the
                                                         RESTORE size instead of skipping forever
                                                         (DWM keeps the surface alive while
                                                         minimized; a source that prints black
                                                         caps out at the commit below anyway) */
            WINDOWPLACEMENT wp;
            wp.length = sizeof(wp);
            if (!GetWindowPlacement(h, &wp) || IsRectEmpty(&wp.rcNormalPosition)) continue;
            rc = wp.rcNormalPosition;
        }
        w = rc.right - rc.left; hgt = rc.bottom - rc.top;
        if (w <= 0 || hgt <= 0) continue;
        fw = w > SNAP_MAX_W ? SNAP_MAX_W : w;
        fh = (int)((LONGLONG)hgt * fw / w);
        if (fh > SNAP_MAX_H) { fw = (int)((LONGLONG)w * SNAP_MAX_H / fh); fh = SNAP_MAX_H; }
        if (fw < 1) fw = 1;
        if (fh < 1) fh = 1;
        stride = (DWORD)fw << 2;
        EnterCriticalSection(&g_csWin);
        epoch = s_snapEpoch;
        LeaveCriticalSection(&g_csWin);
        snapDib = DibAcquire(fw, fh, (void**)&sbits);
        if (snapDib && w == fw && hgt == fh) {
            /* Build 4.12 (optimised): the window already fits the caps (dialogs, chat and tool
               windows — the common captures) — one DIB serves as both the print target and the
               cache: no full-size temp allocation and no 1:1 StretchBlt per capture. */
            temp = snapDib; tbits = sbits;
        } else {
            temp = DibAcquire(w, hgt, &tbits);        /* PrintWindow renders at the window's own
                                                         size — it never scales to the DC */
        }
        mdcP = temp ? CreateCompatibleDC(NULL) : NULL;
        mdcS = (snapDib && temp != snapDib && mdcP) ? CreateCompatibleDC(NULL) : NULL;
        if (mdcP && tbits && sbits && (mdcS || temp == snapDib)) {
            HGDIOBJ oldP = SelectObject(mdcP, temp);
            HGDIOBJ oldS = mdcS ? SelectObject(mdcS, snapDib) : NULL;
            if (oldP && oldP != HGDI_ERROR && (!mdcS || (oldS && oldS != HGDI_ERROR))) {
                int printed = PrintWindow(h, mdcP, PW_RENDERFULLCONTENT) != 0;
                if (printed && temp != snapDib) {           /* oversized window: downscale the print
                                                             into the cached reduced DIB; an in-cap
                                                             window printed straight into it */
                    SetStretchBltMode(mdcS, COLORONCOLOR);
                    printed = StretchBlt(mdcS, 0, 0, fw, fh, mdcP, 0, 0, w, hgt, SRCCOPY) != 0;
                }
                if (printed) {
                    /* spread sample, same 64 points as before. Two verdicts: lit rejects a
                       dead black surface — a few stray bright pixels on garbage are not
                       content, so the sampled sum must clear a floor a real dark-mode
                       window clears with room to spare; flat flags a splash screen (one
                       flat colour behind a small glyph), whose commit keeps refreshing for
                       real content instead of freezing it for the session. */
                    GdiFlush();                            /* the DIB bits are sampled directly */
                    int sum = 0, nz = 0, mB = 255, MB = 0, mg = 255, Mg = 0, mr = 255, MR = 0;
                    for (y = 0; y < 64; y++) {
                        const BYTE* p = sbits + ((y * 37) % fh) * stride + (((y * 91) % fw) << 2);
                        int b = p[0], g = p[1], r = p[2];
                        if (b | g | r) nz = 1;
                        sum += b + g + r;
                        if (b < mB) mB = b;
                        if (b > MB) MB = b;
                        if (g < mg) mg = g;
                        if (g > Mg) Mg = g;
                        if (r < mr) mr = r;
                        if (r > MR) MR = r;
                    }
                    lit = nz && sum >= 64 * 3 * 12;
                    flat = lit && (MB - mB) <= SNAP_FLAT_SPREAD &&
                                   (Mg - mg) <= SNAP_FLAT_SPREAD &&
                                   (MR - mr) <= SNAP_FLAT_SPREAD;
                    /* Build 4.13: a flat SATURATED frame from a UWP host is its splash (blue,
                       small glyph in a corner), never content: keep the centred app icon */
                    if (flat) {
                        int hi = MB > Mg ? MB : Mg, lo = mB < mg ? mB : mg;
                        WCHAR cls[40];
                        if (MR > hi) hi = MR;
                        if (mr < lo) lo = mr;
                        cls[0] = 0;
                        GetClassNameW(h, cls, ARRAYSIZE(cls));
                        if (hi - lo > 60 && !wcscmp(cls, L"ApplicationFrameWindow")) lit = flat = 0;
                    }
                }
            }
            if (mdcS && oldS && oldS != HGDI_ERROR) SelectObject(mdcS, oldS);
            if (oldP && oldP != HGDI_ERROR) SelectObject(mdcP, oldP);
        }
        if (mdcS) DeleteDC(mdcS);
        if (mdcP) DeleteDC(mdcP);
        if (temp != snapDib) DibDiscard(temp);          /* full-size capture: screen content, never pooled */
        temp = NULL;
        EnterCriticalSection(&g_csWin);
        if (g_win && !g_bShuttingDown && epoch == s_snapEpoch && IsWindow(h)) {
            int map[WIN_INDEX_MAP_N];
            int wi;
            WinIndexMapBuild(map);
            wi = WinIndexMapFind(map, h);
            if (wi >= 0 && g_win[wi].hwnd == h && g_win[wi].pid == pid &&
                (g_win[wi].vdCur == VD_OTHER || g_win[wi].cloakCls == 1 || g_win[wi].cloakCls == 2)) {
                WinInfo* w2 = &g_win[wi];
                if (lit && snapDib) {                   /* commit: replace, bump the cache serial,
                                                         repaint the tile through the dirty path */
                    if (w2->snapHbm) DibDiscard(w2->snapHbm);
                    w2->snapHbm = snapDib; w2->snapBits = sbits;
                    w2->snapW = fw; w2->snapH = fh;
                    w2->snapSer = ++s_snapSer;
                    w2->snapTries = 0;
                    w2->snapLastTry = GetTickCount();
                    w2->snapFlat = (BYTE)flat;
                    w2->snapFlatTries = flat ? (BYTE)(w2->snapFlatTries + 1) : 0;
                    w2->dirty = 1;
                    committed++;
                    snapDib = NULL;
                } else {
                    w2->snapTries++;                  /* black surface, failed print or no memory:
                                                         bounded retries, then the icon fallback */
                }
            }
        }
        LeaveCriticalSection(&g_csWin);
        if (snapDib) DibDiscard(snapDib);
    }
    if (committed) PostMessageW(g_hMsgWnd, WM_APP_ASYNC, 1, 0);  /* visible: RepaintDirtyTiles;
                                                                    hidden: the coalesced pre-paint
                                                                    refreshes the stamp */
    if (committed && (remaining || n == SNAP_PER_PASS)) SetEvent(g_hColWake);  /* more candidates:
                                                                    carry on right away (bounded by
                                                                    SNAP_MAX_TRIES per window) */
    return committed;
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
    if (g_fsHbm && g_fsId.hwnd == fg && g_fsId.pid == pid) {   /* ONE cached frame per covering
                                                         identity per session (the documented
                                                         "one small in-memory frame"): re-grabbing
                                                         the screen ~4×/s while visible served no
                                                         purpose — the frame goes back to the cache
                                                         after every blit now */
        LeaveCriticalSection(&g_csWin);
        return;
    }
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
            clip.right - clip.left > (((mr->right - mr->left) * 3) >> 2) &&
            clip.bottom - clip.top > (((mr->bottom - mr->top) * 3) >> 2))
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

/* Build 4.08: the tile a mouse press currently holds down, or -1 — the Windows button feel.
   The identity captured at WM_LBUTTONDOWN is resolved against today's list, so a reconcile
   between press and paint can never shrink the wrong tile. A scrollbar drag or an active
   drag-to-monitor gesture owns the pointer instead. Callers hold g_csWin (both painters do;
   EnterCriticalSection is recursive, so painters may also call TileIndexOfId-style walks). */
static int TilePressedIndex(void)
{
    int i, hit = -1;
    if (g_pressP < 0 || s_dragActive || s_sbDragO) return -1;
    /* The common case is a steady list: verify the press-time slot by identity, not merely
       by index. A reconcile may move/reuse the slot, in which case retain the safe scan. */
    if (g_pressP < g_cTile) {
        const WinInfo* w = &g_win[g_tile[g_pressP]];
        if (w->hwnd == g_pressId.hwnd && w->pid == g_pressId.pid) return g_pressP;
    }
    for (i = 0; i < g_cTile; i++)
        if (g_win[g_tile[i]].hwnd == g_pressId.hwnd && g_win[g_tile[i]].pid == g_pressId.pid) { hit = i; break; }
    return hit;
}

/* Build 4.08: repaint exactly one tile position (the press-shrink transitions). Outside the
   caller's CS, one pass, one blit per overlay — the same discipline as SetHotSel — plus the
   tile's live DWM thumbnail, which must follow the card's shrink pixel for pixel. */
static void RepaintTilePos(int p)
{
    int ps[1], k;
    if (!g_bVisible || p < 0 || p >= g_cTile) return;
    ps[0] = p;
    EnterCriticalSection(&g_csWin);
    RepaintTiles(ps, 1);
    LeaveCriticalSection(&g_csWin);
    for (k = 0; k < g_cOv; k++)
        if (g_ov[k].jOf[p] >= 0) UpdateThumbs(&g_ov[k]);   /* the thumbnail rides the shrink */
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
   same geometry (the warm-up parks the pair at 1x1, which simply differs and takes the full path).
   Prefer the overlay's last applied geometry (no kernel round-trip); fall back to GetWindowRect
   only when the cache is cold (first show, after recreate, after warm-up park). */
static UINT PlaceFlags(HWND h, int x, int y, int w, int ht, UINT fl)
{
    RECT r;
    if (GetWindowRect(h, &r)) {
        if (r.left == x && r.top == y) fl |= SWP_NOMOVE;
        if (r.right - r.left == w && r.bottom - r.top == ht) fl |= SWP_NOSIZE;
    }
    return fl;
}

/* Place the two overlay hosts as a single Z-order operation. For a first GPU reveal this is
   called while both HWNDs are still DWM-cloaked: their final size and TOPMOST position are
   established before CreateTargetForHwnd/swapchain paint, but SWP_NOACTIVATE preserves the
   foreground application. GDI/DC-D2D keep their original paint-then-position order. */
static int PositionOverlayPair(Overlay* o, int x, int y, int w, int h, UINT show, int* resized)
{
    UINT fb, ff;
    HDWP dw;
    BOOL ok;
    UINT flags = SWP_NOACTIVATE | SWP_NOCOPYBITS | show;
    int sameGeo;
    if (!o || !o->hBack || !o->hFront || w <= 0 || h <= 0) return 0;
    sameGeo = o->posValid && o->posX == x && o->posY == y && o->posW == w && o->posH == h;
    if (sameGeo) {
        fb = ff = flags | SWP_NOMOVE | SWP_NOSIZE;
        if (resized) *resized = 0;
        /* Geometry and visibility already match: skip the DWM round-trip entirely. */
        if (!(show & SWP_SHOWWINDOW))
            return 1;
    } else {
        fb = PlaceFlags(o->hBack, x, y, w, h, flags);
        ff = PlaceFlags(o->hFront, x, y, w, h, flags);
        if (resized) *resized = !(fb & SWP_NOSIZE) || !(ff & SWP_NOSIZE);
        if ((fb & SWP_NOMOVE) && (fb & SWP_NOSIZE) && (ff & SWP_NOMOVE) && (ff & SWP_NOSIZE)
            && !(show & SWP_SHOWWINDOW)) {
            o->posValid = 1; o->posX = x; o->posY = y; o->posW = w; o->posH = h;
            return 1;
        }
    }
    dw = BeginDeferWindowPos(2);
    if (dw) dw = DeferWindowPos(dw, o->hBack, HWND_TOPMOST, x, y, w, h, fb);
    if (dw) dw = DeferWindowPos(dw, o->hFront, HWND_TOPMOST, x, y, w, h, ff);
    ok = dw ? EndDeferWindowPos(dw) : FALSE;
    if (!ok) {
        /* Match the original ordered fallback if the batch cannot be committed. */
        BOOL backOk = SetWindowPos(o->hBack, HWND_TOPMOST, x, y, w, h, fb);
        BOOL frontOk = SetWindowPos(o->hFront, HWND_TOPMOST, x, y, w, h, ff);
        ok = backOk && frontOk;
    }
    if (ok) {
        o->posValid = 1;
        o->posX = x; o->posY = y; o->posW = w; o->posH = h;
    } else {
        o->posValid = 0;
    }
    return ok != FALSE;
}

/* per-dpi paint metrics for one overlay. A DPI change is the only trigger — the fifteen Sc()
   calls below used to run inside every painted tile (Build 3.02) */
static void OverlayMetrics(Overlay* o)
{
    int dpi;
    if (o->mDpi == o->dpi) return;
    dpi = o->dpi;
    o->mDpi = dpi;
    TileMetricsAt(&o->tm, dpi);                   /* shared with the D2D painter */
    o->mMy      = Sc(MARGIN_Y_D, dpi);
    o->mTileGap = Sc(GAP_D, dpi);
    o->mSbW     = Sc(SB_W_D, dpi);                /* Build 4.06: the UseScrollbar strip */
    o->mSbGap   = Sc(SB_GAP_D, dpi);
    o->mSbMin   = Sc(SB_THUMB_MIN_D, dpi);
    o->mSbRest  = Sc(SB_THUMB_REST_D, dpi);       /* Build 4.08: the Win11 capsule's rest width */
}

/* release the cached clip regions (rebuild and teardown share it) */
static void TileRgnsFree(Overlay* o)
{
    if (o->rgn) { DeleteObject(o->rgn); o->rgn = NULL; }
    if (o->rgnP) { DeleteObject(o->rgnP); o->rgnP = NULL; }   /* Build 4.08: the pressed tile's */
    if (o->rgnSbTrack) { DeleteObject(o->rgnSbTrack); o->rgnSbTrack = NULL; }
    if (o->rgnSbThumb) { DeleteObject(o->rgnSbThumb); o->rgnSbThumb = NULL; }
    o->rgnSbTrackW = o->rgnSbTrackH = o->rgnSbTrackX = o->rgnSbTrackY = 0;
    o->rgnSbThumbW = o->rgnSbThumbH = o->rgnSbThumbX = o->rgnSbThumbY = 0;
}

/* Hash only the inputs that affect tile membership and geometry. ALT-down prepaint computes
   these once; the immediately following Alt+Tab show can reuse them instead of rebuilding the
   grid, per-tile rectangles and rounded regions on the latency-critical path. */
static ULONGLONG LayoutInputHash(const Overlay* o)
{
    ULONGLONG h = 1469598103934665603ULL;
    ULONGLONG v;
    int i;
#define LAYOUT_HASH_VALUE(x) do { v = (ULONGLONG)(ULONG_PTR)(x); h ^= v; h *= 1099511628211ULL; } while (0)
    LAYOUT_HASH_VALUE(o->hMon);
    LAYOUT_HASH_VALUE(o->rcWork.left); LAYOUT_HASH_VALUE(o->rcWork.top);
    LAYOUT_HASH_VALUE(o->rcWork.right); LAYOUT_HASH_VALUE(o->rcWork.bottom);
    LAYOUT_HASH_VALUE(o->dpi);
    LAYOUT_HASH_VALUE(g_cfg.onlyOnThisMonitor);
    /* Build 4.06: the scrollbar choice decides the whole geometry (fixed tiles, viewport
       height, strip) — an Apply flip must recompute, never reuse the old layout figure. */
    LAYOUT_HASH_VALUE(g_cfg.useScrollbar);
    LAYOUT_HASH_VALUE(g_cTile);
    LAYOUT_HASH_VALUE(g_szSearch[0] != 0);
    for (i = 0; i < g_cTile; i++) {
        int p = g_tile[i];
        LAYOUT_HASH_VALUE(p);
        if (p >= 0 && p < g_cWin) LAYOUT_HASH_VALUE(g_win[p].hMon);
        else LAYOUT_HASH_VALUE(0);
    }
#undef LAYOUT_HASH_VALUE
    return h;
}

/* the pure half of a relayout, shared by LayoutOverlay (show) and PrePaintIdle (ALT-down):
   tile list, per-dpi metrics, panel layout, per-tile rects and clip regions */
static void LayoutCompute(Overlay* o)
{
    int p, j, strip;
    int workW = o->rcWork.right - o->rcWork.left, workH = o->rcWork.bottom - o->rcWork.top;
    OverlayMetrics(o);
    strip = g_szSearch[0] ? o->tm.strip : 0;
    o->cnt = 0;
    for (p = 0; p < g_cTile; p++) {
        o->jOf[p] = -1;
        if (g_cfg.onlyOnThisMonitor && g_win[g_tile[p]].hMon != o->hMon) continue;
        o->jOf[p] = (short)o->cnt;
        o->list[o->cnt++] = (short)p;
    }
    ComputeLayout(workW, workH, o->dpi, o->cnt, strip,
                  o->mTileGap, o->tm.mx, o->mMy, &o->L);
    /* Build 4.06: the scroll offset rides every relayout — a smaller list clamps it, a
       non-scrollable layout zeroes it, and the visible rects shift by it once, here, so
       paint, hit-test, thumbnails and the input region all read the same viewport truth. */
    if (o->scrollPx > o->L.scrollMax) o->scrollPx = o->L.scrollMax;
    if (o->scrollPx < 0) o->scrollPx = 0;
    if (!o->L.scrollMax) o->scrollPx = 0;
    for (j = 0; j < o->cnt; j++) {
        int x, y;
        TilePos(&o->L, o->cnt, j, &x, &y);
        y -= o->scrollPx;
        o->tr[j].left = x; o->tr[j].top = y;
        o->tr[j].right = x + o->L.cw; o->tr[j].bottom = y + o->L.ch;
    }
    if (o->cnt > 0) ZeroMemory(o->noThumb, (size_t)o->cnt);
    o->layoutHash = LayoutInputHash(o);
    o->layoutValid = 1;
}

static void LayoutOverlay(Overlay* o)
{
    int p, px, py, resized = 1, hidden, erase, fallbackPresented = 0;
    int positionedBeforePaint = 0;
    UINT show = g_bVisible ? SWP_SHOWWINDOW : 0;
    if (!o->layoutValid || o->layoutHash != LayoutInputHash(o)) LayoutCompute(o);
    else if (o->cnt > 0) ZeroMemory(o->noThumb, (size_t)o->cnt); /* only the live tile slots */
    OverlayMetrics(o);                                /* cheap no-op when dpi unchanged */
    px = o->rcWork.left + (o->rcWork.right - o->rcWork.left - o->L.pw) / 2;
    py = o->rcWork.top + (o->rcWork.bottom - o->rcWork.top - o->L.ph) / 2;
    if (g_cfg.panelAnchor) {                          /* pin away from the taskbar (Build 2.05) */
        int mi, e, mx = o->tm.mx, my = o->mMy;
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
    if (PanelUseGpuD2D()) { o->bw = o->L.pw; o->bh = o->L.ph; }
    else EnsureBackbuffer(o);                        /* D2D-DC / GDI panel DIB */
    /* A hidden window has an empty visible region: whatever is drawn before the show is clipped
       away and DWM composes a stale or blank first frame. Show cloaked, paint, then uncloak
       (the caller does it, once every panel and thumbnail is in place). */
    hidden = show && !IsWindowVisible(o->hFront);
    if (hidden)
        OverlaySetCloak(o, TRUE);   /* track state — raw DWMWA_CLOAK left dwmCloaked stale */
    /* On the first GPU frame, establish the final HWND bounds and TOPMOST z-order before
       creating/binding the DirectComposition target and painting. The HWND remains cloaked, so
       no blank frame can leak to the desktop; SWP_NOACTIVATE leaves the current app foreground.
       This is intentionally DComp-only: the frozen GDI/D2D-DC order is unchanged. */
    if (hidden && PanelUseGpuD2D())
        positionedBeforePaint = PositionOverlayPair(o, px, py, o->L.pw, o->L.ph, show, &resized);
    {
        EnterCriticalSection(&g_csWin);
        if (hidden && PanelUseGpuD2D()) g_preValid = 0; /* GPU prepaint is never reusable behind a cloak */
        if (PaintHit() || GpuPaintHit(o)) {           /* the pre-painted DIBs — or, Build 4.04, a warm GPU
                                                         surface — already hold this exact state: the show's
                                                         dominant cost (the chrome paint) drops out */
            if (hidden && PanelUseGpuD2D())
                s_gpuTick[(int)(o - g_ov)] = GetTickCount();     /* touch: the watchdog counts from last use */
            for (p = 0; p < g_cTile; p++) g_win[g_tile[p]].dirty = 0;
        } else {
            g_preValid = 0;                           /* the other overlays must paint too: this one */
            PaintChromeFull(o);                       /* consumes the dirty flags they would check  */
            if (hidden && PanelUseGpuD2D())
                D2dGpuPanelDeferUntilVisible(&s_panelGpu[(int)(o - g_ov)]);
            for (p = 0; p < g_cTile; p++) g_win[g_tile[p]].dirty = 0;
            if (o == &g_ov[g_cOv - 1]) {
                PaintStamp();                         /* stamp only once every panel holds the state */
                if (PanelUseGpuD2D()) GpuStampSync();
            }
        }
        LeaveCriticalSection(&g_csWin);
    }
    ZeroMemory(o->dirty, sizeof(o->dirty));
    /* the erase is owed when the window was hidden or the layered surface will be reallocated:
       an unchanged visible geometry keeps its content, and a theme change bumps g_themeEpoch */
    {
        RECT cr;
        erase = hidden || o->eraseEpoch != g_themeEpoch || !GetWindowRect(o->hBack, &cr) ||
                cr.right - cr.left != o->L.pw || cr.bottom - cr.top != o->L.ph;
    }
    /* Acrylic needs the NC-active pulse immediately before the show composition (OmniTab).
       Doing it only in PrepareBackdrop was sometimes too early relative to the first present. */
    if (o->backKind == 2)
        SendMessageW(o->hBack, WM_NCACTIVATE, TRUE, 0);
    if (!hidden) BltOverlay(o, NULL, 0);
    if (!positionedBeforePaint)                   /* existing GDI/D2D-DC order; GPU relayouts use prepaint placement above */
        PositionOverlayPair(o, px, py, o->L.pw, o->L.ph, show, &resized);
    /* SetWindowRgn is in window coordinates. Apply it only after the HWND has its final
       dimensions; applying it to CreateWindowEx's 100x100 placeholder would clip the panel. */
    if (PanelUseGpuD2D()) {
        RECT client;
        int sizeOk = GetClientRect(o->hFront, &client) &&
                     client.right - client.left == o->L.pw &&
                     client.bottom - client.top == o->L.ph;
        /* Build 4.10: a scroll glide's steps skip the per-tile region (the wide region from
           PanelGpuWideRegion is already in place; the land rebuilds it). */
        if (!sizeOk || (!o->noRegionUpdate && !PanelGpuSetInputRegion(o))) {
            if (!sizeOk && GetClientRect(o->hFront, &client) &&
                (client.right - client.left != o->L.pw || client.bottom - client.top != o->L.ph))
                D2dGpuPanelSetFailure(D2D_GPU_FAIL_WINDOW_SIZE, HRESULT_FROM_WIN32(ERROR_INVALID_WINDOW_HANDLE));
            PanelGpuFail();
            EnterCriticalSection(&g_csWin);
            PaintChromeFull(o);                     /* GPU failed: rebuild on the frozen DIB path */
            LeaveCriticalSection(&g_csWin);
            if (g_bVisible) { BltOverlay(o, NULL, 0); fallbackPresented = 1; }
        }
    }
    /* second present only when the layered size actually changed (front is color-keyed layered):
       a size change makes DWM reallocate the surface and lose the first present's content — an
       unchanged geometry keeps it, and the full-panel blit after every repeat show is gone */
    if (erase) {
        HDC bdc = GetDC(o->hBack);                    /* replicate BackdropProc's erase */
        if (bdc) {
            RECT rc = { 0, 0, o->L.pw, o->L.ph };
            if (o->backKind >= 2) FillRect(bdc, &rc, (HBRUSH)GetStockObject(BLACK_BRUSH));   /* black = glass */
            else if (g_th.bPanel) FillRect(bdc, &rc, g_th.bPanel);
            ReleaseDC(o->hBack, bdc);
        }
        o->eraseEpoch = g_themeEpoch;
    }
    if (show && (resized || hidden) && !fallbackPresented)
        BltOverlay(o, NULL, !hidden && o->gpuRegionHash);   /* visible: scanned above, pixels unchanged */
    /* tooltips are queued on a low-priority timer after the first frame */
}

/* the tile tooltips only matter after the pointer has rested on a tile for a while, so their
   rects are refreshed AFTER the chrome and the live thumbnails are on screen — one control
   message per tile no longer sits between Alt+Tab and the first visible frame */
static void UpdateAllTooltips(void)
{
    int i;
    for (i = 0; i < g_cOv; i++) UpdateTooltipTools(&g_ov[i]);
}

/* Tooltip rectangles are optional chrome, not part of the first frame or keyboard path.
   Register one overlay per low-priority timer tick: queued keyboard/mouse input gets serviced
   between overlays instead of waiting behind hundreds of TTM_* messages on every monitor. */
static void RequestTooltipUpdate(void)
{
    if (!g_bVisible || !g_hMsgWnd) return;
    s_tipNext = 0;
    s_tipTarget = g_cOv;
    if (!s_tipTarget) return;
    if (!SetTimer(g_hMsgWnd, TM_TOOLTIPS, 1, NULL)) {
        UpdateAllTooltips();                 /* timer creation failure must not disable tooltips */
        s_tipNext = s_tipTarget = 0;
    }
}

static void TooltipUpdateTick(void)
{
    if (!g_bVisible || s_tipNext >= s_tipTarget || s_tipNext >= g_cOv) {
        KillTimer(g_hMsgWnd, TM_TOOLTIPS);
        s_tipNext = s_tipTarget = 0;
        return;
    }
    UpdateTooltipTools(&g_ov[s_tipNext++]);
    if (s_tipNext >= s_tipTarget) {
        KillTimer(g_hMsgWnd, TM_TOOLTIPS);
        s_tipNext = s_tipTarget = 0;
    }
}

static void RevealAllThumbs(void)
{
    int i;
    s_thumbFlipN = 0;
    for (i = 0; i < g_cOv; i++) UpdateThumbs(&g_ov[i]);
    if (s_thumbFlipN) {                               /* a tile lost its thumbnail during this pass:
                                                          its fallback paints in the same reveal tick */
        EnterCriticalSection(&g_csWin);
        RepaintTiles(s_thumbFlip, s_thumbFlipN);
        LeaveCriticalSection(&g_csWin);
        s_thumbFlipN = 0;
    }
}

/* the visible-state reveal, one sequence for every caller so they cannot drift: thumbnails
   live again, the DIB path flushes (the GPU panel presents directly), every overlay
   uncloaks, a hidden GPU panel queues its owed present, tooltips refresh */
static void OverlaysReveal(void)
{
    int i;
    RevealAllThumbs();
    if (!PanelUseGpuD2D()) GdiFlush();
    for (i = 0; i < g_cOv; i++) OverlaySetCloak(&g_ov[i], FALSE);
    PanelGpuScheduleVisiblePresent();
    RequestTooltipUpdate();
}

static void RelayoutAll(void)
{
    int i;
    for (i = 0; i < g_cOv; i++) LayoutOverlay(&g_ov[i]);
    if (g_bVisible) OverlaysReveal();
}

/* ---- Build 4.06: the UseScrollbar strip ----
   One geometry helper serves the GDI paint, the Direct2D paint (via the D2dTheme rects),
   the click hit-test and the thumb drag — the four can never drift. The track spans the
   viewport (the tile field's top to the panel's inner bottom edge); the thumb is
   proportional to the visible fraction, never shorter than SB_THUMB_MIN_D, and its
   position maps linearly to the overlay's scrollPx. */
static void ScrollbarRects(const Overlay* o, RECT* track, RECT* thumb)
{
    int vh, th;
    track->left = o->L.ox + o->L.used + o->mSbGap;
    track->right = track->left + o->mSbW;
    track->top = o->L.oy;
    track->bottom = o->L.ph - o->mMy;                 /* the viewport's inner bottom edge */
    vh = track->bottom - track->top;
    if (!o->L.scrollMax || vh <= 0) {
        SetRectEmpty(thumb);
        return;
    }
    th = vh * vh / (vh + o->L.scrollMax);             /* vh² / content height, proportional */
    if (th < o->mSbMin) th = o->mSbMin;
    if (th > vh) th = vh;
    thumb->left = track->left;
    thumb->right = track->right;
    thumb->top = track->top + (int)((LONGLONG)o->scrollPx * (vh - th) / o->L.scrollMax);
    thumb->bottom = thumb->top + th;
}

/* press inside the strip (±2 px grab tolerance): a scrollbar drag, never a tile press */
static int ScrollbarHit(const Overlay* o, int x, int y)
{
    RECT trk, th;
    if (!o->L.scrollMax) return 0;
    ScrollbarRects(o, &trk, &th);
    return x >= trk.left - 2 && x < trk.right + 2 && y >= trk.top && y < trk.bottom;
}

/* Build 4.08: the strip reacts like Windows 11's overlay scrollbar — the capsule widens while
   the pointer rests on the strip or a thumb drag is in flight (the drag keeps it hot even when
   the pointer briefly escapes the ±2 px tolerance). */
static int ScrollbarStripHot(const Overlay* o)
{
    return o == s_sbHotO || o == s_sbDragO;
}

/* the DRAW geometry (the renderers paint this; ScrollbarRects stays the one hit/position
   source): the thumb is a capsule RIGHT-ALIGNED in the strip — 2 dp from the panel's edge,
   SB_THUMB_REST_D wide at rest and the strip's full width while hot, widening leftward —
   and the track is drawn only while hot, exactly like Windows 11 */
static void ScrollbarDrawRects(const Overlay* o, RECT* track, RECT* thumb)
{
    RECT trk;
    int hot, w;
    ScrollbarRects(o, &trk, thumb);
    *track = trk;
    if (!o->L.scrollMax || IsRectEmpty(thumb)) {
        SetRectEmpty(track); SetRectEmpty(thumb);
        return;
    }
    hot = ScrollbarStripHot(o);
    w = hot ? o->mSbW : o->mSbRest;
    if (!hot) SetRectEmpty(track);                /* at rest Windows 11 draws no track at all */
    thumb->right = trk.right - Sc(2, o->mDpi);    /* 2 dp off the panel's right edge */
    thumb->left = thumb->right - w;
}

/* the strip's one clamped band — the erase on every GDI paint, the hit-test slack and the
   strip-only repaint all share it (one formula: repaint margins and blits can never drift) */
static void ScrollbarBand(const Overlay* o, RECT* band)
{
    RECT trk, th;
    ScrollbarRects(o, &trk, &th);
    *band = trk;
    InflateRect(band, 2, 2);                      /* ScrollbarHit's grab tolerance */
    if (band->top < o->L.oy) band->top = o->L.oy;
    if (band->bottom > o->L.ph - o->mMy) band->bottom = o->L.ph - o->mMy;
    if (band->left < 0) band->left = 0;
    if (band->right > o->bw) band->right = o->bw;
}

/* Move or rebuild one cached scrollbar capsule. The dimensions determine its shape; position
   changes use OffsetRgn, while an unexpected GDI failure falls back to a fresh absolute region. */
static void ScrollbarFillCached(HDC hdc, const RECT* r, HRGN* cache,
                                int* cw, int* ch, int* cx, int* cy, HBRUSH brush)
{
    int w = r->right - r->left;
    int h = r->bottom - r->top;
    if (w <= 0 || h <= 0) return;
    if (!*cache || *cw != w || *ch != h) {
        if (*cache) DeleteObject(*cache);
        *cache = CreateRoundRectRgn(0, 0, w + 1, h + 1, w, w);
        *cw = w; *ch = h; *cx = *cy = 0;
    }
    if (!*cache) return;
    if (*cx != r->left || *cy != r->top) {
        if (OffsetRgn(*cache, r->left - *cx, r->top - *cy) != ERROR) {
            *cx = r->left; *cy = r->top;
        } else {
            DeleteObject(*cache);
            *cache = CreateRoundRectRgn(r->left, r->top, r->right + 1, r->bottom + 1, w, w);
            *cw = w; *ch = h; *cx = r->left; *cy = r->top;
        }
    }
    if (*cache) FillRgn(hdc, *cache, brush);
}

/* the strip's GDI painter, shared by RenderFull (a full paint just keyed the panel) and
   ScrollbarRepaint (a partial repaint must erase the band first). */
static void ScrollbarPaintGdi(Overlay* o, HDC hdc, int clear)
{
    RECT trk, th, band;
    if (!o->L.scrollMax) return;
    ScrollbarDrawRects(o, &trk, &th);
    if (clear) {
        ScrollbarBand(o, &band);
        if (band.left < band.right && band.top < band.bottom)
            FillRect(hdc, &band, g_brKey);
    }
    if (!IsRectEmpty(&trk))
        ScrollbarFillCached(hdc, &trk, &o->rgnSbTrack,
                            &o->rgnSbTrackW, &o->rgnSbTrackH,
                            &o->rgnSbTrackX, &o->rgnSbTrackY,
                            g_th.bSbTrack ? g_th.bSbTrack : g_th.bUnsel);
    if (!IsRectEmpty(&th))
        ScrollbarFillCached(hdc, &th, &o->rgnSbThumb,
                            &o->rgnSbThumbW, &o->rgnSbThumbH,
                            &o->rgnSbThumbX, &o->rgnSbThumbY,
                            g_th.bSbThumb ? g_th.bSbThumb : g_th.bThumb);
}

/* ---- Build 4.09: the wheel's eased glide ----
   Windows 11's own surfaces scroll smoothly, not in row-sized jumps. The wheel sets a target
   and a 16 ms timer walks the offset there with an ease-out cubic (~160 ms); every step goes
   through ScrollSetPx, the same clamp + relayout + repaint path a jump used. External callers
   (keyboard walk, thumb drag, selection jump, hide) cancel the glide first: they must land
   instantly, never chase a moving target. Rapid rolling re-targets from the CURRENT offset,
   so a burst of notches reads as one continuous motion. */
static Overlay* s_scrollAnimO;                    /* the overlay whose glide is in flight */
static int s_scrollFrom, s_scrollTo;              /* offset at glide start and the target */
static DWORD s_scrollT0;                          /* glide start tick */
#define SCROLL_ANIM_MS 160

static void ScrollAnimCancel(void)
{
    if (s_scrollAnimO) {
        Overlay* o = s_scrollAnimO;
        s_scrollAnimO = NULL;
        KillTimer(g_hMsgWnd, TM_SCROLL);
        o->noRegionUpdate = 0;
        PanelGpuSetInputRegion(o);            /* the per-tile click-through gaps return at once */
        RequestTooltipUpdate();
    }
}

/* the thumb drag is over: the per-tile region and the tooltips catch up with the new offset */
static void ScrollDragEnd(void)
{
    Overlay* o = s_sbDragO;
    s_sbDragO = NULL;
    if (!o || !o->noRegionUpdate) return;
    o->noRegionUpdate = 0;
    if (g_bVisible) {
        PanelGpuSetInputRegion(o);
        RequestTooltipUpdate();
    }
}

/* the raw scroll primitive: clamp, relayout, repaint. The glide's timer steps call this
   with noRegionUpdate already set; everyone else goes through PanelScrollTo, which cancels
   the glide first — instant paths keep the per-tile region exact. */
static void ScrollSetPx(Overlay* o, int px)
{
    if (!o || !o->L.scrollMax) return;
    if (px < 0) px = 0;
    if (px > o->L.scrollMax) px = o->L.scrollMax;
    if (px == o->scrollPx) return;
    if (g_bVisible) RepaintDirtyTiles();  /* 4.17: LayoutOverlay clears every flag, other panels' too */
    o->scrollPx = px;
    o->layoutValid = 0;                   /* LayoutCompute re-runs and shifts the tile rects */
    LayoutOverlay(o);
    UpdateThumbs(o);                      /* the DWM destinations follow the new offsets */
    /* 4.17: the tooltip rects wait for the land; refreshing them between glide or drag steps
       sent one message per tile, every step */
    if (!o->noRegionUpdate) RequestTooltipUpdate();
}

static void ScrollAnimTick(void)
{
    Overlay* o = s_scrollAnimO;
    double p;
    DWORD t;
    if (!o) { KillTimer(g_hMsgWnd, TM_SCROLL); return; }
    t = GetTickCount() - s_scrollT0;
    if (t >= SCROLL_ANIM_MS) {                    /* landed: the target, exactly, with the
                                                     per-tile click-through region restored */
        s_scrollAnimO = NULL;
        KillTimer(g_hMsgWnd, TM_SCROLL);
        o->noRegionUpdate = 0;
        ScrollSetPx(o, s_scrollTo);
        PanelGpuSetInputRegion(o);                /* a no-op when the final step already landed */
        RequestTooltipUpdate();                   /* the last step may not have moved anything */
        return;
    }
    o->noRegionUpdate = 1;                        /* every step rides the wide region */
    p = 1.0 - (double)t / SCROLL_ANIM_MS;
    p = 1.0 - p * p * p;                          /* ease-out cubic: fast start, soft landing */
    ScrollSetPx(o, s_scrollFrom + (int)((LONGLONG)(s_scrollTo - s_scrollFrom) * p));
}

/* the wheel's entry point: glide toward px instead of jumping */
static void PanelScrollAnimated(Overlay* o, int px)
{
    if (!o || !o->L.scrollMax) return;
    if (px < 0) px = 0;
    if (px > o->L.scrollMax) px = o->L.scrollMax;
    if (px == o->scrollPx && (!s_scrollAnimO || s_scrollAnimO != o)) return;
    {
        BOOL anim = TRUE;
        SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION, 0, &anim, 0);
        if (!anim) { PanelScrollTo(o, px); return; }  /* "Animation effects" off: land at once */
    }
    if (s_scrollAnimO == o && GetTickCount() - s_scrollT0 < SCROLL_ANIM_MS) {
        /* rapid rolling: extend the target, keep the glide's phase — one continuous motion
           that accelerates and soft-lands, not a restart of the ease per notch */
        s_scrollTo = px;
    } else {
        s_scrollFrom = o->scrollPx;
        s_scrollTo = px;
        s_scrollT0 = GetTickCount();
    }
    s_scrollAnimO = o;
    if (!o->noRegionUpdate) PanelGpuWideRegion(o);  /* one region for the whole glide (Build 4.10) */
    o->noRegionUpdate = 1;
    SetTimer(g_hMsgWnd, TM_SCROLL, 16, NULL);
}

/* scroll one panel and repaint it in place (layout → chrome → thumbnails → tooltips).
   A no-op when the offset would not change, so selection walks pay nothing while the
   selection stays inside the viewport. */
static void PanelScrollTo(Overlay* o, int px)
{
    ScrollAnimCancel();
    ScrollSetPx(o, px);
}

/* keyboard / scroll-follow: keep tile p inside the viewport of the panel that draws it.
   Hover and hidden paths never scroll — only an explicit selection change lands here. */
static void PanelEnsureVisible(int p)
{
    Overlay* o;
    int m, j, row, top, bottom, vh;
    if (!g_bVisible || p < 0 || p >= g_cTile) return;
    for (m = 0; m < g_cOv; m++) {             /* every monitor that shows the tile, not just the first */
        o = &g_ov[m];
        if (o->jOf[p] < 0 || !o->L.scrollMax) continue;
        j = o->jOf[p];
        row = j / o->L.cols;
        vh = o->L.ph - o->mMy - o->L.oy;                  /* the viewport's height */
        if (vh <= 0) continue;
        top = row * (o->L.ch + o->L.gap);                 /* the row's content-space top */
        bottom = top + o->L.ch;
        if (top < o->scrollPx) PanelScrollTo(o, top);
        else if (bottom > o->scrollPx + vh) PanelScrollTo(o, bottom - vh);
    }
}

/* Build 4.08: repaint just the scrollbar strip — a hover or drag transition moves only the
   capsule, and the tile dirty passes never cross the strip. The band is cleared and the theme's
   current draw rects (rest or hot) repainted; a failed D2D pass falls back to a full repaint. */
static void ScrollbarRepaint(Overlay* o)
{
    RECT r;
    if (!o || !g_bVisible || !o->L.scrollMax) return;
    OverlayMetrics(o);
    ScrollbarBand(o, &r);                         /* the one clamped band (Build 4.10) */
    if (r.left >= r.right || r.top >= r.bottom) return;
    if (PanelUseGpuD2D()) {
        D2dTheme thm;
        int slot = (int)(o - g_ov);
        FillD2dTheme(&thm);
        D2dThemeScrollbar(o, &thm);
        o->bw = o->L.pw; o->bh = o->L.ph;
        if (D2dGpuPanelRenderDirty(&s_panelGpu[slot], o->hFront, o->bw, o->bh, o->dpi,
                &thm, s_d2dTiles, 0, NULL, NULL, &r, 1))
            return;
        PaintChromeFull(o);                       /* the strip pass failed: rebuild the whole panel */
        return;
    }
    if (PanelUseD2D()) {
        D2dTheme thm;
        FillD2dTheme(&thm);
        D2dThemeScrollbar(o, &thm);
        if (D2dRenderDirty(&s_panelD2d, o->hdc, o->bw, o->bh, o->dpi,
                &thm, s_d2dTiles, 0, &r, 1, NULL)) {
            HDC wdc;
            PanelGdiShape(o, &r, 1);
            wdc = GetDC(o->hFront);
            if (wdc) {
                BitBlt(wdc, r.left, r.top, r.right - r.left, r.bottom - r.top,
                       o->hdc, r.left, r.top, SRCCOPY);
                ReleaseDC(o->hFront, wdc);
            }
            return;
        }
        PanelD2dFail();
        PaintChromeFull(o);
        return;
    }
    if (!o->hdc || !o->hbm) return;
    EnsureFonts(o);
    ScrollbarPaintGdi(o, o->hdc, 1);
    {
        HDC wdc;
        PanelGdiShape(o, &r, 1);
        wdc = GetDC(o->hFront);
        if (wdc) {
            BitBlt(wdc, r.left, r.top, r.right - r.left, r.bottom - r.top,
                   o->hdc, r.left, r.top, SRCCOPY);
            ReleaseDC(o->hFront, wdc);
        }
    }
}

/* elevated (UIPI-blocked) or not-yet-fetched titles fall back to the exe name */
static SC_INLINE LPCWSTR TileTitle(const WinInfo* w)
{
    if (w->title[0]) [[likely]] return w->title;
    return w->exe[0] ? w->exe : w->title;
}

static SC_INLINE int TileTitleLen(const WinInfo* w)
{
    return w->title[0] ? (int)w->titleLen : (int)w->exeLen;
}

/* icon shown on a tile: the collector's real icon once fetched, else the message-free class icon */
static SC_INLINE HICON TileIcon(const WinInfo* w)
{
    /* A shared stock icon is only a last resort: keep a copied class icon visible if a window
       answered with no usable WM_GETICON handle after its class icon had already been captured. */
    if (w->icon && w->icon != StockAppIcon()) [[likely]] return w->icon;
    if (w->clsIcon) return w->clsIcon;
    return w->icon ? w->icon : StockAppIcon();
}

/* does this tile carry a "Desktop N" strip? Only when every desktop is listed (VirtualDesktops=1)
   and the shell classified the window onto a different one. The strip must sit BELOW the
   thumbnail area: a live DWM preview composites above any pixels drawn inside its rect. */
static SC_INLINE int TileVdTag(const WinInfo* w)
{
    return g_cfg.vdMode && w->vdCur == VD_OTHER && w->vdOk;
}

/* ---- paint ---- */
/* the dual selection ring with the overlay's cached pens — two inset RoundRects inside one
   NULL_BRUSH selection. PaintTile's show path and PaintSelRingGdi's keyboard walk share it,
   so the two GDI ring paintings cannot drift. */
static void RingDraw(HDC hdc, const Overlay* o, const RECT* t, int e, int rw, int R)
{
    HGDIOBJ ob = SelectObject(hdc, GetStockObject(NULL_BRUSH)), op;
    RECT r = *t;
    InflateRect(&r, e, e);
    op = SelectObject(hdc, o->penDark);
    RoundRect(hdc, r.left, r.top, r.right, r.bottom, 2 * (R + e), 2 * (R + e));
    InflateRect(&r, rw, rw);
    SelectObject(hdc, o->penAccent);
    RoundRect(hdc, r.left, r.top, r.right, r.bottom, 2 * (R + e + rw), 2 * (R + e + rw));
    SelectObject(hdc, op); SelectObject(hdc, ob);
}

/* the one blit commit per overlay: sparse rect blits when the union would move substantially
   more pixels than the tiles, else a single union copy. nSparse = valid rs entries
   (0 = union only — the counted list exceeded the storage, sparse would be incomplete). */
static void GdiCommitRects(Overlay* o, const RECT* rs, int nSparse, const RECT* u, ULONGLONG sumArea)
{
    HDC wdc = GetDC(o->hFront);
    if (wdc) {
        ULONGLONG unionArea = (ULONGLONG)(u->right - u->left) * (unsigned)(u->bottom - u->top);
        /* A single larger copy is cheaper for adjacent/overlapping changes; keep sparse
           blits only when the union would move substantially more pixels than the tiles. */
        if (nSparse > 1 && unionArea > sumArea + sumArea / 3) {
            int i;
            for (i = 0; i < nSparse; i++)
                BitBlt(wdc, rs[i].left, rs[i].top, rs[i].right - rs[i].left,
                       rs[i].bottom - rs[i].top, o->hdc, rs[i].left, rs[i].top, SRCCOPY);
        } else {
            BitBlt(wdc, u->left, u->top, u->right - u->left, u->bottom - u->top,
                   o->hdc, u->left, u->top, SRCCOPY);
        }
        ReleaseDC(o->hFront, wdc);
    }
}

static void PaintTile(Overlay* o, int j, int clear, int pressedP)
{
    HDC hdc = o->hdc;
    RECT t = o->tr[j], clr, br;
    TileBox box;
    int p = o->list[j], sel = (p == g_iSelected), hot = (p == g_iHot);
    int pressed = (pressedP >= 0 && p == pressedP);   /* 4.18: resolved once per paint pass */
    int hdr = o->tm.hdr, R = o->tm.R, ic = o->tm.ic;
    int ins = o->tm.ins;
    int gap = o->tm.gap, dk = o->tm.dk, rw = o->tm.rw;
    int tagH, titleLen, clipTile, resetClip = 0;
    const WinInfo* w = &g_win[g_tile[p]];
    LPCWSTR title = TileTitle(w);
    HICON icon = TileIcon(w);

    tagH = TileVdTag(w) ? o->tm.tagH : 0;                /* "Desktop N" strip below the thumbnail */
    titleLen = TileTitleLen(w);
    /* Most normal tiles are large enough that every painter's destination is already inside
       the tile. Keep a region clip only for dense layouts / undersized no-thumbnail fallbacks. */
    clipTile = (t.right - t.left < hdr || t.right - t.left < o->tm.iconX + ic ||
                t.bottom - t.top < hdr);
    if (o->noThumb[j] && (t.right - t.left - 2 * ins < o->tm.fb ||
                          t.bottom - t.top - hdr - ins - tagH < o->tm.fb))
        clipTile = 1;

    clr = t; InflateRect(&clr, o->tm.pad, o->tm.pad);   /* must cover what the partial-repaint blit clears */
    if (clear) FillRect(hdc, &clr, g_brKey);          /* RenderFull has just keyed the whole panel */
    if (pressed) {
        /* the whole card — thumbnail, frame, header and name — shrinks a hair over 4 % around
           its centre while the press holds, exactly like a button the user is pushing. The
           amount is measured on a native Windows 11 capture (pressed card 354 px vs 371 px
           neighbours at 150 % = scale 0.954): the first 4.08 cut (20 %) read far too heavy. */
        TilePressShrink(&t);
    }

    if (sel) {
        /* the ring pens live in the overlay (rebuilt only with the theme), so cycling pays
           zero GDI-object churn per repaint */
        RingDraw(hdc, o, &t, gap + dk, rw, R);
    }

    /* one cached rounded region per panel, moved onto the tile: no GDI object churn per paint.
       The press-shrunk tile has its own cache (rgnP) — a shared one would rebuild on every
       alternating paint while the press holds. */
    {
        int rw2 = t.right - t.left, rh2 = t.bottom - t.top;
        int regionReady = 0;
        HRGN* cache = pressed ? &o->rgnP : &o->rgn;
        int* cw = pressed ? &o->rgnPW : &o->rgnW;
        int* ch = pressed ? &o->rgnPH : &o->rgnH;
        int* cr = pressed ? &o->rgnPR : &o->rgnR;
        int* cx = pressed ? &o->rgnPX : &o->rgnX;
        int* cy = pressed ? &o->rgnPY : &o->rgnY;
        if (!*cache || *cw != rw2 || *ch != rh2 || *cr != R) {
            if (*cache) DeleteObject(*cache);
            *cache = CreateRoundRectRgn(0, 0, rw2 + 1, rh2 + 1, 2 * R, 2 * R);
            *cw = rw2; *ch = rh2; *cr = R; *cx = *cy = 0;
        }
        if (*cache) {
            if (*cx == t.left && *cy == t.top) {
                regionReady = 1;                 /* unchanged tile: no win32k region call */
            } else if (OffsetRgn(*cache, t.left - *cx, t.top - *cy) != ERROR) {
                *cx = t.left; *cy = t.top;
                regionReady = 1;
            }
        }
        {
            int clipInstalled = 0;
            if (regionReady) {
                if (!FillRgn(hdc, *cache, sel ? g_th.bSel : g_th.bUnsel)) {
                    /* Rare fallback: preserve rounded fill when the region can still be selected.
                       Keep the selected region through the rest of the tile so its 1 px thumbnail
                       frame cannot escape the rounded bounds. If selection fails, a rectangular
                       clip is mandatory before any text/icon content is drawn. */
                    if (SelectClipRgn(hdc, *cache) != ERROR) {
                        clipInstalled = 1;
                        FillRect(hdc, &t, sel ? g_th.bSel : g_th.bUnsel);
                    } else {
                        FillRect(hdc, &t, sel ? g_th.bSel : g_th.bUnsel);
                        if (IntersectClipRect(hdc, t.left, t.top, t.right, t.bottom) == ERROR)
                            return;
                        clipInstalled = 1;
                    }
                }
            } else {
                /* HRGN allocation/offset can fail under GDI pressure. Square fill is safe, but
                   the expanded thumbnail frame still needs a rectangular guard even for a tile
                   that normally does not require clipping. */
                FillRect(hdc, &t, sel ? g_th.bSel : g_th.bUnsel);
                if (IntersectClipRect(hdc, t.left, t.top, t.right, t.bottom) == ERROR)
                    return;
                clipInstalled = 1;
            }
            if (clipTile && !clipInstalled) {
                if (regionReady && SelectClipRgn(hdc, *cache) != ERROR)
                    clipInstalled = 1;
                else if (IntersectClipRect(hdc, t.left, t.top, t.right, t.bottom) != ERROR)
                    clipInstalled = 1;
                else
                    return;                         /* never paint content without a hard clip */
            }
            if (clipInstalled) resetClip = 1;      /* this block owns the DC clip reset */
        }
    }

    /* Windows 11 frames the thumbnail area with a hairline, and when DWM cannot deliver a
       thumbnail it centres the app icon instead — all paint bounds stay inside the rounded tile. The
       virtual-desktop tag (if any) carves its strip out of the thumbnail area. */
    TileBoxesAt(&t, &o->tm, tagH, w->audio, p < 10, &box);
    br = box.thumb;
    if (o->noThumb[j]) {
        int fb = o->tm.fb;
        if (w->fsClass == 2) {
            /* exclusive fullscreen: no thumbnail. A cached frame when the opt-in captured one,
               else the black tile labelled as a fullscreen app — title, icon, number, close and
               activation all still work on it. */
            if (!FsFrameDraw(hdc, &br, w)) {
                RECT brc;
                FillRect(hdc, &br, (HBRUSH)GetStockObject(BLACK_BRUSH));
                DrawIconEx(hdc, box.fbX, box.fbY,
                           icon, fb, fb, 0, NULL, DI_NORMAL);
                brc = br;
                brc.top = brc.bottom - (brc.bottom - brc.top) / 3;
                PaintSelectFont(o, o->fSmall);
                PaintTextColor(o, g_th.textDim);
                DrawTextW(hdc, Tr(L"Fullscreen app"), -1, &brc,
                          DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
            }
        } else if (w->vdCur == VD_OTHER || w->cloakCls == 1 || w->cloakCls == 2) {
            /* Build 4.12: foreign desktop or cloaked in place — the live thumbnail painted
               black or the frozen splash, so it is parked and the collector's snapshot is
               drawn instead (aspect-fit, centred). No snapshot yet (capture in flight, or a
               source that cannot be printed): Windows 11's own fallback, the centred app
               icon. */
            if (!SnapDraw(hdc, &br, w))
                DrawIconEx(hdc, box.fbX, box.fbY,
                           icon, fb, fb, 0, NULL, DI_NORMAL);
        } else {
            DrawIconEx(hdc, box.fbX, box.fbY,
                       icon, fb, fb, 0, NULL, DI_NORMAL);
        }
    }
    InflateRect(&br, 1, 1);
    FrameRect(hdc, &br, g_th.bThumb);

    if (hot && g_bHotX) FillRect(hdc, &box.close, g_th.bClose);

    DrawIconEx(hdc, box.iconX, box.iconY, icon, ic, ic, 0, NULL, DI_NORMAL);

    /* 4.18: glyph font once for audio + close (both use fGlyph); then small for the digit,
       title font for the name, small again only if a Desktop-N strip is present. */
    if (w->audio || hot) {
        const int mdl = CloseGlyphIsMdl();
        PaintSelectFont(o, o->fGlyph);
        if (w->audio) {
            RECT& ar = box.audio;
            WCHAR aglyph = TileAudioGlyph(w->audioMuted, mdl);
            PaintTextColor(o, g_th.textDim);
            DrawTextW(hdc, &aglyph, 1, &ar, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
            if (w->audioMuted && !mdl) {             /* pre-Win10: strike the note */
                HPEN op = (HPEN)SelectObject(hdc, GetStockObject(DC_PEN));
                SetDCPenColor(hdc, g_th.textDim);
                MoveToEx(hdc, ar.left + ((ar.right - ar.left) >> 2), ar.bottom - 2, NULL);
                LineTo(hdc, ar.right - ((ar.right - ar.left) >> 2), ar.top + 2);
                SelectObject(hdc, op);
            }
        }
        if (hot) {
            PaintTextColor(o, g_bHotX ? RGB(255, 255, 255) : g_th.text);
            DrawTextW(hdc, CloseGlyph(), 1, &box.close, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
        }
    }
    if (p < 10) {
        WCHAR num = TileDigit(p);
        PaintSelectFont(o, o->fSmall);
        PaintTextColor(o, g_th.textDim);
        DrawTextW(hdc, &num, 1, &box.num, DT_RIGHT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    }
    PaintSelectFont(o, o->fTitle);
    PaintTextColor(o, g_th.text);
    DrawTextW(hdc, title, titleLen, &box.title, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);

    if (tagH) {
        int cch = 0;
        LPCWSTR lb = VdLabel(VdOrdinal(&w->vdId), &cch);
        PaintSelectFont(o, o->fSmall);
        PaintTextColor(o, g_th.textDim);
        DrawTextW(hdc, lb, cch, &box.tag, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
    }
    /* Build 4.35: excluded tiles (only listed while Shift is held) draw dimmed gray. */
    if (w->excluded) {
        BLENDFUNCTION bf = { AC_SRC_OVER, 0, 115, 0 };   /* ~45 % gray wash */
        if (!s_exclReady) {
            BITMAPINFO bi = { 0 };
            bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
            bi.bmiHeader.biWidth = 1; bi.bmiHeader.biHeight = 1;
            bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32;
            bi.bmiHeader.biCompression = BI_RGB;
            s_exclDc = CreateCompatibleDC(NULL);
            if (s_exclDc) {
                s_exclBm = CreateDIBSection(s_exclDc, &bi, DIB_RGB_COLORS, (void**)&s_exclBits, NULL, 0);
                if (s_exclBm && s_exclBits) {
                    *(DWORD*)s_exclBits = 0xFF808080;   /* opaque mid-gray source pixel */
                    SelectObject(s_exclDc, s_exclBm);
                    s_exclReady = 1;
                }
            }
        }
        if (s_exclReady)
            AlphaBlend(hdc, t.left, t.top, t.right - t.left, t.bottom - t.top,
                       s_exclDc, 0, 0, 1, 1, bf);
    }
    if (resetClip) SelectClipRgn(hdc, NULL);
}

/* the type-to-search strip across the panel top. Returns the band it painted so cheap callers
   can blit exactly that area (WM_APP_SEARCH's fast path). */
static void RenderSearchBand(Overlay* o, RECT* band)
{
    HDC hdc = o->hdc;
    WCHAR bar[MAX_SEARCH + 288];      /* the Tr() label can be long: never truncate the key */
    RECT sr;
    OverlayMetrics(o);
    sr.left = o->tm.mx;
    sr.top = o->tm.searchTop;
    sr.right = o->bw - o->tm.mx;
    sr.bottom = o->tm.strip;
    SetRect(band, 0, 0, o->bw, o->tm.strip);      /* the whole strip: scrolled tiles pass under it */
    FillRect(hdc, band, g_brKey);
    MakeSearchLabel(bar);
    PaintSelectFont(o, o->fSearch);
    PaintTextColor(o, g_th.text);
    DrawTextW(hdc, bar, -1, &sr, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
}

static void RenderFull(Overlay* o)
{
    HDC hdc = o->hdc;
    RECT all = { 0, 0, o->bw, o->bh };
    int j;
    /* EnsureBackbuffer sets TRANSPARENT once when the persistent DC is created. */
    FillRect(hdc, &all, g_brKey);
    /* the band before the tiles only when nothing will repaint it below: a scrolled layout
       tiles under the strip and repaints the band over them after the tile loop */
    if (g_szSearch[0] && !o->L.scrollMax) RenderSearchBand(o, &all);
    if (!o->cnt) {
        RECT mr = { 0, g_szSearch[0] ? o->tm.strip : 0, o->bw, o->bh };
        PaintSelectFont(o, o->fSearch);
        PaintTextColor(o, g_th.textDim);
        DrawTextW(hdc, PanelEmptyMsg(), -1, &mr,
            DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
        return;
    }
    {
        const int pressedP = TilePressedIndex();      /* 4.18: one identity walk for the whole pass */
        for (j = 0; j < o->cnt; j++) {
            /* 4.17: tiles scrolled out of the panel cost no GDI calls */
            if (o->tr[j].bottom + o->tm.pad <= 0 || o->tr[j].top - o->tm.pad >= o->bh) continue;
            PaintTile(o, j, 0, pressedP);
        }
    }
    if (g_szSearch[0] && o->L.scrollMax) RenderSearchBand(o, &all);   /* over the scrolled tiles */
    ScrollbarPaintGdi(o, hdc, 0);                     /* Build 4.08: the Windows 11 overlay strip */
}

static void RenderDirty(Overlay* o)
{
    int j;
    const int pressedP = TilePressedIndex();          /* 4.18: one identity walk for the whole pass */
    for (j = 0; j < o->cnt; j++)
        if (o->dirty[j]) { PaintTile(o, j, 1, pressedP); o->dirty[j] = 0; }
    if (g_szSearch[0] && o->L.scrollMax) { RECT band; RenderSearchBand(o, &band); }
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
        ULONGLONG sumArea = 0;
        int any = 0, nr = 0;
        OverlayMetrics(o);
        for (i = 0; i < n; i++) {
            int p = ps[i], j;
            RECT r;
            ULONGLONG area;
            if (p < 0 || p >= g_cTile) continue;
            j = o->jOf[p];
            if (j < 0 || j >= o->cnt) continue;
            r = o->tr[j];
            InflateRect(&r, o->tm.pad, o->tm.pad);
            if (r.left < 0) r.left = 0;
            if (r.top < 0) r.top = 0;
            if (r.right > o->bw) r.right = o->bw;
            if (r.bottom > o->bh) r.bottom = o->bh;
            if (r.left >= r.right || r.top >= r.bottom) continue;
            if (g_bVisible && (o->hbm || PanelUseGpuD2D())) {
                o->dirty[j] = 0;
                if (nr < 4) rs[nr] = r;
                nr++;
                area = (ULONGLONG)(r.right - r.left) * (unsigned)(r.bottom - r.top);
                sumArea += area;
                if (!any) { u = r; any = 1; } else UnionRect(&u, &u, &r);
            } else {
                o->dirty[j] = 1;
                InvalidateRect(o->hFront, &r, FALSE);
            }
        }
        if (!any) continue;
        PaintChromeDirty(o, ps, n);
        if (D2dGpuPanelIsReady(&s_panelGpu[k])) continue;
        PanelGdiShape(o, rs, nr <= 4 ? nr : 0);
        GdiCommitRects(o, rs, nr <= 4 ? nr : 0, &u, sumArea);
    }
    if (PanelUseGpuD2D()) GpuStampSync();             /* Build 4.04: every overlay is in sync again */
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

/* GDI selection-ring only: erase or draw the dual RoundRect in the pad around tile j without
   redrawing icon/title/thumbnail. Keyboard Tab walks use this; hover (close-button) still
   takes the full PaintTile path. */
static void PaintSelRingGdi(Overlay* o, int j, int on)
{
    HDC hdc;
    RECT t, outer;
    int gap, dk, rw, R, e;
    if (!o || j < 0 || j >= o->cnt || !o->hdc) return;
    hdc = o->hdc;
    t = o->tr[j];
    gap = o->tm.gap; dk = o->tm.dk; rw = o->tm.rw; R = o->tm.R;
    e = gap + dk;
    outer = t;
    InflateRect(&outer, e + rw, e + rw);
    if (outer.left < 0) outer.left = 0;
    if (outer.top < 0) outer.top = 0;
    if (outer.right > o->bw) outer.right = o->bw;
    if (outer.bottom > o->bh) outer.bottom = o->bh;
    /* clear previous ring pixels in the pad (leave the tile body alone) */
    ExcludeClipRect(hdc, t.left, t.top, t.right, t.bottom);
    FillRect(hdc, &outer, g_brKey);
    SelectClipRgn(hdc, NULL);
    if (!on || !o->penDark || !o->penAccent) return;
    RingDraw(hdc, o, &t, e, rw, R);
}

/* GDI keyboard selection: ring erase/draw + one shape merge + sparse BitBlt — no full tile paint.
   Build 4.36: the scan/blit rects are the RING BAND (tile rect inflated by gap+dk+rw), four
   strips per tile. PaintSelRingGdi clears the pad and draws the ring with the tile body
   EXCLUDED from the clip, so the interior never changes — the old tile+pad rect made both the
   shape rescan and the pixel copy re-process ~4× the pixels the ring actually touched. */
static void RepaintSelRingsGdi(int oldSel, int newSel)
{
    int k, i, ps[2], n = 0;
    if (oldSel >= 0) ps[n++] = oldSel;
    if (newSel >= 0 && newSel != oldSel) ps[n++] = newSel;
    if (!n) return;
    for (k = 0; k < g_cOv; k++) {
        Overlay* o = &g_ov[k];
        RECT u = { 0, 0, 0, 0 }, rs[8];
        int any = 0, nr = 0;
        ULONGLONG sumArea = 0;
        if (!o->hdc || !o->hbm) continue;
        OverlayMetrics(o);
        if (o->penEpoch != g_themeEpoch) EnsureFonts(o);   /* pens ride the font slot */
        for (i = 0; i < n; i++) {
            int p = ps[i], j, b;
            RECT t, outer, band[4];
            if (p < 0 || p >= g_cTile) continue;
            j = o->jOf[p];
            if (j < 0 || j >= o->cnt) continue;
            PaintSelRingGdi(o, j, p == newSel);
            t = o->tr[j];
            /* clamp the tile rect first: PaintSelRingGdi paints inside this same clamp, so
               nothing changed beyond it — the four bands then need no clamping of their own */
            if (t.left < 0) t.left = 0;
            if (t.top < 0) t.top = 0;
            if (t.right > o->bw) t.right = o->bw;
            if (t.bottom > o->bh) t.bottom = o->bh;
            outer = t;
            InflateRect(&outer, o->tm.gap + o->tm.dk + o->tm.rw, o->tm.gap + o->tm.dk + o->tm.rw);
            if (outer.left < 0) outer.left = 0;
            if (outer.top < 0) outer.top = 0;
            if (outer.right > o->bw) outer.right = o->bw;
            if (outer.bottom > o->bh) outer.bottom = o->bh;
            band[0].left = outer.left; band[0].top = outer.top;  band[0].right = outer.right; band[0].bottom = t.top;
            band[1].left = outer.left; band[1].top = t.bottom;   band[1].right = outer.right; band[1].bottom = outer.bottom;
            band[2].left = outer.left; band[2].top = t.top;      band[2].right = t.left;       band[2].bottom = t.bottom;
            band[3].left = t.right;    band[3].top = t.top;      band[3].right = outer.right; band[3].bottom = t.bottom;
            for (b = 0; b < 4; b++) {
                RECT r = band[b];
                if (r.left >= r.right || r.top >= r.bottom) continue;
                if (nr < 8) rs[nr] = r;
                nr++;
                sumArea += (ULONGLONG)(r.right - r.left) * (unsigned)(r.bottom - r.top);
                if (!any) { u = r; any = 1; } else UnionRect(&u, &u, &r);
            }
        }
        if (!any) continue;
        PanelGdiShape(o, rs, nr);
        GdiCommitRects(o, rs, nr, &u, sumArea);
    }
}

/* hover and selection change together: one CS pass, one blit per overlay for up to four tiles */
static void SetHotSel(int hot, int onX, int sel)
{
    int ps[4], n = 0;
    int oldHot = g_iHot, oldSel = g_iSelected;
    int hotChanged = (hot != oldHot || onX != g_bHotX);
    int selChanged = (sel != oldSel);
    if (hotChanged) { g_iHot = hot; g_bHotX = onX; ps[n++] = oldHot; ps[n++] = hot; }
    if (selChanged) { g_iSelected = sel; ps[n++] = oldSel; ps[n++] = sel; }
    if (!n) return;
    /* Hidden: the next show paints full chrome from the new selection — no partial blit. */
    if (!g_bVisible) return;
    /* GDI pure path, keyboard selection only (hover unchanged): ring erase/draw without
       redrawing every icon and title. D2D already pays ~150 µs full-tile; GDI paid ~2 ms. */
    if (selChanged && !hotChanged && !PanelUseGpuD2D() && !PanelUseD2D()) {
        EnterCriticalSection(&g_csWin);
        RepaintSelRingsGdi(oldSel, sel);
        LeaveCriticalSection(&g_csWin);
        return;
    }
    n = DedupPos(ps, n);
    EnterCriticalSection(&g_csWin);
    RepaintTiles(ps, n);
    LeaveCriticalSection(&g_csWin);
}

/* Selection: chrome-only — plus, Build 4.06, the viewport follows so a keyboard walk (or a
   digit jump) never parks the ring on a tile the scrollbar hid. Hover stays chrome-only. */
static SC_INLINE void SetSel(int p)
{
    SetHotSel(g_iHot, g_bHotX, p);
    PanelEnsureVisible(p);
}

/* dir: 0 next, 1 prev, 2 down (same column), 3 up, 4 page up, 5 page down, 6 first, 7 last —
   grid columns from the overlay that holds the selection */
static int MoveSelection(int dir)
{
    int m, j, cols, cnt, rows;
    const Overlay* o = NULL;
    if (g_cTile <= 0 || g_iSelected < 0) return 0;
    for (m = 0; m < g_cOv; m++)
        if (g_ov[m].jOf[g_iSelected] >= 0 &&   /* rows and pages follow the grid on the active monitor */
            (!o || (g_iActiveMon < g_cMon && g_ov[m].hMon == g_mons[g_iActiveMon].hMon))) o = &g_ov[m];
    if (dir >= 4) {
        /* Build 4.06: PgUp / PgDn / Home / End, exactly like Windows' own Alt+Tab. The page
           is the panel's VISIBLE rows (visRows) times its columns, walked inside the overlay
           that draws the selection — the same discipline as next/prev. Without an overlay
           (the selection sits on no visible panel) the whole tile list is the page. */
        if (o && o->cnt > 0) {
            int page;
            j = o->jOf[g_iSelected];
            if (j < 0) j = 0;
            if (dir == 6) j = 0;
            else if (dir == 7) j = o->cnt - 1;
            else {
                page = o->L.visRows * o->L.cols;
                if (page < 1) page = 1;
                j = dir == 4 ? j - page : j + page;
                if (j < 0) j = 0;
                if (j >= o->cnt) j = o->cnt - 1;
            }
            return o->list[j];
        }
        return dir == 4 ? 0 : g_cTile - 1;
    }
    if (dir <= 1) {
        /* Walk the overlay that draws the selection, not the global order: with
           OnlyThisMonitor=1 the global list also holds windows another monitor's panel
           draws (or none), so next/prev could land on a tile with no ring anywhere on
           screen. The overlay list preserves the global order, so a panel that lists
           everything walks exactly as before (Build 4.02). */
        if (o && o->cnt > 0) {
            j = o->jOf[g_iSelected];
            j = dir == 0 ? (j + 1) % o->cnt : (j - 1 + o->cnt) % o->cnt;
            return o->list[j];
        }
        return dir == 0 ? (g_iSelected + 1) % g_cTile : (g_iSelected - 1 + g_cTile) % g_cTile;
    }
    if (!o || o->cnt <= 0)
        return dir == 2 ? (g_iSelected + 1) % g_cTile : (g_iSelected - 1 + g_cTile) % g_cTile;
    {
        int row, nj, j0, j1, best, have;
        long cxSrc, dx, dxBest = 0;
        j = o->jOf[g_iSelected];
        cols = o->L.cols > 0 ? o->L.cols : 1;
        cnt = o->cnt;
        rows = (cnt + cols - 1) / cols;
        row = j / cols;
        if (dir == 2) { if (++row >= rows) row = 0; }
        else          { if (--row < 0) row = rows - 1; }
        /* Up/down follows the PICTURE, not the grid index (Build 4.02): TilePos centres a
           partial last row, so its visual column sits offset from the logical one and
           stepping by the logical column selected a tile that is not the one drawn directly
           above/below. Pick the drawn tile of the target row whose centre x is nearest the
           current tile's centre x — the grid is regular, so on full rows this is the same
           column, and on a centred partial row it is the visually adjacent tile. */
        j0 = row * cols;
        j1 = j0 + cols; if (j1 > cnt) j1 = cnt;
        cxSrc = ((long)o->tr[j].left + o->tr[j].right) >> 1;
        best = j0; have = 0;
        for (nj = j0; nj < j1; nj++) {
            dx = (((long)o->tr[nj].left + o->tr[nj].right) >> 1) - cxSrc;
            if (dx < 0) dx = -dx;
            if (!have || dx < dxBest) { have = 1; dxBest = dx; best = nj; }
        }
        return o->list[best];
    }
}

/* Resolve a point against the same regular grid used by TilePos(). Mouse movement is the
   highest-frequency hit-test path: derive row/column in O(1), account for the centred partial
   last row and the live scroll offset, then verify the exact cached RECT so gaps stay inert. */
static int TilePointPosition(const Overlay* o, int x, int y)
{
    if (o->L.scrollMax && g_szSearch[0] && y < o->tm.strip) return -1;   /* hidden under the search strip */
    const Layout* L = &o->L;
    int stepX = L->cw + L->gap, stepY = L->ch + L->gap;
    int row, first, rowCount, off = 0, col, j;
    const RECT* r;
    if (o->cnt <= 0 || L->cols <= 0 || L->rows <= 0 || stepX <= 0 || stepY <= 0 ||
        L->cw <= 0 || L->ch <= 0) return -1;
    if (y < L->oy - o->scrollPx) return -1;
    row = (y - (L->oy - o->scrollPx)) / stepY;
    if (row < 0 || row >= L->rows) return -1;
    first = row * L->cols;
    if (first < 0 || first >= o->cnt) return -1;
    rowCount = o->cnt - first;
    if (rowCount > L->cols) rowCount = L->cols;
    if (row == L->rows - 1 && rowCount < L->cols)
        off = ((L->cols - rowCount) * stepX) >> 1;
    if (x < L->ox + off) return -1;
    col = (x - (L->ox + off)) / stepX;
    if (col < 0 || col >= rowCount) return -1;
    j = first + col;
    r = &o->tr[j];
    return (x >= r->left && x < r->right && y >= r->top && y < r->bottom) ? j : -1;
}

static int HitTest(const Overlay* o, int x, int y, int* onX)
{
    int j, hdr = o->tm.hdr;                             /* cached per-dpi metric: this runs on every WM_MOUSEMOVE */
    *onX = 0;
    j = TilePointPosition(o, x, y);
    if (j >= 0) {
        const RECT* r = &o->tr[j];
        *onX = x >= r->right - hdr && y < r->top + hdr;
        return o->list[j];
    }
    return -1;
}

/* Build 4.05: the click-to-mute zone — the badge rect of the tile under the point, but only
   while that tile actually shows the badge (w->audio). Press and release must BOTH land in
   it (same discipline as the close button), so a drag started on the badge never mutes and
   a click that straddles the edge never fires. Works unchanged in GDI, D2D-DC and GPU
   panels: one rect helper in 4TabD2D.h serves both painters and this hit-test. */
static int AudioBadgeHit(const Overlay* o, int x, int y)
{
    int j = TilePointPosition(o, x, y);
    if (j >= 0) {
        const RECT* r = &o->tr[j];
        const WinInfo* w = &g_win[g_tile[o->list[j]]];
        RECT ar;
        if (!w->audio) return 0;
        AudioBadgeRect(r, o->tm.hdr, o->tm.numW, &ar);
        return x >= ar.left && x < ar.right && y < ar.bottom;
    }
    return 0;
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

/* Synthetic key taps are limited to replaying swallowed Tab and masking Win+Tab (0xE8).
   Both events carry HK_MAGIC. If SendInput accepts only the down event, immediately balance it
   with an up so a partial injection cannot leave a modifier/key logically stuck. */
static void SendKeyTap(WORD vk)
{
    INPUT in[2];
    UINT sent;
    ZeroMemory(in, sizeof(in));
    in[0].type = INPUT_KEYBOARD; in[0].ki.wVk = vk; in[0].ki.dwExtraInfo = HK_MAGIC;
    in[1].type = INPUT_KEYBOARD; in[1].ki.wVk = vk; in[1].ki.dwFlags = KEYEVENTF_KEYUP; in[1].ki.dwExtraInfo = HK_MAGIC;
    sent = SendInput(2, in, sizeof(INPUT));
    if (sent == 1) SendInput(1, &in[1], sizeof(INPUT));
}

static SC_INLINE int AltSidePhysicallyDown(UINT vk)
{
    return (GetAsyncKeyState((int)vk) & 0x8000) != 0;
}

static SC_INLINE int AltPhysicallyDown(void)
{
    return AltSidePhysicallyDown(VK_LMENU) || AltSidePhysicallyDown(VK_RMENU);
}

/* restore the system Alt state. When our hook commits by swallowing the physical Alt-up, the
   OS keeps believing Alt is held: an event eaten by a low-level hook never updates the system
   key state, and the app we just switched to would treat every key as an Alt combination (the
   keyboard "stops working"). The swallowed up is then synthesized here. The g_hkAteUp gate is
   essential: on a mouse-click or Esc commit the user may still be HOLDING Alt — injecting an
   up then would desync the state, and the next Tab would no longer reach our hook as Alt+Tab
   (the panel never re-appeared until Alt was released). Only a swallowed up is ever repaired. */
static int RepairAltState(void)
{
    INPUT in;
    UINT vk;
    UINT sent;
    if (!g_hkAteUp) return 1;
    vk = (UINT)g_hkAteVk;
    if (vk != VK_LMENU && vk != VK_RMENU) vk = VK_LMENU;
    /* The original physical up is about to be swallowed by this hook. Always insert exactly
       that side's matching up; do not query GetAsyncKeyState here, because low-level callbacks
       run before Windows updates the asynchronous state and that check can race the event. */
    ZeroMemory(&in, sizeof(in));
    in.type = INPUT_KEYBOARD;
    in.ki.wVk = (WORD)vk;
    in.ki.dwFlags = KEYEVENTF_KEYUP | (vk == VK_RMENU ? KEYEVENTF_EXTENDEDKEY : 0);
    in.ki.dwExtraInfo = HK_MAGIC;
    sent = SendInput(1, &in, sizeof(INPUT));
    g_hkAteUp = 0; g_hkAteVk = 0;
    /* If UIPI or another system restriction rejects injection, the caller must let the
       original physical key-up continue to Windows. Swallowing it would leave Alt stuck. */
    return sent == 1;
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
   RepairAltState inserts the exact matching side once. If SendInput is rejected, the original
   physical key-up is passed through instead of leaving the system's Alt state stuck. */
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
    s_maskMods = 0;                       /* no leftover language-hotkey mask after the chord ends */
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
    s_maskMods = 0;
    g_session = SESSION_IDLE;
}
/* Windows' own switcher on top? Two kernel queries, no message pump — cheap enough for a hook. */
static BOOL IsSystemSwitcherFg(void)
{
    WCHAR cls[64];
    HWND fg = GetForegroundWindow();
    return fg && GetClassNameW(fg, cls, 64) &&
        (!wcscmp(cls, L"MultitaskingViewFrame") || !wcscmp(cls, L"XamlExplorerHostIslandWindow"));
}

/* Build 4.35: when the preference is on and the foreground covers a monitor in a foreign
   (exclusive fullscreen) display mode, let the native Windows Alt-Tab handle the chord.
   Best-effort: g_monModeDiff is refreshed by the collector; a one-frame lag is acceptable. */
static int FgIsExclusiveFs(void)
{
    HWND fg;
    RECT rc;
    int m;
    if (!g_cfg.useWinAltTabFs) return 0;
    fg = GetForegroundWindow();
    if (!fg || !GetWindowRect(fg, &rc)) return 0;
    m = MonCovering(&rc);
    return (m >= 0 && m < g_cMon && g_monModeDiff[m]) ? 1 : 0;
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

/* Raise a target window without waiting for its thread. BringWindowToTop is a SetWindowPos in
   disguise that delivers WM_WINDOWPOSCHANGING synchronously, so a hung chosen window parked the
   caller — on the commit path that meant the hook thread stuck with the panel still on screen.
   With SWP_ASYNCWINDOWPOS the request is queued to the owner thread and the caller continues;
   SetForegroundWindow + the bounded WaitFront that follow already tolerate the late arrival.
   Same Vista-era API surface, no new dependency. (Pattern proven in rustyfiles 1.3.5-beta.2's
   switcher raise.) Safe on own-thread windows too: same-queue SetWindowPos stays synchronous. */
static BOOL RaiseTopAsync(HWND hwnd)
{
    if (!hwnd || !IsWindow(hwnd)) return FALSE;
    return SetWindowPos(hwnd, HWND_TOP, 0, 0, 0, 0,
                        SWP_NOMOVE | SWP_NOSIZE | SWP_ASYNCWINDOWPOS);
}

static void SwitchToWindow(HWND hwnd)
{
    /* Fast Alt+Tab path: do not synthesize modifier keys to obtain foreground rights. Such a
       tap can combine with a concurrently held Shift/Ctrl and trigger the Windows language
       hotkey. Unlock foreground activation and use the real user-initiated switch paths. */
    DWORD dl = GetTickCount() + HOOK_BUDGET_MS;
    if (IsWindow(hwnd)) {
        int max = IsIconic(hwnd) ? RestoreMinimized(hwnd, dl) : 0;
        LockSetForegroundWindow(LSFW_UNLOCK);
        /* 0) Pull FG onto our message window whenever this process currently owns FG (or the
           panel is still logically up). HideSwitcher hides surfaces before switching but keeps
           g_hkVis set so we still take this path — otherwise SetForegroundWindow(target) fails
           and Windows flashes the taskbar button. */
        {
            HWND fg = GetForegroundWindow();
            DWORD fgPid = 0;
            if (fg) GetWindowThreadProcessId(fg, &fgPid);
            if (g_hMsgWnd && hwnd != g_hMsgWnd &&
                (fgPid == GetCurrentProcessId() || g_bVisible || g_hkVis))
                SetForegroundWindow(g_hMsgWnd);
        }
        /* 1) historical fast path */
        if (pSwitchToThisWindow) {
            pSwitchToThisWindow(hwnd, TRUE);
            /* Do not wait here: if this fast API did not synchronously win foreground,
               the SetForegroundWindow route below is the useful fallback. Waiting first
               adds up to 40 ms to every commit where the fast path cannot land. */
        }
        /* 2) SetForegroundWindow. No synthetic Alt-down is needed here: the user action that
           opened this switcher already grants the foreground opportunity, and step 0 has
           transferred it to our message window when applicable. */
        if (!IsInFront(hwnd)) {
            RaiseTopAsync(hwnd);                  /* never block on a hung target's thread */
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
                RaiseTopAsync(hwnd);              /* async raise: the attach cannot un-hang the target */
                SetForegroundWindow(hwnd);
                if (ok) AttachThreadInput(us, fg, FALSE);
                WaitFront(hwnd, 40, dl);
            }
        }
        if (max && IsWindow(hwnd) && !IsIconic(hwnd) && !IsZoomed(hwnd)) ShowWindowAsync(hwnd, SW_SHOWMAXIMIZED);
        /* kill any taskbar attention flash the OS started when FG briefly failed */
        if (IsWindow(hwnd)) {
            FLASHWINFO fi;
            ZeroMemory(&fi, sizeof(fi));
            fi.cbSize = sizeof(fi);
            fi.hwnd = hwnd;
            fi.dwFlags = FLASHW_STOP;
            FlashWindowEx(&fi);
        }
    }
    RepairAltState();
}

static HMONITOR s_tileMenuMon;                        /* TileMenu: panel monitor for ACT_MOVE_MON */

/* Move hwnd onto hMon's work area, preserving relative placement. Maximized windows are
   restored, moved, then maximized again on the destination (same idea as Win+Shift+Arrow). */
static void MoveWindowToMonitor(HWND hwnd, HMONITOR hMon)
{
    MONITORINFO miDst, miSrc;
    RECT wr;
    HMONITOR cur;
    int w, h, x, y, nw, nh, wasZoomed, wasIconic;
    if (!hwnd || !hMon || !IsWindow(hwnd)) return;
    miDst.cbSize = sizeof(miDst);
    if (!GetMonitorInfoW(hMon, &miDst)) return;
    cur = MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST);
    if (cur == hMon) return;
    wasZoomed = IsZoomed(hwnd);
    wasIconic = IsIconic(hwnd);
    if (wasZoomed || wasIconic) ShowWindow(hwnd, SW_RESTORE);
    if (!GetWindowRect(hwnd, &wr)) return;
    miSrc.cbSize = sizeof(miSrc);
    if (!cur || !GetMonitorInfoW(cur, &miSrc)) miSrc.rcWork = miDst.rcWork;
    w = wr.right - wr.left;
    h = wr.bottom - wr.top;
    x = wr.left - miSrc.rcWork.left;
    y = wr.top - miSrc.rcWork.top;
    nw = miDst.rcWork.right - miDst.rcWork.left;
    nh = miDst.rcWork.bottom - miDst.rcWork.top;
    if (w > nw) w = nw;
    if (h > nh) h = nh;
    if (x < 0) x = 0;
    if (y < 0) y = 0;
    if (x + w > nw) x = nw - w;
    if (y + h > nh) y = nh - h;
    SetWindowPos(hwnd, NULL, miDst.rcWork.left + x, miDst.rcWork.top + y, w, h,
                 SWP_NOZORDER | SWP_NOACTIVATE);
    if (wasZoomed) ShowWindowAsync(hwnd, SW_MAXIMIZE);
}

/* Build 4.05: F5 — the unpublished force-refresh. Deliberately in no menu. It drops every
   cache a paint trusts: the GDI/D2D-DC chrome stamp, the per-monitor GPU stamp, the
   fullscreen frame cache and every tile's collector fields (the collector re-completes
   titles/icons/audio and the flips ride the WM_APP_ASYNC burst). DWM's live thumbnails
   never go stale and the D2D icon uploads are serial-keyed, so neither needs a reset.
   RelayoutAll then repaints every visible panel from scratch and re-stamps. */
static void ForceRefresh(void)
{
    int i;
    if (!g_bVisible || g_bShuttingDown) return;
    FsFrameFree();                                    /* fullscreen tiles re-capture on the next paint */
    SnapFreeAll();                                    /* foreign-desktop snapshots re-capture too */
    EnterCriticalSection(&g_csWin);
    InterlockedIncrement(&g_colGen);                  /* every title is stale: the collector asks again */
    for (i = 0; i < g_cWin; i++) { g_win[i].dirty = 1; g_win[i].haveIcon = 0; g_win[i].iconTries = 0; }   /* icons too; the old ones stay until replaced */
    g_preValid = 0;                                   /* the GDI/D2D-DC stamp is retired */
    GpuStampInvalidateAll();                          /* Build 4.10: one helper for every slot */
    LeaveCriticalSection(&g_csWin);
    SetEvent(g_hColWake);                             /* serve the dirty fields right away */
    RelayoutAll();                                    /* full chrome repaint of every visible panel */
}

static void DoWindowAction(HWND hwnd, DWORD pid, int act)
{
    if (!IsWindow(hwnd)) return;
    switch (act) {
    case ACT_CLOSE: PostMessageW(hwnd, WM_SYSCOMMAND, SC_CLOSE, 0); break;
    case ACT_MIN:   ShowWindowAsync(hwnd, SW_MINIMIZE); break;
    case ACT_MAX:   ShowWindowAsync(hwnd, IsZoomed(hwnd) ? SW_RESTORE : SW_MAXIMIZE); break;
    case ACT_ENDTASK:
        if (pid == g_dwPid) PostMessageW(hwnd, WM_SYSCOMMAND, SC_CLOSE, 0);   /* our own dialog: close it, never kill ourselves */
        else if (pid) {
            HANDLE hp = OpenProcess(PROCESS_TERMINATE, FALSE, pid);
            if (hp) { TerminateProcess(hp, 1); CloseHandle(hp); }
        }
        break;
    case ACT_MOVE_MON:
        MoveWindowToMonitor(hwnd, s_tileMenuMon);
        break;
    case ACT_MUTE:
        AudioToggleMute(hwnd);                        /* badge click / F8 / menu: the collector serves the
                                                         toggle on its own COM apartment */
        break;
    case ACT_EXCLUDE:
        {
            int i;
            EnterCriticalSection(&g_csWin);
            for (i = 0; i < g_cWin; i++)
                if (g_win[i].hwnd == hwnd) {
                    g_win[i].excluded ^= 1;
                    g_win[i].dirty = 1;
                    break;
                }
            LeaveCriticalSection(&g_csWin);
            if (g_bVisible) {
                RebuildTiles();
                /* selection may have vanished; keep a valid one */
                if (g_iSelected >= g_cTile) g_iSelected = g_cTile ? g_cTile - 1 : -1;
                RelayoutAll();
            }
        }
        break;
    }
    if (act != ACT_MUTE && act != ACT_EXCLUDE) {      /* mute/exclude do not destroy windows */
        g_nRefresh = 4;                                   /* closing is asynchronous: poll the list a few times */
        SetTimer(g_hMsgWnd, TM_REFRESH, 200, NULL);
    }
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
    static HMONITOR oldMon[MAX_WINDOWS];
    int i, nOld, oldSel, nNew, nOut, sel, fchg, same;
    if (!g_bVisible) return;
    const int oldHot = g_iHot, oldHotX = g_bHotX;
    EnterCriticalSection(&g_csWin);
    nOld = g_cTile;
    for (i = 0; i < nOld; i++) { oldId[i].hwnd = g_win[g_tile[i]].hwnd; oldId[i].pid = g_win[g_tile[i]].pid; oldMon[i] = g_win[g_tile[i]].hMon; }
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
        same = oldId[i].hwnd == g_win[g_tile[i]].hwnd && oldId[i].pid == g_win[g_tile[i]].pid && oldMon[i] == g_win[g_tile[i]].hMon;
    /* 4.17: same tiles in the same places keep their hover. Dropping it here left the close
       box painted on the tile the pointer had already left. */
    if (same && !fchg) { g_iHot = oldHot; g_bHotX = oldHotX; }
    LeaveCriticalSection(&g_csWin);
    if (!nOut) { HideSwitcher(0); return; }           /* the session emptied itself */
    if (same && !fchg) {
        /* Tile set and geometry unchanged: never RelayoutAll / UpdateThumbs.
           Selection may have moved (identity reconcile); chrome dirty covers retitles. */
        static int dirtyP[MAX_WINDOWS];
        int nd = 0, p, have;
        EnterCriticalSection(&g_csWin);
        for (p = 0; p < g_cTile; p++)
            if (g_win[g_tile[p]].dirty) {
                g_win[g_tile[p]].dirty = 0;
                if (nd < MAX_WINDOWS) dirtyP[nd++] = p;
            }
        if (sel != oldSel) {
            int add[2]; int na = 0;
            if (oldSel >= 0 && oldSel < g_cTile) add[na++] = oldSel;
            if (sel >= 0 && sel < g_cTile) add[na++] = sel;
            for (i = 0; i < na; i++) {
                have = 0;
                for (p = 0; p < nd; p++) if (dirtyP[p] == add[i]) { have = 1; break; }
                if (!have && nd < MAX_WINDOWS) dirtyP[nd++] = add[i];
            }
        }
        if (nd) RepaintTiles(dirtyP, nd);
        LeaveCriticalSection(&g_csWin);
        return;
    }
    RelayoutAll();
    PanelEnsureVisible(g_iSelected);                  /* Build 4.06: the set changed — the viewport follows */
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
    wnsprintfW(label, 128, L"%s\tDel", Tr(L"Close"));
    AppendMenuW(m, MF_STRING, ACT_CLOSE, label);
    wnsprintfW(label, 128, L"%s", Tr(L"Minimize"));   /* F5 is the unpublished force-refresh now */
    AppendMenuW(m, MF_STRING, ACT_MIN, label);
    wnsprintfW(label, 128, L"%s\tF6", Tr(L"Maximize"));
    AppendMenuW(m, MF_STRING, ACT_MAX, label);
    /* Build 4.05: mute / unmute, F8 — the badge doubles as a menu entry. Grayed while the
       badge is dark: a window that is not emitting sound and holds no muted session has
       nothing to toggle. A muted window keeps its badge lit (the unmute stays reachable),
       so enabled == badge lit, exactly like the click hit-test. */
    wnsprintfW(label, 128, L"%s\tF8", Tr(w->audioMuted ? L"Unmute" : L"Mute"));
    AppendMenuW(m, MF_STRING | (w->audio ? 0 : MF_GRAYED), ACT_MUTE, label);
    /* Move to this monitor: only when other-monitor windows can appear on this panel.
       Separator is tied to the item — never a lone separator. */
    s_tileMenuMon = NULL;
    if (!g_cfg.onlyOnThisMonitor) {
        int i;
        for (i = 0; i < g_cOv; i++)
            if (g_ov[i].hFront == owner || g_ov[i].hBack == owner) {
                s_tileMenuMon = g_ov[i].hMon;
                break;
            }
        if (s_tileMenuMon && w->hMon != s_tileMenuMon) {
            AppendMenuW(m, MF_SEPARATOR, 0, NULL);
            wnsprintfW(label, 128, L"%s\tF7", Tr(L"Move to this monitor"));
            AppendMenuW(m, MF_STRING, ACT_MOVE_MON, label);
        }
    }
    AppendMenuW(m, MF_SEPARATOR, 0, NULL);
    wnsprintfW(label, 128, L"%s\tF9", Tr(L"End Task"));
    AppendMenuW(m, MF_STRING, ACT_ENDTASK, label);
    /* Build 4.35: Exclude / Remove from Exclusion (F10). When Shift shows excluded tiles the
       menu flips to the remove action for an already-excluded window. */
    wnsprintfW(label, 128, L"%s\tF10", Tr(w->excluded ? L"Remove from Exclusion" : L"Exclude"));
    AppendMenuW(m, MF_STRING, ACT_EXCLUDE, label);
    InterlockedExchange(&g_hkMenu, 1);
    g_sessionBase = g_session;
    g_session = SESSION_MENU;                         /* Alt-up means nothing while the menu is open */
    /* owner is WS_EX_NOACTIVATE TOPMOST: without a brief foreground pulse TrackPopupMenu
       often returns 0 (no menu). Harmless on the GDI path; required when D2D slows paints. */
    {
        HWND prev = GetForegroundWindow();
        SetForegroundWindow(owner);
        cmd = TrackPopupMenu(m, TPM_RETURNCMD | TPM_RIGHTBUTTON | TPM_NONOTIFY,
                             pt.x, pt.y, 0, owner, NULL);
        if (prev && IsWindow(prev)) SetForegroundWindow(prev);
    }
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
    /* A timer can be cancelled by HideSwitcher just as a rare PostMessage failure leaves the
       fallback rebuild pending. Repair the hosts before BuildOverlaySlots reuses their HWNDs. */
    if (s_panelGpuOff && s_panelGpuHostsPending) {
        KillTimer(g_hMsgWnd, TM_GPU_PRESENT_RETRY);
        s_panelGpuRelayoutPending = 0;
        PanelGpuRebuildFallbackHosts();
        if (g_iTrayFault == TRAY_FAULT_OVERLAY) return;
    }
    if (g_bVisible) {
        if (g_hkMenu) EndMenu();                      /* another Tab closes an open context menu */
        if (!g_cTile) return;
        SetSel(MoveSelection(dir));
        return;
    }
    g_szSearch[0] = 0; g_hkSearch = 0; g_iHot = -1; g_bHotX = 0; s_wheelPin = -1;
    /* Build 4.35: if Shift is already held when the panel opens, list excluded tiles in gray. */
    g_showExcl = (GetAsyncKeyState(VK_SHIFT) < 0) ||
                 (GetAsyncKeyState(VK_LSHIFT) < 0) ||
                 (GetAsyncKeyState(VK_RSHIFT) < 0);
    EnsureMonitorTopology();
    if (!g_cMon) { g_hkActive = 0; SessionEnd(); TraySetFault(TRAY_FAULT_DISPLAY); return; } /* no usable display */
    g_iActiveMon = ActiveMonitorIndex();
    g_bBigIcons = g_mons[g_iActiveMon].dpi >= 120;
    {
        /* Build 4.36: the Alt-down warm path already collected on this very thread a moment
           ago (WM_APP_ASYNC wp=2 runs FastCollect right before PrePaintIdle). A snapshot
           younger than COLLECT_FRESH_MS answers the same set, so the show skips its second
           full walk (EnumWindows + one DWM cloak RPC per candidate + per-tile monitor/rect/
           title — ~3 ms with 38 windows) from the latency-critical path. The generation bump
           rides the collect: skipping it keeps the titles settled, so the collector does not
           re-read them over SendMessageTimeout either. Drift inside the window is absorbed:
           a window closed ≤50 ms ago no-ops at commit (SwitchToWindow revalidates every step),
           one opened shows up on the first reconcile poll. */
        if (GetTickCount() - s_collectTick > COLLECT_FRESH_MS) {
            InterlockedIncrement(&g_colGen);          /* new generation BEFORE the snapshot: the titles it reads count as fresh */
            FastCollect();                            /* message-free snapshot from the persistent cache */
        }
        RebuildTiles();
        if (!g_cWin) { g_hkActive = 0; SessionEnd(); return; }        /* nothing to switch: balance the ledger */
        n = g_cTile;
        g_iSelected = n > 1 ? (dir == 1 ? n - 1 : 1) : (n ? 0 : -1);
        /* quick tap: switch without ever showing the panel. Alt-chord only — the sticky owners stay
           panels by definition. The hook's belief (g_hkAlt) is checked too: it saw the Alt-up even
           if the system key state has not caught up yet. */
        if (how == 0 && n && (!AltPhysicallyDown() || !g_hkAlt)) {
            SwitchToWindow(g_win[g_tile[g_iSelected]].hwnd);
            g_hkActive = 0;                           /* the quick-tap commit clears the hook's view too */
            SessionEnd();                             /* the quick-tap commit balances the ledger like every other */
            return;
        }
        FsModeRefresh();                              /* fullscreen classification: only a session that paints needs it */
        FsClassRefresh();
        if (!g_th.bPanel || g_themeDirty || SystemThemeChanged()) {
            BuildTheme();
            g_themeDirty = 0;
        }
        g_hkVis = 1;                                  /* hook, poll and collector see a consistent state */
        g_bVisible = 1;
        g_bAltShown = (how == 0);
        g_hFgAtShow = how ? GetForegroundWindow() : NULL;
        /* Build 3.06: capture the typing layout from whatever window is foreground NOW —
           before this call changes anything. For the Alt chord that is still the app the
           user came from (g_hFgAtShow is deliberately NULL there, so it cannot be used);
           for the tray flow it is our own window, whose layout is as good as any. A NULL
           fg yields thread id 0 and GetKeyboardLayout answers our own layout. */
        g_hklShow = GetKeyboardLayout(GetWindowThreadProcessId(GetForegroundWindow(), NULL));
        for (m = 0; m < MAX_MONITORS; m++) g_ov[m].scrollPx = 0;   /* Build 4.06: a fresh session
                                                                      opens at the grid's top */
        PanelRebuildLayout(1, 0);
        if (!g_cOv) { g_hkVis = 0; g_bVisible = 0; g_hkActive = 0; g_bAltShown = 0; SessionEnd(); TraySetFault(TRAY_FAULT_OVERLAY); return; } /* no overlay slot */
        PanelEnsureVisible(g_iSelected);              /* dir=1 opens on the LAST tile: the viewport follows */
        /* chrome and live previews for every monitor while cloaked, then one reveal */
        RevealAllThumbs();
        if (!PanelUseGpuD2D()) GdiFlush();
        for (m = 0; m < g_cOv; m++)
            OverlaySetCloak(&g_ov[m], FALSE);
        PanelGpuScheduleVisiblePresent();       /* guarantee chrome is submitted after reveal */
    }
    /* Wake the collector before tooltips: icons/titles land while we wire hover text —
       the first painted frame stays the measured critical path; field fill feels instant. */
    if (g_hColWake) SetEvent(g_hColWake);
    RequestTooltipUpdate();                           /* low-priority: cannot delay the next key gesture */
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
    TraySetFault(0);                                  /* a complete show proves the capture/render path is alive */
}

/* Build 4.04: drag a tile onto another monitor's panel to move that window there. The
   gesture binds to the identity captured at press (WM_LBUTTONDOWN — the invariant every
   gesture follows); the drop reuses MoveWindowToMonitor, the ACT_MOVE_MON engine (restore
   if zoomed/iconic, preserve relative placement, re-maximize on the destination). A release
   without a foreign panel under the pointer falls through to the normal click handling.
   Build 4.05 FIX: the statics are declared before HideSwitcher — which clears them
   on every hide — instead of below it, where the file did not compile. (s_dragActive
   moved up further in 4.08: TilePressedIndex reads it.) */
static HMONITOR s_dragTarget;             /* monitor under the pointer outside the source panel, else NULL */
static POINT s_dragPt;                    /* screen point of the press */
/* Build 4.08: the drag preview — a topmost click-through popup that shows the dragged window's
   LIVE DWM thumbnail following the pointer, the way Task View drags its cards. Created at the
   drag threshold, destroyed at drop/capture loss/hide; statics declared here because
   HideSwitcher (below) tears it down with the session. */
static HWND   s_dragGhost;                /* the preview popup, NULL when no drag is in flight */
static void*  s_dragGhostThumb;           /* its registered DWM thumbnail handle */
static int    s_dragGhostW, s_dragGhostH; /* client size (scaled at creation) */
static int    s_dragGhostDpi;             /* the source overlay's dpi at creation (position offset) */
static void DragGhostDestroy(void);       /* defined with the drag helpers, below DragTargetAt */
/* Build 4.06: the UseScrollbar thumb drag — s_sbDragO lives with s_sbHotO near the renderer
   globals (D2dThemeScrollbar reads it); these carry the press's client Y and the offset at
   press: the movement maps linearly onto scrollPx. */
static int s_sbDragY, s_sbDragPx;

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
    KillTimer(g_hMsgWnd, TM_GPU_PRESENT_RETRY);
    s_panelGpuRetryCount = 0;
    KillTimer(g_hMsgWnd, TM_TOOLTIPS);
    s_tipNext = s_tipTarget = 0;
    KillTimer(g_hMsgWnd, TM_REFRESH);
    g_nRefresh = 0;
    KillTimer(g_hMsgWnd, TM_DISPDEB);
    ScrollAnimCancel();                       /* Build 4.09: no glide outlives the session */
    for (i = 0; i < MAX_MONITORS; i++) g_ov[i].noRegionUpdate = 0;   /* Build 4.10: the next
                                                         session starts from the per-tile region */
    s_dropDone = 0;                           /* Build 4.10: and with clean drag bookkeeping */
    InterlockedExchange(&s_dragUpQ, 0);
    MouseHookUpdate();                        /* the drag observer retires with the session */
    if (g_hWinEvtD) { UnhookWinEvent(g_hWinEvtD); g_hWinEvtD = NULL; }
    if (g_hWinEvtN) { UnhookWinEvent(g_hWinEvtN); g_hWinEvtN = NULL; }
    {
        HWND to = NULL;
        if (doSwitch && g_iSelected >= 0 && g_iSelected < g_cTile)
            to = g_win[g_tile[g_iSelected]].hwnd;
        /* dismiss chrome first; keep g_hkVis so SwitchToWindow still sees we own FG rights */
        for (i = 0; i < g_cOv; i++) {
            if (g_ov[i].hTip) SendMessageW(g_ov[i].hTip, TTM_POP, 0, 0);
            ShowWindow(g_ov[i].hFront, SW_HIDE);
            ShowWindow(g_ov[i].hBack, SW_HIDE);
            /* HWND is hidden but DWM cloak attribute may still be FALSE; do not let the
               skip-cache think we are already uncloaked for the next show's reveal. */
            g_ov[i].dwmCloaked = 0xFF;
        }
        if (to) SwitchToWindow(to);
        FsFrameFree();                                /* capture memory goes after the switch: */
        SnapFreeAll();                                /* the commit must not wait for it */
        HideThumbs();                                 /* after the switch: DWM work must not delay FG */
    }
    g_bVisible = 0;
    g_showExcl = 0;                                   /* Build 4.35: excluded list hides again */
    g_bAltShown = 0;
    g_hkVis = 0;
    g_hklShow = 0;                                    /* Build 3.06: the captured typing layout goes with the session */
    g_hkActive = 0; g_hkSearch = 0;
    g_preValid = 0;                                   /* session-end partial paints left the frame */
    /* Memory: GPU sessions keep no panel DIB. GDI/D2D-DC may keep a small warm buffer. */
    {
        int forceDib = PanelUseGpuD2D() ? 1 : 0;
        for (i = 0; i < g_cOv; i++) FreeBackbuffer(&g_ov[i], forceDib);
    }
    DibPoolAge(0);
    /* Build 4.04: GPU per-monitor swapchains stay warm — the paint stamp reuses their
       committed visual on the next show (zero chrome CPU for a repeat burst); the watchdog
       returns them to the GPU after 15 idle seconds. GDI/D2D-DC surfaces idle out via
       TM_PREPAINT as before. */
    if (!PanelUseGpuD2D())
        SetTimer(g_hMsgWnd, TM_PREPAINT, PREPAINT_IDLE_MS, NULL);
    g_szSearch[0] = 0; g_iHot = -1; g_bHotX = 0; g_pressP = -1; s_wheelPin = -1;
    g_pressA = 0;
    s_dragActive = 0; s_dragTarget = NULL;
    s_sbHotO = NULL;
    DragGhostDestroy();                               /* Build 4.08: the preview dies with the session */
    SessionEnd();
    s_idleTick = GetTickCount() | 1;               /* arms IdleRetryAge */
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

static HMONITOR DragTargetAt(const Overlay* o, POINT pt)   /* no second panel needed: any monitor is a drop target */
{
    RECT r;
    if (GetWindowRect(o->hFront, &r) && PtInRect(&r, pt))
        return NULL;                      /* still over the source panel: a plain click */
    return MonitorFromPoint(pt, MONITOR_DEFAULTTONULL);
}

/* ---- Build 4.08: the drag preview popup ----
   A small topmost window that follows the pointer and composites the dragged window's LIVE
   DWM thumbnail (the same source the tile uses, so the preview is always truthful — even a
   playing video keeps moving). Registered once per drag, repositioned on every WM_MOUSEMOVE;
   DWM tracks the destination in client coordinates, so MoveWindow is the only update. The
   window is WS_EX_TRANSPARENT + NOACTIVATE + TOOLWINDOW: it never takes the mouse, never
   flashes in the taskbar or Alt+Tab, and carries Win11 rounded corners + drop shadow. */

static LRESULT CALLBACK DragGhostProc(HWND hWnd, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_CREATE:
        SetWindowLongPtrW(hWnd, GWLP_USERDATA, (LONG_PTR)((CREATESTRUCTW*)lp)->lpCreateParams);
        return 0;
    case WM_ERASEBKGND: {
        RECT rc; GetClientRect(hWnd, &rc);
        if (g_th.bPanel) FillRect((HDC)wp, &rc, g_th.bPanel);
        else FillRect((HDC)wp, &rc, (HBRUSH)GetStockObject(BLACK_BRUSH));
        return 1;
    }
    case WM_PAINT: ValidateRect(hWnd, NULL); return 0;   /* DWM composites the thumbnail */
    case WM_MOUSEACTIVATE: return MA_NOACTIVATE;
    }
    return DefWindowProcW(hWnd, msg, wp, lp);
}

static void DragGhostDestroy(void)
{
    if (s_dragGhostThumb) {
        DwmUnregisterThumbnail((HTHUMBNAIL)s_dragGhostThumb);
        s_dragGhostThumb = NULL;
    }
    if (s_dragGhost) {
        DestroyWindow(s_dragGhost);
        s_dragGhost = NULL;
    }
    s_dragGhostW = s_dragGhostH = 0;
    s_dragGhostDpi = 0;
}

static POINT s_dragGhostLast;

static void DragGhostCreate(const Overlay* o, int p)
{
    static BYTE s_ghostClass;
    HWND h;
    HRESULT hr;
    int w, hgt;
    if (s_dragGhost || p < 0 || p >= g_cTile || !o) return;
    if (!s_ghostClass) {
        WNDCLASSW wc;
        ZeroMemory(&wc, sizeof(wc));
        wc.lpfnWndProc = DragGhostProc;
        wc.hInstance = g_hInst;
        wc.hCursor = LoadCursor(NULL, IDC_ARROW);
        wc.hbrBackground = NULL;
        wc.lpszClassName = L"4TabDragGhost";
        wc.style = CS_DROPSHADOW;
        if (!RegisterClassW(&wc)) return;
        s_ghostClass = 1;
    }
    w = Sc(186, o->dpi);                              /* the tile card's aspect, small enough to steer */
    hgt = Sc(122, o->dpi);
    h = CreateWindowExW(WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_TOPMOST | WS_EX_TOOLWINDOW |
                        WS_EX_NOACTIVATE,
                        L"4TabDragGhost", L"", WS_POPUP,
                        0, 0, w, hgt, NULL, NULL, g_hInst, NULL);
    if (!h) return;
    {
        /* attribute numbers, like K_DWM_* everywhere else: 20 dark chrome, 33 corner preference
           (2 = round). Pre-Win11 hosts reject 33 and keep square corners — harmless. */
        DWORD dark = 1, round = 2;
        DwmSetWindowAttribute(h, K_DWM_DARK, &dark, sizeof(dark));
        DwmSetWindowAttribute(h, K_DWM_CORNER, &round, sizeof(round));
    }
    SetLayeredWindowAttributes(h, 0, 226, LWA_ALPHA); /* the preview floats just under full opacity */
    {
        HTHUMBNAIL th = NULL;
        DWM_THUMBNAIL_PROPERTIES tp;
        HWND src;
        int vdOther;
        EnterCriticalSection(&g_csWin);               /* the source window is read once, under the
                                                         lock the tile list expects */
        src = p < g_cTile ? g_win[g_tile[p]].hwnd : NULL;
        vdOther = (src && p < g_cTile) ? g_win[g_tile[p]].vdCur == VD_OTHER : 0;
        LeaveCriticalSection(&g_csWin);
        if (!src || vdOther) {                        /* Build 4.12: a foreign-desktop source's live
                                                         thumbnail paints black, like every tile's —
                                                         no ghost preview; cursor feedback still works */
            DestroyWindow(h);
            return;
        }
        ZeroMemory(&tp, sizeof(tp));
        hr = DwmRegisterThumbnail(h, src, &th);
        if (FAILED(hr) || !th) {                      /* no preview possible: cursor feedback still works */
            DestroyWindow(h);
            return;
        }
        tp.dwFlags = DWM_TNP_RECTDESTINATION | DWM_TNP_VISIBLE | DWM_TNP_SOURCECLIENTAREAONLY;
        tp.rcDestination.left = 0; tp.rcDestination.top = 0;
        tp.rcDestination.right = w; tp.rcDestination.bottom = hgt;
        tp.fVisible = TRUE;
        tp.fSourceClientAreaOnly = FALSE;             /* the full window, like the tile's thumbnail */
        hr = DwmUpdateThumbnailProperties(th, &tp);
        if (FAILED(hr)) {
            DwmUnregisterThumbnail(th);
            DestroyWindow(h);
            return;
        }
        s_dragGhostThumb = th;
    }
    s_dragGhost = h;
    s_dragGhostLast.x = s_dragGhostLast.y = -0x7FFFFFFF;
    s_dragGhostW = w; s_dragGhostH = hgt;
    s_dragGhostDpi = o->dpi;
    ShowWindow(h, SW_SHOWNOACTIVATE);
    SetWindowPos(h, HWND_TOPMOST, 0, 0, 0, 0,
                 SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_SHOWWINDOW);
}

static void DragGhostMoveTo(POINT sp)                 /* screen point of the pointer */
{
    int dpi = s_dragGhostDpi > 0 ? s_dragGhostDpi : 96;
    if (sp.x == s_dragGhostLast.x && sp.y == s_dragGhostLast.y) return;   /* the LL hook and the panel both feed this */
    s_dragGhostLast = sp;
    if (s_dragGhost)
        SetWindowPos(s_dragGhost, NULL, sp.x + Sc(18, dpi), sp.y + Sc(26, dpi),
                     0, 0, SWP_NOSIZE | SWP_NOACTIVATE | SWP_NOZORDER);
}

/* Build 4.10: the drag's drop performed exactly once, from either delivery path: the panel's
   captured WM_LBUTTONUP, or the pump's WM_APP_DRAGUP — the low-level hook sees the physical
   release on ANY monitor even when a layered (GDI/D2D-DC) host never delivers the captured
   mouse across monitors, which is how the GDI cross-monitor drop used to die silently.
   Returns 1 when the gesture was a cross-monitor drop and the move has run. */
static int DragDropFinish(POINT sp)
{
    HMONITOR target;
    int cur;
    if (!g_bVisible || !s_dragActive || g_pressP < 0 || s_dropDone) return 0;
    target = DragTargetAt(s_dragSrc, sp);
    if (!target) return 0;                    /* released over the source panel: a plain click */
    s_dropDone = 1;
    if (GetCapture()) ReleaseCapture();   /* capture is per-thread: the panel or the pump path
                                             releases whichever window holds it (Build 4.10) */
    s_dragActive = 0;
    s_dragTarget = NULL;
    s_sbDragO = NULL;                             /* the scrollbar drag ends with the press */
    DragGhostDestroy();                           /* the preview dies with the gesture */
    cur = TileIndexOfId(g_pressId);
    RepaintTilePos(cur);                          /* the card pops back before any action */
    if (cur >= 0 && g_win[g_tile[cur]].hMon != target) {
        s_tileMenuMon = target;
        ActionOnTile(cur, ACT_MOVE_MON);          /* same path as F7 */
    }
    g_pressP = -1;
    g_pressA = 0;
    MouseHookUpdate();                            /* the observer is no longer needed for the drag */
    return 1;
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
        if (o && g_bVisible && D2dGpuPanelIsReady(&s_panelGpu[(int)(o - g_ov)])) {
            /* DirectComposition owns a retained visual; validating WM_PAINT is sufficient. */
        } else if (o && g_bVisible && o->hbm) {
            int j, painted = 0;                       /* an exposure alone leaves the shape as it is */
            EnterCriticalSection(&g_csWin);
            for (j = 0; j < o->cnt && !painted; j++) painted = o->dirty[j];
            RenderDirty(o);
            LeaveCriticalSection(&g_csWin);
            if (painted) PanelGdiShape(o, NULL, 0);
            if (o->hdc) {
                BitBlt(hdc, ps.rcPaint.left, ps.rcPaint.top,
                    ps.rcPaint.right - ps.rcPaint.left, ps.rcPaint.bottom - ps.rcPaint.top,
                    o->hdc, ps.rcPaint.left, ps.rcPaint.top, SRCCOPY);
            }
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
        if (s_sbDragO == o && GetCapture() == hWnd) {   /* Build 4.06: the scrollbar owns the pointer */
            RECT trk, th;
            int vh, thh, dy = pt.y - s_sbDragY;
            ScrollbarRects(o, &trk, &th);
            vh = trk.bottom - trk.top;
            thh = th.bottom - th.top;
            if (vh > thh)
                PanelScrollTo(o, s_sbDragPx + (int)((LONGLONG)dy * o->L.scrollMax / (vh - thh)));
            return 0;                                   /* the drag owns the pointer: no hover ring */
        }
        if (GetCapture() == hWnd && g_pressP >= 0 && !g_pressX && !g_pressA) {      /* Build 4.04: the drag-to-monitor gesture */
            if (!s_dragActive) {
                int dx = sp.x - s_dragPt.x, dy = sp.y - s_dragPt.y;
                if (dx < 0) dx = -dx;
                if (dy < 0) dy = -dy;
                if (dx > (GetSystemMetrics(SM_CXDRAG) >> 1) || dy > (GetSystemMetrics(SM_CYDRAG) >> 1)) {
                    s_dragActive = 1;
                    s_dragSrc = o;
                    MouseHookUpdate();            /* Build 4.10: the LL hook backs the drop up */
                    RepaintTilePos(TileIndexOfId(g_pressId));   /* Build 4.08: the card pops back out
                                                                   — the floating preview takes over */
                }
            }
            if (s_dragActive) {
                int cur = TileIndexOfId(g_pressId);
                s_dragTarget = DragTargetAt(o, sp);
                if (!s_dragGhost && cur >= 0) DragGhostCreate(o, cur);   /* Build 4.08: the dragged
                                                                            card's live preview */
                DragGhostMoveTo(sp);
                SetCursor(LoadCursor(NULL, (cur >= 0 && s_dragTarget && s_dragTarget != g_win[g_tile[cur]].hMon) ? IDC_HAND : IDC_NO));
                return 0;                                 /* the drag owns the pointer: no hover ring */
            }
        }
        p = HitTest(o, pt.x, pt.y, &onX);
        if (p != s_wheelPin) s_wheelPin = -1;   /* off the wheel anchor: hover owns the selection again */
        /* Select on hover mirrors Windows 11; when off only the close-button highlight moves.
           While the pointer rests on the wheel's anchor tile the wheel keeps the selection —
           a resting hand's micro-moves must not drag the ring back to the hover point. */
        SetHotSel(p, onX, (g_cfg.selectOnHover && p >= 0 && p != s_wheelPin) ? p : g_iSelected);
        {
            /* Build 4.08: the strip's hot state — Windows 11's scrollbar widens while touched. */
            Overlay* sbHot = (p < 0 && !s_sbDragO && ScrollbarHit(o, pt.x, pt.y)) ? o : NULL;
            if (sbHot != s_sbHotO) {
                Overlay* old = s_sbHotO;
                s_sbHotO = sbHot;
                if (old) ScrollbarRepaint(old);
                if (sbHot) ScrollbarRepaint(sbHot);
            }
        }
        return 0;
    }
    case WM_MOUSELEAVE:
        if (o) o->tracking = 0;
        if (s_sbHotO == o) { s_sbHotO = NULL; ScrollbarRepaint(o); }   /* Build 4.08: capsule back to rest */
        if (g_bVisible) SetHotSel(-1, 0, g_iSelected);
        return 0;
    case WM_MOUSEWHEEL: {
        /* AltTab/AltSnap-style: hover a tile, roll the wheel, the selection walks from there.
           Notch accumulation keeps high-resolution wheels honest; WM_MOUSEWHEEL's lParam carries
           SCREEN coordinates, so the hover hit-test converts them first. The hovered tile
           anchors the walk ONCE per hover spot (Build 4.02): the old handler re-anchored on
           every wheel message, and since the cursor never moves while rolling, the selection
           oscillated between the hovered tile and its neighbour instead of walking the row.
           s_wheelPin also keeps select-on-hover from pulling the ring back while the pointer
           rests on the anchor tile; any physical move hands the selection to hover again. */
        static int s_wheelRem;
        int d = GET_WHEEL_DELTA_WPARAM(wp), steps;
        if (!g_bVisible || g_cTile <= 0) { s_wheelRem = 0; s_wheelPin = -1; return 0; }
        s_wheelRem += d;
        steps = s_wheelRem / WHEEL_DELTA;
        s_wheelRem -= steps * WHEEL_DELTA;
        if (!steps) return 0;
        if (o && g_cfg.useScrollbar) {
            /* Build 4.09: with the scrollbar the wheel belongs to the LIST, exactly like
               Windows 11's own surfaces — one tile row per notch, up/down only, GLIDED with
               an ease-out cubic (rapid rolling re-targets from the current offset, one
               continuous motion); it never walks the selection. A panel that fits without
               scrolling has nothing to wheel. */
            if (o->L.scrollMax) {
                int pitch = o->L.ch + o->L.gap;
                int start = (s_scrollAnimO == o) ? s_scrollTo : o->scrollPx;
                PanelScrollAnimated(o, start - steps * pitch);    /* up: rows earlier, down: later */
            }
            s_wheelPin = -1;
            return 0;
        }
        if (o) {
            POINT pt;
            int onX, p;
            pt.x = GET_X_LPARAM(lp); pt.y = GET_Y_LPARAM(lp);
            ScreenToClient(hWnd, &pt);
            p = HitTest(o, pt.x, pt.y, &onX);
            if (p != s_wheelPin) {                     /* a new anchor tile (or the dim) */
                s_wheelPin = p;
                if (p >= 0 && p != g_iSelected) SetSel(p);   /* start from the hovered tile even when
                                                                select-on-hover is off */
            }
        }
        while (steps > 0) { SetSel(MoveSelection(1)); steps--; }   /* wheel up: previous */
        while (steps < 0) { SetSel(MoveSelection(0)); steps++; }   /* wheel down: next */
        return 0;
    }
    case WM_LBUTTONDOWN:
        if (o && g_bVisible && o->L.scrollMax &&
            ScrollbarHit(o, GET_X_LPARAM(lp), GET_Y_LPARAM(lp))) {
            /* Build 4.06: a press on the strip scrolls — a thumb press drags from where it
               sits, a track press jumps so the thumb centres under the pointer (then drags). */
            RECT trk, th;
            int y = GET_Y_LPARAM(lp);
            ScrollbarRects(o, &trk, &th);
            ScrollAnimCancel();                             /* 4.17: before the drag takes the region */
            s_sbDragO = o;
            s_sbDragY = y;
            s_sbDragPx = o->scrollPx;
            if (y < th.top || y >= th.bottom) {
                int vh = trk.bottom - trk.top, thh = th.bottom - th.top;
                int target = y - (thh >> 1) - trk.top;         /* thumb-top position under the pointer */
                if (vh > thh) PanelScrollTo(o, (int)((LONGLONG)target * o->L.scrollMax / (vh - thh)));
                s_sbDragPx = o->scrollPx;                   /* the jump already moved the thumb */
            }
            /* 4.17: one wide region for the whole drag, as the wheel glide does, instead of a
               new per-tile region on every mouse move. With a search band on screen the wide
               region would clip it, so that case keeps the per-tile one. */
            if (!g_szSearch[0] && PanelGpuWideRegion(o)) o->noRegionUpdate = 1;
            g_pressP = -1;                                  /* no tile gesture: this press is the scrollbar's */
            g_pressA = 0;
            g_pressId.hwnd = NULL; g_pressId.pid = 0;       /* Build 4.08: no stale identity may look
                                                               pressed (WM_LBUTTONUP repaints by it) */
            SetCapture(hWnd);
            return 0;
        }
        if (o && g_bVisible) {
            POINT dp = { GET_X_LPARAM(lp), GET_Y_LPARAM(lp) };
            s_dropDone = 0;
            g_pressP = HitTest(o, GET_X_LPARAM(lp), GET_Y_LPARAM(lp), &g_pressX);
            g_pressId = TileIdentity(g_pressP);       /* bind the action to the window, not the index:
                                                          the AltTabVim-style bug — a reconcile between
                                                          press and release must not close another tile */
            g_pressA = AudioBadgeHit(o, dp.x, dp.y);  /* Build 4.05: a press on the badge is a mute
                                                          click, not an activation */
            ClientToScreen(hWnd, &dp);
            s_dragPt = dp;
            s_dragActive = 0;
            s_dragTarget = NULL;
            SetCapture(hWnd);
            RepaintTilePos(g_pressP);                 /* Build 4.08: the pressed card shrinks at once */
        }
        return 0;
    case WM_LBUTTONUP: {
        /* ReleaseCapture delivers WM_CAPTURECHANGED synchronously — save the drag state first
           or the drop could never fire. Build 4.10: DragDropFinish owns the whole drop and is
           deduped with the LL hook's WM_APP_DRAGUP (either delivery may win). */
        POINT sp = { GET_X_LPARAM(lp), GET_Y_LPARAM(lp) };
        int pressedTile = TileIndexOfId(g_pressId);   /* Build 4.08: the card to pop back out */
        ClientToScreen(hWnd, &sp);
        if (DragDropFinish(sp)) return 0;             /* a cross-monitor drop: already handled */
        if (GetCapture() == hWnd) ReleaseCapture();
        s_dragActive = 0;
        s_dragTarget = NULL;
        ScrollDragEnd();                              /* the scrollbar drag ends with the press */
        DragGhostDestroy();                           /* the preview dies with the gesture */
        if (o && g_bVisible && g_pressP >= 0) {
            int onX, p = HitTest(o, GET_X_LPARAM(lp), GET_Y_LPARAM(lp), &onX);
            int onA = AudioBadgeHit(o, GET_X_LPARAM(lp), GET_Y_LPARAM(lp));
            int cur = TileIndexOfId(g_pressId);       /* where that window sits NOW */
            if (cur >= 0 && p == cur) {
                if (onA && onA == g_pressA)
                    AudioToggleMute(g_win[g_tile[cur]].hwnd);   /* badge click: mute / unmute */
                else if (onX == g_pressX && !onA) {
                    if (onX) ActionOnTile(cur, ACT_CLOSE);
                    else { g_iSelected = cur; HideSwitcher(1); }
                }
            }
        }
        g_pressP = -1;
        g_pressA = 0;
        if (!s_dropDone) RepaintTilePos(pressedTile); /* Build 4.08: pop the card back even when the
                                                         release landed off the tile it pressed */
        MouseHookUpdate();                            /* Build 4.10: the observer may retire */
        return 0;
    }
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
    case WM_CAPTURECHANGED:
        s_dragActive = 0;                             /* capture stolen: the gesture dies here */
        s_dragTarget = NULL;
        ScrollDragEnd();                              /* and the scrollbar drag with it */
        DragGhostDestroy();                           /* Build 4.08: the preview dies with the capture */
        MouseHookUpdate();                            /* Build 4.10: the observer may retire */
        return 0;
    case WM_DPICHANGED: return 0;
    }
    return DefWindowProcW(hWnd, msg, wp, lp);
}

/* ---- Find My Mouse ----
   PowerToys' spotlight, rebuilt leaner. Two activations, like PowerToys: two CLEAN same-side Ctrl
   presses (the second down only counts after its key-up arrived, so a held key's auto-repeat — a
   stream of downs without an up — can never fire it; both inside the system double-click time, no
   other key touched in between, which also keeps AltGr, sent as Ctrl+RAlt on European layouts,
   and Ctrl+C, Ctrl+C from ever faking it), and — with FindShake=1 — a vigorous mouse shake,
   detected only while the input has been idle for a few seconds so the idle program never pays a
   mouse hook (see the shake module below). Either one dims every monitor except a soft circle
   around the cursor, which zooms in, follows the mouse, and ends at the first key press or mouse
   click, exactly like PowerToys; on entry the spotlight zooms from PowerToys' 200 % initial
   radius down to 100 % over its 500 ms animation, and the wheel resizes the circle live.
   Efficiency: one layered window + DIB per physical monitor (Build 2.17), so every part of
   every monitor is dimmed, presents stay local to the monitor that changed, and a circle
   that crosses a bezel simply appears in both surfaces. The texture is premultiplied
   per-pixel alpha, black everywhere except the circle, so only its alpha byte ever changes;
   following the cursor rewrites the alpha of the band between the previous and the next
   circle (constant restore + radial carve, integer math, no division inside the disk) and
   pushes one UpdateLayeredWindowIndirect with a dirty rect — the compositor only touches
   what moved.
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
#define FMM_TRACK_IDLE_MS 16              /* steady-state follow tick: the mouse hook's move ticks
                                             carry the real work; this is a safety net only */
#define FMM_IDLE_MS       15000           /* GDI DIBs or D2D device: short warm window; multi-mon DIBs free on hide */
#define FMM_TEXTURE_KEEP (8 * 1024 * 1024)  /* ~one 1080p; multi-monitor / 4K free textures on hide */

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
    FmmD2dMon d2d;                       /* DirectComposition target + visual (D2D path) */
    BYTE     d2dOn;                      /* this monitor renders through DComp, not ULW */
} FmmMon;

static FmmMon  g_fmm[MAX_MONITORS];
static int     g_cFmm;
static BYTE    s_fmmD2dOff;              /* the DComp path failed once: GDI carries this session */
static BYTE    s_fmmD2dFail;             /* consecutive DComp frames that failed to land (device loss) */
static BYTE    s_fmmRetry;               /* last pass dropped a frame: retry even at rest (Build 3.07) */
static int     g_rFmmBase;               /* spotlight radius at 100 % (dpi-scaled) */
static int     g_rFmm;                   /* radius currently carved */
static POINT   g_ptFmm;                  /* screen point the circle is carved for */
static LONGLONG g_fmmAnimEndQpc;         /* QPC deadline when the zoom lands; 0 = done */
static BYTE    g_fmmHiRes;               /* timeBeginPeriod(1) is ours while the entry zoom runs */

/* Find My Mouse rides DirectComposition when the D2D option is on (Build 3.03): no CPU dim
   texture, no per-pixel carve, no layered-window copy, and nothing resident while idle.
   One-shot fallback: any failure switches the whole session back to the layered windows.
   FmmD2dBroken counts complete DComp frames that failed to land (render or Commit); a
   stale-surface hiccup heals itself on the next frame, but a lost D3D device fails every
   frame — three in a row means the chain is dead, and the recovery must free the monitors'
   targets BEFORE the device (FmmFree's exact order), so it happens here and not inside
   4TabD2D.cpp (Build 3.05). Returns 1 when it rebuilt the session — the caller must then
   abandon whatever loop it was in: g_fmm and g_cFmm belong to the new session now. */
static void FmmFree(void);                           /* defined below: the recovery frees the monitors
                                                         before the device chain, in that exact order */
static void FmmShow(void);

/* The tray/About report the selected Find My Mouse backend. A rejected or failed D2D
   session is reported as GDI immediately, not merely after the next user interaction. */
static LPCWSTR FmmRendererName(void)
{
    return (g_cfg.fmmD2D && !s_fmmD2dOff) ? L"Direct2D" : L"GDI";
}

static void FmmD2dDisable(void)
{
    if (!s_fmmD2dOff) {
        s_fmmD2dOff = 1;
        TrayRefresh();
        AboutRendererRefresh();
    }
    s_fmmD2dFail = 0;
}

static int FmmD2dBroken(void)
{
    if (++s_fmmD2dFail < 3) return 0;
    FmmD2dDisable();
    g_bFmmOn = 0;
    FmmFree();                                        /* targets first, then the device chain */
    FmmShow();                                        /* the running spotlight rebuilds on GDI at once:
                                                         same activation, no user action needed */
    return 1;
}

static int FmmUseD2D(void)
{
    if (!g_cfg.fmmD2D || s_fmmD2dOff) return 0;
    return FmmD2dWarm();
}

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
   Black is premultiplied by any alpha, so only the alpha byte matters.
   The feather ring is the one genuinely arithmetic hot loop in the program (up to ~125 passes a
   second while the spotlight follows the cursor), so on x86/x64 the SSE2 body fills four pixels
   per pass — one _mm_madd_epi16 squares the four |dx| and the single 32x32 multiply runs on its
   even-lane form twice per group. SSE2 is the architectural baseline
   of both x86 and x64, and NEON that of ARM64 (Build 4.47), so no CPUID dispatch is needed and no
   CPU is excluded; the plain C tail finishes each span. Intrinsics only: one source, no forks,
   no assembler. The results are bit-identical to the scalar body. */
static void FmmFeather(DWORD* row, int W, int xa, int xb, int cx, int dy2, int R2, unsigned K)
{
    int t2 = dy2 - R2;
    if (xa < 0) xa = 0;
    if (xb >= W) xb = W - 1;
#if defined(_M_IX86) || defined(_M_X64)
    if (xa - cx >= -32767 && xb - cx <= 32767) {    /* |dx| fits 16 bits: _mm_madd_epi16 squares it */
        const __m128i vK    = _mm_set1_epi32((int)K);
        const __m128i vT2   = _mm_set1_epi32(t2);
        const __m128i v4    = _mm_set1_epi32(4);
        const __m128i vA    = _mm_set1_epi32((int)0xFF000000);
        const int dx0       = xa - cx;
        __m128i d           = _mm_setr_epi32(dx0, dx0 + 1, dx0 + 2, dx0 + 3);   /* stepped, not rebuilt */
        while (xb - xa + 1 >= 4) {
            __m128i sra = _mm_srai_epi32(d, 31);
            __m128i da  = _mm_sub_epi32(_mm_xor_si128(d, sra), sra);   /* |dx|: the square is
                                                                          unsigned-safe */
            __m128i t   = _mm_add_epi32(_mm_madd_epi16(da, da), vT2);  /* upper halves are zero: dx*dx */
            __m128i aE  = _mm_mul_epu32(t, vK);                     /* lanes 0 and 2 */
            __m128i aO  = _mm_mul_epu32(_mm_srli_si128(t, 4), vK);  /* lanes 1 and 3 */
            aE = _mm_shuffle_epi32(aE, _MM_SHUFFLE(2, 0, 2, 0));
            aO = _mm_shuffle_epi32(aO, _MM_SHUFFLE(2, 0, 2, 0));
            /* bits 16..23 of the low product are the alpha byte */
            __m128i a   = _mm_and_si128(_mm_slli_epi32(_mm_unpacklo_epi32(aE, aO), 8), vA);
            _mm_storeu_si128((__m128i*)(row + xa), a);
            d = _mm_add_epi32(d, v4);
            xa += 4;
        }
    }
#endif
#ifdef SPAN_NEON
    {
        const int dx0 = xa - cx;
        const int32_t lanes[4] = { dx0, dx0 + 1, dx0 + 2, dx0 + 3 };
        const int32x4_t vT2 = vdupq_n_s32(t2);
        const int32x4_t v4 = vdupq_n_s32(4);
        const uint32x4_t vK = vdupq_n_u32(K);
        int32x4_t d = vld1q_s32(lanes);
        while (xb - xa + 1 >= 4) {
            const uint32x4_t t = vreinterpretq_u32_s32(vmlaq_s32(vT2, d, d));
            /* the same 32-bit (t * K) >> 16 << 24 as the scalar tail */
            vst1q_u32((uint32_t*)(row + xa), vshlq_n_u32(vshrq_n_u32(vmulq_u32(t, vK), 16), 24));
            d = vaddq_s32(d, v4);
            xa += 4;
        }
    }
#endif
    for (; xa <= xb; xa++) {
        int dx = xa - cx;
        row[xa] = (((unsigned)(dx * dx + t2) * K) >> 16) << 24;
    }
}

static SC_INLINE void FmmSpan(DWORD* row, int a, int b, DWORD v)
{
    for (; a < b; a++) row[a] = v;
}

/* Radial carve, one row at a time: the first valid scanline seeds each integer radius with
   sqrt; subsequent rows adjust the extent incrementally as |dy| approaches/leaves zero. The
   disk (most of the area) is a plain memset and only the feather ring does per-pixel math.
   4.17: with dimOutside the rows also write the dim beside the circle, across its bounding box,
   so a move no longer fills the box and then overwrites most of it. */
static void FmmCarve(DWORD* px, int W, int H, int cx, int cy, int r, int dimOutside)
{
    int F = r / 3, R2, O2, y, y0, y1;
    int ro = 0, ri = 0, lastOuterAd = -1, lastInnerAd = -1;
    unsigned K;
    LONGLONG outer, top, bottom;
    if (!px || W <= 0 || H <= 0 || r <= 0) return;
    if (!F) F = 1;
    outer = (LONGLONG)r + F;
    /* This bound keeps every squared radius/delta inside signed 32-bit arithmetic. Real UI
       radii (including the 200% entry zoom at maximum DPI) are far smaller. */
    if (outer > 46340) return;
    /* FmmShow visits every monitor to prepare a synchronized first frame. Most monitors do not
       intersect the spotlight; skip their entire scan instead of walking up to 2*outer rows. */
    if ((LONGLONG)cx + outer <= 0 || (LONGLONG)cx - outer >= W ||
        (LONGLONG)cy + outer <= 0 || (LONGLONG)cy - outer >= H) return;
    R2 = r * r; O2 = (int)(outer * outer);
    K = (((unsigned)FMM_DIM << 16) + (unsigned)(O2 - R2) / 2) / (unsigned)(O2 - R2);
    top = (LONGLONG)cy - outer;
    bottom = (LONGLONG)cy + outer;
    y0 = top > 0 ? (int)top : 0;
    y1 = bottom < H ? (int)bottom : H;
    for (y = y0; y < y1; y++) {
        int dy = y - cy, ad = dy < 0 ? -dy : dy, dy2 = dy * dy;
        int outerLimit, innerLimit, xl, xr;
        DWORD* row = px + (size_t)y * W;
        const int bl = cx - (int)outer < 0 ? 0 : cx - (int)outer;
        const int br = cx + (int)outer > W ? W : cx + (int)outer;
        if (dy2 >= O2) {
            if (dimOutside) FmmSpan(row, bl, br, (DWORD)FMM_DIM << 24);
            continue;
        }

        /* |dy| moves monotonically toward zero and then away from it. Start each radius with
           one exact sqrt; subsequent scanlines adjust the integer extent at its square edge.
           This removes the two floating-point sqrt calls per row from the 8 ms mouse path. */
        outerLimit = O2 - 1 - dy2;
        if (lastOuterAd < 0) ro = (int)sqrt((double)outerLimit);
        else if (ad < lastOuterAd) {
            while ((ro + 1) * (ro + 1) <= outerLimit) ro++;
        } else if (ad > lastOuterAd) {
            while (ro * ro > outerLimit) ro--;
        }
        lastOuterAd = ad;
        if (dimOutside) {
            FmmSpan(row, bl, cx - ro < br ? cx - ro : br, (DWORD)FMM_DIM << 24);
            FmmSpan(row, cx + ro + 1 > bl ? cx + ro + 1 : bl, br, (DWORD)FMM_DIM << 24);
        }

        if (dy2 > R2) {
            FmmFeather(row, W, cx - ro, cx + ro, cx, dy2, R2, K);
            continue;
        }

        innerLimit = R2 - dy2;
        if (lastInnerAd < 0) ri = (int)sqrt((double)innerLimit);
        else if (ad < lastInnerAd) {
            while ((ri + 1) * (ri + 1) <= innerLimit) ri++;
        } else if (ad > lastInnerAd) {
            while (ri * ri > innerLimit) ri--;
        }
        lastInnerAd = ad;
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
    LONGLONG e, l, t, rr, bb;
    if (!rc) return;
    if (r <= 0 || W <= 0 || H <= 0) { SetRectEmpty(rc); return; }
    e = (LONGLONG)r + (r / 3 ? r / 3 : 1);
    l = (LONGLONG)cx - e; t = (LONGLONG)cy - e;
    rr = (LONGLONG)cx + e; bb = (LONGLONG)cy + e;
    if (rr <= 0 || bb <= 0 || l >= W || t >= H) { SetRectEmpty(rc); return; }
    rc->left   = l < 0 ? 0 : (int)l;
    rc->top    = t < 0 ? 0 : (int)t;
    rc->right  = rr > W ? W : (int)rr;
    rc->bottom = bb > H ? H : (int)bb;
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
static int FmmPresentMon(FmmMon* m, const RECT* dirty)
{
    BLENDFUNCTION bf = { AC_SRC_OVER, 0, 255, AC_SRC_ALPHA };
    POINT src = { 0, 0 }, dst = { m->rc.left, m->rc.top };
    SIZE size = { m->cx, m->cy };
    UPDATELAYEREDWINDOWINFO u;
    if (!m->hWnd || !m->dc) return 0;
    ZeroMemory(&u, sizeof(u));
    u.cbSize = sizeof(u);
    u.pptDst = &dst; u.psize = &size;
    u.hdcSrc = m->dc; u.pptSrc = &src;
    u.pblend = &bf; u.dwFlags = ULW_ALPHA;
    u.prcDirty = dirty;
    if (UpdateLayeredWindowIndirect(m->hWnd, &u)) return 1;
    /* A dirty-rectangle update can be rejected by some composition drivers. The exceptional
       recovery copies the full monitor once; the normal path remains strictly partial. */
    return UpdateLayeredWindow(m->hWnd, NULL, &dst, &size, m->dc, &src, 0, &bf, ULW_ALPHA);
}

/* re-carve the spotlight for a new cursor / radius across every monitor surface.
   Only the monitors that intersect the old∪new circle boxes do work; others stay. */
static void FmmUpdate(POINT pt, int r)
{
    RECT aScr, bScr, uScr;
    int i, eOld, eNew, d2dDrawn = 0, d2dTried = 0, failed = 0;
    if (!g_cFmm) return;
    if (!s_fmmRetry && pt.x == g_ptFmm.x && pt.y == g_ptFmm.y && r == g_rFmm) return;
    s_fmmRetry = 0;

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
        RECT inter, clip;
        int cx, cy;
        if (!m->d2dOn && !m->bits) continue;
        if (!IntersectRect(&inter, &uScr, &m->rc)) continue;   /* this monitor is untouched */
        /* local dirty = the old∪new circle box offset into this monitor's texture, clamped —
           the ONE clip both render paths draw (the D2D and GDI branches used to hand-copy it) */
        clip.left   = inter.left   - m->rc.left;
        clip.top    = inter.top    - m->rc.top;
        clip.right  = inter.right  - m->rc.left;
        clip.bottom = inter.bottom - m->rc.top;
        if (clip.left < 0) clip.left = 0;
        if (clip.top < 0) clip.top = 0;
        if (clip.right > m->cx) clip.right = m->cx;
        if (clip.bottom > m->cy) clip.bottom = m->cy;
        if ((unsigned)(clip.right - clip.left) == 0 || (unsigned)(clip.bottom - clip.top) == 0) continue;
        cx = pt.x - m->rc.left;
        cy = pt.y - m->rc.top;
        if (m->d2dOn) {                               /* DComp: the gradient does the whole carve */
            d2dTried = 1;
            if (FmmD2dRender(&m->d2d, cx, cy, r, &clip, FMM_DIM))
                d2dDrawn = 1;
            else
                failed = 1;                               /* aggregate failures across the whole monitor pass */
            continue;
        }
        {
            RECT box;
            FmmBox(&box, cx, cy, r, m->cx, m->cy);
            if (IsRectEmpty(&box)) FmmFillDim(m, &clip);
            else {                                    /* 4.17: flat fill only around the circle's box */
                const RECT band[4] = {
                    { clip.left, clip.top, clip.right, box.top }, { clip.left, box.bottom, clip.right, clip.bottom },
                    { clip.left, box.top, box.left, box.bottom }, { box.right, box.top, clip.right, box.bottom } };
                for (int b = 0; b < 4; b++) FmmFillDim(m, &band[b]);
                FmmCarve((DWORD*)m->bits, m->cx, m->cy, cx, cy, r, 1);
            }
        }
        if (!FmmPresentMon(m, &clip)) failed = 1;
    }
    if (d2dDrawn && !failed && !FmmD2dCommit())
        failed = 1;                                       /* publish only a complete all-monitor frame */
    /* Build 3.07: the tracked circle only advances when the whole pass landed. A failed frame
       leaves the screen showing the PREVIOUS carve while the old code stamped (pt, r) into
       g_ptFmm/g_rFmm anyway — the next pass then computed its restore-union from a state the
       screen never had, the real old circle fell outside it and its hole never went back to
       dim: a trail no later frame ever cleaned. Keeping the old state costs one extra fill on
       the recovery tick (the recreated surface is painted whole) and restores exactly.
       s_fmmRetry re-runs a failed pass even when the cursor stands still — otherwise a dropped
       frame would leave its monitor undimmed until the next move. */
    if (failed) {
        s_fmmRetry = 1;
        /* Count one failed composition/present pass, not one monitor. A healthy later monitor
           must not erase a preceding monitor's device-loss error. */
        if (d2dTried && FmmD2dBroken()) {
            return;
        }
    } else {
        s_fmmD2dFail = 0;
        g_ptFmm = pt; g_rFmm = r;
    }
}

/* The entry zoom's frame clock: SetTimer never fires faster than 10 ms and knows nothing of the
   display, so the zoom also arms a high-resolution waitable timer for the next vertical blank,
   served by the main message loop. TM_FMMTRACK stays as the safety net: modal loops (tray menu,
   dialogs) do not wait on handles, and systems before Windows 10 1803 have no such timer. */
static HANDLE   s_fmmHr;                     /* NULL = not available */
static BYTE     s_fmmHrArmed;
static LONGLONG s_fmmPeriod;                 /* refresh period, QPC ticks */
static LONGLONG s_fmmVBlank;                 /* one vertical blank, QPC: the phase */
static LONGLONG s_fmmHrLast;                 /* last arm: TM_FMMTRACK stands by while this is recent */

static void FmmHrArm(void)
{
    LARGE_INTEGER now, due;
    LONGLONG wait;
    QueryPerformanceCounter(&now);
    wait = s_fmmPeriod - (now.QuadPart - s_fmmVBlank) % s_fmmPeriod;
    if (wait < s_fmmPeriod / 4) wait += s_fmmPeriod;   /* too close: take the one after */
    due.QuadPart = -(wait * 10000000 / g_perfQpf.QuadPart);   /* relative, 100 ns units */
    s_fmmHrArmed = SetWaitableTimer(s_fmmHr, &due, 0, NULL, NULL, FALSE) != 0;
    s_fmmHrLast = now.QuadPart;
}

static void FmmHrStop(void)
{
    if (s_fmmHrArmed) { CancelWaitableTimer(s_fmmHr); s_fmmHrArmed = 0; }
}

/* one zoom / tracking tick — driven by the TM_FMMTRACK timer and by the mouse hook's move ticks */
static void FmmTrackTick(void)
{
    POINT pt;
    int r;
    if (!g_bFmmOn) return;
    r = g_rFmmBase;
    if (g_fmmAnimEndQpc) {
        LARGE_INTEGER now;
        QueryPerformanceCounter(&now);
        if (now.QuadPart < g_fmmAnimEndQpc) {
            /* ease-out in QPC time: smoother than GetTickCount on coarse timers (ARM64 laptops) */
            LONGLONG span = g_perfQpf.QuadPart * FMM_ANIM_MS / 1000;
            LONGLONG start = g_fmmAnimEndQpc - span;
            LONGLONG elapsed = now.QuadPart - start;
            int t = span > 0 ? (int)((elapsed * 256) / span) : 256;
            int q;
            if (t < 0) t = 0;
            if (t > 256) t = 256;
            q = 256 - t;
            r = g_rFmmBase * (256 + q * q / 256) / 256;
        } else {
            g_fmmAnimEndQpc = 0;
            FmmHrStop();
            if (g_fmmHiRes) {                     /* the zoom landed: the system's timers go back to
                                                      normal and the follow drops to the slower safety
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
static LONGLONG s_fmmMoveQpc;               /* last move posted by the hook */
static LONGLONG s_fmmMoveMin;               /* QPC ticks between moves: set by each FmmShow */
static volatile LONG s_fmmMoveQueued;       /* at most one WM_APP_FMM move waits in the UI queue */
static BYTE  s_fmmSaved;                  /* the radius changed while up: persist on hide */
static int   s_wheelFmm;                  /* wheel remainder, for high-resolution wheels */
static BYTE  g_bShakeArm;                 /* shake detector armed: the hook exists for it */

static LRESULT CALLBACK FmmMouseProc(int code, WPARAM wp, LPARAM lp)
{
    const MSLLHOOKSTRUCT* m = (const MSLLHOOKSTRUCT*)lp;
    if (code == HC_ACTION && m) {
        if (s_dragActive && g_bVisible) {
            /* Build 4.10: the drag's safety net. A layered (GDI/D2D-DC) host can miss captured
               mouse delivery across monitors; the LL hook sees every physical event on any
               monitor in any window model. The release posts the drop (deduped with the
               panel's WM_LBUTTONUP); moves keep the floating preview honest. Never eats an
               event — the click still reaches whatever holds capture. */
            if (wp == WM_LBUTTONUP) {
                if (!InterlockedExchange(&s_dragUpQ, 1))
                    PostMessageW(g_hMsgWnd, WM_APP_DRAGUP,
                                 (WPARAM)(UINT)m->pt.x, (LPARAM)(UINT)m->pt.y);
            } else if (wp == WM_MOUSEMOVE) {
                DragGhostMoveTo(m->pt);
            }
        } else if (g_bFmmOn) {
            if (wp == WM_MOUSEMOVE) {
                /* During the entry zoom the 8 ms timer already samples the cursor every tick —
                   posting moves would only queue stale points behind the animation. Afterwards
                   coalesce with QPC (m->time only steps every 10-16 ms on many systems). */
                if (!g_fmmAnimEndQpc) {
                    LARGE_INTEGER now;
                    QueryPerformanceCounter(&now);
                    if (now.QuadPart - s_fmmMoveQpc >= s_fmmMoveMin) {
                        s_fmmMoveQpc = now.QuadPart;
                        if (!InterlockedExchange(&s_fmmMoveQueued, 1) &&
                            !PostMessageW(g_hMsgWnd, WM_APP_FMM, 2, 0))
                            InterlockedExchange(&s_fmmMoveQueued, 0);
                    }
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

/* one WH_MOUSE_LL observer serves three mouse consumers: the spotlight's tracking feed, the
   idle-armed shake detector and — Build 4.10 — a live drag-to-monitor gesture's drop safety
   net. Installed while any of them needs it, so the idle program — the 99 % case — never pays
   a mouse-hook hop. */
static void MouseHookUpdate(void)
{
    if ((g_bFmmOn || g_bShakeArm || (s_dragActive && g_bVisible)) && !g_hFmmHook) {
        s_fmmMoveQpc = 0;
        ShakeReset();
        g_hFmmHook = SetWindowsHookExW(WH_MOUSE_LL, FmmMouseProc, g_hInst, 0);
    } else if (!g_bFmmOn && !g_bShakeArm && !(s_dragActive && g_bVisible) && g_hFmmHook) {
        InterlockedExchange(&s_dragUpQ, 0);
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
   so freeing only the texture would not give the memory back (the D2D path has no texture:
   its surface is dropped the moment the spotlight hides, so idle bytes are zero) */
/* the wheel size survives restarts. It is written when the spotlight texture is given back (idle
   timer, desktop change, exit, logoff) and never inside FmmHide: a synchronous INI write there —
   tens of milliseconds behind a busy antivirus — would stall the UI thread right after the dismiss */
static void FmmFlushRadius(void)
{
    WCHAR b[16];
    if (!s_fmmSaved) return;
    wnsprintfW(b, 16, L"%d", g_fmmUser);
    WritePrivateProfileStringW(L"Settings", L"FmmRadius", b, g_szIniPath);
    s_fmmSaved = 0;
}

/* Timer, hi-res period and anim deadline: any path that tears the spotlight down (hide,
   D2D recovery via FmmD2dBroken, topology rebuild) must not leave timeBeginPeriod(1) or a
   TM_FMMTRACK tick armed against a free session. */
static void FmmRuntimeReset(void)
{
    InterlockedExchange(&s_fmmMoveQueued, 0);
    g_fmmAnimEndQpc = 0;
    FmmHrStop();
    if (g_fmmHiRes) { timeEndPeriod(1); g_fmmHiRes = 0; }
    if (g_hMsgWnd) KillTimer(g_hMsgWnd, TM_FMMTRACK);
}

static void FmmFree(void)
{
    int i;
    FmmRuntimeReset();
    FmmFlushRadius();
    for (i = 0; i < g_cFmm; i++) {
        FmmMon* m = &g_fmm[i];
        /* a DirectComposition target pins its window: release it before DestroyWindow */
        if (m->d2dOn) { FmmD2dFree(&m->d2d); m->d2dOn = 0; }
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
    /* Release the device chain after monitor targets/surfaces. Explicit teardown wins over an
       idle grace: the next activation re-warms only when the user asks. */
    FmmD2dShutdown();
}

/* allocate a fully-dim DIB + DC for one monitor; 0 = failed (caller frees everything).
   m->rc is already recorded by FmmEnsure for both paths (Build 3.06). */
/* Drop the full-monitor DIB while keeping the HWND for a cheap next show. */
static void FmmReleaseGdiTexture(FmmMon* m)
{
    if (!m || m->d2dOn) return;
    if (m->dc && m->bmpOld) SelectObject(m->dc, m->bmpOld);
    m->bmpOld = NULL;
    if (m->bmp) { DibDiscard(m->bmp); m->bmp = NULL; }
    if (m->dc) { DeleteDC(m->dc); m->dc = NULL; }
    m->bits = NULL;
    m->cx = m->cy = 0;
}

static int FmmAllocMon(FmmMon* m, const RECT* rc)
{
    int W = rc->right - rc->left, H = rc->bottom - rc->top;
    RECT all;
    if (m->bmp && m->dc && m->cx == W && m->cy == H) return 1; /* already sized */
    FmmReleaseGdiTexture(m);
    m->bmp = DibAcquire(W, H, &m->bits);
    m->dc = m->bmp ? CreateCompatibleDC(NULL) : NULL;
    if (!m->dc) {
        if (m->bmp) { DibDiscard(m->bmp); m->bmp = NULL; }
        m->bits = NULL;
        return 0;
    }
    {
        HGDIOBJ old = SelectObject(m->dc, m->bmp);
        if (!old || old == HGDI_ERROR) {
            DeleteDC(m->dc); m->dc = NULL;
            DibDiscard(m->bmp); m->bmp = NULL; m->bits = NULL;
            return 0;
        }
        m->bmpOld = (HBITMAP)old;
    }
    m->cx = W; m->cy = H;
    all.left = 0; all.top = 0; all.right = W; all.bottom = H;
    FmmFillDim(m, &all);                          /* the same row-memcpy fill the restore path uses */
    return 1;
}

/* ensure one spotlight window per physical monitor matching current topology: a
   DirectComposition visual when the D2D path is on, a layered window + DIB otherwise */
static int FmmEnsure(void)
{
    FmmEnum en;
    int i, same, useD2;
    en.n = 0;
    EnumDisplayMonitors(NULL, NULL, FmmMonEnumCb, (LPARAM)&en);
    if (en.n <= 0) return 0;

    same = (en.n == g_cFmm);
    for (i = 0; same && i < en.n; i++)
        same = EqualRect(&en.r[i], &g_fmm[i].rc) && g_fmm[i].hWnd &&
               (g_fmm[i].d2dOn ? g_fmm[i].d2d.target != NULL : 1);
    if (same) {
        /* Re-attach GDI textures dropped on hide without destroying HWNDs. */
        for (i = 0; i < en.n; i++) {
            if (g_fmm[i].d2dOn) continue;
            if (!g_fmm[i].bmp && !FmmAllocMon(&g_fmm[i], &en.r[i])) {
                FmmFree();
                return 0;
            }
        }
        return 1;
    }

    FmmFree();                                        /* topology change: full rebuild */

    useD2 = FmmUseD2D();
    if (g_cfg.fmmD2D && !useD2) FmmD2dDisable(); /* one failed warm: stop retrying every activation */
    for (i = 0; i < en.n; i++) {
        FmmMon* m = &g_fmm[i];
        RECT rc = en.r[i];
        DWORD ex = WS_EX_TOPMOST | WS_EX_TRANSPARENT | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE;
        m->d2dOn = (BYTE)useD2;
        /* Build 3.06: the screen rect MUST be recorded for BOTH paths, not only the layered
           one (FmmAllocMon). The 3.03-3.05 D2D branch only set m->cx/m->cy, so m->rc stayed
           empty after FmmFree's SetRectEmpty and the whole D2D spotlight broke in exactly
           the two ways that were reported: FmmShow moved the window to (0,0) of the virtual
           screen (SetWindowPos uses m->rc.left/top — the "misplaced layer") and FmmUpdate
           intersected against an empty rect, so no monitor ever re-rendered ("the circle
           does not move"). The GDI path never saw this: FmmAllocMon set m->rc itself. */
        m->rc = rc;
        /* the DComp target refuses WS_EX_LAYERED — that style belongs to the GDI path only.
           The D2D host also drops the redirection bitmap: the window is never GDI-painted,
           yet DWM would otherwise keep a monitor-sized surface for it alive while the
           (hidden) window exists — 8 MB at 1440p, 33 MB per 4K monitor — on top of the
           composed spotlight itself. WS_EX_NOREDIRECTIONBITMAP is the standard host style
           for a composition target and cannot break anything here: this path already
           requires Windows 8 (ID2D1Factory1 + dcomp.dll), so Vista/7 never reach it. */
        m->hWnd = CreateWindowExW(useD2 ? (ex | WS_EX_NOREDIRECTIONBITMAP)
                                        : (ex | WS_EX_LAYERED), APP_FMM, L"", WS_POPUP,
            rc.left, rc.top, rc.right - rc.left, rc.bottom - rc.top, NULL, NULL, g_hInst, NULL);
        /* Build 3.06: a failure here previously called FmmFree while g_cFmm still held the
           PREVIOUS build's count — the windows and DComp targets created in this very pass
           leaked (handles + the DComp target pinning each HWND). Count this pass up to the
           failed entry so FmmFree reaches them: entry i's hWnd is freed when non-NULL, and
           a NULL hWnd is simply skipped. */
        if (!m->hWnd) { g_cFmm = i + 1; FmmFree(); return 0; }
        if (useD2) {
            if (!FmmD2dEnsure(&m->d2d, m->hWnd, rc.right - rc.left, rc.bottom - rc.top)) {
                g_cFmm = i + 1; FmmFree();
                FmmD2dDisable();                       /* one-shot fallback this session */
                return FmmEnsure();                   /* retry once, now on the layered path */
            }
            m->cx = rc.right - rc.left; m->cy = rc.bottom - rc.top;
        } else if (!FmmAllocMon(m, &rc)) {
            g_cFmm = i + 1; FmmFree();
            return 0;
        }
    }
    g_cFmm = en.n;
    return 1;
}

static LONGLONG FmmTotalBytes(void)
{
    int i;
    LONGLONG t = 0;
    for (i = 0; i < g_cFmm; i++)
        if (!g_fmm[i].d2dOn) t += ((LONGLONG)g_fmm[i].cx * g_fmm[i].cy) << 2;
    return t;
}

static void FmmShow(void)
{
    POINT pt;
    int R, i;
    BOOL anim = TRUE;
    if (g_bFmmOn) return;
    if (!GetCursorPos(&pt)) return;
    if (!FmmEnsure()) return;
    /* Cancel the idle teardown only after we know the new activation can reuse/build a session.
       A failed cursor/monitor query must not strand a warmed GPU device without its timer. */
    KillTimer(g_hMsgWnd, TM_FMMFREE);

    R = Sc(g_fmmUser ? g_fmmUser : FMM_RADIUS_D,
           (int)MonitorDpi(MonitorFromPoint(pt, MONITOR_DEFAULTTONEAREST)));
    g_rFmmBase = R;
    g_ptFmm = pt;
    SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION, 0, &anim, 0);
    g_rFmm = anim ? 2 * R : R;                        /* entry zoom: 200 % → 100 % */
    s_fmmMoveQpc = 0;
    {
        /* ~125 Hz at most displays; a faster one (144/240 Hz) is followed at its own rate */
        DWM_TIMING_INFO ti = { sizeof(ti) };
        s_fmmMoveMin = g_perfQpf.QuadPart * (FMM_TRACK_MS - 1) / 1000;
        s_fmmPeriod = 0;
        if (SUCCEEDED(DwmGetCompositionTimingInfo(NULL, &ti))) {
            LONGLONG frame = (LONGLONG)ti.qpcRefreshPeriod * 7 / 8;
            if (frame >= g_perfQpf.QuadPart / 1000 && frame < s_fmmMoveMin) s_fmmMoveMin = frame;
            if (ti.qpcRefreshPeriod >= (ULONGLONG)(g_perfQpf.QuadPart / 1000) &&
                ti.qpcRefreshPeriod <= (ULONGLONG)(g_perfQpf.QuadPart / 20)) {   /* 20 Hz … 1000 Hz */
                s_fmmPeriod = (LONGLONG)ti.qpcRefreshPeriod;
                s_fmmVBlank = (LONGLONG)ti.qpcVBlank;
            }
        }
    }
    InterlockedExchange(&s_fmmMoveQueued, 0);         /* drop any stale coalesced move from a prior show */
    s_fmmRetry = 0;

    /* carve + present every monitor first, then show them together — avoids one monitor
       lighting up a frame before its neighbour when the circle straddles a bezel */
    for (i = 0; i < g_cFmm; i++) {
        FmmMon* m = &g_fmm[i];
        int cx = pt.x - m->rc.left, cy = pt.y - m->rc.top;
        if (m->d2dOn) {
            RECT all;
            all.left = 0; all.top = 0; all.right = m->cx; all.bottom = m->cy;
            if (!FmmD2dRender(&m->d2d, cx, cy, g_rFmm, &all, FMM_DIM)) {
                /* the very first frame is the whole show on this path: a failure here is not
                   a hiccup the follow ticks can paper over — fall back before anything is
                   visible, exactly like FmmEnsure's own one-shot retry */
                FmmD2dDisable();
                s_fmmD2dFail = 0;
                FmmFree();                                /* targets first, then the device chain */
                return FmmShow();                         /* retry once, now on the layered path */
            }
            s_fmmD2dFail = 0;
        } else {
            FmmCarve((DWORD*)m->bits, m->cx, m->cy, cx, cy, g_rFmm, 0);
            if (!FmmPresentMon(m, NULL)) {
                FmmFree();                            /* do not show an unpainted layered window */
                return;
            }
        }
    }
    if (g_cFmm && g_fmm[0].d2dOn && !FmmD2dCommit()) {
        FmmD2dDisable();
        FmmFree();                                    /* commit failed: release every target before D3D */
        return FmmShow();                             /* retry the initial frame with GDI */
    }
    for (i = 0; i < g_cFmm; i++) {
        FmmMon* m = &g_fmm[i];
        SetWindowPos(m->hWnd, HWND_TOPMOST, m->rc.left, m->rc.top, m->cx, m->cy,
                     SWP_SHOWWINDOW | SWP_NOACTIVATE);
    }

    g_bFmmOn = 1;
    InterlockedExchange(&s_fmmMoveQueued, 0);
    {
        LARGE_INTEGER now;
        QueryPerformanceCounter(&now);
        g_fmmAnimEndQpc = anim ? now.QuadPart + g_perfQpf.QuadPart * FMM_ANIM_MS / 1000 : 0;
    }
    if (anim && !g_fmmHiRes && timeBeginPeriod(1) == TIMERR_NOERROR) g_fmmHiRes = 1;
    if (!SetTimer(g_hMsgWnd, TM_FMMTRACK, anim ? FMM_TRACK_MS : FMM_TRACK_IDLE_MS, NULL)) {
        /* Without the frame timer, finish the zoom synchronously and never retain a 1 ms
           system timer request. Mouse-hook move ticks still drive the steady-state follow. */
        FmmRuntimeReset();
        FmmUpdate(pt, g_rFmmBase);
    }
    if (g_fmmAnimEndQpc && s_fmmPeriod) {
        if (!s_fmmHr)
            s_fmmHr = CreateWaitableTimerExW(NULL, NULL, 0x2 /* CREATE_WAITABLE_TIMER_HIGH_RESOLUTION */, TIMER_ALL_ACCESS);
        if (s_fmmHr) FmmHrArm();
    }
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
    FmmRuntimeReset();                                /* timer + timeBeginPeriod + anim + move queue */
    MouseHookUpdate();

    /* restore full dim in each GDI texture so a warm re-show is a pure present; the D2D
       surfaces go back entirely — the next show recreates them, nothing stays resident */
    for (i = 0; i < g_cFmm; i++) {
        FmmMon* m = &g_fmm[i];
        RECT b;
        if (m->d2dOn || !m->bits) continue;
        FmmBox(&b, g_ptFmm.x - m->rc.left, g_ptFmm.y - m->rc.top, g_rFmm, m->cx, m->cy);
        if (!IsRectEmpty(&b)) FmmFillDim(m, &b);
    }
    for (i = 0; i < g_cFmm; i++)
        if (g_fmm[i].d2dOn) FmmD2dDropSurface(&g_fmm[i].d2d);
    if (g_cFmm && g_fmm[0].d2dOn && !FmmD2dCommit()) {
        /* The compositor may still own the old surface when Commit fails. Release targets and
           the device chain now; the next activation uses the stable layered fallback. */
        FmmD2dDisable();
        FmmFree();
    }
    /* Memory: multi-monitor GDI DIBs are huge — drop textures (keep HWNDs) immediately.
       Single-monitor under budget may stay warm briefly for a fast re-trigger. */
    KillTimer(g_hMsgWnd, TM_FMMFREE);
    {
        int gdi = 0;
        for (i = 0; i < g_cFmm; i++)
            if (!g_fmm[i].d2dOn && g_fmm[i].bmp) gdi = 1;
        if (gdi && (g_cFmm > 1 || FmmTotalBytes() > FMM_TEXTURE_KEEP)) {
            for (i = 0; i < g_cFmm; i++)
                FmmReleaseGdiTexture(&g_fmm[i]);
        }
        if (FmmTotalBytes() > FMM_TEXTURE_KEEP)
            FmmFree();
        else if (g_cFmm)
            SetTimer(g_hMsgWnd, TM_FMMFREE, FMM_IDLE_MS, NULL);
    }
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
   Two CLEAN same-side Ctrl presses inside GetDoubleClickTime (and not faster than a fifth of it).
   No other key may intervene — keeps AltGr and Ctrl+C, Ctrl+C from faking a double Ctrl. */
static DWORD s_fmmTick;
static BYTE  s_fmmArm;                                /* saw a clean Ctrl press */
static BYTE  s_fmmUp;                                 /* and its release */
static UINT  s_fmmVk;                                 /* which Ctrl: both taps must be the same key */

static void FmmKey(UINT vk, int down, DWORD t)
{
    if (g_bFmmOn) {
        if (down) PostMessageW(g_hMsgWnd, WM_APP_FMM, 0, 0);   /* any key dismisses */
        return;
    }
    if (!g_cfg.findMouse || (vk != VK_LCONTROL && vk != VK_RCONTROL)) { s_fmmArm = 0; return; }
    if (!down) {
        s_fmmUp = s_fmmArm && vk == s_fmmVk;          /* the release arms the next press */
        if (s_fmmUp && !g_cFmm)                       /* clean first tap: build before the second */
            PostMessageW(g_hMsgWnd, WM_APP_FMM, 4, 0);
        return;
    }
    if (s_fmmArm && s_fmmUp && vk == s_fmmVk) {
        DWORD dt = GetDoubleClickTime(), lo = dt / 5, d = t - s_fmmTick;
        if (lo > 100) lo = 100;
        if (d >= lo && d <= dt) {
            s_fmmArm = 0; s_fmmUp = 0;
            PostMessageW(g_hMsgWnd, WM_APP_FMM, 1, 0);
            return;
        }
    }
    s_fmmArm = 1;                                     /* (re)arm with this press */
    s_fmmVk = vk;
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

/* Windows stops calling a process's own WH_KEYBOARD_LL hook while that process is registered
   for raw keyboard input AND owns the foreground. After Preferences or the tray menu the
   foreground stays on 4Tab, so the next Alt+Tab went to the Windows switcher (every window of
   every monitor). The sink is only the elevated-foreground fallback, so it is dropped whenever
   the foreground is ours; a foreground event keeps it in step with no polling. */
static HWINEVENTHOOK s_hFgEvt;

static void CALLBACK RawFgCb(HWINEVENTHOOK hook, DWORD event, HWND hwnd, LONG idObject,
                             LONG idChild, DWORD thread, DWORD time)
{
    (void)hook; (void)event; (void)hwnd; (void)idObject; (void)idChild; (void)thread; (void)time;
    FmmRawSync();
}

static void FmmRawSync(void)
{
    int want = g_cfg.findMouse && !g_bShuttingDown;
    HWND fg = want ? GetForegroundWindow() : NULL;
    DWORD pid = 0;
    if (want && !s_hFgEvt)
        s_hFgEvt = SetWinEventHook(EVENT_SYSTEM_FOREGROUND, EVENT_SYSTEM_FOREGROUND, NULL,
                                   RawFgCb, 0, 0, WINEVENT_OUTOFCONTEXT);
    else if (!want && s_hFgEvt) {
        UnhookWinEvent(s_hFgEvt);
        s_hFgEvt = NULL;
    }
    if (fg) GetWindowThreadProcessId(fg, &pid);
    RawSink(HID_USAGE_GENERIC_KEYBOARD, want && pid != g_dwPid, &s_rawKbd);
}

/* the hook's side: log the key, then run the normal detector.
   While the spotlight is down only a Ctrl key can arm the double-tap, so other keys skip the
   UIPI dedup ring (still needed when the dim is up: any key dismisses and raw input may race). */
static void FmmHookKey(UINT vk, int down, DWORD t)
{
    if (g_bFmmOn || vk == VK_LCONTROL || vk == VK_RCONTROL) {
        BYTE i = s_fmmHkN++ & (FMM_HKRING - 1);
        s_fmmHk[i].vk = (WORD)vk; s_fmmHk[i].kind = (BYTE)(down ? 1 : 2); s_fmmHk[i].t = t;
    }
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
    /* Zoom is timer-driven; skip raw move work until it lands (same rule as the LL hook). */
    if (g_fmmAnimEndQpc) return;
    QueryPerformanceCounter(&t);                      /* same pace as the hook's feed */
    if (t.QuadPart - s_rawMoveQpc >= s_fmmMoveMin) {
        s_rawMoveQpc = t.QuadPart;
        FmmTrackTick();
    }
}

/* ---- keyboard hook (UI thread: same pump as g_hMsgWnd; keep the callback cheap) ---- */
/* VK → the character the search box should receive, under the layout the user was typing in
   (captured at panel-open; Build 3.06). Falls back to the foreground thread's layout when
   nothing was captured — GetKeyboardLayout is per-thread, so our own thread may run a
   different alphabet than the window the user came from. */
static UINT KeyChar(UINT vk)
{
    HKL hkl;
    UINT c;
    if (g_hklShow) hkl = g_hklShow;                   /* captured at show (3.06): the foreground is
                                                         ours now, and the layout that matters is
                                                         the one the user was typing in — no need
                                                         to resolve the foreground thread per key */
    else hkl = GetKeyboardLayout(GetWindowThreadProcessId(GetForegroundWindow(), NULL));
    c = MapVirtualKeyExW(vk, MAPVK_VK_TO_CHAR, hkl);
    return (c & 0x80000000u) ? 0 : c;
}

/* AltGr = Left-Ctrl + Right-Alt. Windows cannot tell it from a real Ctrl either, but an
   AltGr character is TEXT, never a shortcut: the search accepts it while real Ctrl chords
   (Ctrl+C, Ctrl+V) stay excluded, and AltGr+digit types instead of jumping (Build 3.08c). */
static SC_INLINE int AltGrDown(void)
{
    return (GetAsyncKeyState(VK_RMENU) & 0x8000) && (GetAsyncKeyState(VK_CONTROL) & 0x8000);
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
    if (code != HC_ACTION || ((k->flags & LLKHF_INJECTED) && k->dwExtraInfo == HK_MAGIC)) [[unlikely]]
        return CallNextHookEx(NULL, code, wp, lp);
    vk = k->vkCode;
    down = !(k->flags & LLKHF_UP);
    /* Find My Mouse: observes, never eats. One volatile read when it is off and hidden. */
    if (g_cfg.findMouse || g_bFmmOn) [[unlikely]] FmmHookKey(vk, down, k->time);
    if (g_cfg.paused) [[unlikely]] {
        /* Build 4.08: even paused, keep the Alt ledger truthful. Every key still passes
           through (the native switcher answers Alt+Tab), but the watchdog compares this
           ledger with the PHYSICAL Alt state the moment the user resumes: an Alt pressed
           during the pause used to read as a "lost keystroke" and left the tray icon grey
           with a phantom fault after reactivating. */
        if (vk == VK_LMENU || vk == VK_RMENU || vk == VK_MENU) {
            LONG bit = (vk == VK_RMENU || (vk == VK_MENU && (k->flags & LLKHF_EXTENDED))) ? 2 : 1;
            if (down) g_hkAltMask |= bit;
            else g_hkAltMask &= ~bit;
            g_hkAlt = g_hkAltMask != 0;
        }
        return CallNextHookEx(NULL, code, wp, lp);
    }
    ctx = (g_hkActive | g_hkVis) != 0;                /* panel open: own the keyboard (Alt or tray) */

    /* Alt+Shift and Ctrl+Shift are Windows' OTHER language hotkeys. With the Tab (or arrow, or
       letter) swallowed, the system only sees the two modifiers and switches the layout when one
       is released. An unassigned key tap before that release breaks the combination. */
    if (!down && s_maskMods && ((vk >= VK_LSHIFT && vk <= VK_RMENU) || (vk >= VK_SHIFT && vk <= VK_MENU))) {
        SendKeyTap(0xE8);
        if (!ctx) s_maskMods = 0;
    }

    if (vk == VK_LMENU || vk == VK_RMENU || vk == VK_MENU) {
        UINT altVk = (vk == VK_RMENU || (vk == VK_MENU && (k->flags & LLKHF_EXTENDED)))
            ? VK_RMENU : VK_LMENU;
        LONG bit = altVk == VK_RMENU ? 2 : 1;
        if (down) {
            if (!g_hkAltMask && !ctx && k->time - s_warmTick > 1000) {
                HANDLE w = g_hColWake;
                s_warmTick = k->time;
                if (w) SetEvent(w);
                PostMessageW(g_hMsgWnd, WM_APP_ASYNC, 2, 0);
            }
            g_hkAltMask |= bit;
            g_hkAlt = g_hkAltMask != 0;
            if (g_session == SESSION_IDLE) g_session = SESSION_ALT_ARMED;
        } else {
            g_hkAltMask &= ~bit;
            g_hkAlt = g_hkAltMask != 0;
            /* Left and right Alt can overlap (notably with AltGr transitions). Only the final
               release ends an Alt chord; the other side remains a genuine held modifier. */
            if (g_hkAlt) return CallNextHookEx(NULL, code, wp, lp);
            if (g_session == SESSION_ALT_ARMED) g_session = SESSION_IDLE;
            if ((g_session == SESSION_ALT_TAB_TRANSIENT || g_session == SESSION_ALT_TAB_LATCHED) &&
                ctx && !g_hkMenu) {
                g_hkActive = 0;
                g_session = SESSION_REPLAY;
                g_hkAteVk = (LONG)altVk;
                g_hkAteUp = 1;
                /* Repair in this callback before a subsequent Shift/Ctrl event can be observed
                   as part of the old Alt chord. RepairAltState releases the exact side. */
                {
                    int repaired = RepairAltState();
                    PostMessageW(g_hMsgWnd, WM_APP_HIDE, 1, 0);
                    return repaired ? 1 : CallNextHookEx(NULL, code, wp, lp);
                }
            }
            g_hkAteUp = 0;
            g_hkAteVk = 0;
        }
        return CallNextHookEx(NULL, code, wp, lp);
    }

    /* Build 4.35: while the panel is open, Shift shows excluded tiles in gray. Rebuild on the
       UI thread when the held state changes (direction Shift+Tab still uses the same key).
       Build 4.36 FIX: the state reads THE EVENT, not the async table for the event's own key.
       Inside a low-level hook GetAsyncKeyState can still lag the key being processed (the same
       lag the Alt+Tab branch works around below), so a fast second press read as "up" — the
       excluded tiles vanished on the press — and its release read as "down": they came back on
       release. A down event IS a Shift going down; on an up event only the OTHER Shift key's
       settled async state can keep the list revealed (L/R overlap). */
    if (ctx && (vk == VK_SHIFT || vk == VK_LSHIFT || vk == VK_RSHIFT)) {
        int show;
        if (down) show = 1;
        else if (vk == VK_LSHIFT) show = GetAsyncKeyState(VK_RSHIFT) < 0;
        else if (vk == VK_RSHIFT) show = GetAsyncKeyState(VK_LSHIFT) < 0;
        else show = (GetAsyncKeyState(VK_LSHIFT) < 0) || (GetAsyncKeyState(VK_RSHIFT) < 0);
        if (show != g_showExcl) {
            g_showExcl = show;
            PostMessageW(g_hMsgWnd, WM_APP_SHOWEXCL, 0, 0);
        }
        return CallNextHookEx(NULL, code, wp, lp);
    }

    /* Plain keys while the panel is closed: the dominant path — pass through immediately. */
    if (!down || (!ctx && vk != VK_TAB)) [[likely]] return CallNextHookEx(NULL, code, wp, lp);

    /* Alt+Tab: the LLKHF_ALTDOWN flag, the hook's own belief and the async Alt state all
       decide. The async check is what revives the second Tab after a mouse-click commit:
       the user is still holding Alt, and after injected key events the flag can lag one
       event behind the physical state — it is only ever gated on g_hkAteUp (a commit whose
       Alt-up we swallowed is still being balanced), so a plain Tab in any app pays no
       GetAsyncKeyState at all (Build 3.08c).
       The foreign-switcher guard: when Windows' own view is already foreground (Task View
       open, or our hook arrived late and it showed first) the Tab passes through untouched —
       never stack our panel on top of theirs. Ctrl held turns the chord sticky: Ctrl+Alt+Tab
       opens the panel that survives the Alt release, like Windows' own (an AltGr — Ctrl+RAlt
       — decides the same way Windows does: it cannot tell them apart either). */
    if (vk == VK_TAB && (ctx || (k->flags & LLKHF_ALTDOWN) ||
        (g_hkAteUp && AltPhysicallyDown())) &&
        !IsSystemSwitcherFg() && !FgIsExclusiveFs()) {
        int shift = GetAsyncKeyState(VK_SHIFT) < 0;   /* direction only when Tab is Tab */
        int sticky = GetAsyncKeyState(VK_CONTROL) < 0;
        InterlockedExchange(&g_hkActive, 1);
        s_maskMods = 1;
        LedgerAdd(LED_TAB, VK_TAB);
        g_session = SESSION_ALT_TAB_TRANSIENT;        /* owner refined at the pump (Ctrl → sticky) */
        PostMessageW(g_hMsgWnd, WM_APP_HOTKEY, shift, sticky ? 2 : 0);
        return 1;
    }
    /* Win+Tab → 4Tab (optional). Same panel as Alt+Tab; swallow so Task View never opens.
       The cheap GetAsyncKeyState pair comes first: a plain Tab in an app pays two syscalls,
       not a foreground query (Build 3.08c). */
    if (vk == VK_TAB && g_cfg.replaceWinTab && !ctx &&
        (GetAsyncKeyState(VK_LWIN) < 0 || GetAsyncKeyState(VK_RWIN) < 0) &&
        !IsSystemSwitcherFg() && !FgIsExclusiveFs() &&
        GetAsyncKeyState(VK_CONTROL) >= 0 && !AltPhysicallyDown()) {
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
    if (!(vk >= VK_LSHIFT && vk <= VK_RMENU) && !(vk >= VK_SHIFT && vk <= VK_CONTROL)) s_maskMods = 1;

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
    if (vk == VK_RIGHT || vk == VK_DOWN || vk == VK_LEFT || vk == VK_UP || vk == VK_TAB ||
        vk == VK_PRIOR || vk == VK_NEXT || vk == VK_HOME || vk == VK_END) {
        int d = 0;                                    /* 0 next, 1 prev, 2 down, 3 up, 4 page up,
                                                         5 page down, 6 first, 7 last (Build 4.06:
                                                         PgUp/PgDn/Home/End, like Windows' Alt+Tab) */
        if (vk == VK_LEFT) d = 1;
        else if (vk == VK_DOWN) d = 2;
        else if (vk == VK_UP) d = 3;
        else if (vk == VK_TAB && GetAsyncKeyState(VK_SHIFT) < 0) d = 1;
        else if (vk == VK_PRIOR) d = 4;
        else if (vk == VK_NEXT) d = 5;
        else if (vk == VK_HOME) d = 6;
        else if (vk == VK_END) d = 7;
        PostMessageW(g_hMsgWnd, WM_APP_HOTKEY, d, 0);
        return 1;
    }
    if (vk == VK_DELETE) { PostMessageW(g_hMsgWnd, WM_APP_ACTION, ACT_CLOSE, 0); return 1; }
    if (vk == VK_F5) { PostMessageW(g_hMsgWnd, WM_APP_REFRESH, 0, 0); return 1; }   /* force refresh: in no menu */
    if (vk == VK_F6) { PostMessageW(g_hMsgWnd, WM_APP_ACTION, ACT_MAX, 0); return 1; }
    if (vk == VK_F7) { PostMessageW(g_hMsgWnd, WM_APP_ACTION, ACT_MOVE_MON, 0); return 1; }
    if (vk == VK_F8) { PostMessageW(g_hMsgWnd, WM_APP_ACTION, ACT_MUTE, 0); return 1; }
    if (vk == VK_F9) { PostMessageW(g_hMsgWnd, WM_APP_ACTION, ACT_ENDTASK, 0); return 1; }
    if (vk == VK_F10) { PostMessageW(g_hMsgWnd, WM_APP_ACTION, ACT_EXCLUDE, 0); return 1; }
    if (!g_hkSearch && !AltGrDown() && ((vk >= '0' && vk <= '9') || (vk >= VK_NUMPAD0 && vk <= VK_NUMPAD9))) {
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
        (GetAsyncKeyState(VK_CONTROL) >= 0 || AltGrDown())) {
        UINT c = KeyChar(vk);
        if (c >= 0x20) {
            g_hkSearch = 1;
            PostMessageW(g_hMsgWnd, WM_APP_SEARCH, c, 0);
            return 1;
        }
    }
    return CallNextHookEx(NULL, code, wp, lp);
}

/* watchdog every WATCHDOG_MS on the UI thread; repairs a hook Windows may silently remove,
   then reconciles the modifier ledger with physical state:
   - a missing hook is reinstalled even while no key is down (otherwise an idle loss is permanent)
   - Alt physically up but the hook still believes it down → commit an Alt-chord session
   - Alt physically down but never reported → fold the missed Alt into the session */
static BYTE g_altMiss;

static void AltWatchdog(void)
{
    int physicalMask, seenMask;
    /* Windows may silently remove a low-level hook even while idle. Reinstall independently
       of modifier state so an idle loss cannot leave Alt+Tab broken until process restart. */
    if (!g_hHook && !g_cfg.paused) {
        g_hHook = SetWindowsHookExW(WH_KEYBOARD_LL, LLKeyboardProc, g_hInst, 0);
        if (!g_hHook) { TraySetFault(TRAY_FAULT_KEYBOARD_HOOK); return; }
        TraySetFault(TRAY_FAULT_NONE);
    }
    if ((g_bFmmOn || g_bShakeArm) && !g_hFmmHook) MouseHookUpdate();
    if (g_cfg.paused) return;

    physicalMask = (AltSidePhysicallyDown(VK_LMENU) ? 1 : 0) |
                   (AltSidePhysicallyDown(VK_RMENU) ? 2 : 0);
    seenMask = (int)g_hkAltMask;
    if (physicalMask == seenMask) {
        g_altMiss = 0;
        /* Build 4.08: TRAY_FAULT_KEYBOARD_MISSED is historical — the recovery (reinstall) has
           already happened by the time it is set, so once the ledger agrees with the physical
           state again the incident is over and the icon goes back to normal by itself. */
        if (g_iTrayFault == TRAY_FAULT_KEYBOARD_MISSED) TraySetFault(TRAY_FAULT_NONE);
        return;
    }

    if (!physicalMask && seenMask) {
        /* The missing physical up already reached Windows; do NOT synthesize another keyup.
           We only reconcile our session state and close the transient switcher. */
        g_altMiss = 0;
        g_hkAltMask = 0; g_hkAlt = 0; g_hkAteUp = 0; g_hkAteVk = 0;
        if (!g_hkMenu && (g_hkActive || g_hkVis) &&
            (g_session == SESSION_ALT_TAB_TRANSIENT || g_session == SESSION_ALT_TAB_LATCHED)) {
            g_hkActive = 0;
            g_session = SESSION_REPLAY;
            PostMessageW(g_hMsgWnd, WM_APP_HIDE, 1, 0);
        } else if (g_session == SESSION_ALT_ARMED) {
            g_session = SESSION_IDLE;
        }
        return;
    }

    if (++g_altMiss < 2) return;             /* debounce input-queue races */
    g_altMiss = 0;
    if (g_hHook) UnhookWindowsHookEx(g_hHook);
    g_hHook = SetWindowsHookExW(WH_KEYBOARD_LL, LLKeyboardProc, g_hInst, 0);
    TraySetFault(!g_hHook ? TRAY_FAULT_KEYBOARD_HOOK : TRAY_FAULT_KEYBOARD_MISSED);
    g_hkAltMask = physicalMask;
    g_hkAlt = physicalMask != 0;
    if (physicalMask) {
        if (g_bVisible && g_bAltShown) g_session = SESSION_ALT_TAB_LATCHED;
        else if (g_session == SESSION_IDLE) g_session = SESSION_ALT_ARMED;
    }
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
    TraySetFault(g_hHook ? TRAY_FAULT_NONE : TRAY_FAULT_KEYBOARD_HOOK);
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
static void AboutRendererRefresh(void)
{
    HWND h = s_hTrayDlg;
    WCHAR b[320];
    if (!h || !GetDlgItem(h, IDC_ABOUT_RENDERER)) return; /* Settings has no such control */
    if (s_panelGpuOff && PanelUseD2D()) {
        UINT stage = 0; HRESULT hr = S_OK;
        D2dGpuPanelGetFailure(&stage, &hr);
        wnsprintfW(b, 320, L"%s: Direct2D DC (DComp fallback: %s, 0x%08X)\r\n%s: %s",
                  Tr(L"Alt-Tab renderer"),
                  D2dGpuPanelFailureName(stage), (UINT)hr,
                  Tr(L"Find My Mouse renderer"), FmmRendererName());
    } else {
        wnsprintfW(b, 320, L"%s: %s\r\n%s: %s", Tr(L"Alt-Tab renderer"),
                  PanelUseGpuD2D() ? L"Direct2D + DirectComposition (GPU)" :
                  (PanelUseD2D() ? L"Direct2D DC" : L"GDI"),
                  Tr(L"Find My Mouse renderer"), FmmRendererName());
    }
    SetDlgItemTextW(h, IDC_ABOUT_RENDERER, b);
}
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
    TaskDialogIndirect(&tc, NULL, NULL, NULL);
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
    RaiseTopAsync(h);                                 /* async raise: same hung-target rule */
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
    g_hkActive = 0; g_hkVis = 0; g_hkSearch = 0; g_hkMenu = 0; g_hkAteUp = 0; g_hkAteVk = 0; g_hkAlt = 0; g_hkAltMask = 0;
    g_session = SESSION_IDLE; g_cLedg = 0;            /* no chord survives a dialog */
    if (g_bFmmOn) FmmHide();
    LockSetForegroundWindow(LSFW_UNLOCK);
    SetForegroundWindow(g_hMsgWnd);
    FmmRawSync();               /* before the first Alt+Tab over the dialog, not one event later */
    DialogBoxParamW(g_hInst, MAKEINTRESOURCEW(idd), NULL, proc, 0);
    FmmRawSync();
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
        if (nm == IMAGE_FILE_MACHINE_ARM64 && wcscmp(APP_ARCH, L"ARM64"))
            wnsprintfW(host, 96, L" (%s)", Tr(L"emulated on ARM64"));
        else if (pm != IMAGE_FILE_MACHINE_UNKNOWN)
            wnsprintfW(host, 96, L" (%s)", Tr(L"32-bit on 64-bit Windows"));
    }
    wnsprintfW(b, 256, L"%s %s \x2014 %s%s", Tr(L"Version"), APP_VERSION, APP_ARCH, host);
    SetDlgItemTextW(h, IDC_ABOUT_VER, b);
    SetDlgItemTextW(h, IDC_ABOUT_DESC, Tr(L"Compact Alt-Tab task switcher"));
    wnsprintfW(b, 256, L"Copyright \xA9 %s %s", APP_YEAR, APP_AUTHOR);
    SetDlgItemTextW(h, IDC_ABOUT_COPY, b);
    if (pRGV && pRGV(&vi) == 0)
        wnsprintfW(os, 96, L"Windows %d (build %lu)", vi.dwBuildNumber >= 22000 ? 11 : vi.dwMajorVersion, vi.dwBuildNumber);
    else lstrcpyW(os, L"Windows");
#if defined(_MSC_VER)
    wnsprintfW(cc, 128, L"Microsoft Visual C++ %d.%02d.%05d (%s)", _MSC_VER / 100, _MSC_VER % 100, _MSC_FULL_VER % 100000, VS_NAME);
#else
    lstrcpynW(cc, W1(__VERSION__), 128);
#endif
    wnsprintfW(b, 256, L"%s: %s\r\n%s: %s", Tr(L"Built"), built, Tr(L"Running on"), os);
    SetDlgItemTextW(h, IDC_ABOUT_SYS, b);
    AboutRendererRefresh();
    wnsprintfW(b, 256, L"%s: %s", Tr(L"Compiler"), cc);
    SetDlgItemTextW(h, IDC_ABOUT_CC, b);
}

static INT_PTR CALLBACK AboutProc(HWND h, UINT msg, WPARAM wp, LPARAM lp)
{
    static HFONT hf;
    (void)lp;
    if (msg == WM_INITDIALOG) {
        LOGFONTW lf = { 0 };                          /* GetObjectW fills it; zeroed keeps a failed query
                                                         from building a garbage title font */
        BOOL dark;
        s_hTrayDlg = h;
        SendMessageW(h, WM_SETICON, ICON_BIG, (LPARAM)LoadIconW(g_hInst, MAKEINTRESOURCEW(IDI_4TAB)));   /* the tile's icon */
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
        wnsprintfW(when, 96, L"%s %s", d, t);
    } else lstrcpynW(when, Tr(L"Never"), 96);
    wnsprintfW(b, 192, Tr(L"Last check: %s"), when);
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
        { L"ko", L"\xD55C\xAD6D\xC5B4 (ko)" }, { L"zh", L"\x4E2D\x6587 (zh)" },
        { L"pt-BR", L"Portugu\xEAs, Brasil (pt-BR)" }, { L"zh-TW", L"\x7E41\x9AD4\x4E2D\x6587 (zh-TW)" },
        { L"pl", L"Polski (pl)" }, { L"uk", L"\x423\x43A\x440\x430\x457\x43D\x441\x44C\x43A\x430 (uk)" } };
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
        { IDC_PREF_SB,         L"Keep every thumbnail at the Windows 11 size, with at most four columns like Windows, and scroll the list vertically instead of shrinking the tiles when there are more windows." },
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
        { IDC_PREF_FMM,        L"Double-press either Ctrl to dim the screen and highlight the mouse cursor." },
        { IDC_PREF_HOVER,      L"Select a window when the pointer moves over its tile. Windows 11 never selects on hover: only the close button lights up." },
        { IDC_PREF_WINTAB,     L"Intercept Win+Tab and show 4Tab instead of the Windows Task View." },
        { IDC_PREF_FRAMES,     L"Capture a small in-memory preview frame of fullscreen apps so their tiles can show a real picture instead of a placeholder. Memory only: never saved to disk and dropped when the panel hides." },
        { IDC_PREF_SHAKE,      L"Find My Mouse also fires when you shake the mouse, like PowerToys' other activation. The detector is only armed after a few seconds without input, so the idle program never pays a mouse hook." },
        { IDC_PREF_VD,         L"Alt+Tab lists windows from every virtual desktop, each labelled like Task View. When off, only the windows of the current desktop are listed — the Windows 11 default." },
        { IDC_PREF_ANCHOR,     L"Pin the switcher panel to the edge that faces away from the taskbar, instead of centring it in the work area. Works with the taskbar on any edge of any monitor." },
        { IDC_PREF_D2D,        L"Direct2D is the default renderer for Alt+Tab (GPU DirectComposition panel) and Find My Mouse. Uncheck only to force classic GDI. If Direct2D fails, the session falls back automatically." },
        { IDC_PREF_WINALTABFS, L"When a fullscreen exclusive-mode game is in the foreground, let the native Windows Alt-Tab switcher handle the key chord instead of 4Tab. Off by default so 4Tab remains the switcher everywhere." },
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
/* the preferences dialog's own one-shot timer id (per-window namespace: the TM_* ids above
   belong to g_hMsgWnd and never meet this one) — tooltip install, quarter second after open */
#define TM_PREFDLGTIPS 1

static Settings s_prefsSnap;                      /* config as it was when the dialog opened */
static int s_prefsSt0;                            /* autostart state at dialog open */
static int s_prefsBg;                             /* background kind actually on screen right now */
static int s_prefsApplied;                        /* Apply has changed live state; Cancel must roll it back */

/* the open panel picks the g_cfg that was just written up at once: theme, slot set, tile
   set, layout (Build 3.08c — the old code only applied live for desktops/anchor, so Apply
   changed nothing on screen until the next Alt+Tab). Shared by Apply and Cancel's rollback. */
static void PrefsApplyLive(int recollect)
{
    /* Preferences change the monitor / virtual-desktop filter: drop any pre-painted chrome
       so the next Alt+Tab cannot reuse a full-set frame from before Apply. The re-enumeration
       itself is only owed when a FILTER setting changed (ShowOnAllMonitors / ActiveIsCursor /
       OnlyOnThisMonitor / VirtualDesktops): VirtualDesktops flips the CanBeTile cloak gate, so
       only then must the window cache be re-enumerated (FastCollect) or other-desktop HWNDs
       never enter g_win. A theme or hover toggle applies without paying the ~3 ms walk. */
    g_preValid = 0;
    if (!g_bVisible) {
        EnsureMonitorTopology();              /* Build 4.06: a stale monitor table (or an empty one
                                                 right after a settings write) must not filter the
                                                 tiles with a dead handle — or drop the restriction
                                                 entirely, which listed every monitor's windows */
        if (g_cMon > 0) {
            g_iActiveMon = ActiveMonitorIndex();
            if (recollect) {
                InterlockedIncrement(&g_colGen);   /* titles/VD classification are stale after a filter flip */
                FastCollect();                /* re-enum under the new CanBeTile / vdMode rules */
                RebuildTiles();
                if (g_hColWake) SetEvent(g_hColWake); /* collector refills icons/VD for new entries */
            }
        }
        /* Build 4.09: an Apply is a settings epoch. Every frame, per-slot GPU stamp and
           per-overlay prepared layout painted under the previous values dies HERE — not at
           the next show's hash check — so the first Alt+Tab after an Apply derives its lists
           and its frame cold, exactly like a fresh session. The hash foldings already covered
           the settings; this retires the one state they cannot describe: surfaces and layouts
           left behind by the previous session that the first show would otherwise be allowed
           to reuse wholesale. */
        GpuStampInvalidateAll();
        {
            int i;
            for (i = 0; i < MAX_MONITORS; i++) g_ov[i].layoutValid = 0;
        }
        return;
    }
    BuildTheme();                             /* the paints below read g_th pens and the epoch */
    g_themeDirty = 0;
    EnsureMonitorTopology();
    g_iActiveMon = ActiveMonitorIndex();
    if (recollect) {
        InterlockedIncrement(&g_colGen);
        FastCollect();                            /* VirtualDesktops / OnlyOnThisMonitor need a fresh enum */
        if (g_hColWake) SetEvent(g_hColWake);
    }
    GpuStampInvalidateAll();                  /* Build 4.09: the settings epoch (see the hidden branch) */
    PanelRebuildLayout(1, 1);                 /* slots → tiles → layout (unified path) */
    if (!g_cOv) { HideSwitcher(0); return; }
    if (g_bVisible) OverlaysReveal();
}

/* Rebuild the optional shared D2D renderer for the panel and Find My Mouse. */
static void FmmRendererReset(void)
{
    if (g_bFmmOn) FmmHide();
    KillTimer(g_hMsgWnd, TM_FMMFREE);
    FmmFree();
    s_fmmD2dOff = 0;
    s_fmmD2dFail = 0;
    s_panelD2dOff = 0;
    if (g_bVisible) HideSwitcher(0);
    /* The host ex-style differs (NOREDIRECTIONBITMAP vs layered), so recreate overlay HWNDs.
       This is a settings-apply path, not the Alt+Tab hot path; the GDI fallback remains frozen. */
    DestroyOverlayWindows();
    D2dReleaseOverlay(&s_panelD2d);
    D2dShutdown();
    s_panelGpuOff = 0;
    s_panelGpuRelayoutPending = 0;
    s_panelGpuHostsPending = 0;
    s_panelGpuRetryCount = 0;
    KillTimer(g_hMsgWnd, TM_GPU_PRESENT_RETRY);
    g_preValid = 0;
    PostMessageW(g_hMsgWnd, WM_APP_WARM, 0, 0);
    TrayRefresh();
    AboutRendererRefresh();
}

/* A lost device (driver update or reset, resume, RDP) must not leave the process on the fallback
   renderer until Preferences are applied. System events (event = 1) refill the retry budget; the
   idle trim (event = 0) spends it, so hardware that always fails stops being retried. */
static void GpuRearm(int event)
{
    static int left = 3;
    if (event) left = 3;
    if (g_bVisible || g_bFmmOn || g_bShuttingDown || !g_cfg.fmmD2D || !left) return;
    if (!s_panelGpuOff && !s_panelD2dOff && !s_fmmD2dOff) return;
    left--;
    FmmRendererReset();
}

/* what Apply and Cancel both do once g_cfg holds the values to live with */
static void PrefsCommit(int oldBg, int recollect)
{
    if (!g_cfg.findMouse) { FmmHide(); FmmFree(); }
    if (!g_cfg.fullFrames) FsFrameFree();             /* nothing stays resident for a disabled feature */
    g_themeDirty = 1;
    if (g_cfg.background != oldBg) DestroyOverlayWindows();
    PrefsApplyLive(recollect);                        /* the open panel follows live */
    ShakeTimerSync();
    FmmRawSync();
    PostMessageW(g_hMsgWnd, WM_APP_WARM, 0, 0);
}

/* did an Apply change anything the collection depends on? Only the monitor / virtual-desktop
   filter flips what CanBeTile accepts or which slots exist; theme, hover, scrollbar and
   renderer settings repaint or reset without a new window walk. */
static int PrefsRecollectChanged(void)
{
    return g_cfg.showOnAllMonitors != s_prefsSnap.showOnAllMonitors ||
           g_cfg.activeIsCursor    != s_prefsSnap.activeIsCursor ||
           g_cfg.onlyOnThisMonitor != s_prefsSnap.onlyOnThisMonitor ||
           g_cfg.vdMode            != s_prefsSnap.vdMode;
}

/* Read the dialog's control states into g_cfg and commit them if anything changed. Returns 1
   when the committed config moved (caller then owes SaveSettings), 0 for a true no-op. */
static int PrefsApply(HWND h, int keepOpen)
{
    HWND cb = GetDlgItem(h, IDC_PREF_LANG);
    WCHAR oldLang[16];
    Settings pre;                                     /* what is committed right now: an Apply that
                                                         re-reads these very values is a no-op, even
                                                         on a second press — and a filter the tray
                                                         toggled mid-dialog compares against its real
                                                         current state, not the dialog-open snapshot
                                                         (which must stay untouched for Cancel) */
    int sel, st, oldBg, langChanged, changed = 0;
    pre = g_cfg;
    oldBg = g_cfg.background;
    sel = (int)SendMessageW(cb, CB_GETCURSEL, 0, 0);
    lstrcpynW(oldLang, g_cfg.lang, ARRAYSIZE(oldLang));
    g_cfg.showOnAllMonitors = IsDlgButtonChecked(h, IDC_PREF_SHOWALL) == BST_CHECKED;
    g_cfg.activeIsCursor    = IsDlgButtonChecked(h, IDC_PREF_CURSOR) == BST_CHECKED;
    g_cfg.onlyOnThisMonitor = IsDlgButtonChecked(h, IDC_PREF_ONLYTHIS) == BST_CHECKED;
    g_cfg.useScrollbar      = IsDlgButtonChecked(h, IDC_PREF_SB) == BST_CHECKED;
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
    {
        int oldD2d = g_cfg.fmmD2D;
        g_cfg.fmmD2D = IsDlgButtonChecked(h, IDC_PREF_D2D) == BST_CHECKED;
        if (oldD2d != g_cfg.fmmD2D) {
            /* one switch for both renderers: Alt-Tab panel and Find My Mouse */
            FmmRendererReset();
        }
    }
    g_cfg.useWinAltTabFs = IsDlgButtonChecked(h, IDC_PREF_WINALTABFS) == BST_CHECKED;
    st = IsDlgButtonChecked(h, IDC_PREF_STARTUP) == BST_CHECKED;
    /* always reconcile Run + StartupApproved with the checkbox (not only when they differ) */
    if (st != IsAutostart()) ApplyAutostart(st);
    else { g_cfg.startWithWindows = st; }     /* keep INI in sync even if registry already matches */
    if (sel <= 0) lstrcpyW(g_cfg.lang, L"auto");
    else if (sel == 1) lstrcpyW(g_cfg.lang, L"en");
    else {
        int i = (int)SendMessageW(cb, CB_GETITEMDATA, sel, 0);
        if (i >= 0 && i < s_nCodes) lstrcpynW(g_cfg.lang, s_codes[i], 16);
        else lstrcpyW(g_cfg.lang, L"auto");
    }
    langChanged = lstrcmpiW(oldLang, g_cfg.lang) != 0;
    if (langChanged) {
        /* LangRevert touches every child caption. Suppress redraw before doing it so DWM never
           presents the intermediate English strings while the remaining settings are applied. */
        if (keepOpen) {
            SendMessageW(h, WM_SETREDRAW, FALSE, 0);
            LangRevert(h);                    /* reverse with the OLD catalogue still loaded */
        }
        LangReload();                         /* the panel and future dialogs use the new language */
        TrayRefresh();                        /* a gray systray reason is translated immediately too */
    }
    /* Apply with nothing changed (Apply pressed twice, OK without edits): the whole commit is
       a no-op, so skip it — the settings epoch would otherwise kill the pre-painted frame, the
       prepared layouts and the warm GPU surfaces for nothing, and the next Alt+Tab would derive
       everything cold. memcmp is exact here: pre is a struct copy of g_cfg taken at entry, so
       equal bytes mean the controls re-read the committed values, and any real edit differs in
       at least one field (the language above, the registry start-up reconcile, or an int). */
    if (langChanged || memcmp(&g_cfg, &pre, sizeof(Settings)) != 0) {
        int recollect = g_cfg.showOnAllMonitors != pre.showOnAllMonitors ||
                        g_cfg.activeIsCursor    != pre.activeIsCursor ||
                        g_cfg.onlyOnThisMonitor != pre.onlyOnThisMonitor ||
                        g_cfg.vdMode            != pre.vdMode;
        PrefsCommit(oldBg, langChanged || recollect);
        changed = 1;
    }
    if (keepOpen && langChanged) {
        KillTimer(h, TM_PREFDLGTIPS);     /* tips (re)install right here after the translation */
        PrefsFillLang(h);
        LangDialog(h);
        PrefsInstallTips(h);
        PrefsShowLastCheck(h);
        SendMessageW(h, WM_SETREDRAW, TRUE, 0);
        /* Let the normal message pump paint the final translated state once; no synchronous
           full-child redraw is needed, and the Apply click can finish its pressed animation. */
        RedrawWindow(h, NULL, NULL, RDW_INVALIDATE | RDW_ALLCHILDREN);
    }
    return changed;
}

static INT_PTR CALLBACK PrefsProc(HWND h, UINT msg, WPARAM wp, LPARAM lp)
{
    (void)lp;
    if (msg == WM_DESTROY) {
        KillTimer(h, TM_PREFDLGTIPS);
        if (s_hPrefsTip) { DestroyWindow(s_hPrefsTip); s_hPrefsTip = NULL; }   /* owned popups die with the owner, but do not rely on it */
        g_hPrefs = NULL;
        if (s_hTrayDlg == h) s_hTrayDlg = NULL;
        return FALSE;
    }
    if (msg == WM_INITDIALOG) {
        TimingScope timed(TIMED_DLGINIT);             /* the rest of "settings: create" is the controls */
        g_hPrefs = h;
        s_hTrayDlg = h;
        SendMessageW(h, WM_SETICON, ICON_BIG, (LPARAM)LoadIconW(g_hInst, MAKEINTRESOURCEW(IDI_4TAB)));   /* the tile's icon */
        s_prefsSnap = g_cfg;
        s_prefsSt0 = IsAutostart();
        s_prefsBg = g_cfg.background;
        s_prefsApplied = 0;
        CheckRadioButton(h, IDC_PREF_SHOWALL, IDC_PREF_SHOWACTIVE, g_cfg.showOnAllMonitors ? IDC_PREF_SHOWALL : IDC_PREF_SHOWACTIVE);
        CheckRadioButton(h, IDC_PREF_CURSOR, IDC_PREF_FOREGROUND, g_cfg.activeIsCursor ? IDC_PREF_CURSOR : IDC_PREF_FOREGROUND);
        CheckDlgButton(h, IDC_PREF_ONLYTHIS, g_cfg.onlyOnThisMonitor ? BST_CHECKED : BST_UNCHECKED);
        CheckDlgButton(h, IDC_PREF_SB, g_cfg.useScrollbar ? BST_CHECKED : BST_UNCHECKED);
        CheckDlgButton(h, IDC_PREF_STARTUP, s_prefsSt0 ? BST_CHECKED : BST_UNCHECKED);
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
        CheckDlgButton(h, IDC_PREF_D2D, g_cfg.fmmD2D ? BST_CHECKED : BST_UNCHECKED);
        CheckDlgButton(h, IDC_PREF_WINALTABFS, g_cfg.useWinAltTabFs ? BST_CHECKED : BST_UNCHECKED);
        {
            BOOL dark;
            if (!g_th.bPanel || g_themeDirty) { BuildTheme(); g_themeDirty = 0; }
            dark = !g_th.light;                   /* Look 2027: the title bar follows the theme */
            DwmSetWindowAttribute(h, K_DWM_DARK, &dark, sizeof(dark));
        }
        PrefsFillLang(h);
        LangDialog(h);
        PrefsShowLastCheck(h);
        /* Tooltips are optional chrome, not part of the first frame: install them a quarter
           second after the dialog is up, like the tile tooltips do — ~25 TTM_ADDTOOLW never sit
           between the user's click and the visible dialog, and a dialog that closes early just
           drops it (timers die with the window). */
        PostMessageW(h, WM_APP_FORCEFG, 0, 0);
        SetTimer(h, TM_PREFDLGTIPS, 250, NULL);
        return TRUE;
    }
    if (msg == WM_APP_FORCEFG) { RaiseDialog(h); return TRUE; }
    if (msg == WM_TIMER && wp == TM_PREFDLGTIPS) { KillTimer(h, TM_PREFDLGTIPS); PrefsInstallTips(h); return TRUE; }
    if (msg == WM_COMMAND) {
        if (LOWORD(wp) == IDOK) { if (PrefsApply(h, 0)) SaveSettings(); EndDialog(h, 1); return TRUE; }
        if (LOWORD(wp) == IDCANCEL) {
            if (!s_prefsApplied) { EndDialog(h, 0); return TRUE; }
            if (IsAutostart() != s_prefsSt0) ApplyAutostart(s_prefsSt0);   /* undo an applied checkbox */
            {
                int oldD2d = g_cfg.fmmD2D, paused = g_cfg.paused;
                int recollect = PrefsRecollectChanged();   /* the rollback may flip a filter back */
                g_cfg = s_prefsSnap;
                g_cfg.paused = paused;            /* a tray toggle, not a dialog setting */
                if (oldD2d != g_cfg.fmmD2D) FmmRendererReset();
                SaveSettings();                   /* Apply already wrote its state to the INI: persist
                                                     the rollback too, or the next start resurrects
                                                     the values the user just backed out of */
                LangReload();
                TrayRefresh();                    /* restore the tooltip language along with the dialog */
                PrefsCommit(s_prefsBg, recollect);/* the open panel rolls back live, like it applied live */
            }
            EndDialog(h, 0); return TRUE;
        }
        if (LOWORD(wp) == IDC_PREF_APPLY) {
            if (PrefsApply(h, 1)) SaveSettings();   /* a no-op Apply owes no INI open-read-flush */
            s_prefsBg = g_cfg.background;
            s_prefsApplied = 1;
            /* The dialog manager owns button press/release and focus. Only restore the default
               command; do not force focus to OK or repaint the button synchronously. */
            SendMessageW(h, DM_SETDEFID, IDOK, 0);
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
    /* Theme, overlay HWNDs, fonts and a small backbuffer are prepared while idle so the
       first Alt+Tab only paints and shows. The optional panel D2D target is warmed here; the
       separate D3D/DirectComposition chain for Find My Mouse remains activation-lazy. */
    if (g_bVisible) return;
    g_preValid = 0;                                   /* topology/monitor refresh invalidates the stamp */
    if (!g_th.bPanel || g_themeDirty) { BuildTheme(); g_themeDirty = 0; }
    g_cMon = 0; EnumDisplayMonitors(NULL, NULL, EnumMonCb, 0);
    if (!g_cMon) return;

    n = g_cfg.showOnAllMonitors ? g_cMon : 1;
    for (m = 0; m < n; m++) {
        Overlay* o = &g_ov[m];
        HDC dc;
        SIZE sz;
        int ww, wh;
        if (!o->hFront && !CreateOverlayWindows(o)) break;
        {
            int mi = g_cfg.showOnAllMonitors ? m : ActiveMonitorIndex();   /* fonts at the right dpi */
            o->hMon = g_mons[mi].hMon;
            o->rcWork = g_mons[mi].rcWork;
            o->dpi = g_mons[mi].dpi;
        }

        /* Layout metrics always; GDI fonts/pens only when the session may paint with GDI
           (Direct2D GPU is the default — skip realizing four HFONTs and a DIB per monitor). */
        OverlayMetrics(o);
        if (!PanelUseGpuD2D()) {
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
        }

        /* Warm: GPU → shared device chain only. D2D-DC/GDI → tiny DIB (+ optional DC target). */
        ww = o->rcWork.right - o->rcWork.left;
        wh = o->rcWork.bottom - o->rcWork.top;
        if (ww > 0 && wh > 0) {
            o->L.pw = o->L.ph = 64;
            o->layoutValid = 0;
            if (PanelUseGpuD2D()) {
                if (!D2dGpuPanelWarm())
                    PanelGpuFail();
            } else {
                EnsureBackbuffer(o);
                if (o->hdc && o->hbm && g_brKey) {
                    RECT all = { 0, 0, o->bw, o->bh };
                    FillRect(o->hdc, &all, g_brKey);
                    if (PanelUseD2D()) {
                        D2dTheme th;
                        D2dTileDesc none = { 0 };   /* zeroed: the renderer takes nTiles=0, but a
                                                       descriptor must never ride in uninitialized */
                        FillD2dTheme(&th);
                        if (!D2dRenderPanel(&s_panelD2d, o->hdc, o->bw, o->bh, o->dpi,
                                            &th, &none, 0, NULL, NULL))
                            PanelD2dFail();
                    }
                }
            }
        }

        /* Prime DWM composition for this process: brief show of TOPMOST layered surfaces. */
        if (o->hBack) {
            SetWindowPos(o->hBack, HWND_TOPMOST, -32000, -32000, 1, 1, SWP_NOACTIVATE | SWP_SHOWWINDOW);
            ShowWindow(o->hBack, SW_HIDE);
        }
        if (o->hFront) {
            SetWindowPos(o->hFront, HWND_TOPMOST, -32000, -32000, 1, 1, SWP_NOACTIVATE | SWP_SHOWWINDOW);
            ShowWindow(o->hFront, SW_HIDE);
        }
        o->posValid = 0; /* parked off-screen: next real show must re-measure */
    }
    /* Warm only the GDI spotlight texture while idle. The optional hardware D3D/D2D chain is
       created on actual Find My Mouse activation (never on an ordinary Ctrl press) and is
       released 15 seconds after hide. */
    if (g_cfg.findMouse && !g_cfg.fmmD2D && !g_cFmm && !g_bFmmOn) {
        if (FmmEnsure() && FmmTotalBytes() <= FMM_TEXTURE_KEEP)
            SetTimer(g_hMsgWnd, TM_FMMFREE, FMM_IDLE_MS, NULL);
        else if (FmmTotalBytes() > FMM_TEXTURE_KEEP)
            FmmFree();
    }
}

/* ---- ALT-down pre-paint (Build 3.02) ----
   The hook's first-Alt-down warm-up (already throttled to ≤1 Hz — AltGr typing must not keep
   the collector busy) wakes the collector and folds the message-free structural snapshot. This
   adds the other half of the show's cost: the chrome itself is painted into the hidden
   backbuffers while Alt is still travelling to Tab — the very same GDI PaintChromeFull the show
   runs, so the first visible frame is one present away.
   Everything here is strictly message-free (window cache + registry theme reads only); no
   window is moved, shown or presented, so a press that never reaches Tab costs one off-screen
   paint per Alt press. TM_PREPAINT later returns the surfaces to the post-hide state.
   The painted frame is stamped (PaintStamp): the show that follows within the TTL skips its
   own paint when nothing it depends on has moved — its first visible frame is one present
   away. A fast chord (Tab already queued) skips the pre-paint: the show paints the final
   state anyway. */
static int TabQueued(void)
{
    MSG m;
    return PeekMessageW(&m, g_hMsgWnd, WM_APP_HOTKEY, WM_APP_HOTKEY, PM_NOREMOVE | PM_NOYIELD) != 0;
}

/* the collector's burst changed fields while hidden (icons/titles of windows that appeared
   since the last show): one coalesced off-screen repaint keeps the stamped frame current */
static void RequestPrePaint(void)
{
    if (!g_bVisible && !InterlockedExchange(&g_prePaintQ, 1))
        PostMessageW(g_hMsgWnd, WM_APP_PREPAINT, 0, 0);
}

static void PrePaintIdle(void)
{
    int i;
    if (g_bVisible || g_cfg.paused || g_bShuttingDown) return;
    if (TabQueued()) return;
    if (!g_th.bPanel || g_themeDirty) { BuildTheme(); g_themeDirty = 0; }
    EnsureMonitorTopology();
    if (!g_cMon) return;
    g_iActiveMon = ActiveMonitorIndex();              /* same helper as show — no drift */
    g_bBigIcons = g_mons[g_iActiveMon].dpi >= 120;
    g_iHot = -1; g_bHotX = 0;
    for (i = 0; i < MAX_MONITORS; i++) g_ov[i].scrollPx = 0;   /* Build 4.06: the pre-paint matches
                                                                  the show's first frame — grid top */
    if (!g_cWin) return;
    PanelPrepareSlots(0, 1);
    /* Default selection matches the first show: next window after the foreground. */
    g_iSelected = g_cTile > 1 ? 1 : (g_cTile ? 0 : -1);
    if (!g_cOv) return;
    for (i = 0; i < g_cOv; i++) {
        Overlay* o = &g_ov[i];
        LayoutCompute(o);
        if (PanelUseGpuD2D()) o->bw = o->L.pw, o->bh = o->L.ph;   /* logical size, no CPU DIB */
        else EnsureBackbuffer(o);
        WarmThumbs(o);                        /* DwmRegister off the show path */
    }
    EnterCriticalSection(&g_csWin);
    if (PanelUseGpuD2D()) {
        /* A DComp swapchain is tied to a hidden HWND, so a hidden Present1 is not a reusable
           prepaint. Do not mark the fingerprint valid: LayoutOverlay must paint after reveal. */
        g_preValid = 0;
    } else if (!PaintHit()) {                          /* repeated Alt / AltGr presses repaint nothing */
        int p;
        for (i = 0; i < g_cOv; i++) PaintChromeFull(&g_ov[i]);
        for (p = 0; p < g_cTile; p++) g_win[g_tile[p]].dirty = 0;
        PaintStamp();
    }
    LeaveCriticalSection(&g_csWin);
    SetTimer(g_hMsgWnd, TM_PREPAINT, PREPAINT_IDLE_MS, NULL);   /* Tab may never come:
                                                         the surfaces idle out one-shot */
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
#define GP_BTN_A      0x0001              /* HID button usage 1 */
#define GP_BTN_B      0x0002              /* usage 2 */
#define GP_BTN_X      0x0004              /* usage 3 */
#define GP_BTN_Y      0x0008              /* usage 4 */
#define GP_BTN_LB     0x0010              /* usage 5 */
#define GP_BTN_RB     0x0020              /* usage 6 */
#define GP_BTN_VIEW   0x0040              /* usage 7 — Xbox View/Back */
#define GP_BTN_MENU   0x0080              /* usage 8 — Xbox Menu/Start */
#define GP_BTN_START  (GP_BTN_VIEW | GP_BTN_MENU)  /* either opens/cancels (both feel like Start) */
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
static int   s_gpDir;                         /* held direction (0 none, else MoveSelection dir + 1) */
static DWORD s_gpTick;                        /* last report seen: the repeat timer stops without fresh input */

/* one navigation step; the repeat rides TM_GAMEPAD while the direction stays held.
   Both callers (GamepadInput and the TM_GAMEPAD repeat) run only while the panel is
   visible and the spotlight is off — GamepadInput handles the hidden/FMM cases itself —
   so the guard lives there and this stays one MoveSelection call. */
static void GamepadNav(int dir)
{
    if (g_bFmmOn) return;                     /* the spotlight ate this report's press: no nav */
    if (g_iSelected < 0 && g_cTile > 0) g_iSelected = 0;
    SetSel(MoveSelection(dir - 1));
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

/* A removed HID device no longer needs its preparsed report description. Keeping stale
   entries made repeated unplug/replug cycles exhaust GP_MAX_DEVICES and could associate a
   recycled raw-input handle with the previous controller's button/axis layout. */
static void GamepadDeviceRemove(HANDLE hDev)
{
    int i;
    for (i = 0; i < s_cGp; i++) {
        if (s_gp[i].dev == hDev) {
            if (s_gp[i].pp) HeapFree(GetProcessHeap(), 0, s_gp[i].pp);
            if (i < s_cGp - 1)
                memmove(&s_gp[i], &s_gp[i + 1], sizeof(GpDev) * (size_t)(s_cGp - i - 1));
            ZeroMemory(&s_gp[--s_cGp], sizeof(GpDev));
            s_gpButtons = 0;
            s_gpDir = 0;
            if (g_hMsgWnd) KillTimer(g_hMsgWnd, TM_GAMEPAD);
            return;
        }
    }
}

static void GamepadRegister(void)
{
    RAWINPUTDEVICE rid[2];
    rid[0].usUsagePage = HID_USAGE_PAGE_GENERIC;
    rid[0].usUsage = 4;                           /* joystick */
    rid[0].dwFlags = RIDEV_INPUTSINK | RIDEV_DEVNOTIFY; /* WM_INPUT + hot-plug notifications */
    rid[0].hwndTarget = g_hMsgWnd;
    rid[1] = rid[0];
    rid[1].usUsage = 5;                           /* gamepad */
    RegisterRawInputDevices(rid, 2, sizeof(RAWINPUTDEVICE));
}

static void GamepadShutdown(void)
{
    RAWINPUTDEVICE rid[2];
    int i;
    /* Build 3.06: the joystick/gamepad sinks were registered with RIDEV_INPUTSINK and never
       removed — process exit would have cleaned them up, but a teardown that runs while the
       process stays alive (the relay relaunch path) must not keep WM_INPUT flowing into a
       window that is about to die. Best effort: RIDEV_REMOVE on an unregistered usage fails
       harmlessly. */
    rid[0].usUsagePage = HID_USAGE_PAGE_GENERIC;
    rid[0].usUsage = 4;                           /* joystick */
    rid[0].dwFlags = RIDEV_REMOVE;
    rid[0].hwndTarget = NULL;
    rid[1] = rid[0];
    rid[1].usUsage = 5;                           /* gamepad */
    RegisterRawInputDevices(rid, 2, sizeof(RAWINPUTDEVICE));
    for (i = 0; i < s_cGp; i++)
        if (s_gp[i].pp) HeapFree(GetProcessHeap(), 0, s_gp[i].pp);
    ZeroMemory(s_gp, sizeof(s_gp));
    s_cGp = 0;
    s_gpButtons = 0;
    s_gpDir = 0;
}

/* One HID report → panel actions. RawInputDispatch walks every bounded report in a WM_INPUT
   packet. The standard Xbox layout: usage 1-4 = A/B/X/Y, 5-6 = LB/RB, 7 = View/Back,
   8 = Menu/Start (both cancel / open), hat 0-7 = N/NE/E/SE/S/SW/W/NW. */
static void GamepadInput(const RAWINPUT* ri, const BYTE* report, UINT reportBytes)
{
    UINT cur = 0, rise, i;
    GpDev* d;
    USAGE btn[16];                           /* HidP_GetUsages writes USAGE (USHORT) entries, not ULONGs:
                                                a ULONG array would pair two usages into one value and
                                                every button decode would read 0x00050004-style garbage */
    ULONG nBtn = 16, vx, vy, vhat;
    int haveX, haveY, haveHat, dir = 0;
    static const int hatDir[8] = { 4, 1, 1, 3, 3, 2, 2, 4 };   /* MoveSelection dir + 1: 0 is "none" */   /* diagonal → primary axis */
    d = GpDevice(ri->header.hDevice);
    if (!d) return;
    for (i = 0; i < 16; i++) btn[i] = 0;
    if (HidP_GetUsages(HidP_Input, HID_USAGE_PAGE_BUTTON, 0, btn, &nBtn, d->pp,
                       (PCHAR)report, reportBytes) == HIDP_STATUS_SUCCESS)
        for (i = 0; i < nBtn && i < 16; i++)
            if (btn[i] >= 1 && btn[i] <= 16) cur |= 1u << (btn[i] - 1);
    haveX = HidP_GetUsageValue(HidP_Input, HID_USAGE_PAGE_GENERIC, 0, HID_USAGE_GENERIC_X, &vx, d->pp,
                               (PCHAR)report, reportBytes) == HIDP_STATUS_SUCCESS;
    haveY = HidP_GetUsageValue(HidP_Input, HID_USAGE_PAGE_GENERIC, 0, HID_USAGE_GENERIC_Y, &vy, d->pp,
                               (PCHAR)report, reportBytes) == HIDP_STATUS_SUCCESS;
    haveHat = HidP_GetUsageValue(HidP_Input, HID_USAGE_PAGE_GENERIC, 0, HID_USAGE_GENERIC_HATSWITCH, &vhat, d->pp,
                                 (PCHAR)report, reportBytes) == HIDP_STATUS_SUCCESS;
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
        int ns;                                       /* a jump wider than the tile list must wrap, not
                                                         clear the selection: C's % keeps the sign of
                                                         the dividend, so -3 % 5 is -3, not 2 */
        if (g_cTile > 0 && g_iSelected >= 0) {
            ns = (g_iSelected + step) % g_cTile;
            if (ns < 0) ns += g_cTile;
            SetSel(ns);
        }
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
            if (wx >= wy) dir = dx > 0 ? 1 : 2;   /* horizontal dominates: E next, W prev */
            else          dir = dy > 0 ? 3 : 4;   /* vertical dominates: S down, N up */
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

/* WM_INPUT is normally small enough for this aligned stack buffer. Unusual HID packet sizes
   take a bounded, reusable heap path instead of being silently dropped or allocating per packet. */
static BYTE* s_rawLargeBuf;
static UINT  s_rawLargeCap;

static void RawInputDispatch(const RAWINPUT* ri, UINT cb)
{
    UINT dataOff = (UINT)FIELD_OFFSET(RAWINPUT, data);
    if (!ri || cb < sizeof(RAWINPUTHEADER) ||
        ri->header.dwSize < sizeof(RAWINPUTHEADER) || ri->header.dwSize > cb)
        return;
    switch (ri->header.dwType) {
    case RIM_TYPEHID: {
        UINT hidOff = (UINT)FIELD_OFFSET(RAWINPUT, data.hid.bRawData);
        UINT report, count, i;
        const BYTE* data;
        if (ri->header.dwSize < hidOff) break; /* includes the two DWORD RAWHID fields */
        report = ri->data.hid.dwSizeHid;
        count = ri->data.hid.dwCount;
        /* Validate multiplication by division first: a broken HID descriptor must not
           wrap the report length or let HidP_* read past the returned RAWINPUT buffer. A
           WM_INPUT can contain several fixed-size HID reports; consume each in order, but
           cap one UI dispatch so a malformed device cannot monopolise the message pump. */
        if (!report || !count || count > (ri->header.dwSize - hidOff) / report) break;
        if (count > 128) count = 128;             /* process a bounded prefix instead of starving the UI */
        data = ri->data.hid.bRawData;
        for (i = 0; i < count; i++)
            GamepadInput(ri, data + (size_t)i * report, report);
        break;
    }
    case RIM_TYPEKEYBOARD:
        if (ri->header.dwSize >= dataOff + sizeof(RAWKEYBOARD)) FmmRawKey(ri);
        break;
    case RIM_TYPEMOUSE:
        if (ri->header.dwSize >= dataOff + sizeof(RAWMOUSE)) FmmRawMouseMsg(ri);
        break;
    }
}

static void RawInputMsg(HRAWINPUT hIn)
{
    ULONGLONG bufA[64];                      /* 512 bytes, 8-aligned: RAWINPUT needs it on x64/ARM64 */
    RAWINPUT* ri = (RAWINPUT*)bufA;
    UINT sz = sizeof(bufA);
    UINT got = GetRawInputData(hIn, RID_INPUT, ri, &sz, sizeof(RAWINPUTHEADER));
    if (got == (UINT)-1) {
        UINT need = sz;
        BYTE* p;
        if (need <= sizeof(bufA) || need > (1u << 20)) return; /* cap malformed or absurd reports at 1 MiB */
        if (need > s_rawLargeCap) {
            p = (BYTE*)(s_rawLargeBuf
                ? HeapReAlloc(GetProcessHeap(), 0, s_rawLargeBuf, need)
                : HeapAlloc(GetProcessHeap(), 0, need));
            if (!p) return;
            s_rawLargeBuf = p;
            s_rawLargeCap = need;
        }
        sz = s_rawLargeCap;
        got = GetRawInputData(hIn, RID_INPUT, (PRAWINPUT)s_rawLargeBuf, &sz, sizeof(RAWINPUTHEADER));
        if (got == (UINT)-1 || got < sizeof(RAWINPUTHEADER) || got > sz) return;
        RawInputDispatch((const RAWINPUT*)s_rawLargeBuf, got);
        return;
    }
    if (got >= sizeof(RAWINPUTHEADER) && got <= sz) RawInputDispatch(ri, got);
}

/* ---- message window ---- */
static LRESULT CALLBACK MsgWndProc(HWND hWnd, UINT msg, WPARAM wp, LPARAM lp)
{
    if (msg == g_uTaskbarCreated) {
        TrayCancelClick(); s_trayIgnoreLeftUp = 0;
        g_bTray = 0; TrayAdd(); return 0;
    }   /* Explorer restarted — discard any click sequence from the old tray */
    if (msg == WM_SETTINGCHANGE) {
        if (wp == SPI_SETHIGHCONTRAST || (lp && !lstrcmpiW((LPCWSTR)lp, L"ImmersiveColorSet"))) g_themeDirty = 1;
        return 0;
    }
    if (msg == WM_DISPLAYCHANGE) {
        g_monDirty = 1;
        FsFrameFree();                                /* the screen changed under the cached frame */
        SnapFreeAll();                                /* Build 4.12: window rects/monitors changed under the snapshots */
        if (g_bFmmOn) FmmHide();                      /* dismiss first: wrong-size surfaces must not stay up */
        if (g_cFmm) FmmFree();                        /* per-monitor DIBs match the old topology */
        if (g_bVisible) {
            SetTimer(g_hMsgWnd, TM_DISPDEB, 400, NULL);
            return 0;
        }
        GpuRearm(1);                                  /* a driver reset or update arrives as a display change */
        PostMessageW(hWnd, WM_APP_WARM, 0, 0);        /* rebuild monitor slots / fonts when idle */
        return 0;
    }
    if (msg == WM_WTSSESSION_CHANGE &&                /* the session was locked or switched away:
                                                         the frame cache is resident screen content */
        (wp == WTS_SESSION_LOCK || wp == WTS_CONSOLE_DISCONNECT || wp == WTS_REMOTE_DISCONNECT)) {
        FsFrameFree();
        SnapFreeAll();                                /* Build 4.12: snapshots are resident screen content too */
        return 0;
    }
    if (msg == WM_WTSSESSION_CHANGE &&
        (wp == WTS_SESSION_UNLOCK || wp == WTS_CONSOLE_CONNECT || wp == WTS_REMOTE_CONNECT)) {
        GpuRearm(1);
        return 0;
    }
    if (msg == WM_INPUT_DEVICE_CHANGE) {
        if (wp == GIDC_REMOVAL || wp == GIDC_ARRIVAL)
            GamepadDeviceRemove((HANDLE)lp); /* also flush a recycled handle on arrival */
        return 0;
    }
    if (msg == WM_INPUT) {                            /* DefWindowProc releases the raw-input buffer behind the call */
        RawInputMsg((HRAWINPUT)lp);
        return DefWindowProcW(hWnd, msg, wp, lp);
    }
    if (msg == WM_POWERBROADCAST && wp == PBT_APMSUSPEND) { FsFrameFree(); SnapFreeAll(); return TRUE; }
    if (msg == WM_POWERBROADCAST && wp == PBT_APMRESUMEAUTOMATIC) { GpuRearm(1); return TRUE; }
    if (msg == WM_THEMECHANGED || msg == WM_SYSCOLORCHANGE || msg == WM_DWMCOLORIZATIONCOLORCHANGED) { g_themeDirty = 1; return 0; }
    switch (msg) {
    case WM_APP_TRAY:
        if (lp == WM_LBUTTONDBLCLK) {
            TrayCancelClick();
            s_trayIgnoreLeftUp = 1;      /* Win32 sends WM_LBUTTONUP after WM_LBUTTONDBLCLK */
            PostMessageW(hWnd, WM_COMMAND, MAKEWPARAM(ID_OPEN, 0), 0);
            return 0;
        }
        if (lp == WM_LBUTTONUP) {
            UINT delay;
            if (s_trayIgnoreLeftUp) { s_trayIgnoreLeftUp = 0; return 0; }
            if (!GetCursorPos(&s_trayClickPt)) return 0;
            s_trayClickPending = 1;
            delay = GetDoubleClickTime();
            if (!delay) delay = 1;
            /* Windows measures the double-click interval between clicks: start at this UP,
               not at DOWN (a long first press must not consume the user's double-click window).
               Do not enter TrackPopupMenu yet: the next Shell callback may be DBLCLK. */
            if (!SetTimer(hWnd, TM_TRAYCLICK, delay, NULL)) {
                s_trayClickPending = 0;
                /* Without a timer we cannot distinguish single from double click: prefer the
                   default Open action rather than opening a menu that pre-empts the second click. */
                PostMessageW(hWnd, WM_COMMAND, MAKEWPARAM(ID_OPEN, 0), 0);
            }
            return 0;
        }
        if (lp == WM_RBUTTONUP) {
            POINT pt;
            TrayCancelClick();
            s_trayIgnoreLeftUp = 0;
            if (GetCursorPos(&pt)) TrayShowMenu(hWnd, &pt);
        }
        return 0;
    case WM_APP_HOTKEY: ShowSwitcher((int)wp, (int)lp); return 0;
    case WM_APP_HIDE:
        if (wp == 0 && g_hkMenu) { EndMenu(); return 0; }
        HideSwitcher((int)wp);
        return 0;
    case WM_APP_ACTION:
        if (g_bVisible) {
            int act = (int)wp;
            if (act == ACT_MOVE_MON) {
                /* Keyboard F7: destination is the overlay that lists the selected tile. */
                int i, j;
                s_tileMenuMon = NULL;
                if (!g_cfg.onlyOnThisMonitor && g_iSelected >= 0 && g_iSelected < g_cTile) {
                    for (i = 0; i < g_cOv && !s_tileMenuMon; i++)
                        for (j = 0; j < g_ov[i].cnt; j++)
                            if (g_ov[i].list[j] == g_iSelected) {
                                s_tileMenuMon = g_ov[i].hMon;
                                break;
                            }
                    if (!s_tileMenuMon && g_cMon > 0) {
                        int am = (g_iActiveMon >= 0 && g_iActiveMon < g_cMon) ? g_iActiveMon : 0;
                        s_tileMenuMon = g_mons[am].hMon;
                    }
                    if (s_tileMenuMon && g_win[g_tile[g_iSelected]].hMon == s_tileMenuMon)
                        s_tileMenuMon = NULL;
                }
                if (!s_tileMenuMon) return 0;
            }
            ActionOnTile(g_iSelected, act);
        }
        return 0;
    case WM_APP_JUMP:
        if (g_bVisible && (int)wp < g_cTile) { g_iSelected = (int)wp; HideSwitcher(1); }
        else HideSwitcher(0);
        return 0;
    case WM_APP_REFRESH:
        ForceRefresh();                               /* F5, unpublished: rebuild and repaint everything */
        RefreshList();                                /* and enumerate the windows again */
        return 0;
    case WM_APP_SHOWEXCL:                             /* Build 4.35: Shift toggled — refilter tiles */
        if (g_bVisible) {
            int prev[MAX_WINDOWS], prevCnt = g_cTile, i;
            int prevSel = g_iSelected;
            HWND keep = (prevSel >= 0 && prevSel < g_cTile) ? g_win[g_tile[prevSel]].hwnd : NULL;
            for (i = 0; i < prevCnt; i++) prev[i] = g_tile[i];
            RebuildTiles();
            if (TilesUnchanged(prev, prevCnt)) {
                g_iSelected = prevSel;                /* Build 4.36: nothing revealed or hidden
                                                         (no excluded windows) — no relayout, no
                                                         repaint, no DWM thumbnail pass at all */
                return 0;
            }
            g_iSelected = -1;
            if (keep) {
                for (i = 0; i < g_cTile; i++)
                    if (g_win[g_tile[i]].hwnd == keep) { g_iSelected = i; break; }
            }
            if (g_iSelected < 0) g_iSelected = g_cTile ? 0 : -1;
            RelayoutAll();
            PanelEnsureVisible(g_iSelected);          /* Build 4.36: a scrollbar session follows the
                                                         selection, like search and reconcile do —
                                                         revealed tiles outside the viewport could
                                                         not be seen before */
        }
        return 0;
    case WM_APP_UPDATEDONE:
        UpdNoteCheckDone((int)lp == 1);
        if (g_hPrefs) PrefsShowLastCheck(g_hPrefs);   /* the Settings dialog is open: show the new stamp now */
        if (g_szUpdResult[0]) {
            WCHAR b[512];
            /* The updater has already expanded any version into g_szUpdResult. Treat that
               buffer as display data, never as a second format string: ProductVersion is
               embedded in the downloaded PE and is not a trusted format template. */
            wnsprintfW(b, 512, L"%s", Tr(g_szUpdResult));
            if ((int)wp == 2) TaskInfo(g_hPrefs, b);   /* g_hPrefs if Settings is open, else NULL → active monitor */
            else if (g_szUpdVer[0]) TrayBalloon(b, APP_NAME);   /* auto: only real news surfaces */
        }
        return 0;
    case WM_APP_PREPAINT:
        InterlockedExchange(&g_prePaintQ, 0);         /* a burst of collector updates repaints once */
        PrePaintIdle();
        return 0;
    case WM_APP_FMM:
        if (wp == 1) FmmShow();
        else if (wp == 2) {
            InterlockedExchange(&s_fmmMoveQueued, 0);
            FmmTrackTick();                           /* one coalesced latest-cursor update */
        }
        else if (wp == 3) FmmWheel((int)lp);          /* hook-delivered wheel: the circle resizes live */
        else if (wp == 4) {                           /* pre-warm: device, windows, surfaces; nothing shown */
            if (!g_bFmmOn && !g_cFmm && FmmEnsure()) {
                s_fmmMoveQpc = 0;                     /* first follow after show is not throttled by a stale stamp */
                SetTimer(hWnd, TM_FMMFREE, !g_fmm[0].d2dOn &&
                         FmmTotalBytes() > FMM_TEXTURE_KEEP ? 3000 : FMM_IDLE_MS, NULL);
            }
        }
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
            /* same strip state and TilesUnchanged? then typing costs one band + the moved
               selection per overlay instead of a full relayout with its ComputeLayout,
               SetWindowPos pair, full repaint and DWM thumbnail pass */
            same = stripWas && g_hkSearch && TilesUnchanged(prev, prevCnt);
            g_iSelected = g_cTile ? 0 : -1;
            g_iHot = -1; g_bHotX = 0;
            if (!same) { RelayoutAll(); PanelEnsureVisible(g_iSelected); return 0; }
            /* selection state to refresh: the old and the new selected tile when it moved, and
               the tile whose hover highlight is being cleared. When the selection already sat
               on tile 0 (the common case while typing) no tile is touched at all. */
            if (oldSel != g_iSelected) { ps[np++] = oldSel; ps[np++] = g_iSelected; }
            if (oldHot >= 0) ps[np++] = oldHot;
            np = DedupPos(ps, np);
            EnterCriticalSection(&g_csWin);
            /* changed selection tiles and the search band only */
            if (np) RepaintTiles(ps, np);
            for (k = 0; k < g_cOv; k++) {
                RECT band;
                if (PanelUseD2D()) PaintBandD2D(&g_ov[k], &band);
                else RenderSearchBand(&g_ov[k], &band);
                BltOverlay(&g_ov[k], &band, 0);
            }
            LeaveCriticalSection(&g_csWin);
        }
        return 0;
    case WM_APP_RECONCILE:
        InterlockedExchange(&g_reconQ, 0);            /* a burst of WinEvents reconciles once */
        if (g_bVisible && !g_hkMenu) RefreshList();
        return 0;
    case WM_APP_DRAGUP: {                             /* Build 4.10: the LL hook saw the drag's
                                                         physical release; the panel's own
                                                         WM_LBUTTONUP may already have dropped */
        POINT dp = { (LONG)(UINT)wp, (LONG)(UINT)lp };
        InterlockedExchange(&s_dragUpQ, 0);
        DragDropFinish(dp);
        return 0;
    }
    case WM_APP_RENDERERFALLBACK:
        s_panelGpuRelayoutPending = 0;
        PanelGpuRebuildFallbackHosts();
        return 0;
    case WM_APP_ASYNC: {
        int chg = 0;
        if (g_bShuttingDown) return 0;
        if (wp & 2) {                                 /* the window set may have changed: snapshot it on this thread */
            chg = FastCollect();
            SetEvent(g_hColWake);                     /* and let the collector complete the new entries */
            if (!g_bVisible) PrePaintIdle();          /* ALT-down: the chrome is painted off-screen while
                                                         Alt travels to Tab; the show only presents it */
        }
        if (!g_bVisible) {
            if (wp & 1) RequestPrePaint();            /* the collector fetched icons/titles since the
                                                         pre-paint: refresh the stamped frame once */
            return 0;
        }
        if (g_szSearch[0] || chg) {                   /* a retitle under a search, or a real new/quit window: re-filter */
            int prev[MAX_WINDOWS], prevCnt = g_cTile, i, same;
            for (i = 0; i < g_cTile; i++) prev[i] = g_tile[i];
            RebuildTiles();
            same = g_szSearch[0] && !chg && TilesUnchanged(prev, prevCnt);
            if (g_iSelected >= g_cTile) g_iSelected = g_cTile ? g_cTile - 1 : -1;
            if (!same) { RelayoutAll(); PanelEnsureVisible(g_iSelected); return 0; }
        }
        RepaintDirtyTiles();                          /* one blit per overlay for all dirty tiles */
        return 0;
    }
    case WM_TIMER:
        if (wp == TM_GPU_PRESENT_RETRY) {
            KillTimer(hWnd, TM_GPU_PRESENT_RETRY);
            if (s_panelGpuHostsPending && s_panelGpuOff) {
                s_panelGpuRelayoutPending = 0;
                PanelGpuRebuildFallbackHosts();
            } else PanelGpuPresentPending(1);
        } else if (wp == TM_TOOLTIPS) {
            TooltipUpdateTick();
        } else if (wp == TM_TRAYCLICK) {
            POINT pt = s_trayClickPt;
            KillTimer(hWnd, TM_TRAYCLICK);
            if (s_trayClickPending) {
                s_trayClickPending = 0;
                TrayShowMenu(hWnd, &pt);
            }
        } else if (wp == TM_POLL) {
            if (g_bVisible && !g_hkMenu) {
                if (g_bAltShown && (!AltPhysicallyDown() || !g_hkAlt)) {
                    g_hkAlt = 0; g_hkAltMask = 0;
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
            EnsureMonitorTopology();                      /* WM_DISPLAYCHANGE armed this timer with
                                                             g_monDirty set; a WarmUp/PrePaintIdle that
                                                             ran meanwhile already refreshed the table */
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
            SnapFreeAll();                            /* Build 4.12: the snapshots show it too */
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
            LARGE_INTEGER now;
            QueryPerformanceCounter(&now);
            if (!s_fmmHrArmed || now.QuadPart - s_fmmHrLast >= s_fmmPeriod * 3)
                FmmTrackTick();                       /* reliable path: msg window always pumps */
        } else if (wp == TM_SHAKEARM) {
            ShakeArmTick();                           /* arm the shake detector on input silence */
        } else if (wp == TM_GAMEPAD) {
            if (s_gpDir && g_bVisible && (LONG)(GetTickCount() - s_gpTick) < 300)
                GamepadNav(s_gpDir);                  /* stick / D-pad auto-repeat; a device that stopped
                                                         sending reports releases the direction */
            else { s_gpDir = 0; KillTimer(hWnd, TM_GAMEPAD); }
        } else if (wp == TM_PREPAINT) {
            KillTimer(hWnd, TM_PREPAINT);
            if (!g_bVisible && !g_bShuttingDown) {
                /* Tab never came: return the panel surfaces to the post-hide GDI pool state.
                   GPU swapchains are NOT freed here any more — the paint stamp keeps them
                   reusable and PanelGpuAge returns them after the idle timeout. */
                int i;
                for (i = 0; i < MAX_MONITORS; i++)
                    FreeBackbuffer(&g_ov[i], 0);
                g_preValid = 0;
            }
        } else if (wp == TM_WATCHDOG) {
            DibPoolAge(0);                            /* stale free surfaces go back to the system */
            PanelGpuAge();                            /* Build 4.04: idle warm swapchains go back to the GPU */
            IdleRetryAge();                           /* one deferred GPU retry per idle spell */
            AltWatchdog();
        } else if (wp == TM_SCROLL) {
            ScrollAnimTick();                         /* Build 4.09: the wheel glide's next step */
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
            if (!g_cfg.paused) {
                /* Build 4.08: resuming forgives the pause period. The hook keeps the Alt
                   ledger truthful while paused (see LLKeyboardProc), so this normally finds
                   an exact match; if Windows silently removed the hook during the pause the
                   watchdog below reinstalls it within one tick, and a genuinely lost
                   keystroke surfaces ONCE — the fault now auto-clears in AltWatchdog. */
                int phys = (AltSidePhysicallyDown(VK_LMENU) ? 1 : 0) |
                           (AltSidePhysicallyDown(VK_RMENU) ? 2 : 0);
                g_hkAltMask = phys;
                g_hkAlt = phys != 0;
                g_hkAteUp = 0; g_hkAteVk = 0;         /* a chord caught mid-flight ends here */
                g_altMiss = 0;
            }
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
        UpdSetNotifyWindow(NULL);         /* a late updater result must not target a dying HWND */
        if (s_wtsRegistered) {
            WTSUnRegisterSessionNotification(hWnd);
            s_wtsRegistered = 0;
        }
        UninstallHook();                  /* unhook on this same thread — no orphan worker */
        g_bShakeArm = 0; MouseHookUpdate(); /* the shake detector's mouse hook goes too */
        FmmRawSync();                     /* findMouse is moot now: the keyboard sink is released */
        StopCollector();
        GamepadShutdown();
        if (s_rawLargeBuf) {
            HeapFree(GetProcessHeap(), 0, s_rawLargeBuf);
            s_rawLargeBuf = NULL; s_rawLargeCap = 0;
        }
        FmmHide();
        FmmFree();
        HideSwitcher(0);
        DestroyOverlayWindows();          /* also unregisters the thumbnails */
        D2dShutdown();                    /* after the per-overlay targets */
        GdiSharedShutdown();              /* shared HFONT/HPEN cache */
        FsFrameFree();
        SnapFreeAll();                    /* Build 4.12: snapshot DIBs go back before the pool empties */
        DibPoolAge(1);                    /* every pooled surface is free by now: the pool empties */
        FreeWinCache();                   /* the grown window cache and scratch buffers */
        DeleteTheme();
        TrayRemove();
        /* StopCollector has a bounded wait. If a shell call outlived it, the worker still
           needs g_csWin once to observe g_win == NULL and dispose its fetched icon results.
           The process reclaims this tiny synchronization object at exit; deleting it here
           would turn a slow shutdown into a use-after-delete in the detached worker. */
        if (!s_colDetached) DeleteCriticalSection(&g_csWin);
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

/* ---- /timing: benchmark of the real paths, also the PGO training run of the CI ----
   Opens the panel over TIMING_WINDOWS test windows, cycles, searches and closes it, once with GDI
   and once with Direct2D (software D2D is allowed here only, so a runner without a GPU still
   trains that code). No installed hook, tray, updater or INI writes (TimingTrain calls the hook
   procedures directly). Writes 4Tab-timing.txt. */
#define TIMING_WINDOWS 24
#define TIMING_ROUNDS  40
#define TIMING_SPOTS   8
#define TIMING_DIALOGS 6

static void TimingPump(void)
{
    MSG m;
    while (PeekMessageW(&m, NULL, 0, 0, PM_REMOVE)) { TranslateMessage(&m); DispatchMessageW(&m); }
}

static int __cdecl TimingCompare(const void* a, const void* b)
{
    double d = *(const double*)a - *(const double*)b;
    return d < 0 ? -1 : d > 0;
}

static void TimingLine(HANDLE out, const char* name, double* v, int n)
{
    char line[160];
    DWORD done;
    int med, p95;
    if (n <= 0) return;
    qsort(v, (size_t)n, sizeof(v[0]), TimingCompare);
    med = (int)(v[n >> 1] * 1000.0);
    p95 = (int)(v[n * 95 / 100] * 1000.0);
    wsprintfA(line, "  %-28s median %6d us   p95 %6d us\r\n", name, med, p95);
    WriteFile(out, line, (DWORD)lstrlenA(line), &done, NULL);
}

static double TimingSince(LARGE_INTEGER* from)
{
    LARGE_INTEGER now;
    double ms;
    QueryPerformanceCounter(&now);
    ms = (double)(now.QuadPart - from->QuadPart) * 1000.0 / (double)g_perfQpf.QuadPart;
    *from = now;
    return ms;
}

/* The second half of /timing: what the measured loops above never reach, so PGO does not treat it
   as cold code. The real collector thread (titles, icons, virtual desktops, audio), a list long
   enough to scroll, keys through the keyboard hook's own procedure (no hook is installed), hover
   and wheel, the switch to the chosen window and the mouse hook of Find My Mouse. It runs after
   the other measurements, which stay comparable with earlier builds. */
#define TIMING_EXTRA  72
#define TIMING_TRAINS 3

static void TimingWait(DWORD ms)                      /* pumps, so the collector's messages are answered */
{
    const DWORD t0 = GetTickCount();
    DWORD gone = 0;
    while (gone < ms) {
        MsgWaitForMultipleObjects(0, NULL, FALSE, ms - gone, QS_ALLINPUT);
        TimingPump();
        gone = GetTickCount() - t0;
    }
}

static void TimingKey(UINT vk)
{
    KBDLLHOOKSTRUCT k = { 0 };
    k.vkCode = vk;
    LLKeyboardProc(HC_ACTION, WM_KEYDOWN, (LPARAM)&k);
    k.flags = LLKHF_UP;
    LLKeyboardProc(HC_ACTION, WM_KEYUP, (LPARAM)&k);
}

static void TimingTrain(HANDLE out, LPCWSTR className)
{
    static const UINT keys[] = { VK_RIGHT, VK_DOWN, VK_LEFT, VK_UP, VK_NEXT, VK_PRIOR, VK_END, VK_HOME, 'T', VK_BACK, 'Z', VK_BACK };
    static double key[TIMING_TRAINS * ARRAYSIZE(keys)], mouse[TIMING_TRAINS], sw[TIMING_TRAINS];
    HWND win[TIMING_EXTRA];
    WCHAR title[64];
    LARGE_INTEGER t;
    int i, k, nKey = 0, nDone = 0;

    for (i = 0; i < TIMING_EXTRA; i++) {
        wsprintfW(title, L"4Tab timing extra %02d", i + 1);
        win[i] = CreateWindowExW(0, className, title, WS_OVERLAPPEDWINDOW, 60 + (i % 12) * 24, 60 + (i % 12) * 18,
                                 480, 320, NULL, NULL, g_hInst, NULL);
        if (win[i]) ShowWindow(win[i], SW_SHOWNOACTIVATE);
    }
    TimingPump();
    if (!g_hColThread) { InterlockedExchange(&g_bRun, 1); StartCollector(); }
    for (k = 0; k < TIMING_TRAINS; k++) {
        TimingKey('A');                               /* the hook's everyday path: panel closed, not ours */
        s_collectTick = 0;
        ShowSwitcher(0, 2);
        TimingPump();
        if (!g_bVisible) continue;
        EnterCriticalSection(&g_csWin);               /* give the collector a full pass to do */
        for (i = 0; i < g_cWin; i++) { g_win[i].haveIcon = 0; g_win[i].dirty = 1; }
        LeaveCriticalSection(&g_csWin);
        InterlockedIncrement(&g_colGen);
        if (g_hColWake) SetEvent(g_hColWake);
        TimingWait(600);                              /* long enough for the visible-panel audio tick */
        for (i = 0; i < (int)ARRAYSIZE(keys) && g_bVisible; i++) {
            QueryPerformanceCounter(&t);
            TimingKey(keys[i]);
            TimingPump();
            key[nKey++] = TimingSince(&t);
        }
        if (g_bVisible && g_cOv) {
            const HWND h = g_ov[0].hFront;
            RECT rc;
            GetClientRect(h, &rc);
            QueryPerformanceCounter(&t);
            for (i = 0; i < 48; i++) {
                POINT pt = { rc.right * (i % 12) / 12 + 8, rc.bottom * (i / 12) / 4 + 40 };
                SendMessageW(h, WM_MOUSEMOVE, 0, MAKELPARAM(pt.x, pt.y));
                if (!(i % 12)) {
                    ClientToScreen(h, &pt);
                    SendMessageW(h, WM_MOUSEWHEEL, MAKEWPARAM(0, -WHEEL_DELTA), MAKELPARAM(pt.x, pt.y));
                }
                TimingPump();
            }
            mouse[nDone] = TimingSince(&t);
        }
        TimingWait(200);                              /* let the scroll glide finish */
        QueryPerformanceCounter(&t);
        HideSwitcher(1);                              /* close AND switch, the Alt release */
        sw[nDone++] = TimingSince(&t);
        TimingPump();
        FmmShow();
        for (i = 0; i < 12 && g_bFmmOn; i++) {
            MSLLHOOKSTRUCT m = { 0 };
            m.pt.x = 200 + i * 40; m.pt.y = 200 + i * 20;
            FmmMouseProc(HC_ACTION, WM_MOUSEMOVE, (LPARAM)&m);
            TimingWait(10);
        }
        FmmHide();
        TimingPump();
    }
    StopCollector();
    if (!g_hColThread) InterlockedExchange(&g_bRun, 1);   /* joined: the next round starts it again */
    TimingPump();
    TimingLine(out, "key on a long list", key, nKey);
    TimingLine(out, "48 mouse moves and wheel", mouse, nDone);
    TimingLine(out, "close and switch", sw, nDone);
    for (i = 0; i < TIMING_EXTRA; i++)
        if (win[i]) DestroyWindow(win[i]);
    TimingPump();
}

static int TimingRun(int quiet)
{
    static double collect[TIMING_ROUNDS], cold[TIMING_ROUNDS], warm[TIMING_ROUNDS], cycle[TIMING_ROUNDS * 8],
                  search[TIMING_ROUNDS], hide[TIMING_ROUNDS], prep[TIMING_ROUNDS], spot[TIMING_SPOTS * 16],
                  dlg[TIMING_DIALOGS], dlgMake[TIMING_DIALOGS], dlgInit[TIMING_DIALOGS], dlgShow[TIMING_DIALOGS], dlgApply[TIMING_DIALOGS];
    HWND win[TIMING_WINDOWS];
    WCHAR path[MAX_PATH];
    char line[160];
    HANDLE out;
    DWORD done;
    LARGE_INTEGER t;
    WNDCLASSW wc = { 0 };
    int i, k, pass, nc, nc2;

    wsprintfW(path, L"%s\\4Tab-timing.txt", g_szExeDir);
    out = CreateFileW(path, GENERIC_WRITE, FILE_SHARE_READ, NULL, CREATE_ALWAYS, 0, NULL);
    if (out == INVALID_HANDLE_VALUE) return 1;

    wc.lpfnWndProc = DefWindowProcW;
    wc.hInstance = g_hInst;
    wc.hbrBackground = (HBRUSH)(COLOR_HIGHLIGHT + 1);
    wc.lpszClassName = L"4TabTiming";
    RegisterClassW(&wc);
    for (i = 0; i < TIMING_WINDOWS; i++) {
        wsprintfW(path, L"4Tab timing window %02d", i + 1);
        win[i] = CreateWindowExW(0, wc.lpszClassName, path, WS_OVERLAPPEDWINDOW, 40 + i * 20, 40 + i * 14,
                                 480, 320, NULL, NULL, g_hInst, NULL);
        if (win[i]) ShowWindow(win[i], SW_SHOWNOACTIVATE);
    }
    TimingPump();
    D2dAllowSoftware();
    g_cfg.findMouse = 1;
    g_cfg.updates = 0;

    for (pass = 0; pass < 2; pass++) {
        g_cfg.fmmD2D = pass;
        FmmRendererReset();
        TimingPump();
        nc = 0;
        ZeroMemory(s_timedTicks, sizeof(s_timedTicks));
        ZeroMemory(s_timedCalls, sizeof(s_timedCalls));
        for (k = 0; k < TIMING_ROUNDS; k++) {
            QueryPerformanceCounter(&t);
            FastCollect();
            collect[k] = TimingSince(&t);
            g_preValid = 0;                           /* nothing pre-painted: the worst first frame */
            GpuStampInvalidateAll();
            s_collectTick = 0;                        /* a cold show re-collects: keep this metric
                                                         measuring the same thing across builds */
            ShowSwitcher(0, 2);
            cold[k] = TimingSince(&t);
            TimingPump();
            QueryPerformanceCounter(&t);
            for (i = 0; i < 8 && g_bVisible && g_cTile; i++) {
                SetSel((g_iSelected + 1) % g_cTile);
                TimingPump();
                cycle[nc++] = TimingSince(&t);
            }
            SendMessageW(g_hMsgWnd, WM_APP_SEARCH, L'0', 0);
            SendMessageW(g_hMsgWnd, WM_APP_SEARCH, VK_BACK, 0);
            TimingPump();
            search[k] = TimingSince(&t);
            HideSwitcher(0);
            hide[k] = TimingSince(&t);
            TimingPump();
            QueryPerformanceCounter(&t);
            s_collectTick = 0;                        /* same rule as the cold show: open again measures
                                                         a re-collecting show, comparable across builds */
            ShowSwitcher(0, 2);                       /* again, over what the last session left */
            warm[k] = TimingSince(&t);
            HideSwitcher(0);
            TimingPump();
        }
        wsprintfA(line, "4Tab %d windows listed, %s\r\n", g_cWin,
                  PanelUseGpuD2D() ? "Direct2D GPU panel" : PanelUseD2D() ? "Direct2D DC" : "GDI");
        WriteFile(out, line, (DWORD)lstrlenA(line), &done, NULL);
        {                                             /* totals of the loop above, per call */
            static const char* const part[TIMED_DLGINIT] = { "window filter", "chrome paint", "GDI window shape", "thumbnails", "DWM cloak query", "EnumWindows + filter" };
            double part_us[TIMED_DLGINIT];
            int part_n[TIMED_DLGINIT];
            for (i = 0; i < TIMED_DLGINIT; i++) {
                part_n[i] = s_timedCalls[i];
                part_us[i] = part_n[i] ? (double)s_timedTicks[i] * 1000000.0 / (double)g_perfQpf.QuadPart / part_n[i] : 0.0;
            }
            for (i = 0; i < TIMED_DLGINIT; i++) {
                wsprintfA(line, "  part: %-22s %6d us  x %d calls\r\n", part[i], (int)part_us[i], part_n[i]);
                WriteFile(out, line, (DWORD)lstrlenA(line), &done, NULL);
            }
        }
        for (k = 0; k < TIMING_ROUNDS; k++) {         /* Alt held first, then Tab */
            g_preValid = 0;
            GpuStampInvalidateAll();
            FastCollect();                            /* Build 4.36: the real Alt-down collects before the
                                                         prepaint (WM_APP_ASYNC wp=2); its time rides the
                                                         Alt travel, exactly like the unmeasured prepaint */
            PrePaintIdle();
            QueryPerformanceCounter(&t);
            ShowSwitcher(0, 2);
            prep[k] = TimingSince(&t);
            HideSwitcher(0);
            TimingPump();
        }
        nc2 = 0;
        for (k = 0; k < TIMING_SPOTS; k++) {          /* Find My Mouse: show, follow, resize, hide */
            POINT pt;
            FmmShow();
            TimingPump();
            QueryPerformanceCounter(&t);
            for (i = 0; i < 16 && g_bFmmOn; i++) {
                pt.x = 200 + i * 40; pt.y = 200 + i * 20;
                FmmUpdate(pt, g_rFmm > 0 ? g_rFmm : 100);
                if (i == 8) FmmWheel(k & 1 ? WHEEL_DELTA : -WHEEL_DELTA);
                TimingPump();
                spot[nc2++] = TimingSince(&t);
            }
            FmmHide();
            TimingPump();
        }
        for (k = 0; k < TIMING_DIALOGS; k++) {        /* Settings: open and apply unchanged; About */
            HWND dh;
            LARGE_INTEGER part;
            QueryPerformanceCounter(&t);
            part = t;
            dlgMake[k] = dlgInit[k] = dlgShow[k] = dlgApply[k] = 0.0;
            s_timedTicks[TIMED_DLGINIT] = 0;
            dh = CreateDialogParamW(g_hInst, MAKEINTRESOURCEW(IDD_PREFERENCES), NULL, PrefsProc, 0);
            if (dh) {
                dlgMake[k] = TimingSince(&part);      /* controls created, WM_INITDIALOG done */
                dlgInit[k] = (double)s_timedTicks[TIMED_DLGINIT] * 1000000.0 / (double)g_perfQpf.QuadPart;
                TimingPump();
                dlgShow[k] = TimingSince(&part);      /* shown, painted, raised */
                SendMessageW(dh, WM_COMMAND, IDC_PREF_APPLY, 0);
                TimingPump();
                dlgApply[k] = TimingSince(&part);
                DestroyWindow(dh);
            }
            dlg[k] = TimingSince(&t);
            dh = CreateDialogParamW(g_hInst, MAKEINTRESOURCEW(IDD_ABOUTBOX), NULL, AboutProc, 0);
            if (dh) { TimingPump(); DestroyWindow(dh); }
            TimingPump();
        }
        TimingLine(out, "collect windows", collect, TIMING_ROUNDS);
        TimingLine(out, "open, nothing pre-painted", cold, TIMING_ROUNDS);
        TimingLine(out, "open again", warm, TIMING_ROUNDS);
        TimingLine(out, "open after Alt pre-paint", prep, TIMING_ROUNDS);
        TimingLine(out, "move selection", cycle, nc);
        TimingLine(out, "type and erase a letter", search, TIMING_ROUNDS);
        TimingLine(out, "close", hide, TIMING_ROUNDS);
        TimingLine(out, "find my mouse: follow", spot, nc2);
        TimingLine(out, "settings open and apply", dlg, TIMING_DIALOGS);
        TimingLine(out, "  settings: create", dlgMake, TIMING_DIALOGS);
        TimingLine(out, "    of it, init code", dlgInit, TIMING_DIALOGS);
        TimingLine(out, "  settings: first paint", dlgShow, TIMING_DIALOGS);
        TimingLine(out, "  settings: apply", dlgApply, TIMING_DIALOGS);
    }
    for (pass = 0; pass < 2; pass++) {                /* after every measurement: nothing above changes */
        const char* name = pass ? "training, Direct2D\r\n" : "training, GDI\r\n";
        g_cfg.fmmD2D = pass;
        FmmRendererReset();
        TimingPump();
        WriteFile(out, name, (DWORD)lstrlenA(name), &done, NULL);
        TimingTrain(out, wc.lpszClassName);
    }
    CloseHandle(out);
    DestroyOverlayWindows();
    for (i = 0; i < TIMING_WINDOWS; i++)
        if (win[i]) DestroyWindow(win[i]);
    if (!quiet) {
        wsprintfW(path, L"%s\\4Tab-timing.txt", g_szExeDir);
        ShellExecuteW(NULL, L"open", path, NULL, NULL, SW_SHOWNORMAL);
    }
    return 0;
}

int WINAPI wWinMain(HINSTANCE hi, HINSTANCE hp, LPWSTR cmd, int show)
{
    HANDLE mx = NULL;
    MSG msg = { 0 };                                  /* wParam 0 if GetMessage ever fails (-1) */
    int updated = cmd && wcsstr(cmd, L"/updated") != NULL;   /* relaunched by the previous build after an update */
    (void)hp; (void)show;
    {
        /* first thing: every later LoadLibrary and delay-load resolves from System32 only, never
           from the folder 4Tab.exe was dropped in (Downloads, a USB stick) */
        typedef BOOL (WINAPI *PFN_SetDllDirs)(DWORD);
        PFN_SetDllDirs f = (PFN_SetDllDirs)GetProcAddress(GetModuleHandleW(L"kernel32.dll"), "SetDefaultDllDirectories");
        if (f) f(0x800 /* LOAD_LIBRARY_SEARCH_SYSTEM32 */);
    }
    g_hInst = hi;
    g_bTiming = cmd && StrStrIW(cmd, L"/timing") != NULL;
    g_dwPid = GetCurrentProcessId();

    if (!g_bTiming) {                             /* a benchmark runs beside the resident instance */
        /* per session: hooks, tray and windows never cross sessions, so neither does the
           instance. Fail closed rather than risk running two switchers. */
        mx = CreateMutexW(NULL, TRUE, L"Local\\4Tab_SingleInstance");
        if (!mx) return 0;
        if (GetLastError() == ERROR_ALREADY_EXISTS) {
            /* A normal second launch is intentionally silent. Only the updater's hand-off waits
               for the old process to release its ownership before taking over. */
            DWORD w = updated ? WaitForSingleObject(mx, 5000) : WAIT_TIMEOUT;
            if (w != WAIT_OBJECT_0 && w != WAIT_ABANDONED) { CloseHandle(mx); return 0; }
        }

    }
    {
        INITCOMMONCONTROLSEX icc = { sizeof(icc), ICC_WIN95_CLASSES | ICC_STANDARD_CLASSES };
        InitCommonControlsEx(&icc);                   /* tooltips, TaskDialog, combo — before any UI */
    }

    if (!g_bTiming) UpdApplyStaged();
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
    pIsHungAppWindow = (PFN_IsHungAppWindow)GetProcAddress(GetModuleHandleW(L"user32.dll"), "IsHungAppWindow");
    pGetAumidProc = (PFN_GetAppUserModelId)GetProcAddress(GetModuleHandleW(L"kernel32.dll"), "GetApplicationUserModelId");
    {
        g_hShcore = LoadLibraryExW(L"shcore.dll", NULL, 0x800 /* LOAD_LIBRARY_SEARCH_SYSTEM32: never the app folder */);
        pGetDpiMon = g_hShcore ? (PFN_GetDpiForMon)GetProcAddress(g_hShcore, "GetDpiForMonitor") : NULL;   /* NULL before 8.1: MonitorDpi falls back */
    }

    BuildIniPath(); LoadSettings(); LangReload();
    QueryPerformanceFrequency(&g_perfQpf);            /* µs chronometer: one read, and BEFORE the raw-input
                                                         sinks below — FmmRawMouseMsg thresholds on QPF, so
                                                         a WM_INPUT delivered between RegisterRawInputDevices
                                                         and this call used to see 0 and ran every tick */
    /* reconcile Run + StartupApproved with the INI preference (Task Manager may have disabled us) */
    if (!g_bTiming && g_cfg.startWithWindows != IsAutostart())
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
            if (!i) {
                w.style = CS_DBLCLKS;             /* Shell tray double-clicks arrive as WM_LBUTTONDBLCLK */
                w.hIcon = LoadIconW(hi, MAKEINTRESOURCEW(IDI_4TAB));   /* class icon: only the message window ever shows one */
            }
            RegisterClassExW(&w);
        }
    }

    g_uTaskbarCreated = RegisterWindowMessageW(L"TaskbarCreated");
    /* TOP-LEVEL 1x1 off-screen (not HWND_MESSAGE: must receive TaskbarCreated / WM_SETTINGCHANGE).
       Size must never be 0x0: Windows refuses SetForegroundWindow on a zero-area window, which
       is exactly why tray dialogs and the first FMM session failed until Alt+Tab. */
    g_hMsgWnd = CreateWindowExW(WS_EX_TOOLWINDOW, APP_CLASS, APP_NAME, WS_POPUP,
        -32000, -32000, 1, 1, NULL, NULL, hi, NULL);
    if (!g_hMsgWnd) {
        /* This is the only post-initialisation early exit: release the GDI brush and the
           optional shcore.dll reference as well as the lock and single-instance mutex. */
        if (g_brKey) { DeleteObject(g_brKey); g_brKey = NULL; }
        if (g_hShcore) { FreeLibrary(g_hShcore); g_hShcore = NULL; pGetDpiMon = NULL; }
        FreeWinCache();                              /* EnsureWinCap ran before the HWND was created */
        DeleteCriticalSection(&g_csWin);
        if (mx) { ReleaseMutex(mx); CloseHandle(mx); }
        return 1;
    }
    if (g_bTiming) {
        WarmUp();
        return TimingRun(wcsstr(cmd, L"/quiet") != NULL);   /* a normal CRT exit writes the PGO counts */
    }
    /* Windows starts 4Tab again after an update reboot (when "restart apps" is on), for those
       without Start with Windows; the single-instance mutex absorbs having both. Not after a crash
       or a hang: a fault at start-up must not loop. */
    RegisterApplicationRestart(L"", RESTART_NO_CRASH | RESTART_NO_HANG);
    ShowWindow(g_hMsgWnd, SW_SHOWNOACTIVATE);         /* real HWND for FG / timers; stays off-screen */
    s_wtsRegistered = (BYTE)WTSRegisterSessionNotification(g_hMsgWnd, NOTIFY_FOR_THIS_SESSION); /* lock/switch → drop the frame cache */

    TrayAdd(); InstallHook(); StartCollector();
    GamepadRegister();                    /* RawInput sink: A opens the panel, D-pad/stick navigate */
    FmmRawSync();                         /* keyboard sink for Find My Mouse under an elevated foreground */
    ShakeTimerSync();                                /* polls input idleness to arm the shake detector, only when enabled */
    WarmUp();                                         /* sync: first Alt+Tab must not pay cold create */
    PostMessageW(g_hMsgWnd, WM_APP_WARM, 0, 0);       /* again after the queue settles / display ready */
    /* 4.17: fill the window cache now and let the collector classify it, so the first Alt-Tab
       is as filtered as the next ones. Waking the collector alone did nothing: it completes
       cached windows, it never adds them. */
    PostMessageW(g_hMsgWnd, WM_APP_ASYNC, 2, 0);
    UpdSetNotifyWindow(g_hMsgWnd);
    if (updated) {
        WCHAR b[320];                     /* the Tr() template can be long: clamp explicitly */
        wnsprintfW(b, 320, Tr(L"4Tab updated to %s."), APP_VERSION);
        TrayBalloon(b, APP_NAME);
    }
    if (!g_bPackaged && UpdAutoDue()) UpdStart(0);                    /* throttled background check */

    for (;;) {
        if (!s_fmmHrArmed) {                          /* the idle program: a plain blocking pump */
            if (GetMessageW(&msg, NULL, 0, 0) <= 0) break;
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
            continue;
        }
        /* the spotlight's zoom is running: wake for its frame clock or for input, whichever first */
        DWORD w = MsgWaitForMultipleObjectsEx(1, &s_fmmHr, INFINITE, QS_ALLINPUT, MWMO_INPUTAVAILABLE);
        if (w == WAIT_OBJECT_0) {
            FmmTrackTick();
            if (s_fmmHrArmed) FmmHrArm();             /* FmmHrStop ran if the zoom landed */
        } else if (w == WAIT_FAILED) FmmHrStop();
        int quit = 0;
        while (!quit && PeekMessageW(&msg, NULL, 0, 0, PM_REMOVE)) {
            if (msg.message == WM_QUIT) quit = 1;
            else { TranslateMessage(&msg); DispatchMessageW(&msg); }
        }
        if (quit) break;
    }
    if (s_fmmHr) CloseHandle(s_fmmHr);
    if (g_brKey) DeleteObject(g_brKey);                /* the window's WM_DESTROY already tore everything else down */
    if (g_hShcore) { FreeLibrary(g_hShcore); g_hShcore = NULL; pGetDpiMon = NULL; }
    if (mx) { ReleaseMutex(mx); CloseHandle(mx); }
    return (int)msg.wParam;
}
