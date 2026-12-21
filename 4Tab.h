/* 4Tab.h — Build 2.19 */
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
   would add a Windows 8.1+ load-time import. 4Tab binds it at run time (MonitorDpi in 4Tab.c). */
#include <dwmapi.h>
#include <wchar.h>
#include <shobjidl.h>                /* IShellItem / IShellItemImageFactory: Store app icons */
#include <propsys.h>                 /* IPropertyStore: the Store apps' AppUserModelID */

#include "resource.h"

#define APP_NAME        L"4Tab"
#define APP_VERSION     L"2.19"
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

/* Windows 11 Alt-Tab geometry, in device-independent pixels (96 dpi = 1.0).
   Measured on a 150 % Windows 11 capture: tile 477x307 px, header 49 px, gap 32 px,
   header icon ~30 px and title text ~24 px — 20 dp and -15 at 96 dpi. */
#define TILE_W_D        318
#define TILE_H_D        205
#define HDR_H_D         33
#define GAP_D           21
#define MARGIN_X_D      46
#define MARGIN_Y_D      11
#define CORNER_D        8
#define ICON_D          20
#define ICON_X_D        12
#define TEXT_X_D        40
#define THUMB_INSET_D   3
#define THUMB_FALLBACK_D 48        /* centred icon when DWM gives no thumbnail */
#define RING_GAP_D      4
#define RING_DARK_D     2
#define RING_W_D        3
#define STRIP_D         40
#define EMPTY_W_D       360
#define EMPTY_H_D       80
#define PANEL_MAX_W_PCT 84
#define PANEL_MAX_H_PCT 74

#define WM_APP_TRAY     (WM_APP + 1)
#define WM_APP_HOTKEY   (WM_APP + 2)   /* wParam: direction (0 next, 1 prev, 2 down, 3 up); lParam: chord owner (0 Alt+Tab, 1 tray open, 2 Ctrl+Alt+Tab sticky, 3 Win+Tab sticky) */
#define WM_APP_WARM     (WM_APP + 3)   /* startup: build the theme, overlay windows and fonts while idle */
#define WM_APP_HIDE     (WM_APP + 4)   /* wParam: 1 = switch to the selection */
#define WM_APP_SEARCH   (WM_APP + 5)   /* wParam: character, or VK_BACK */
#define WM_APP_ACTION   (WM_APP + 6)   /* wParam: ACT_* on the selected tile */
#define WM_APP_JUMP     (WM_APP + 7)   /* wParam: 0-based tile to switch to */
#define WM_APP_FMM      (WM_APP + 8)   /* Find My Mouse: wParam 1 = show, 0 = hide */
#define WM_APP_THUMBS   (WM_APP + 12)  /* deferred DWM thumbnail registration after first chrome frame */
#define WM_APP_ASYNC    (WM_APP + 9)   /* collector thread published new data; wParam: 1 = fields changed, 2 = the window set changed */
                                  /* (WM_APP + 10) = WM_APP_UPDATEDONE, see 4TabUpdate.h */
#define WM_APP_RECONCILE (WM_APP + 11) /* a watched session window died or retitled: reconcile the visible session */
#define WM_APP_PREFS    (WM_APP + 20)  /* deferred from the tray menu: Settings dialog */
#define WM_APP_ABOUT    (WM_APP + 21)  /* deferred from the tray menu: About dialog */
#define WM_APP_FORCEFG  (WM_APP + 40) /* activate a tray dialog after it is shown (optional) */

#define ACT_CLOSE       1
#define ACT_MIN         2
#define ACT_MAX         3
#define ACT_ENDTASK     4

typedef struct {
    int   showOnAllMonitors;
    int   activeIsCursor;
    int   onlyOnThisMonitor;
    int   startWithWindows;
    int   paused;
    int   background;   /* 0 see-through, 1 blurred (acrylic), 2 solid */
    int   colours;      /* 0 follow Windows, 1 dark, 2 light */
    int   updates;      /* check GitHub for a newer build in the background */
    int   findMouse;    /* Find My Mouse: double left-Ctrl spotlight (off by default) */
    int   selectOnHover;/* select the tile under the pointer (Windows 11 behaviour, on by default) */
    int   replaceWinTab;/* intercept Win+Tab and show 4Tab instead of Task View (on by default) */
    int   fullFrames;   /* opt-in: keep one small in-memory frame of a fullscreen-mode foreground
                           so its tile can show a real preview (off by default; memory only) */
    int   findShake;    /* Find My Mouse also fires on a mouse shake, PowerToys' other activation
                           (the detector is armed only after seconds of input silence) */
    int   vdMode;       /* 0 list the current virtual desktop only (Windows 11 Alt+Tab default),
                           1 list every desktop, foreign tiles labelled like Task View */
    int   panelAnchor;  /* 0 centre the panel in the work area (default), 1 pin it to the edge
                           opposite the taskbar */
    WCHAR lang[16];
} Settings;

typedef struct {
    HWND   hwnd;
    HMONITOR hMon;
    DWORD  pid;
    LONG   gen;                       /* collector generation the title was last fetched under */
    HICON  icon;                      /* real icon (collector thread), borrowed or owned */
    HICON  clsIcon;                   /* message-free class icon: shown until icon arrives */
    BYTE   ownIcon;                   /* icon is ours (Store apps): destroy on replacement */
    BYTE   seeded;                    /* exe name + class icon are filled once per entry */
    BYTE   haveIcon;
    BYTE   iconTries;                 /* consecutive blank GETICON timeouts (AltTabio #81): retry before cooldown */
    BYTE   dirty;                     /* collector changed a field: repaint the tile */
    WCHAR  title[MAX_TITLE];
    WCHAR  exe[64];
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
} WinInfo;

/* useful identity is more than HWND: Windows reuses HWND values, so the process id rides along */
typedef struct { HWND hwnd; DWORD pid; } WinIdent;

typedef struct { WCHAR eng[128]; WCHAR tr[256]; } TrPair;

#endif
