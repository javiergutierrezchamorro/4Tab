/* 4TabD2D.h — Build 4.03 — Direct2D is the default panel renderer (GPU-resident DComp, D2D-DC fallback)
   plus the Find My Mouse DirectComposition spotlight. GDI is emergency fallback only. */
#ifndef _4TAB_D2D_H_
#define _4TAB_D2D_H_

#include <windows.h>

/* ---- Windows 11 Alt-Tab geometry, in device-independent pixels (96 dpi = 1.0) ----
   THE one definition, included by both paint paths (4Tab.cpp's GDI and 4TabD2D.cpp's
   Direct2D) so the two renderers can never drift apart. Measured on a 150 % Windows 11
   capture: tile 477x307 px, header 49 px, gap 32 px, header icon ~30 px and title text
   ~24 px — 20 dp and -15 at 96 dpi. */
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

#ifdef __cplusplus
extern "C" {
#endif

typedef struct D2dTheme {
    COLORREF panel, tileSel, tileUnsel, stroke, text, textDim, ring, thumbStroke;
} D2dTheme;

typedef struct D2dTileDesc {
    RECT  tr;
    const WCHAR* title;       /* borrowed from the window cache, valid under g_csWin */
    HICON icon;
    BYTE  sel, hot, hotX, noThumb;
    BYTE  titleLen, vdLabelLen, fsLabelLen;
    int   tileIdx;
    int   vdOrdinal;
    WCHAR vdLabel[48];        /* pre-formatted translated tag — the GDI paint's own label */
    /* exclusive-fullscreen fallback (noThumb tiles): the cached frame's bits (read-only
       borrow, copied by the renderer into a bitmap immediately, always under g_csWin) or,
       when no frame exists, the labelled black tile. fsLabel is only filled for these tiles
       (48 = the same buffer the GDI paint uses — some translations run past 30 chars). */
    const void* fsBits;
    int   fsW, fsH;
    UINT  fsGen;
    WCHAR fsLabel[48];
} D2dTileDesc;

typedef struct D2dOverlayState {
    void* rt;
    void* tfTitle;
    void* tfSmall;
    void* tfSearch;
    void* tfGlyph;
    void* brushes;            /* FrameBrushes* cached on the RT */
    void* fsBmp;              /* ID2D1Bitmap of the fullscreen frame (keyed by fsGen) */
    UINT  fsGen; int fsW, fsH;
    int   fontDpi;
    BYTE  glyphMdl;           /* 1 = Segoe MDL2 U+E8BB (matches GDI CloseGlyph on Win10+) */
    HDC   boundDc;            /* backing DIB DC associated with this target */
    int   boundW, boundH;
    int   boundFull;          /* last BindDC covered the full panel, not a dirty sub-rect */
} D2dOverlayState;

/* GPU-resident panel (default Direct2D path since 3.51).
   Per monitor: composition target + flip-sequential swapchain + buffer-0 target bitmap.
   Shared across all monitors: one ID2D1DeviceContext, fonts, brushes and icon cache (so
   multi-monitor does not re-upload the same icons or duplicate text formats). No CPU DIB. */
typedef struct D2dGpuPanelState {
    void* swapChain;          /* IDXGISwapChain1* */
    void* target;             /* IDCompositionTarget* */
    void* visual;             /* IDCompositionVisual* */
    void* bitmap;             /* ID2D1Bitmap1*: target wrapper of swapchain buffer 0 */
    HWND  hwnd;
    UINT  width, height;
    BYTE  pending;            /* must be presented again once the host is visible */
    UINT64 bytes;             /* accounted swapchain bytes (two BGRA buffers) */
} D2dGpuPanelState;

/* ---- Find My Mouse on the Direct2D path (Build 3.03) ----
   One DirectComposition visual per monitor surface: the dim + radial hole are drawn by D2D
   into the composition surface, so no CPU DIB exists, no per-pixel carve runs and nothing
   resident stays behind after the spotlight hides. dcomp.dll and d3d11.dll are bound at run
   time — the load-time import set stays Vista-clean. The host window must NOT carry
   WS_EX_LAYERED (CreateTargetForHwnd refuses it). */
typedef struct FmmD2dMon {
    void* target;             /* IDCompositionTarget*  */
    void* visual;             /* IDCompositionVisual*  */
    void* surface;            /* IDCompositionSurface* (created at first draw, freed at hide) */
    int   w, h;               /* surface size, for the update-rect clamp */
} FmmD2dMon;

int  FmmD2dWarm(void);                      /* D2D 1.x device + dcomp bound; 0 = unavailable */
void FmmD2dShutdown(void);                  /* releases the shared D3D/D2D/DComp objects */
int  FmmD2dEnsure(FmmD2dMon* s, HWND hWnd, int w, int h);   /* target + visual for one monitor */
void FmmD2dFree(FmmD2dMon* s);                              /* everything, including the target */
void FmmD2dDropSurface(FmmD2dMon* s);                       /* surface only (memory back at hide) */
int  FmmD2dRender(FmmD2dMon* s, int cx, int cy, int r, const RECT* dirty, unsigned dim);
int  FmmD2dCommit(void);                    /* success is required before a frame is considered presented */

int  D2dWarm(void);
void D2dShutdown(void);
void D2dReleaseOverlay(D2dOverlayState* s);
void D2dInvalidateFrameBitmap(D2dOverlayState* s); /* release the per-overlay copy when the cache drops */
void D2dInvalidateIcon(HICON icon);               /* release cached bitmaps before an HICON is retired */

int  D2dRenderPanel(D2dOverlayState* s, HDC hdc, int bw, int bh, int dpi,
                    const D2dTheme* th, const D2dTileDesc* tiles, int nTiles,
                    const WCHAR* searchLabel, const WCHAR* emptyMsg);

/* For a dirty render, tiles is prefiltered to descriptors whose D2D paint bounds intersect
   dirty. The dirty area is cleared and only those candidate tiles are redrawn; the caller
   presents the dirty rectangle from the backing DIB. */
int  D2dRenderDirty(D2dOverlayState* s, HDC hdc, int bw, int bh, int dpi,
                    const D2dTheme* th, const D2dTileDesc* tiles, int nTiles,
                    const RECT* dirty, int nDirty, const WCHAR* searchLabel);

/* Ensure the shared D3D11 / D2D / DirectComposition device chain only (no per-monitor
   swapchain). Safe from idle warm-up; first real paint creates swapchains at the correct
   size. Returns 0 if hardware is unavailable. */
int  D2dGpuPanelWarm(void);

/* Convert the session's tile icons into D2D bitmaps for the shared panel context without
   rendering or presenting (Build 4.03): the ALT-down prepaint cannot paint a hidden DComp
   swapchain, so without this the show's first frame paid every DrawIconEx + staging-DIB +
   CreateBitmap conversion on its critical path. Misses pay that cost here, off the show
   path; hits are one hash lookup. No swapchain required — the icon LRU is a device
   resource. pxSmall = header icon size, pxFallback = centred fallback size (the exact
   values the renderer derives from dpi). Returns 0 if the device chain is unavailable. */
int  D2dGpuPanelPrefetchIcons(const HICON* icons, int n, int pxSmall, int pxFallback);

/* GPU-resident Alt-Tab panel (default when UseDirect2D is on). Every call repaints the
   whole panel. Returns 0 on any unsupported API/device/present failure; caller must switch
   the host HWND back to the layered D2D-DC/GDI path before retrying. */
int  D2dGpuPanelRender(D2dGpuPanelState* s, HWND hwnd, int bw, int bh, int dpi,
                       const D2dTheme* th, const D2dTileDesc* tiles, int nTiles,
                       const WCHAR* searchLabel, const WCHAR* emptyMsg);
/* Same as D2dGpuPanelRender but paints/presents only dirty rects (selection/hover). */
int  D2dGpuPanelRenderDirty(D2dGpuPanelState* s, HWND hwnd, int bw, int bh, int dpi,
                            const D2dTheme* th, const D2dTileDesc* tiles, int nTiles,
                            const WCHAR* searchLabel, const WCHAR* emptyMsg,
                            const RECT* dirty, int nDirty);
int  D2dGpuPanelIsReady(const D2dGpuPanelState* s);
int  D2dGpuPanelNeedsPresent(const D2dGpuPanelState* s);
void D2dGpuPanelDeferUntilVisible(D2dGpuPanelState* s);
/* Last GPU-panel failure, retained after teardown so the tray/About can identify the fallback. */
enum D2D_GPU_PANEL_FAILURE {
    D2D_GPU_FAIL_NONE = 0,
    D2D_GPU_FAIL_ARGUMENT,
    D2D_GPU_FAIL_D2D_WARM,
    D2D_GPU_FAIL_D3D_LIBRARY,
    D2D_GPU_FAIL_D3D_CREATE,
    D2D_GPU_FAIL_DXGI_DEVICE,
    D2D_GPU_FAIL_D2D_DEVICE,
    D2D_GPU_FAIL_DCOMP_LIBRARY,
    D2D_GPU_FAIL_DCOMP_DEVICE,
    D2D_GPU_FAIL_DXGI_FACTORY,
    D2D_GPU_FAIL_SWAPCHAIN,
    D2D_GPU_FAIL_DCOMP_TARGET,
    D2D_GPU_FAIL_DCOMP_VISUAL,
    D2D_GPU_FAIL_DCOMP_ATTACH,
    D2D_GPU_FAIL_DCOMP_COMMIT,
    D2D_GPU_FAIL_D2D_CONTEXT,
    D2D_GPU_FAIL_SWAPCHAIN_BUFFER,
    D2D_GPU_FAIL_D2D_BITMAP,
    D2D_GPU_FAIL_RESIZE,
    D2D_GPU_FAIL_FONTS,
    D2D_GPU_FAIL_DRAW,
    D2D_GPU_FAIL_PRESENT,
    D2D_GPU_FAIL_MEMORY,
    D2D_GPU_FAIL_WINDOW_STYLE = 32,
    D2D_GPU_FAIL_WINDOW_SIZE,
    D2D_GPU_FAIL_INPUT_REGION,
    D2D_GPU_FAIL_WINDOW_RECREATE
};
void D2dGpuPanelSetFailure(UINT stage, HRESULT hr);
void D2dGpuPanelGetFailure(UINT* stage, HRESULT* hr);
LPCWSTR D2dGpuPanelFailureName(UINT stage);
UINT D2dGpuPanelMemoryMiB(void);          /* approximate swapchain-buffer budget, not driver allocations */
void D2dGpuPanelFree(D2dGpuPanelState* s);
void D2dGpuPanelShutdown(void);        /* call after every per-monitor state has been freed */
void D2dGpuPanelInvalidateFrameBitmap(void); /* drop the shared fullscreen-frame D2D bitmap */

#ifdef __cplusplus
}
#endif
#endif
