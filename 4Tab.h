/* 4Tab.h — Build 3.54 (C++23) */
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
#define APP_VERSION     L"3.54"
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
#define MAX_SEARCH      128
#define MAX_TR          256
#define MAX_LANGS       32

/* (the Win11 tile geometry block — TILE_W_D, HDR_H_D, RING_* and friends — lives in
   4TabD2D.h, the shared Win11 geometry header used by the GDI panel renderer */

#define WM_APP_TRAY     (WM_APP + 1)
#define WM_APP_HOTKEY   (WM_APP + 2)   /* wParam: direction (0 next, 1 prev, 2 down, 3 up); lParam: chord owner (0 Alt+Tab, 1 tray open, 2 Ctrl+Alt+Tab sticky, 3 Win+Tab sticky) */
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
#define WM_APP_PREFS    (WM_APP + 20)  /* deferred from the tray menu: Settings dialog */
#define WM_APP_ABOUT    (WM_APP + 21)  /* deferred from the tray menu: About dialog */
#define WM_APP_FORCEFG  (WM_APP + 40) /* activate a tray dialog after it is shown (optional) */

#define ACT_CLOSE       1
#define ACT_MIN         2
#define ACT_MAX         3
#define ACT_ENDTASK     4
#define ACT_MOVE_MON    5   /* move the window onto the panel's monitor (all-windows mode) */

/* The defaults ride the struct as C++23 default member initializers: LoadSettings() overrides
   them from the INI, and the old 17-field positional aggregate at the definition of g_cfg —
   one wrong index away from shipping flipped defaults — is gone (Build 3.08c). The struct is
   NAMED: MSVC's C7626 rejects default member initializers inside an unnamed class used in a
   typedef name, while the same initializers are fine once it has a tag. */
typedef struct Settings {
    int   showOnAllMonitors = 0;
    int   activeIsCursor = 1;
    int   onlyOnThisMonitor = 1;
    int   startWithWindows = 0;
    int   paused = 0;
    int   background = 0;   /* 0 see-through, 1 blurred (acrylic), 2 solid */
    int   colours = 0;      /* 0 follow Windows, 1 dark, 2 light */
    int   updates = 1;      /* check GitHub for a newer build in the background */
    int   findMouse = 0;    /* Find My Mouse: double left-Ctrl spotlight (off by default) */
    int   selectOnHover = 1;/* select the tile under the pointer (Windows 11 behaviour, on by default) */
    int   replaceWinTab = 1;/* intercept Win+Tab and show 4Tab instead of Task View (on by default) */
    int   fullFrames = 0;   /* opt-in: keep one small in-memory frame of a fullscreen-mode foreground
                               so its tile can show a real preview (off by default; memory only) */
    int   findShake = 1;    /* Find My Mouse also fires on a mouse shake, PowerToys' other activation
                               (the detector is armed only after seconds of input silence) */
    int   vdMode = 0;       /* 0 list the current virtual desktop only (Windows 11 Alt+Tab default),
                               1 list every desktop, foreign tiles labelled like Task View */
    int   panelAnchor = 0;  /* 0 centre the panel in the work area (default), 1 pin it to the edge
                               opposite the taskbar */
    int   fmmD2D = 1;       /* Direct2D (GPU DComp panel + FMM) is the default; GDI is emergency fallback only */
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
    WCHAR  title[MAX_TITLE];
    WCHAR  exe[64];
    WORD   titleLen, exeLen;          /* cached lengths: hot GDI paint avoids rescanning strings */
    WCHAR  cls[40];                   /* window class name: one GetClassNameW per new window, no message */
    RECT   rcWin;                     /* window rect, fetched message-free at every snapshot pass */
    BYTE   fsClass;                   /* 0 windowed, 1 covers a monitor (borderless: thumbnail ok),
                                         2 covers a monitor whose mode changed (exclusive: thumbnail
                                         would be black — frame cache or fallback tile) */
    HTHUMBNAIL thumbs[MAX_MONITORS];  /* one DWM thumbnail per overlay slot */
    RECT   thumbRc[MAX_MONITORS];     /* destination last given to each thumbnail: unchanged = no DWM call */
    GUID   vdId;                      /* virtual desktop the window sits on (shell, collector thread) */
    BYTE   vdCur;                     /* 0 unknown, 1 on the current desktop, 2 on another one */
    BYTE   vdOk;                      /* vdId is valid (the shell answered GetWindowDesktopId) */
    /* cached DWM thumbnail source size (Build 3.02): the per-tile-per-show round trip is gone;
       re-queried only on (re)registration or when the window resized (rcWin decides — a
       minimized window's parked (-32000) rect never invalidates the cached restore size) */
    int    srcW, srcH;                /* last DwmQueryThumbnailSourceSize answer */
    int    srcRcW, srcRcH;            /* the window rect the answer was taken under */
    BYTE   srcOk;                     /* srcW/srcH are valid */
} WinInfo;

/* useful identity is more than HWND: Windows reuses HWND values, so the process id rides along */
typedef struct { HWND hwnd; DWORD pid; } WinIdent;

/* eng must hold the LONGEST catalogue key verbatim: the four long preference-tooltip keys
   (Frame cache / Shake / Virtual desktops / Panel anchor) run 160-191 chars in every
   catalogue. LangReload copies keys with lstrcpynW(…, sizeof eng) — a smaller buffer
   truncated them at load, Tr() then never matched and those tooltips silently stayed
   English in all ten languages (Build 3.08b). */
typedef struct { WCHAR eng[224]; WCHAR tr[256]; } TrPair;

#endif
