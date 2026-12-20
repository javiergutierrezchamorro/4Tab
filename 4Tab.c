/* 4Tab — Build 2.02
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
   updater fails fast offline. Keys 1-9, mouse wheel, min/max/close/end-task.
   Build 1.66: full review pass. Win+Tab really opens the panel (it used to behave like a quick
   Alt+Tab tap) and no longer lets the Start menu pop up on the Win release; an applied update
   relaunches the new build at once instead of running the old image until the next start;
   stale DWM thumbnails no longer linger when a search matches nothing; Alt+F4 while the panel is
   open no longer closes the selected tile; Find My Mouse presents only its dirty rectangle and no
   longer takes a screen DC per frame; dead code, duplicate start-up work and no-op parameters gone.
   Build 1.70: the type-to-search filter accepts letters while Alt is still held — the flag that
   marks "Alt is down" used to exclude every key from the search branch, so in the natural
   Alt+Tab flow (panel up, Alt not released) only digits 1-9 did anything (window jump); the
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
   pass. */

#include "4Tab.h"
#include "4TabUpdate.h"
#include <commctrl.h>                /* tile tooltips: TOOLTIPS_CLASS, TTN_GETDISPINFO */
#include <math.h>                   /* sqrt: the spotlight's per-row circle extents */
#include <mmsystem.h>               /* timeBeginPeriod: full frame rate for the FMM zoom (LEAN_AND_MEAN drops it) */
#include <psapi.h>                   /* GetProcessMemoryInfo (PSAPI_VERSION=1): the tooltip's memory line */
#include <wtsapi32.h>                /* session lock / disconnect: the frame cache is dropped */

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
    DWORD modeW, modeH;                 /* desktop (registry) mode: the baseline the fullscreen
                                           classifier compares the live mode against */
    WCHAR dev[32];                      /* display device for EnumDisplaySettingsExW */
} MonInfo;

typedef struct {
    int light;
    COLORREF panel, tileSel, tileUnsel, stroke, text, textDim, accent, thumbStroke;
    HBRUSH bPanel, bSel, bUnsel, bClose, bThumb;
} Theme;

static HINSTANCE g_hInst;
static HWND      g_hMsgWnd;
static DWORD     g_dwPid;               /* our own process id, read once: CanBeTile runs for every window */
static Settings  g_cfg = { 0, 1, 1, 0, 0, 0, 0, 1, 0, 1, 1, 0, L"" };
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
static CACHEALIGN WinInfo g_win[MAX_WINDOWS];
static int       g_tile[MAX_WINDOWS];
static MonInfo   g_mons[MAX_MONITORS];
static Overlay   g_ov[MAX_MONITORS];
static WCHAR     g_szSearch[MAX_SEARCH];
static POINT     g_ptMouse;
static Theme     g_th;
static int       g_themeEpoch;          /* bumped by BuildTheme: pens tied to the epoch */
static int       g_sysLight, g_sysHc;   /* the system theme BuildTheme saw: a change is detected at every show */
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

/* Scale a design-pixel length by the monitor DPI. MulDiv's 64-bit intermediate is not needed:
   every input is bounded (<= ~500 dp, dpi <= 480), so one 32-bit imul plus a rounded division
   is exact — a single instruction sequence on x86, x64 and ARM64, no library call. */
#if defined(_MSC_VER) && !defined(__clang__)
#define SC_INLINE __forceinline
#else
#define SC_INLINE inline
#endif
static SC_INLINE int Sc(int v, int dpi) { return (v * dpi + 48) / 96; }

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
static void BuildIniPath(void)
{
    GetModuleFileNameW(NULL, g_szExeDir, MAX_PATH);
    PathRemoveFileSpecW(g_szExeDir);
    PathCombineW(g_szIniPath, g_szExeDir, INI_NAME);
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
    ULONG_PTR r = GetClassLongPtrW(h, big ? GCLP_HICON : GCLP_HICONSM);
    if (!r) r = GetClassLongPtrW(h, big ? GCLP_HICONSM : GCLP_HICON);
    return r ? (HICON)r : LoadIconW(NULL, IDI_APPLICATION);
}

static HICON GetWinIcon(HWND h)
{
    static const WPARAM bigFirst[3] = { ICON_BIG, ICON_SMALL2, ICON_SMALL };
    static const WPARAM smallFirst[3] = { ICON_SMALL2, ICON_SMALL, ICON_BIG };
    const WPARAM* o = g_bBigIcons ? bigFirst : smallFirst;
    DWORD_PTR r = 0;
    int i;
    for (i = 0; i < 3; i++)
        if (SendMessageTimeoutW(h, WM_GETICON, o[i], 0, SMTO_ABORTIFHUNG | SMTO_BLOCK, ICON_TIMEOUT_MS, &r) && r)
            return (HICON)r;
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

#define NEED_TITLE  1
#define NEED_ICON   2

typedef struct {
    HWND   h;
    int    need, tOk, ownIcon, aumidMiss;
    WCHAR  title[MAX_TITLE];
    HICON  icon;
} FetchRes;

/* messaging part: runs on the collector thread only — never on the UI thread. Fetches only
   what the cache still lacks (the exe name never needs messages: FastCollect already has it) */
static void FetchOne(HWND h, int need, FetchRes* r)
{
    r->h = h; r->need = need; r->tOk = 0; r->ownIcon = 0; r->aumidMiss = 0; r->icon = NULL;
    if (need & NEED_TITLE) {
        DWORD_PTR got = 0;
        if (SendMessageTimeoutW(h, WM_GETTEXT, MAX_TITLE, (LPARAM)r->title, SMTO_ABORTIFHUNG | SMTO_BLOCK, TITLE_TIMEOUT_MS, &got) && got > 0) {
            r->title[got < MAX_TITLE ? got : MAX_TITLE - 1] = 0;
            r->tOk = 1;
        }
    }
    if (need & NEED_ICON) {
        WCHAR cls[40];
        /* Store apps: skip the classic chain (it only answers the frame host's generic icon) */
        GetClassNameW(h, cls, 40);
        if (!lstrcmpW(cls, L"ApplicationFrameWindow") || !lstrcmpW(cls, L"Windows.UI.Core.CoreWindow")) {
            r->icon = GetAumidIcon(h, g_bBigIcons ? 64 : AUMID_ICON_PX);
            r->aumidMiss = r->icon == NULL;          /* the shell was not ready, or the app has no AUMID yet */
        }
        r->ownIcon = r->icon != NULL;
        if (!r->icon) r->icon = GetWinIcon(h);
    }
}

/* unregister every DWM thumbnail of one window (any overlay slot) */
static void ClearThumbs(WinInfo* w)
{
    int s;
    for (s = 0; s < MAX_MONITORS; s++)
        if (w->thumbs[s]) { DwmUnregisterThumbnail(w->thumbs[s]); w->thumbs[s] = NULL; SetRectEmpty(&w->thumbRc[s]); }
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
static void FastCollect(void)
{
    static CACHEALIGN WinInfo nw[MAX_WINDOWS];
    HWND zlist[MAX_WINDOWS];
    int nz, nn = 0, i, k;
    EnumCtx ctx;
    ctx.v = zlist; ctx.n = 0; ctx.cap = MAX_WINDOWS;
    EnumWindows(FastEnumCb, (LPARAM)&ctx);
    nz = ctx.n;
    EnterCriticalSection(&g_csWin);
    for (i = 0; i < nz; i++) {
        WinInfo* src = NULL;
        for (k = 0; k < g_cWin; k++) if (g_win[k].hwnd == zlist[i]) { src = &g_win[k]; break; }
        if (src) nw[nn++] = *src;
        else {
            WinInfo* w = &nw[nn++];
            ZeroMemory(w, sizeof(*w));
            w->hwnd = zlist[i];
            w->hMon = MonitorOfWindow(zlist[i]);
            GetWindowThreadProcessId(zlist[i], &w->pid);
        }
    }
    for (i = 0; i < g_cWin; i++) {                    /* drop what the new list does not keep */
        BOOL live = FALSE;
        for (k = 0; k < nz && !live; k++) if (g_win[i].hwnd == zlist[k]) live = TRUE;
        if (!live) {
            if (g_win[i].ownIcon && g_win[i].icon) { DestroyIcon(g_win[i].icon); g_win[i].icon = NULL; }
            ClearThumbs(&g_win[i]);
        }
    }
    for (i = 0; i < nn; i++) {                        /* message-free refresh + enrichment */
        nw[i].hMon = MonitorOfWindow(nw[i].hwnd);     /* windows move and minimize: re-place them */
        GetWindowRect(nw[i].hwnd, &nw[i].rcWin);      /* for the fullscreen classifier (no message) */
        if (!nw[i].seeded) {
            nw[i].seeded = 1;
            FastExeIcon(nw[i].hwnd, nw[i].pid, nw[i].exe, &nw[i].clsIcon);
            GetClassNameW(nw[i].hwnd, nw[i].cls, 40);   /* tooltip: identify the app by its class (no message) */
        }
        if (pIntTitle) {                              /* the kernel's own caption: no message, no UIPI limit, */
            WCHAR t[MAX_TITLE];                       /* so the first frame already carries the real titles */
            if (pIntTitle(nw[i].hwnd, t, MAX_TITLE) > 0) {
                t[MAX_TITLE - 1] = 0;
                lstrcpyW(nw[i].title, t);
                nw[i].gen = g_colGen;                 /* settled: the collector need not ask the window */
            }
        }
    }
    memcpy(g_win, nw, sizeof(WinInfo) * (size_t)nn);
    g_cWin = nn;
    for (i = 0; i < g_cWin; i++) g_win[i].dirty = 0;
    LeaveCriticalSection(&g_csWin);
}

typedef struct { HWND h; int need; } Work;

/* collector-thread pass: complete the cached fields of the windows already in g_win — icons once,
   titles once per generation (every show starts a new one). Structural changes (add/drop) are
   left to the UI thread, which runs FastCollect on its own. Returns a bit mask: 1 = fields
   changed, 2 = the window set differs, 4 = the time budget ran out and work is left. */
static int CollectStep(void)
{
    static CACHEALIGN FetchRes res[MAX_WINDOWS];
    HWND zlist[MAX_WINDOWS];
    Work work[MAX_WINDOWS];
    LONG gen = g_colGen;
    int nz, changed = 0, diff = 0, i, k, nWork = 0, nDone = 0;
    DWORD t0 = GetTickCount();
    EnumCtx ctx;
    ctx.v = zlist; ctx.n = 0; ctx.cap = MAX_WINDOWS;
    EnumWindows(FastEnumCb, (LPARAM)&ctx);
    nz = ctx.n;
    EnterCriticalSection(&g_csWin);
    if (g_cWin != nz) diff = 2;
    for (i = 0; i < nz; i++) {                           /* z-order = tile order: front windows first */
        for (k = 0; k < g_cWin; k++)
            if (g_win[k].hwnd == zlist[i]) {
                int need = (g_win[k].gen != gen ? NEED_TITLE : 0) | (g_win[k].haveIcon ? 0 : NEED_ICON);
                if (need) { work[nWork].h = zlist[i]; work[nWork++].need = need; }
                break;
            }
        if (k == g_cWin) diff = 2;                       /* a window the cache has not seen */
    }
    LeaveCriticalSection(&g_csWin);
    for (i = 0; i < nWork; i++) {
        FetchOne(work[i].h, work[i].need, &res[i]);
        nDone = i + 1;
        if (GetTickCount() - t0 > COLLECT_BUDGET_MS) break;
    }
    EnterCriticalSection(&g_csWin);
    for (i = 0; i < nDone; i++) {
        const FetchRes* r = &res[i];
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
            w->haveIcon = !r->aumidMiss;             /* a Store app that answered only the generic frame icon is asked again at the next show */
            w->dirty = 1; changed = 1;
        }
    }
    LeaveCriticalSection(&g_csWin);
    return changed | diff | (nDone < nWork ? 4 : 0);
}

static DWORD WINAPI CollectorThread(LPVOID p)
{
    (void)p;
    CoInitializeEx(NULL, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);   /* the shell's icon handlers are apartment-threaded */
    while (WaitForSingleObject(g_hColWake, INFINITE) == WAIT_OBJECT_0 && g_bRun) {
        int st;
        FsFrameCapture();                             /* the fullscreen frame request, if one is pending */
        st = CollectStep();
        if (st & 3) PostMessageW(g_hMsgWnd, WM_APP_ASYNC, (WPARAM)(st & 3), 0);
        if (st & 4) SetEvent(g_hColWake);             /* budget ran out: carry on right away */
    }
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
        /* Exit runs on the hook's thread: a join there may park it no longer than 200 ms or
           Windows may silently drop the LL hook (LowLevelHooksTimeout; the PowerToys rule). The
           collector answers within its COLLECT_BUDGET_MS pass; a straggler keeps running and
           its handle is left for the process exit to reap. */
        if (WaitForSingleObject(g_hColThread, HOOK_BUDGET_MS) == WAIT_OBJECT_0)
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
        if ((!only || g_win[i].hMon == only) && MatchSearch(&g_win[i])) {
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
   palette, and whether a high-contrast theme is active. Cheap (three registry reads and one
   SPI call), so ShowSwitcher compares it with what the last BuildTheme saw at every show. */
static void ReadSystemTheme(int* light, COLORREF* light2, COLORREF* dark1, int* hc)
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
    int light, hc;
    COLORREF a, b;
    ReadSystemTheme(&light, &a, &b, &hc);
    return light != g_sysLight || hc != g_sysHc || a != g_sysAcc1 || b != g_sysAcc2;
}

/* Colours measured on Windows 11 (dark) and the matching WinUI light tokens. With "Follow
   Windows" every input comes from the current system theme: light/dark, accent, and — under a
   high-contrast theme — the user's own system colours. */
static void BuildTheme(void)
{
    COLORREF light2, dark1;
    int sysLight, hc;
    DeleteTheme();
    g_themeEpoch++;                       /* cached theme-dependent pens must be rebuilt */
    ReadSystemTheme(&sysLight, &light2, &dark1, &hc);
    g_sysLight = sysLight; g_sysHc = hc; g_sysAcc1 = light2; g_sysAcc2 = dark1;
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
    if (hc && !g_cfg.colours) {           /* high contrast: the system's own colours, nothing invented */
        COLORREF win = GetSysColor(COLOR_WINDOW), txt = GetSysColor(COLOR_WINDOWTEXT);
        g_th.light = ((GetRValue(win) * 77 + GetGValue(win) * 151 + GetBValue(win) * 28) >> 8) > 127;
        g_th.panel = g_th.tileSel = g_th.tileUnsel = win;
        g_th.stroke = g_th.thumbStroke = g_th.text = txt;
        g_th.textDim = GetSysColor(COLOR_GRAYTEXT);
        g_th.accent = GetSysColor(COLOR_HOTLIGHT);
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
        int bx = t->left + ins, by = t->top + hdr;
        int bw = t->right - t->left - 2 * ins, bh = t->bottom - by - ins;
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
    DWORD64 k, u, cpu = 0, created = 0, now, up = 0, mem = 0, peak = 0, commit = 0;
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
    if (exe[0]) wsprintfW(s_tip, L"%s (PID %lu%s%s)", exe, pid, wow ? L", " : L"", wow ? Tr(L"32-bit") : L"");
    else wsprintfW(s_tip, L"PID %lu", pid);
    if (mem) {
        FmtBytes(mem, num);
        if (peak > mem) {
            WCHAR num2[64];
            FmtBytes(peak, num2);
            wsprintfW(line, L"\r\n%s: %s (%s: %s)", Tr(L"Memory"), num, Tr(L"Peak"), num2);
        } else wsprintfW(line, L"\r\n%s: %s", Tr(L"Memory"), num);
        lstrcatW(s_tip, line);
    }
    if (commit) {
        FmtBytes(commit, num);
        wsprintfW(line, L"\r\n%s: %s", Tr(L"Commit"), num);
        lstrcatW(s_tip, line);
    }
    if (haveTimes) {
        FmtDuration(cpu, num);
        wsprintfW(line, L"\r\n%s: %s", Tr(L"CPU time"), num);
        lstrcatW(s_tip, line);
        FileTimeToSystemTime(&ftC, &stC);
        if (!SystemTimeToTzSpecificLocalTime(NULL, &stC, &stL)) stL = stC;
        if (up) {
            FmtDuration(up, num);
            wsprintfW(line, L"\r\n%s: %02u:%02u (%s)", Tr(L"Started"), stL.wHour, stL.wMinute, num);
        } else wsprintfW(line, L"\r\n%s: %02u:%02u", Tr(L"Started"), stL.wHour, stL.wMinute);
        lstrcatW(s_tip, line);
    }
    if (cls[0]) {
        wsprintfW(line, L"\r\n%s: %s", Tr(L"Class"), cls);
        lstrcatW(s_tip, line);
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
    o->penAccent = CreatePen(PS_INSIDEFRAME, Sc(RING_W_D, o->dpi), g_th.accent);
    o->penDark   = CreatePen(PS_INSIDEFRAME, Sc(RING_DARK_D, o->dpi), g_th.stroke);
    o->fontDpi = o->dpi;
    o->penEpoch = g_themeEpoch;
}

static void EnsureBackbuffer(Overlay* o)
{
    HDC sdc;
    if (o->hbm && o->bw == o->L.pw && o->bh == o->L.ph) return;
    if (!o->hdc) { o->hdc = CreateCompatibleDC(NULL); SetBkMode(o->hdc, TRANSPARENT); }
    if (o->hbm) { SelectObject(o->hdc, o->hbmOld); DeleteObject(o->hbm); }
    sdc = GetDC(NULL);
    o->hbm = CreateCompatibleBitmap(sdc, o->L.pw, o->L.ph);
    ReleaseDC(NULL, sdc);
    o->hbmOld = (HBITMAP)SelectObject(o->hdc, o->hbm);
    o->bw = o->L.pw; o->bh = o->L.ph;
}

static void FreeBackbuffer(Overlay* o, int force)
{
    if (!o->hbm || (!force && (LONGLONG)o->bw * o->bh < 2000000)) return;
    SelectObject(o->hdc, o->hbmOld);
    DeleteObject(o->hbm);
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

/* per-show backdrop tweaks that depend on the theme */
static void PrepareBackdrop(Overlay* o)
{
    if (!o->hBack) return;
    if (o->backKind == 2) {
        BOOL dark = !g_th.light;
        DwmSetWindowAttribute(o->hBack, K_DWM_DARK, &dark, sizeof(dark));
        /* Acrylic often needs an NC activate pulse before the first show (OmniTab does this) */
        SendMessageW(o->hBack, WM_NCACTIVATE, TRUE, 0);
    } else if (o->backKind == 3) {
        ACCENTPOLICY ap = { 4, 2, 0xCC000000u | (g_th.panel & 0xFFFFFFu), 0 };
        WCADATA d = { 19, &ap, sizeof(ap) };
        if (pSetWCA) pSetWCA(o->hBack, &d);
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
    int m, changed = 0;
    for (m = 0; m < g_cMon; m++) {
        DEVMODEW dm;
        BYTE diff;
        ZeroMemory(&dm, sizeof(dm));
        dm.dmSize = sizeof(dm);
        diff = (BYTE)(EnumDisplaySettingsExW(g_mons[m].dev, ENUM_CURRENT_SETTINGS, &dm, 0) &&
               (dm.dmPelsWidth != g_mons[m].modeW || dm.dmPelsHeight != g_mons[m].modeH));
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
    if (g_fsHbm) { DeleteObject(g_fsHbm); g_fsHbm = NULL; }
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
        DeleteObject(hb);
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
    int m, w, h, fw, fh, i, lit = 0;
    DWORD stride;
    HDC sdc, mdc;
    HBITMAP hb = NULL;
    BYTE* bits = NULL;
    BITMAPINFO bi;
    EnterCriticalSection(&g_csWin);
    req = g_fsReq;
    g_fsReq.hwnd = NULL; g_fsReq.pid = 0;
    LeaveCriticalSection(&g_csWin);
    if (!req.hwnd || !g_cfg.fullFrames) return;
    if (!IsWindow(req.hwnd) || !GetWindowRect(req.hwnd, &rc)) return;
    if ((m = MonCovering(&rc)) < 0) return;           /* it no longer covers a monitor */
    w = rc.right - rc.left; h = rc.bottom - rc.top;
    if (w <= 0 || h <= 0) return;
    fw = w > FS_FRAME_MAX_W ? FS_FRAME_MAX_W : w;
    fh = (int)((LONGLONG)h * fw / w);
    if (fh < 1) fh = 1;
    ZeroMemory(&bi, sizeof(bi));
    bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bi.bmiHeader.biWidth = fw;
    bi.bmiHeader.biHeight = -fh;                      /* top-down */
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    bi.bmiHeader.biCompression = BI_RGB;
    sdc = GetDC(NULL);
    if (!sdc) return;
    mdc = CreateCompatibleDC(sdc);
    if (mdc) {
        hb = CreateDIBSection(sdc, &bi, DIB_RGB_COLORS, (void**)&bits, NULL, 0);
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
        if (g_fsHbm) DeleteObject(g_fsHbm);
        g_fsHbm = hb; g_fsW = fw; g_fsH = fh;
        g_fsId = req;
        LeaveCriticalSection(&g_csWin);
    } else if (hb) {
        DeleteObject(hb);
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
static void LayoutOverlay(Overlay* o)
{
    int p, j, strip = g_szSearch[0] ? Sc(STRIP_D, o->dpi) : 0;
    int workW = o->rcWork.right - o->rcWork.left, workH = o->rcWork.bottom - o->rcWork.top;
    int px, py;
    UINT show = g_bVisible ? SWP_SHOWWINDOW : 0;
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
    UpdateTooltipTools(o);
    ZeroMemory(o->noThumb, sizeof(o->noThumb));
    px = o->rcWork.left + (workW - o->L.pw) / 2;
    py = o->rcWork.top + (workH - o->L.ph) / 2;
    EnsureBackbuffer(o);
    EnterCriticalSection(&g_csWin);
    RenderFull(o);
    LeaveCriticalSection(&g_csWin);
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
    BltOverlay(o, NULL);
    SetWindowPos(o->hBack, HWND_TOPMOST, px, py, o->L.pw, o->L.ph,
        SWP_NOACTIVATE | SWP_NOCOPYBITS | show);
    SetWindowPos(o->hFront, HWND_TOPMOST, px, py, o->L.pw, o->L.ph,
        SWP_NOACTIVATE | SWP_NOCOPYBITS | show);
    BltOverlay(o, NULL);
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
    if (g_bVisible) RevealAllThumbs();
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
    if (w->icon) return w->icon;
    return w->clsIcon ? w->clsIcon : LoadIconW(NULL, IDI_APPLICATION);
}

/* ---- paint ---- */
static void PaintTile(const Overlay* o, int j)
{
    HDC hdc = o->hdc;
    RECT t = o->tr[j], clr, xr, tr, br;
    int p = o->list[j], dpi = o->dpi, sel = (p == g_iSelected), hot = (p == g_iHot);
    int hdr = Sc(HDR_H_D, dpi), R = Sc(CORNER_D, dpi), ic = Sc(ICON_D, dpi);
    int ins = Sc(THUMB_INSET_D, dpi);
    int gap = Sc(RING_GAP_D, dpi), dk = Sc(RING_DARK_D, dpi), rw = Sc(RING_W_D, dpi);
    const WinInfo* w = &g_win[g_tile[p]];
    HRGN rg;

    clr = t; InflateRect(&clr, RING_INFLATE(dpi), RING_INFLATE(dpi));   /* must cover what the partial-repaint blit clears */
    FillRect(hdc, &clr, g_brKey);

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
       thumbnail it centres the app icon instead — both stay inside the rounded clip. */
    br.left = t.left + ins; br.top = t.top + hdr; br.right = t.right - ins; br.bottom = t.bottom - ins;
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
    if (p < 9) {
        WCHAR num[2];
        RECT nr = tr;
        num[0] = (WCHAR)(L'1' + p); num[1] = 0;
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
    for (j = 0; j < o->cnt; j++) PaintTile(o, j);
}

static void RenderDirty(Overlay* o)
{
    int j;
    for (j = 0; j < o->cnt; j++)
        if (o->dirty[j]) { PaintTile(o, j); o->dirty[j] = 0; }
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
                PaintTile(o, j);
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
    DWORD dl = GetTickCount() + HOOK_BUDGET_MS;       /* every wait below shares the hook-thread budget */
    if (IsWindow(hwnd)) {
        int max = IsIconic(hwnd) ? RestoreMinimized(hwnd, dl) : 0;
        /* 1) historical fast path */
        if (pSwitchToThisWindow) {
            pSwitchToThisWindow(hwnd, TRUE);
            if (!IsInFront(hwnd)) WaitFront(hwnd, 40, dl);
        }
        /* 2) synthetic Alt only when Alt is not held; then SetForegroundWindow */
        if (!IsInFront(hwnd)) {
            if (!(GetAsyncKeyState(VK_MENU) & 0x8000)) SendKeyTap(VK_MENU);
            BringWindowToTop(hwnd);
            SetForegroundWindow(hwnd);
            WaitFront(hwnd, 50, dl);
        }
        /* 3) AttachThreadInput only as last resort (OmniTab: fallback only) */
        if (!IsInFront(hwnd)) {
            HWND fgw = GetForegroundWindow();
            DWORD fg = GetWindowThreadProcessId(fgw, NULL), us = GetCurrentThreadId();
            if (fg && fg != us && !IsHungAppWindow(fgw)) {
                BOOL ok = AttachThreadInput(us, fg, TRUE);
                BringWindowToTop(hwnd);
                SetForegroundWindow(hwnd);
                if (ok) AttachThreadInput(us, fg, FALSE);
                WaitFront(hwnd, 40, dl);
            }
        }
        /* final guard: whatever raced the activation, a window that was maximized stays maximized */
        if (max && IsWindow(hwnd) && !IsIconic(hwnd) && !IsZoomed(hwnd)) ShowWindowAsync(hwnd, SW_SHOWMAXIMIZED);
    }
    RepairAltState();                                 /* every commit ends here: key state clean */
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
    if (same && sel == oldSel && !fchg) return;       /* nothing the user could see changed */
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
    FastCollect();                                    /* message-free snapshot from the persistent cache */
    RebuildTiles();
    FsModeRefresh();                                  /* fullscreen classification for this session */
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
    g_hkVis = 1;                                      /* hook, poll and collector see a consistent state */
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
    /* all chrome first (every monitor), then one pass of live DWM previews */
    for (m = 0; m < g_cOv; m++) LayoutOverlay(&g_ov[m]);
    RevealAllThumbs();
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
    case WM_MOUSEWHEEL:
        if (g_bVisible && g_cTile > 0)
            SetSel(GET_WHEEL_DELTA_WPARAM(wp) < 0 ? (g_iSelected + 1) % g_cTile : (g_iSelected - 1 + g_cTile) % g_cTile);
        return 0;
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
   PowerToys' spotlight, rebuilt leaner. Two CLEAN left-Ctrl presses (the second down only
   counts after its key-up arrived, so a held key's auto-repeat — a stream of downs without an
   up — can never fire it; both inside the system double-click time, no other key touched in
   between, which also keeps AltGr, sent as Ctrl+RAlt on European layouts, and Ctrl+C, Ctrl+C
   from ever faking it) dim every monitor except a soft circle around the cursor. While
   active the circle follows the mouse and the first key press or mouse click ends it, exactly
   like PowerToys; on entry the spotlight zooms from PowerToys' 200 % initial radius down to
   100 % over its 500 ms animation.
   Efficiency: ONE layered window covering the whole virtual screen, so no part of any monitor
   can ever escape the dim (a window that slid with the cursor used to leave bright zones near
   the screen edges — that was the "illumination" bug). The texture is premultiplied per-pixel
   alpha, black everywhere except the circle, so only its alpha byte ever changes; following
   the cursor rewrites the alpha of the band between the previous and the next circle (constant
   restore + radial carve, integer math, no division inside the disk) and pushes one
   UpdateLayeredWindowIndirect with a dirty rect — the compositor only touches what moved.
   An 8 ms timer guarantees smooth tracking even when the moves are coalesced. The window is
   input-transparent (WS_EX_TRANSPARENT) and owns NO input: a WH_MOUSE_LL observer, installed
   on show and removed on hide so the idle program never pays a mouse-hook hop, sees every
   move and click system-wide and never eats one — the click that dismisses the spotlight
   still lands on the taskbar or the desktop beneath. That is what the old SetCapture design
   got wrong: capture fed every mouse event to the overlay, so the main monitor's taskbar lost
   hovers, tooltips and clicks while the dim was up and looked broken. Moves ride the same
   FmmTrackTick the timer drives, so the circle also follows over the alpha-0 disk and the
   taskbar, where a layered window's WM_MOUSEMOVE never arrives. A queued second trigger can
   never restart the zoom, and everything is freed after a minute unused. */

#define FMM_DIM        128                /* backdrop alpha: PowerToys' 50 % black overlay */
#define FMM_RADIUS_D   100                /* spotlight radius at 96 dpi: PowerToys' default */
#define FMM_ANIM_MS    500                /* PowerToys' AnimationDurationMs */
#define FMM_TRACK_MS   8                  /* zoom / tracking frame: ~125 Hz for smooth circle follow */
#define FMM_TRACK_IDLE_MS 30              /* steady-state follow tick: the mouse hook's move ticks
                                             are the real driver, this only covers swallowed ones */
#define FMM_IDLE_MS    60000              /* texture + window are freed after a minute unused */
#define FMM_TEXTURE_KEEP (24 * 1024 * 1024)   /* textures up to this size (one 4K monitor) stay
                                             resident for instant re-shows; heavier ones are
                                             freed the moment the spotlight hides */

static HWND    g_hFmm;                   /* the spotlight window, alive while the texture is */
static HBITMAP g_hFmmBmp;                /* dim texture; fully dim whenever the spotlight is hidden */
static void*   g_pFmmBits;
static HDC     g_hFmmDc;                 /* keeps the texture selected between updates */
static int     g_cxFmm, g_cyFmm;         /* texture = whole virtual screen */
static RECT    g_rcFmm;                  /* the virtual screen the texture spans */
static int     g_rFmmBase;               /* spotlight radius at 100 % (dpi-scaled) */
static int     g_rFmm;                   /* radius currently carved in the texture */
static POINT   g_ptFmm;                  /* screen point the circle is carved for */
static DWORD   g_fmmAnimEnd;             /* GetTickCount() when the zoom lands; 0 = done */
static BYTE    g_fmmHiRes;               /* timeBeginPeriod(1) is ours to return: raised only
                                             while the entry zoom runs (see FmmTrackTick) */

static BOOL CALLBACK FmmVirtualCb(HMONITOR hMon, HDC hdc, LPRECT prc, LPARAM lp)
{
    (void)hMon; (void)hdc;
    UnionRect((RECT*)lp, (RECT*)lp, prc);             /* physical rects: every monitor, taskbar included */
    return TRUE;
}

/* the whole-virtual-screen rect the dim must cover (FmmVirtualCb unions it); 0 = no monitor */
static int FmmVirtualRect(RECT* rc)
{
    SetRectEmpty(rc);
    EnumDisplayMonitors(NULL, NULL, FmmVirtualCb, (LPARAM)rc);
    return rc->right - rc->left > 0 && rc->bottom - rc->top > 0;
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

/* bounding box of a circle's carve (feather included), clamped to the texture; may come out empty */
static void FmmBox(RECT* rc, int cx, int cy, int r)
{
    int e = r + (r / 3 ? r / 3 : 1);
    rc->left   = cx - e < 0 ? 0 : cx - e;
    rc->top    = cy - e < 0 ? 0 : cy - e;
    rc->right  = cx + e > g_cxFmm ? g_cxFmm : cx + e;
    rc->bottom = cy + e > g_cyFmm ? g_cyFmm : cy + e;
}

static void FmmFillDim(const RECT* rc)
{
    DWORD* px = (DWORD*)g_pFmmBits;
    DWORD* row0;
    int y, n = rc->right - rc->left;
    DWORD dim = (DWORD)FMM_DIM << 24;
    if (n <= 0 || rc->top >= rc->bottom) return;
    row0 = px + (size_t)rc->top * g_cxFmm + rc->left;
    for (y = 0; y < n; y++) row0[y] = dim;            /* value is not a single byte, so no memset */
    for (y = rc->top + 1; y < rc->bottom; y++)        /* every row is the same fill: the CRT memcpy
                                                           is always SIMD (SSE2/NEON), so one call per
                                                           row beats a scalar loop over every pixel */
        memcpy(px + (size_t)y * g_cxFmm + rc->left, row0, (size_t)n * sizeof(DWORD));
}

static void FmmPresent(const RECT* dirty)         /* NULL = the whole surface (first present) */
{
    BLENDFUNCTION bf = { AC_SRC_OVER, 0, 255, AC_SRC_ALPHA };
    POINT src = { 0, 0 }, dst = { g_rcFmm.left, g_rcFmm.top };
    SIZE size = { g_cxFmm, g_cyFmm };
    UPDATELAYEREDWINDOWINFO u;
    if (!g_hFmm || !g_hFmmDc) return;
    ZeroMemory(&u, sizeof(u));
    u.cbSize = sizeof(u);
    u.pptDst = &dst; u.psize = &size;
    u.hdcSrc = g_hFmmDc; u.pptSrc = &src;
    u.pblend = &bf; u.dwFlags = ULW_ALPHA;
    u.prcDirty = dirty;                               /* the compositor only touches what moved */
    UpdateLayeredWindowIndirect(g_hFmm, &u);
}

/* re-carve the spotlight for a new cursor position / radius. Runs on the UI thread at animation
   / tracking rate and touches only the box around both circles: that box goes back to the
   constant dim colour and the new hole is carved in. */
static void FmmUpdate(POINT pt, int r)
{
    RECT a, b, u;
    int cx = pt.x - g_rcFmm.left, cy = pt.y - g_rcFmm.top;
    if (!g_pFmmBits) return;
    if (pt.x == g_ptFmm.x && pt.y == g_ptFmm.y && r == g_rFmm) return;
    FmmBox(&a, g_ptFmm.x - g_rcFmm.left, g_ptFmm.y - g_rcFmm.top, g_rFmm);
    FmmBox(&b, cx, cy, r);
    UnionRect(&u, &a, &b);
    if (IsRectEmpty(&u)) return;
    FmmFillDim(&u);
    FmmCarve((DWORD*)g_pFmmBits, g_cxFmm, g_cyFmm, cx, cy, r);
    g_ptFmm = pt; g_rFmm = r;
    FmmPresent(&u);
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

/* the input observer while the spotlight is up: clicks dismiss (and still go through), moves
   feed FmmTrackTick at a bounded rate. Never eats an event — see the block comment above. */
static HHOOK g_hFmmHook;
static DWORD s_fmmMoveTick;

static LRESULT CALLBACK FmmMouseProc(int code, WPARAM wp, LPARAM lp)
{
    const MSLLHOOKSTRUCT* m = (const MSLLHOOKSTRUCT*)lp;
    if (code == HC_ACTION && g_bFmmOn && m) {
        if (wp == WM_MOUSEMOVE) {
            if ((LONG)(m->time - s_fmmMoveTick) >= FMM_TRACK_MS) {   /* ~125 move ticks a second, at most */
                s_fmmMoveTick = m->time;
                PostMessageW(g_hMsgWnd, WM_APP_FMM, 2, 0);
            }
        } else if (wp == WM_LBUTTONDOWN || wp == WM_RBUTTONDOWN || wp == WM_MBUTTONDOWN ||
                   wp == WM_XBUTTONDOWN || wp == WM_NCLBUTTONDOWN || wp == WM_NCRBUTTONDOWN ||
                   wp == WM_NCMBUTTONDOWN || wp == WM_NCXBUTTONDOWN)
            PostMessageW(g_hMsgWnd, WM_APP_FMM, 0, 0);               /* any click dismisses; the click itself
                                                                        still reaches what was clicked */
    }
    return CallNextHookEx(NULL, code, wp, lp);                       /* observe, never eat */
}

/* window and texture go together: the system keeps its own copy of a layered window's bitmap,
   so freeing only the texture would not give the memory back */
static void FmmFree(void)
{
    if (g_hFmm) { DestroyWindow(g_hFmm); g_hFmm = NULL; }
    if (g_hFmmDc) { DeleteDC(g_hFmmDc); g_hFmmDc = NULL; }
    if (g_hFmmBmp) { DeleteObject(g_hFmmBmp); g_hFmmBmp = NULL; }
    g_pFmmBits = NULL;
    g_cxFmm = g_cyFmm = 0;
    SetRectEmpty(&g_rcFmm);
}

/* the dim texture for the virtual screen rc, fully dim; 0 = allocation failed (all freed again) */
static int FmmAllocTexture(const RECT* rc)
{
    BITMAPINFO bi;
    DWORD* px;
    int W = rc->right - rc->left, H = rc->bottom - rc->top, y;
    size_t i;
    InitBmi32(&bi, W, H);
    g_hFmmBmp = CreateDIBSection(NULL, &bi, DIB_RGB_COLORS, &g_pFmmBits, NULL, 0);
    g_hFmmDc = g_hFmmBmp ? CreateCompatibleDC(NULL) : NULL;
    if (!g_hFmmDc) { FmmFree(); return 0; }
    SelectObject(g_hFmmDc, g_hFmmBmp);
    g_cxFmm = W; g_cyFmm = H; g_rcFmm = *rc;
    px = (DWORD*)g_pFmmBits;
    /* fill one row and memcpy it over the rest: CRT memcpy is always SIMD (NEON/SSE2), so the
       cold-start fill stays in the low-millisecond range even on multi-4K virtual screens */
    for (i = 0; i < (size_t)W; i++) px[i] = (DWORD)FMM_DIM << 24;
    for (y = 1; y < H; y++) memcpy(px + (size_t)y * W, px, (size_t)W * sizeof(DWORD));
    return 1;
}

static void FmmShow(void)
{
    POINT pt;
    RECT rc;
    int R;
    if (g_bFmmOn) return;                 /* a queued second trigger must not restart the zoom */
    KillTimer(g_hMsgWnd, TM_FMMFREE);
    if (!FmmVirtualRect(&rc) || !GetCursorPos(&pt)) return;   /* no monitor or cursor: nothing to dim */
    if (g_hFmmBmp && !EqualRect(&rc, &g_rcFmm)) FmmFree();  /* the desktop changed: start over */
    if (!g_hFmm) {
        /* create already at virtual-screen size — a 100x100 placeholder + SWP_NOSIZE left the
           layered surface stuck and mouse/timer tracking dead until something else (Alt+Tab)
           forced a real resize through DWM. Input-transparent: hit-testing skips the overlay
           entirely, so the taskbar (topmost itself) and every window under the dim keep hover,
           tooltips and clicks — the dim is pixels only, never input. */
        g_hFmm = CreateWindowExW(WS_EX_TOPMOST | WS_EX_LAYERED | WS_EX_TRANSPARENT |
                                 WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE,
            APP_FMM, L"", WS_POPUP, rc.left, rc.top, rc.right - rc.left, rc.bottom - rc.top,
            NULL, NULL, g_hInst, NULL);
        if (!g_hFmm) return;
    }
    if (!g_hFmmBmp && !FmmAllocTexture(&rc)) return;  /* cold start: the whole texture, dim */
    R = Sc(FMM_RADIUS_D, (int)MonitorDpi(MonitorFromPoint(pt, MONITOR_DEFAULTTONEAREST)));
    g_rFmmBase = R;
    g_ptFmm = pt; g_rFmm = 2 * R;                     /* PowerToys' entry zoom: 200 % -> 100 % */
    s_fmmMoveTick = 0;                                /* a fresh session must not inherit the old
                                                         throttle stamp: its first real move would
                                                         otherwise risk being swallowed */
    FmmCarve((DWORD*)g_pFmmBits, g_cxFmm, g_cyFmm, pt.x - g_rcFmm.left, pt.y - g_rcFmm.top, 2 * R);
    g_fmmAnimEnd = GetTickCount() + FMM_ANIM_MS;
    g_bFmmOn = 1;                                     /* set BEFORE the first present: the hook's
                                                         dismiss branch must not miss this show */
    if (!g_fmmHiRes) {                                /* 1 ms system timer resolution ONLY while the entry
                                                         zoom runs; the follow phase rides the mouse
                                                         hook's move ticks plus a 30 ms safety tick, so
                                                         a long spotlight session never keeps every
                                                         system timer coarse */
        timeBeginPeriod(1);
        g_fmmHiRes = 1;
    }
    FmmPresent(NULL);                                 /* surface set while still hidden: the frame DWM
                                                         composes on show already carries the spotlight */
    SetWindowPos(g_hFmm, HWND_TOPMOST, g_rcFmm.left, g_rcFmm.top, g_cxFmm, g_cyFmm,
        SWP_NOACTIVATE | SWP_SHOWWINDOW);
    /* one tracking timer on the message window only (layered NOACTIVATE may miss WM_TIMER) */
    SetTimer(g_hMsgWnd, TM_FMMTRACK, FMM_TRACK_MS, NULL);
    if (!g_hFmmHook)                                  /* the observer is installed last: if it fails,
                                                         the show still works and dismisses on keys,
                                                         and no click can ever be eaten */
        g_hFmmHook = SetWindowsHookExW(WH_MOUSE_LL, FmmMouseProc, g_hInst, 0);
}

/* dismiss first for perceived speed; free texture after FMM_IDLE_MS if unused */
static void FmmHide(void)
{
    RECT b;
    if (!g_bFmmOn) return;
    g_bFmmOn = 0;                         /* first: neither the keyboard nor the mouse hook may see it on */
    if (g_fmmHiRes) {                     /* mirror of FmmShow's timeBeginPeriod: WM_DESTROY and the
                                             mid-zoom dismiss also reach this, so the resolution
                                             is never left high */
        timeEndPeriod(1);
        g_fmmHiRes = 0;
    }
    g_fmmAnimEnd = 0;
    if (g_hFmmHook) {                                 /* off the input path before anything else */
        UnhookWindowsHookEx(g_hFmmHook);
        g_hFmmHook = NULL;
    }
    KillTimer(g_hMsgWnd, TM_FMMTRACK);
    ShowWindow(g_hFmm, SW_HIDE);
    FmmBox(&b, g_ptFmm.x - g_rcFmm.left, g_ptFmm.y - g_rcFmm.top, g_rFmm);
    if (!IsRectEmpty(&b)) FmmFillDim(&b);
    if ((LONGLONG)g_cxFmm * g_cyFmm * 4 > FMM_TEXTURE_KEEP)
        FmmFree();                        /* beyond one 4K monitor the resident texture buys nothing
                                             but instant re-shows: give the memory back at once */
    else
        SetTimer(g_hMsgWnd, TM_FMMFREE, FMM_IDLE_MS, NULL);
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
    if (g_cfg.findMouse || g_bFmmOn) FmmKey(vk, down, k->time);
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
    if (!g_hkSearch && ((vk >= '1' && vk <= '9') || (vk >= VK_NUMPAD1 && vk <= VK_NUMPAD9))) {
        g_hkActive = 0;
        g_session = SESSION_REPLAY;                   /* jump = commit: teardown balances the ledger */
        PostMessageW(g_hMsgWnd, WM_APP_JUMP, vk <= '9' ? vk - '1' : vk - VK_NUMPAD1, 0);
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

/* ---- dialogs ---- */
/* TaskDialog form of MessageBoxW (Vista+): themed, one OK button, ESC cancels.
   Never parent to g_hMsgWnd — it is a 1x1 parked at (-32000,-32000) and
   TDF_POSITION_RELATIVE_TO_WINDOW would open the dialog on the wrong monitor. */
static void TaskInfo(HWND owner, LPCWSTR text)
{
    TASKDIALOGCONFIG tc;
    TASKDIALOG_BUTTON btn = { IDOK, Tr(L"OK") };      /* localized; TaskDialogIndirect reads it synchronously */
    int sel = 0;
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
    LockSetForegroundWindow(LSFW_UNLOCK);
    TaskDialogIndirect(&tc, &sel, NULL, NULL);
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
    if (fgTid && fgTid != ourTid) AttachThreadInput(ourTid, fgTid, TRUE);
    BringWindowToTop(h);
    SetForegroundWindow(h);
    if (fgTid && fgTid != ourTid) AttachThreadInput(ourTid, fgTid, FALSE);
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
}

static INT_PTR CALLBACK AboutProc(HWND h, UINT msg, WPARAM wp, LPARAM lp)
{
    static HFONT hf;
    (void)lp;
    if (msg == WM_INITDIALOG) {
        LOGFONTW lf;
        LangDialog(h);
        AboutText(h);
        GetObjectW((HFONT)SendMessageW(h, WM_GETFONT, 0, 0), sizeof(lf), &lf);
        lf.lfWeight = FW_BOLD; lf.lfHeight = lf.lfHeight * 3 / 2;
        hf = CreateFontIndirectW(&lf);
        SendDlgItemMessageW(h, IDC_ABOUT_TITLE, WM_SETFONT, (WPARAM)hf, TRUE);
        /* after DialogBox has finished creating every child — raise the dialog itself */
        PostMessageW(h, WM_APP_FORCEFG, 0, 0);
        return TRUE;
    }
    if (msg == WM_APP_FORCEFG) { RaiseDialog(h); return TRUE; }
    if (msg == WM_DESTROY) { if (hf) { DeleteObject(hf); hf = NULL; } return FALSE; }
    if (msg == WM_COMMAND && (LOWORD(wp) == IDOK || LOWORD(wp) == IDCANCEL)) { EndDialog(h, 0); return TRUE; }
    return FALSE;
}

static WCHAR s_codes[MAX_LANGS][8];
static int   s_nCodes;
static HWND  g_hPrefs;                /* the Settings dialog while it is open: a finished check refreshes its label */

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
    };
    HWND tip;
    TOOLINFOW ti;
    int i;
    tip = CreateWindowExW(0, TOOLTIPS_CLASSW, NULL, WS_POPUP | TTS_ALWAYSTIP | TTS_NOPREFIX,
                          0, 0, 0, 0, hDlg, NULL, g_hInst, NULL);
    if (!tip) return;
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
    PostMessageW(g_hMsgWnd, WM_APP_WARM, 0, 0);
}

static INT_PTR CALLBACK PrefsProc(HWND h, UINT msg, WPARAM wp, LPARAM lp)
{
    (void)lp;
    if (msg == WM_DESTROY) { g_hPrefs = NULL; return FALSE; }
    if (msg == WM_INITDIALOG) {
        g_hPrefs = h;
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
    /* pre-build the Find My Mouse texture while idle so the first double-Ctrl is instant —
       but only when it is small enough to keep resident: on a virtual screen beyond one 4K
       monitor the allocation is skipped and the first show fills it on demand (the row-memcpy
       fill costs a few milliseconds, invisible under the 500 ms zoom) */
    if (g_cfg.findMouse && !g_hFmmBmp && !g_bFmmOn) {
        RECT rc;
        if (FmmVirtualRect(&rc) &&
            (LONGLONG)(rc.right - rc.left) * (rc.bottom - rc.top) * 4 <= FMM_TEXTURE_KEEP &&
            FmmAllocTexture(&rc))
            SetTimer(g_hMsgWnd, TM_FMMFREE, FMM_IDLE_MS, NULL);   /* window is created lazily on first show */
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
        if (g_bVisible) {                             /* a mode transition arrives as a burst of
                                                         display/DPI/composition notifications: relayout
                                                         in place once it settles — session and selection
                                                         intact, no transient geometry retained */
            SetTimer(g_hMsgWnd, TM_DISPDEB, 400, NULL);   /* re-arm: fire after the LAST one */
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
            AppendMenuW(m, MF_STRING, ID_UPDATE, Tr(L"Check for updates..."));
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
    case WM_APP_FMM:
        if (wp == 1) FmmShow();
        else if (wp == 2) FmmTrackTick();             /* hook-delivered move: the same math as the timer tick */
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
        int p, nd = 0;
        static int dirtyP[MAX_WINDOWS];
        if (g_bShuttingDown) return 0;
        if (wp & 2) {                                 /* the window set changed: snapshot it on this thread */
            FastCollect();
            SetEvent(g_hColWake);                     /* and let the collector complete the new entries */
        }
        if (!g_bVisible) return 0;
        if (g_szSearch[0] || (wp & 2)) {              /* a retitled or new/quit window: re-filter the tiles */
            int prev[MAX_WINDOWS], prevCnt = g_cTile, i, same;
            for (i = 0; i < g_cTile; i++) prev[i] = g_tile[i];
            RebuildTiles();
            same = g_szSearch[0] && !(wp & 2) && prevCnt == g_cTile &&
                   !memcmp(prev, g_tile, (size_t)g_cTile * sizeof(int));
            if (g_iSelected >= g_cTile) g_iSelected = g_cTile ? g_cTile - 1 : -1;
            if (!same) { RelayoutAll(); return 0; }
            /* unchanged set under an active search: no relayout — the dirty-tile repaint below
               refreshes the retitled tile in place, one blit per overlay */
        }
        EnterCriticalSection(&g_csWin);
        for (p = 0; p < g_cTile; p++)
            if (g_win[g_tile[p]].dirty) { g_win[g_tile[p]].dirty = 0; dirtyP[nd++] = p; }
        if (nd) RepaintTiles(dirtyP, nd);             /* one blit per overlay for all dirty tiles */
        LeaveCriticalSection(&g_csWin);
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
        } else if (wp == TM_WATCHDOG) {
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
        case ID_UPDATE: UpdStart(1); break;
        case ID_PAUSE:
            g_cfg.paused = !g_cfg.paused;
            g_session = SESSION_IDLE; g_cLedg = 0;    /* paused: no chord may outlive the flag */
            TrayRefresh();                            /* grey icon + tooltip reflect the pause */
            if (g_cfg.paused && g_bVisible) HideSwitcher(0);
            break;
        }
        return 0;
    case WM_DESTROY:
        g_bShuttingDown = 1;
        UninstallHook();                  /* unhook on this same thread — no orphan worker */
        StopCollector();
        FmmHide();
        FmmFree();
        HideSwitcher(0);
        DestroyOverlayWindows();          /* also unregisters the thumbnails */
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
    pGetDpiMon = (PFN_GetDpiForMon)GetProcAddress(LoadLibraryW(L"shcore.dll"), "GetDpiForMonitor");   /* NULL on 8.0/7/Vista: MonitorDpi falls back */

    BuildIniPath(); LoadSettings(); LangReload();
    /* reconcile Run + StartupApproved with the INI preference (Task Manager may have disabled us) */
    if (g_cfg.startWithWindows != IsAutostart())
        ApplyAutostart(g_cfg.startWithWindows);
    g_brKey = CreateSolidBrush(KEY_COLOR);
    InitializeCriticalSection(&g_csWin);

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
    SetEvent(g_hColWake);                             /* prime the window cache for the first show */
    PostMessageW(g_hMsgWnd, WM_APP_WARM, 0, 0);       /* theme, overlays, fonts, DWM prime — once, while idle */
    UpdSetNotifyWindow(g_hMsgWnd);
    if (updated) {
        WCHAR b[320];                     /* the Tr() template can be long: wsprintfW does not clamp */
        wsprintfW(b, Tr(L"4Tab updated to %s."), APP_VERSION);
        TrayBalloon(b, APP_NAME);
    }
    if (UpdAutoDue()) UpdStart(0);                    /* throttled background check */

    while (GetMessageW(&msg, NULL, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    if (g_brKey) DeleteObject(g_brKey);                /* the window's WM_DESTROY already tore everything else down */
    if (mx) { ReleaseMutex(mx); CloseHandle(mx); }
    return (int)msg.wParam;
}
