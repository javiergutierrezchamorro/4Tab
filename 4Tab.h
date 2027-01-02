/* 4Tab.h — Build 4.06 (C++23) */
#ifndef _4TAB_H_
#define _4TAB_H_

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif

#include <windows.h>
#include <windowsx.h>
#include <shellapi.h>
#include <shlwapi.h>
/* NOTE: shellscalingapi.h (shcore.dll) is deliberately NOT included: its GetDpiForMonitor
   would add a Windows 8.1+ load-time import. 4Tab binds it at run time (MonitorDpi in 4Tab.cpp). */
#include <dwmapi.h>
#include <wchar.h>
#include <shobjidl.h>                /* IShellItem / IShellItemImageFactory: Store app icons */
#include <propsys.h>                 /* IPropertyStore: the Store apps' AppUserModelID */
/* 4TabD2D.h carries the Win11 Alt-Tab geometry constants for the GDI panel renderer. */
#include "4TabD2D.h"

#include "resource.h"

#define APP_NAME        L"4Tab"
#define APP_VERSION     L"4.49"
#define APP_AUTHOR      L"Javier Gutierrez Chamorro"
#define APP_YEAR        L"2026"
#define APP_CLASS       L"4TabMsgWnd"
#define APP_OVERLAY     L"4TabOverlay"
#define APP_BACKDROP    L"4TabBackdrop"
#define APP_FMM         L"4TabSpotlight"
#define INI_NAME        L"4Tab.ini"

#define MAX_WINDOWS     256
#undef MAX_MONITORS                     /* ddeml.h owns the same name (= 4): ours must win */
#define MAX_MONITORS    16
#define MAX_TITLE       256
#define AUD_SESS_PER_WIN 8                /* Build 4.07: session pids a single window can carry */
#define MAX_SEARCH      128
#define MAX_TR          256
#define MAX_LANGS       32

/* (the Win11 tile geometry block — TILE_W_D, HDR_H_D, RING_* and friends — lives in
   4TabD2D.h, the shared Win11 geometry header used by the GDI panel renderer */

#define WM_APP_TRAY     (WM_APP + 1)
#define WM_APP_HOTKEY   (WM_APP + 2)   /* wParam: direction (0 next, 1 prev, 2 down, 3 up, 4 page up, 5 page down, 6 first, 7 last); lParam: chord owner (0 Alt+Tab, 1 tray open, 2 Ctrl+Alt+Tab sticky, 3 Win+Tab sticky) */
#define WM_APP_WARM     (WM_APP + 3)   /* startup: build the theme, overlay windows and fonts while idle */
#define WM_APP_HIDE     (WM_APP + 4)   /* wParam: 1 = switch to the selection */
#define WM_APP_SEARCH   (WM_APP + 5)   /* wParam: character, or VK_BACK */
#define WM_APP_ACTION   (WM_APP + 6)   /* wParam: ACT_* on the selected tile */
#define WM_APP_JUMP     (WM_APP + 7)   /* wParam: 0-based tile to switch to */
#define WM_APP_FMM      (WM_APP + 8)   /* Find My Mouse: wParam 1 = show, 0 = hide */
#define WM_APP_ASYNC    (WM_APP + 9)   /* collector thread published new data; wParam: 1 = fields changed, 2 = the window set changed */
                                  /* (WM_APP + 10) = WM_APP_UPDATEDONE, see 4TabUpdate.h */
#define WM_APP_RECONCILE (WM_APP + 11) /* a watched session window died or retitled: reconcile the visible session */
#define WM_APP_RENDERERFALLBACK (WM_APP + 12) /* GPU panel failed: rebuild every visible monitor on D2D-DC/GDI */
#define WM_APP_PREPAINT (WM_APP + 13)  /* coalesced: the collector's burst updated fields while hidden — refresh the pre-painted frame */
#define WM_APP_REFRESH  (WM_APP + 14)  /* Build 4.05: F5 — force a full interface repaint; deliberately in no menu */
#define WM_APP_DRAGUP   (WM_APP + 15)  /* Build 4.10: the LL mouse hook saw the drag's physical release
                                          (wParam/lParam: packed UINT screen x/y) — the drop runs from the
                                          pump even when a layered host never delivers the captured mouse */
#define WM_APP_SHOWEXCL (WM_APP + 16)  /* Build 4.35: Shift toggled while panel open */
#define WM_APP_PREFS    (WM_APP + 20)  /* deferred from the tray menu: Settings dialog */
#define WM_APP_ABOUT    (WM_APP + 21)  /* deferred from the tray menu: About dialog */
#define WM_APP_PREFSTIPS (WM_APP + 41) /* deferred from the Settings dialog: install its control tooltips
                                         one pump tick after the dialog is visible (optional chrome) */
#define WM_APP_FORCEFG  (WM_APP + 40) /* activate a tray dialog after it is shown (optional) */

#define ACT_CLOSE       1
#define ACT_MIN         2
#define ACT_MAX         3
#define ACT_ENDTASK     4
#define ACT_MOVE_MON    5   /* move the window onto the panel's monitor (all-windows mode) */
#define ACT_MUTE        6   /* Build 4.05: toggle every audio session of the window (badge click, F8, menu) */
#define ACT_EXCLUDE     7   /* Build 4.35: exclude / remove-from-exclusion (F10, context menu) */

/* The defaults ride the struct as C++23 default member initializers: LoadSettings() overrides
   them from the INI, and the old 17-field positional aggregate at the definition of g_cfg —
   one wrong index away from shipping flipped defaults — is gone (Build 3.08c). The struct is
   NAMED: MSVC's C7626 rejects default member initializers inside an unnamed class used in a
   typedef name, while the same initializers are fine once it has a tag. */
typedef struct Settings {
    int   showOnAllMonitors = 0;
    int   activeIsCursor = 0;  /* Build 4.07: the panel answers to the foreground window's monitor,
                                  like the native Windows 11 Alt+Tab (1 = the cursor's monitor) */
    int   onlyOnThisMonitor = 0; /* Build 4.07: the one panel lists every window, like Windows 11;
                                  1 = each monitor shows only its own windows */
    int   startWithWindows = 0;
    int   paused = 0;
    int   background = 1;   /* Build 4.07: 1 blurred (acrylic) = the Windows 11 backdrop; 0 see-through, 2 solid */
    int   colours = 0;      /* 0 follow Windows, 1 dark, 2 light */
    int   updates = 1;      /* check GitHub for a newer build in the background */
    int   findMouse = 0;    /* Find My Mouse: double-Ctrl (either side) spotlight (off by default) */
    int   selectOnHover = 0;/* Build 4.08: OFF like Windows 11 — hovering only moves the close-button
                               highlight, it never moves the selection ring (1 = the old 4Tab hover-select) */
    int   replaceWinTab = 0;/* Build 4.07: Win+Tab keeps the Windows 11 Task View; 1 shows 4Tab instead */
    int   fullFrames = 0;   /* opt-in: keep one small in-memory frame of a fullscreen-mode foreground
                               so its tile can show a real preview (off by default; memory only) */
    int   findShake = 1;    /* Find My Mouse also fires on a mouse shake, PowerToys' other activation
                               (the detector is armed only after seconds of input silence) */
    int   vdMode = 0;       /* 0 list the current virtual desktop only (Windows 11 Alt+Tab default),
                               1 list every desktop, foreign tiles labelled like Task View */
    int   panelAnchor = 0;  /* 0 centre the panel in the work area (default), 1 pin it to the edge
                               opposite the taskbar */
    int   fmmD2D = 1;       /* Direct2D (GPU DComp panel + FMM) is the default; GDI is emergency fallback only */
    int   useScrollbar = 1; /* Build 4.07: 1 keep every tile at the Windows 11 size and scroll the list
                               vertically (a real scrollbar, Windows 11 style); 0 shrink the tiles to
                               fit (classic 4Tab) */
    int   useWinAltTabFs = 0; /* Build 4.35: when a fullscreen exclusive game is foreground, let the
                                 native Windows Alt-Tab handle the switch instead of 4Tab (off by default) */
    WCHAR lang[16] = L"";
} Settings;

typedef struct {
    HWND   hwnd;
    HMONITOR hMon;
    DWORD  pid;
    LONG   gen;                       /* collector generation the title was last fetched under */
    HICON  icon;                      /* stable icon snapshot; shared only for the stock fallback */
    HICON  clsIcon;                   /* owned class-icon snapshot: placeholder until the real icon arrives */
    BYTE   ownIcon;                   /* icon requires DestroyIcon (CopyIcon or Store-app icon) */
    BYTE   seeded;                    /* exe name + class icon are filled once per entry */
    BYTE   haveIcon;
    BYTE   iconTries;                 /* consecutive blank GETICON timeouts (AltTabio #81): retry before cooldown */
    BYTE   dirty;                     /* collector changed a field: repaint the tile */
    BYTE   excluded;                  /* Build 4.35: user-excluded from Alt-Tab (session); Shift shows gray */
    WCHAR  title[MAX_TITLE];
    WCHAR  exe[64];
    WORD   titleLen, exeLen;          /* cached lengths: hot GDI paint avoids rescanning strings */
    WCHAR  cls[40];                   /* window class name: one GetClassNameW per new window, no message */
    RECT   rcWin;                     /* window rect, fetched message-free at every snapshot pass */
    BYTE   fsClass;                   /* 0 windowed, 1 covers a monitor (borderless: thumbnail ok),
                                         2 covers a monitor whose mode changed (exclusive: thumbnail
                                         would be black — frame cache or fallback tile) */
    GUID   vdId;                      /* virtual desktop the window sits on (shell, collector thread) */
    BYTE   vdCur;                     /* 0 unknown, 1 on the current desktop, 2 on another one */
    BYTE   vdOk;                      /* vdId is valid (the shell answered GetWindowDesktopId) */
    LONG   vdGen;                     /* 4.18: generation of the last desktop answer */
    /* cached DWM thumbnail source size (Build 3.02): the per-tile-per-show round trip is gone;
       re-queried only on (re)registration or when the window resized (rcWin decides — a
       minimized window's parked (-32000) rect never invalidates the cached restore size) */
    int    srcW, srcH;                /* last DwmQueryThumbnailSourceSize answer */
    int    srcRcW, srcRcH;            /* the window rect the answer was taken under */
    BYTE   srcOk;                     /* srcW/srcH are valid */
    /* Build 4.12: a foreign-desktop window (VirtualDesktops=1) gets NO live DWM thumbnail —
       DWM does not compose a shell-cloaked window on the current desktop, so its registration
       paints black (no surface yet) or freezes on the frame it had when the window was cloaked
       (Settings' blue splash). Instead the collector captures ONE small snapshot per window
       (PrintWindow, PW_RENDERFULLCONTENT) and the painters draw it; a near-uniform commit (a
       splash caught while the window was still activating) keeps refreshing for real content,
       paced and capped. Session-scoped memory only: the DIBs die with the session exactly like
       the fullscreen frame cache — never written anywhere. */
    HBITMAP snapHbm;           /* 32-bpp DIB of the window as last captured (NULL = none yet) */
    void*   snapBits;          /* the DIB's bits; read by the painters under g_csWin */
    int     snapW, snapH;
    DWORD   snapSer;           /* bumped on every capture: keys the D2D upload cache, so a
                                  recycled DIB address can never serve a stale bitmap */
    BYTE    snapTries;         /* failed/black capture attempts this session (sources that
                                  cannot be printed cap out instead of burning the budget) */
    BYTE    snapFlat;          /* last commit was near-uniform: a splash screen the window may
                                  still replace with real content — keep refreshing */
    BYTE    snapFlatTries;     /* consecutive flat commits (SNAP_FLAT_MAX_TRIES then accept) */
    DWORD   snapLastTry;       /* last flat-refresh attempt (GetTickCount): paces retries */
    BYTE    cloakCls;          /* 0 uncloaked, 1 = DWM_CLOAKED_APP, 2 = shell cloak; set by
                                  FastCollect from the first snapshot. An APP-cloaked window's desktop API often
                                  still reports the current desktop, and DWM does not compose
                                  it — its live thumbnail paints black exactly like a foreign
                                  desktop's (the black explorer/shell tiles), so it parks and
                                  snapshots the same way. */
    /* Build 4.04: the DWM thumbnails left WinInfo — they live in a shared pool sized by the
       REAL overlay count (s_thumbs/s_thumbRc, indexed WinThumbs(wi)[slot]) instead of sixteen
       HTHUMBNAIL+RECT pairs per window, most of which no session ever uses. */
    void*  iconPx;                    /* premultiplied BGRA icon pixels made ONCE by the collector
                                         ([32 px small][64 px fallback] in one heap block); the D2D
                                         painters upload from here with no HICON conversion. NULL =
                                         not converted yet (the collector's ensure pass fills it);
                                         the GDI painter keeps drawing the HICON directly. */
    DWORD  iconSer;                   /* Build 4.05: bumped on every conversion commit — the D2D
                                         upload cache keys on (pointer, serial), so a heap-recycled
                                         address can never serve a stale bitmap */
    BYTE   audio;                     /* an audio session of this process is peaking (collector's
                                         WASAPI meter; 750 ms silence hold against flicker) */
    BYTE   audioMuted;                /* Build 4.05: every audio session of this process is muted
                                         (ISimpleAudioVolume, folded like the peak); a muted window
                                         keeps its badge so the click that unmutes it stays put */
    /* Build 4.07: audio attribution. A WASAPI session does not always belong to the window's
       process: Chromium (Chrome/Opera/Edge) plays in a child "Audio Service" process, and
       packaged apps (the Windows 11 Media Player among them) own no top-level window —
       ApplicationFrameHost.exe does. audSess lists the session pids credited to THIS window
       on the last tick (the mute toggle sends exactly these), aumid caches the window's
       AppUserModelID once for the packaged-app match. */
    DWORD  audSess[AUD_SESS_PER_WIN]; /* session pids attributed to this window */
    BYTE   audNSess;                  /* 0..AUD_SESS_PER_WIN */
    WCHAR  aumid[130];                /* window AUMID cache; empty = not fetched / not packaged
                                         (130 = APPLICATION_USER_MODEL_ID_MAX_LENGTH) */
} WinInfo;

/* useful identity is more than HWND: Windows reuses HWND values, so the process id rides along */
typedef struct { HWND hwnd; DWORD pid; } WinIdent;

/* both point into LangReload's section buffer: no copies, no length limits */
typedef struct { LPCWSTR eng; LPCWSTR tr; } TrPair;

#endif
