/* 4TabD2D.h — Build 4.06 — Direct2D is the default panel renderer (GPU-resident DComp, D2D-DC fallback)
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
/* Build 4.06: the UseScrollbar mode keeps every tile at the full Win11 size (TILE_W_D above)
   and scrolls the list vertically. SB_MAX_COLS is the column cap Windows 11's own grid uses;
   the strip rides SB_GAP_D right of the tile field — a tile's selection-ring inflation
   (RING_GAP+RING_DARK+RING_W+3 = 12 dp) never reaches it — SB_W_D is its width and the
   thumb is never shorter than SB_THUMB_MIN_D. */
#define SB_MAX_COLS     4
#define SB_GAP_D        14
#define SB_W_D          8
#define SB_THUMB_MIN_D  24
/* Build 4.08: Windows 11 draws its overlay scrollbar as a thin capsule at rest that
   widens to the strip's full width only while the pointer is on it or a drag is in flight.
   Build 4.09: the at-rest capsule thins to 3 dp and hugs the strip's right edge (2 dp from
   the panel's edge, measured on the native capture) — it widens leftward, never rightward. */
#define SB_THUMB_REST_D 3

/* Build 4.05: THE audio badge rect in a tile header — hugging the close box, spanning the
   header band. The GDI paint, the Direct2D paint and the click hit-test (AudioBadgeHit in
   4Tab.cpp) all derive it from here so the three can never drift: both renderers scale
   their metrics with the same Sc() macro, so one client-coordinate rect serves both. */
/* One source for both painters: scaling, per-dpi metrics, the rectangles inside a tile and the
   glyphs it shows. 4Tab.cpp (GDI) and 4TabD2D.cpp (Direct2D) only differ in how they draw. */
static __inline int Sc(int v, int dpi) { return (v * dpi + 48) / 96; }

/* icon pixel blocks, top-down premultiplied BGRA: the 32 px header icon, followed by a pointer to
   the 64 px no-thumbnail icon, which stays NULL until a tile actually needs it */
#define ICON_PX_SMALL 32
#define ICON_PX_BIG   64
#define ICON_PX_OFFB  (ICON_PX_SMALL * (ICON_PX_SMALL << 2))

typedef struct TileMetrics {
    int hdr, R, ic, ins, gap, dk, rw, tagH, pad, fb, iconX, textX, numW, numGap, strip, mx, searchTop;
} TileMetrics;

static __inline void TileMetricsAt(TileMetrics* m, int dpi)
{
    m->hdr = Sc(HDR_H_D, dpi);
    m->R = Sc(CORNER_D, dpi);
    m->ic = Sc(ICON_D, dpi);
    m->ins = Sc(THUMB_INSET_D, dpi);
    m->gap = Sc(RING_GAP_D, dpi);
    m->dk = Sc(RING_DARK_D, dpi);
    m->rw = Sc(RING_W_D, dpi);
    m->tagH = Sc(15, dpi);
    m->pad = Sc(RING_GAP_D + RING_DARK_D + RING_W_D + 3, dpi); /* selection ring + slack */
    m->fb = Sc(THUMB_FALLBACK_D, dpi);
    m->iconX = Sc(ICON_X_D, dpi);
    m->textX = Sc(TEXT_X_D, dpi);
    m->numW = Sc(16, dpi);
    m->numGap = Sc(4, dpi);
    m->strip = Sc(STRIP_D, dpi);
    m->mx = Sc(MARGIN_X_D, dpi);
    m->searchTop = Sc(8, dpi);
}

/* a held press shrinks the whole card ~4.6 % around its centre */
static __inline void TilePressShrink(RECT* t)
{
    int dx = (t->right - t->left) / 44, dy = (t->bottom - t->top) / 44;
    t->left += dx; t->right -= dx; t->top += dy; t->bottom -= dy;
}

/* the tenth tile answers to 0 */
static __inline WCHAR TileDigit(int idx) { return (WCHAR)(idx < 9 ? L'1' + idx : L'0'); }
static __inline WCHAR TileAudioGlyph(int muted, int mdl) { return (WCHAR)(mdl ? (muted ? 0xE74F : 0xE768) : 0x266A); }

static __inline void AudioBadgeRect(const RECT* t, int hdr, int numW, RECT* ar)
{
    ar->right  = t->right - hdr;
    ar->left   = ar->right - numW;
    ar->top    = t->top;
    ar->bottom = t->top + hdr;
}

typedef struct TileBox {
    RECT thumb, close, audio, num, title, tag;
    int iconX, iconY;          /* header icon */
    int fbX, fbY;              /* centred no-thumbnail icon */
} TileBox;

/* audio and num are only meaningful when the tile has a speaker badge / a jump digit */
static __inline void TileBoxesAt(const RECT* t, const TileMetrics* m, int tagH, int audio, int digit, TileBox* b)
{
    b->thumb.left = t->left + m->ins; b->thumb.top = t->top + m->hdr;
    b->thumb.right = t->right - m->ins; b->thumb.bottom = t->bottom - m->ins - tagH;
    b->close.left = t->right - m->hdr; b->close.top = t->top; b->close.right = t->right; b->close.bottom = t->top + m->hdr;
    b->title.left = t->left + m->textX; b->title.top = t->top; b->title.right = b->close.left; b->title.bottom = b->close.bottom;
    if (audio) {
        AudioBadgeRect(t, m->hdr, m->numW, &b->audio);
        b->title.right = b->audio.left - m->numGap;
    }
    if (digit) {
        b->num = b->title;
        b->num.left = b->title.right - m->numW;
        b->title.right = b->num.left - m->numGap;
    }
    b->tag.left = b->thumb.left; b->tag.right = b->thumb.right;
    b->tag.top = t->bottom - m->ins - tagH; b->tag.bottom = t->bottom - m->ins;
    b->iconX = t->left + m->iconX;
    b->iconY = t->top + ((m->hdr - m->ic) >> 1);
    b->fbX = (b->thumb.left + b->thumb.right - m->fb) / 2;
    b->fbY = (b->thumb.top + b->thumb.bottom - m->fb) / 2;
}

#ifdef __cplusplus
extern "C" {
#endif

typedef struct D2dTheme {
    COLORREF panel, tileSel, tileUnsel, stroke, text, textDim, ring, thumbStroke;
    /* Build 4.08: the Windows 11 overlay-scrollbar colours (pre-blended solids so the GDI and
       the Direct2D paint match exactly) plus the hot flag — the strip widens while the pointer
       hovers it or a thumb drag is in flight. */
    COLORREF sbThumbC, sbTrackC;
    /* Build 4.06: the UseScrollbar strip, in panel coordinates — the renderers draw it only
       when sbOn is set (full paints; a dirty pass never crosses the strip, because the
       tiles' ring inflation stops SB_GAP_D short of it). FillD2dTheme zeroes it, so every
       caller without an Overlay (warm-up, dirty passes) renders exactly as before.
       Build 4.08: these are the DRAW rects (ScrollbarDrawRects), not the hit geometry —
       sbTrack is empty while the strip is at rest and the thumb is the thin capsule. */
    RECT sbTrack, sbThumb;
    BYTE sbOn, sbHot;
} D2dTheme;

typedef struct D2dTileDesc {
    RECT  tr;
    const WCHAR* title;       /* borrowed from the window cache, valid under g_csWin */
    const void* iconPxS;      /* Build 4.04: premultiplied BGRA pixels made by the collector
                                 (32 px header block), replacing the old HICON + conversion
                                 LRU: the renderer uploads directly, no DrawIconEx and no
                                 HICON invalidation queue (uploads cache in D2dOverlayState,
                                 keyed by the block's commit serial — see iconSer below).
                                 NULL = not converted yet (draw no icon). */
    const void* iconPxF;      /* the same block's 64 px fallback icon (no-thumbnail tiles) */
    UINT32 iconSer;           /* Build 4.05: the block's commit serial — the renderer's upload
                                 cache keys on (pointer, serial) so a recycled heap address
                                 can never serve a stale bitmap */
    BYTE  sel, hot, hotX, noThumb;
    BYTE  excluded;           /* Build 4.35: user-excluded tile drawn dimmed/gray while Shift shows it */
    BYTE  audio;              /* Build 4.04: draw the speaker glyph in the header */
    BYTE  audioMuted;         /* Build 4.05: the badge doubles as a mute toggle — muted tiles
                                 draw the mute glyph (U+E74F) or a struck-through note */
    BYTE  titleLen, vdLabelLen, fsLabelLen;
    int   tileIdx;
    int   vdOrdinal;
    const WCHAR* vdLabel;     /* 4.18: pointer into the shared Desktop-N cache (or NULL) */
    /* exclusive-fullscreen fallback (noThumb tiles): the cached frame's bits (read-only
       borrow, copied by the renderer into a bitmap immediately, always under g_csWin) or,
       when no frame exists, the labelled black tile. fsLabel points at Tr() text (stable
       for the session language) — no per-tile copy. */
    const void* fsBits;
    int   fsW, fsH;
    UINT  fsGen;
    const WCHAR* fsLabel;
    /* Build 4.12: foreign-desktop fallback (noThumb tiles, fsBits empty): the collector's
       PrintWindow snapshot, borrowed under g_csWin like fsBits and drawn aspect-fit and
       centred (a live DWM thumbnail of this source painted black — see 4Tab.cpp). snapSer
       keys the renderer's upload cache so a recycled DIB address never serves a stale
       bitmap. NULL = no snapshot yet (the tile keeps the centred app icon). */
    const void* snapBits;
    int   snapW, snapH;
    DWORD snapSer;
} D2dTileDesc;

typedef struct D2dOverlayState {
    void* rt;
    void* tfTitle;
    void* tfSmall;
    void* tfSearch;
    void* tfGlyph;
    void* altTf[4];           /* Build 4.16: the other DPI's title/small/search/glyph formats */
    int   altDpi;
    BYTE  altGlyphMdl;
    void* brushes;            /* FrameBrushes* cached on the RT */
    /* Build 4.12 (VRAM): uploads of the exclusive-fullscreen frame, already scaled to the
       tile's DRAW size — a fraction of the panel instead of the full monitor (33 MB → ~3 MB
       at 2160p). Keyed by (frame generation, draw size): same-DPI monitors share one slot,
       a mixed-DPI topology keeps one per distinct tile size. Bitmaps are RT-owned — the
       cache dies with the RT in D2dReleaseOverlay. */
#define FS_BMP_RING 3
#define SNAP_BMP_N 32
    struct {
        void* bmp;
        UINT  gen;
        int   w, h;
    } fsRing[FS_BMP_RING];
    unsigned fsClock;         /* unsigned semantics: it only counts slot misses — a signed int
                                 could wrap negative and index behind the ring after 2^31 */
    /* Build 4.12: serial-keyed uploads of the foreign-desktop snapshots. The same (pointer,
       serial) discipline as the icon cache: 4Tab.cpp bumps snapSer on every capture commit,
       so a DIB address recycled by the pool can never serve a stale bitmap. Bitmaps are
       RT-owned — the cache dies with the RT in D2dReleaseOverlay. */
    struct {
        const void* px;
        DWORD ser;
        int w, h;
        void* bmp;
    } snapCache[SNAP_BMP_N];
    UINT32 snapClock;
    int   snapMru;            /* Build 4.20: repeated dirty paints hit the last snapshot directly */
    /* Build 4.05: serial-keyed uploads of the collector's icon pixel blocks. The serial
       changes every time a block is remade, so a heap-recycled pointer can never serve a
       stale bitmap; the two halves (32 px header icon, 64 px fallback) cache independently.
       Bitmaps are RT-owned — the cache dies with the RT in D2dReleaseOverlay. Before this
       cache every repaint re-uploaded every visible icon (hover, selection and audio ticks
       all paid full CreateBitmap + GPU copy). */
    struct {
        const void* px;
        UINT32 ser;
        void* bmp;
    } iconCache[96];
    UINT32 iconClock;         /* round-robin victim when the cache is full */
    int   iconMru;            /* Build 4.20: last-hit shortcut for repeated tile repaints */
    int   fontDpi;
    BYTE  glyphMdl;           /* 1 = Segoe MDL2 U+E8BB (matches GDI CloseGlyph on Win10+) */
    HDC   boundDc;            /* backing DIB DC associated with this target */
    int   boundW, boundH;
    int   boundFull;          /* last BindDC covered the full panel, not a dirty sub-rect */
} D2dOverlayState;

/* GPU-resident Alt-Tab panel (default when UseDirect2D is on). Per monitor: composition
   target + flip-sequential swapchain + buffer-0 target bitmap. Shared across all monitors:
   one ID2D1DeviceContext, fonts, brushes and the icon upload cache (so multi-monitor does
   not re-upload the same icons or duplicate text formats). No CPU DIB. Every call repaints
   the whole panel. Returns 0 on any unsupported API/device/present failure; caller must
   switch the host HWND back to the layered D2D-DC/GDI path before retrying. */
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
    void* visual;             /* IDCompositionVisual*: empty root of the five parts */
    void* part[5];            /* IDCompositionVisual*: spotlight sprite, then top/bottom/left/right dim */
    void* spot;               /* IDCompositionSurface*: the hole + feather sprite (freed at hide) */
    void* tile;               /* IDCompositionSurface*: small solid dim, scaled over the rest */
    int   w, h;               /* monitor size */
    int   half;               /* half side of the sprite as rendered */
    unsigned dim;             /* intensity both surfaces were rendered with */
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
void D2dGpuPanelTrim(void);                 /* hand driver caches back once idle swapchains are gone */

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
void D2dGpuPanelFree(D2dGpuPanelState* s);
void D2dGpuPanelShutdown(void);        /* call after every per-monitor state has been freed */
void D2dGpuPanelInvalidateFrameBitmap(void); /* drop the shared fullscreen-frame D2D bitmap */

void D2dAllowSoftware(void);      /* "/timing" only: let D2D and D3D fall back to software */

#ifdef __cplusplus
}
#endif
#endif
