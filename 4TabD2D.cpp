/* 4TabD2D.cpp — Direct2D renderers (product release 3.51).
   3.51: GPU-resident DirectComposition panel is the default whenever UseDirect2D is on
   (DirectCompositionPanel INI key removed). D2D-DC is the automatic fallback. Idle warm
   only brings up the shared D3D/D2D/DComp device chain; per-monitor swapchains are created
   at first real paint (correct size, no ResizeBuffers tax on first Alt-Tab).
   3.50: GPU panel paints into swapchain buffer 0 only (other flip buffers are read-only in
   D3D11) and always full-repaints — no damage history or GPU-to-GPU copies.
   Shared tile/text painter for DC-bound and GPU backends. Find My Mouse also uses hardware
   Direct2D/DirectComposition. No path uses WARP. */
#include "4TabD2D.h"
#include <d2d1_1.h>
#include <dwrite.h>
#include <d3d11.h>
#include <dxgi.h>
#include <dxgi1_2.h>
#include <dcomp.h>
#include <string.h>

#pragma comment(lib, "d2d1.lib")
#pragma comment(lib, "dwrite.lib")

#define RING_PAD_D       (RING_GAP_D + RING_DARK_D + RING_W_D + 3)

static ID2D1Factory*   g_d2d;
static IDWriteFactory* g_dwrite;
static void TitleLayoutCacheClear(void);


/* One UI-thread staging DIB is reused for every D2D icon cache miss. Previously every miss
   created/deleted a memory DC and DIB before copying its pixels into an RT bitmap. Icon sizes
   are stable for a panel session, so keeping one tiny (usually 20–48 px) staging surface removes
   handle churn and allocator work from the cold-icon path without adding a per-monitor surface. */
static HDC     g_iconStageDc;
static HBITMAP g_iconStageDib;
static HGDIOBJ g_iconStageOld;
static BYTE*   g_iconStageBits;
static int     g_iconStagePx;

/* ---- icon LRU (bitmaps tied to their owning RT) ----
   64 entries covers a typical multi-mon Alt+Tab set; overflow is true LRU, not a hard fail.
   Each entry holds a GPU bitmap — smaller cache = less VRAM when the panel is closed and the
   next show warms only the icons still on screen. */
enum { ICON_CACHE_N = 64, ICON_MAP_N = 128 };
struct IconEnt { HICON h; int px; ID2D1Bitmap* bmp; void* rt; ULONGLONG stamp; };
static IconEnt g_icons[ICON_CACHE_N];
static BYTE    g_iconMap[ICON_MAP_N];   /* slot -> compact cache index + 1; rebuilt after removals */
static int     g_iconN;
static ULONGLONG g_iconStamp;
/* Icon handles are retired by the collector thread, but their D2D bitmaps belong to the UI
   thread's single-threaded factory/render targets. Queue handle invalidations here and release
   the COM bitmaps at the start of the next UI render instead of calling Release cross-thread. */
/* The queue only needs to cover the cache: more than ICON_CACHE_N distinct retirements cannot
   all be represented by the LRU, so overflow safely becomes one full cache flush. */
enum { ICON_INVALIDATE_N = ICON_CACHE_N };
static SRWLOCK g_iconInvalidateLock = SRWLOCK_INIT;
static HICON g_iconInvalidate[ICON_INVALIDATE_N];
static unsigned g_iconInvalidateN;
static BYTE g_iconInvalidateAll;
static volatile LONG g_iconInvalidatePending; /* lock-free render-path check; queue fields remain SRW-locked */

static void IconStageFree(void)
{
    if (g_iconStageDc && g_iconStageOld) SelectObject(g_iconStageDc, g_iconStageOld);
    if (g_iconStageDib) DeleteObject(g_iconStageDib);
    if (g_iconStageDc) DeleteDC(g_iconStageDc);
    g_iconStageDc = nullptr;
    g_iconStageDib = nullptr;
    g_iconStageOld = nullptr;
    g_iconStageBits = nullptr;
    g_iconStagePx = 0;
}

static int IconStageEnsure(int px)
{
    BITMAPINFO bi = {};
    HDC dc;
    HBITMAP dib;
    HGDIOBJ old;
    BYTE* bits = nullptr;
    int cap;
    if (px < 1 || px > 256) return 0;
    /* One max-capacity DIB serves both the thumbnail icon and the smaller header icon. The
       old exact-size cache alternated between those two sizes on every cold tile, recreating
       a DC+DIB pair twice per window. Grow only; keep the prior stage alive if growth fails. */
    if (g_iconStageDc && g_iconStageDib && g_iconStageBits && g_iconStagePx >= px) return 1;
    cap = px > g_iconStagePx ? px : g_iconStagePx;
    dc = CreateCompatibleDC(NULL);
    if (!dc) return 0;
    bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bi.bmiHeader.biWidth = cap;
    bi.bmiHeader.biHeight = -cap * 2;                 /* lower half: scratch for icon masks */
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    bi.bmiHeader.biCompression = BI_RGB;
    dib = CreateDIBSection(dc, &bi, DIB_RGB_COLORS, (void**)&bits, NULL, 0);
    if (!dib || !bits) {
        if (dib) DeleteObject(dib);
        DeleteDC(dc);
        return 0;
    }
    old = SelectObject(dc, dib);
    if (!old || old == HGDI_ERROR) {
        DeleteObject(dib);
        DeleteDC(dc);
        return 0;
    }
    IconStageFree();
    g_iconStageDc = dc;
    g_iconStageDib = dib;
    g_iconStageOld = old;
    g_iconStageBits = bits;
    g_iconStagePx = cap;
    return 1;
}

static unsigned IconHash(HICON h, int px, void* rt)
{
    UINT_PTR v = ((UINT_PTR)h >> 4) ^ ((UINT_PTR)rt >> 4);
    v ^= (UINT_PTR)(unsigned)px * (UINT_PTR)0x9E3779B1u;
    v ^= v >> 16;
#if defined(_WIN64)
    v ^= v >> 32;
#endif
    v ^= v >> 7;
    return (unsigned)v & (ICON_MAP_N - 1);
}

static void IconMapInsert(int index)
{
    unsigned slot = IconHash(g_icons[index].h, g_icons[index].px, g_icons[index].rt);
    while (g_iconMap[slot]) slot = (slot + 1) & (ICON_MAP_N - 1);
    g_iconMap[slot] = (BYTE)(index + 1);
}

static void IconMapRebuild(void)
{
    ZeroMemory(g_iconMap, sizeof(g_iconMap));
    for (int i = 0; i < g_iconN; i++)
        if (g_icons[i].bmp) IconMapInsert(i);
}

static int IconCacheFind(HICON h, int px, void* rt)
{
    unsigned slot = IconHash(h, px, rt);
    for (int probe = 0; probe < ICON_MAP_N; probe++) {
        BYTE item = g_iconMap[slot];
        if (!item) return -1;
        int i = (int)item - 1;
        if (i < g_iconN && g_icons[i].h == h && g_icons[i].px == px &&
            g_icons[i].rt == rt && g_icons[i].bmp) return i;
        slot = (slot + 1) & (ICON_MAP_N - 1);
    }
    return -1;
}

static void IconCacheClearEntries(void)
{
    for (int i = 0; i < g_iconN; i++) {
        if (g_icons[i].bmp) g_icons[i].bmp->Release();
        g_icons[i] = {};
    }
    g_iconN = 0;
    g_iconStamp = 0;
    ZeroMemory(g_iconMap, sizeof(g_iconMap));
}

static void IconCacheClear(void)
{
    AcquireSRWLockExclusive(&g_iconInvalidateLock);
    g_iconInvalidateN = 0;
    g_iconInvalidateAll = 0;
    InterlockedExchange(&g_iconInvalidatePending, 0);
    ReleaseSRWLockExclusive(&g_iconInvalidateLock);
    IconCacheClearEntries();
}

/* A render target owns its bitmaps. Releasing one monitor must not evict the other monitor's
   still-live icon set: that used to turn every monitor rebuild into DrawIconEx + DIB + bitmap
   creation for all windows on the surviving monitor. */
static void IconCacheClearForRt(void* rt)
{
    int i = 0, changed = 0;
    if (!rt) return;
    while (i < g_iconN) {
        if (g_icons[i].rt == rt) {
            if (g_icons[i].bmp) g_icons[i].bmp->Release();
            if (i < g_iconN - 1)
                memmove(&g_icons[i], &g_icons[i + 1], sizeof(IconEnt) * (size_t)(g_iconN - i - 1));
            g_icons[--g_iconN] = {};
            changed = 1;
        } else ++i;
    }
    if (changed) IconMapRebuild();
}

/* HICON handles are borrowed from windows or owned by the window cache. In either case the
   owner may destroy/replace one while the D2D LRU still holds a bitmap keyed by its numeric
   handle value; Windows can reuse that value for a different icon. Queue the invalidation:
   CollectStep may call this while running on the collector thread, but D2D COM objects belong
   to the UI thread and must only be released there. */
extern "C" void D2dInvalidateIcon(HICON icon)
{
    if (!icon) return;
    AcquireSRWLockExclusive(&g_iconInvalidateLock);
    if (!g_iconInvalidateAll) {
        for (unsigned i = 0; i < g_iconInvalidateN; i++)
            if (g_iconInvalidate[i] == icon) {
                ReleaseSRWLockExclusive(&g_iconInvalidateLock);
                return;
            }
        if (g_iconInvalidateN < ICON_INVALIDATE_N)
            g_iconInvalidate[g_iconInvalidateN++] = icon;
        else {
            /* Overflow is still safe: the cache is tiny and bounded, so flush it all on the UI. */
            g_iconInvalidateN = 0;
            g_iconInvalidateAll = 1;
        }
        InterlockedExchange(&g_iconInvalidatePending, 1);
    }
    ReleaseSRWLockExclusive(&g_iconInvalidateLock);
}

/* Apply a collector's whole retirement batch in one stable compaction. Rebuilding the
   open-addressed index after every retired HICON made a burst of window closes do many
   separate cache scans and map rebuilds on the next paint. */
static void IconCacheInvalidateHandles(const HICON* icons, unsigned n)
{
    int i, out = 0, oldN = g_iconN;
    for (i = 0; i < oldN; i++) {
        unsigned k;
        int drop = 0;
        for (k = 0; k < n; k++)
            if (g_icons[i].h == icons[k]) { drop = 1; break; }
        if (drop) {
            if (g_icons[i].bmp) g_icons[i].bmp->Release();
            continue;
        }
        if (out != i) g_icons[out] = g_icons[i];
        out++;
    }
    if (out != oldN) {
        for (i = out; i < oldN; i++) g_icons[i] = {};
        g_iconN = out;
        IconMapRebuild();
    }
}

static void IconCacheDrainInvalidations(void)
{
    HICON pending[ICON_INVALIDATE_N];
    unsigned n;
    BYTE all;
    /* Most frames have no retired icons. Avoid taking the producer lock at all in that
       common case; the queue contents themselves remain protected by the SRW lock. */
    if (!InterlockedCompareExchange(&g_iconInvalidatePending, 0, 0)) return;
    AcquireSRWLockExclusive(&g_iconInvalidateLock);
    n = g_iconInvalidateN;
    all = g_iconInvalidateAll;
    if (n) memcpy(pending, g_iconInvalidate, sizeof(HICON) * n);
    g_iconInvalidateN = 0;
    g_iconInvalidateAll = 0;
    InterlockedExchange(&g_iconInvalidatePending, 0);
    ReleaseSRWLockExclusive(&g_iconInvalidateLock);
    if (all) { IconCacheClearEntries(); return; }
    if (n) IconCacheInvalidateHandles(pending, n);
}

static __forceinline D2D1_COLOR_F Rgb(COLORREF c, float a)
{
    return D2D1::ColorF(GetRValue(c) / 255.f, GetGValue(c) / 255.f, GetBValue(c) / 255.f, a);
}

/* same bounded scaling as 4Tab.cpp's Sc(): every input is bounded (<= ~500 dp, dpi <= 480),
   so one 32-bit imul plus a rounded division is exact — a single instruction sequence on
   x86, x64 and ARM64, no MulDiv library call. */
static __forceinline int Sc(int v, int dpi) { return (v * dpi + 48) / 96; }

/* per-dpi layout metrics — recomputed only when dpi changes */
struct Metrics {
    int dpi, hdr, R, ic, ins, gap, dk, rw, tagH, pad, fb, iconX, textX, numW, numGap, strip, mx, searchTop;
};
static Metrics g_m;

static void MetricsEnsure(int dpi)
{
    if (g_m.dpi == dpi) return;
    g_m.dpi = dpi;
    g_m.hdr = Sc(HDR_H_D, dpi);
    g_m.R = Sc(CORNER_D, dpi);
    g_m.ic = Sc(ICON_D, dpi);
    g_m.ins = Sc(THUMB_INSET_D, dpi);
    g_m.gap = Sc(RING_GAP_D, dpi);
    g_m.dk = Sc(RING_DARK_D, dpi);
    g_m.rw = Sc(RING_W_D, dpi);
    g_m.tagH = Sc(15, dpi);
    g_m.pad = Sc(RING_PAD_D, dpi);
    g_m.fb = Sc(THUMB_FALLBACK_D, dpi);
    g_m.iconX = Sc(ICON_X_D, dpi);
    g_m.textX = Sc(TEXT_X_D, dpi);
    g_m.numW = Sc(16, dpi);
    g_m.numGap = Sc(4, dpi);
    g_m.strip = Sc(STRIP_D, dpi);
    g_m.mx = Sc(MARGIN_X_D, dpi);
    g_m.searchTop = Sc(8, dpi);
}

extern "C" int D2dWarm(void)
{
    if (g_d2d && g_dwrite) return 1;
    if (!g_d2d) {
        /* D2D 1.1 factory (the Find My Mouse path needs ID2D1Factory1 + ID2D1Device): the
           version is chosen by the requested interface, not by an argument, and the 1.1
           object also answers IID_ID2D1Factory, so the panel path is unchanged. d2d1.dll on
           Vista/7 predates ID2D1Factory1 — retry 1.0 and let FMM fall back. */
        D2D1_FACTORY_OPTIONS fo;
        ZeroMemory(&fo, sizeof(fo));
        HRESULT hr = D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, __uuidof(ID2D1Factory1),
            &fo, reinterpret_cast<void**>(&g_d2d));
        if (FAILED(hr) || !g_d2d) {
            if (g_d2d) { g_d2d->Release(); g_d2d = nullptr; }
            hr = D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, __uuidof(ID2D1Factory),
                &fo, reinterpret_cast<void**>(&g_d2d));
            if (FAILED(hr) || !g_d2d) {
                if (g_d2d) { g_d2d->Release(); g_d2d = nullptr; }
                return 0;
            }
        }
    }
    if (!g_dwrite) {
        if (FAILED(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory),
                reinterpret_cast<IUnknown**>(&g_dwrite))) || !g_dwrite) {
            D2dShutdown();
            return 0;
        }
    }
    return 1;
}

struct FrameBrushes {
    ID2D1SolidColorBrush *fillSel, *fillUnsel, *text, *textDim, *ring, *stroke, *close, *thumb, *white;
    ID2D1SolidColorBrush* black;    /* exclusive-fullscreen labelled fallback tile */
    COLORREF cSel, cUnsel, cText, cDim, cRing, cStroke, cThumb;
};

static void FreeBrushes(FrameBrushes* b)
{
    if (!b) return;
    if (b->fillSel) b->fillSel->Release();
    if (b->fillUnsel) b->fillUnsel->Release();
    if (b->text) b->text->Release();
    if (b->textDim) b->textDim->Release();
    if (b->ring) b->ring->Release();
    if (b->stroke) b->stroke->Release();
    if (b->close) b->close->Release();
    if (b->thumb) b->thumb->Release();
    if (b->white) b->white->Release();
    if (b->black) b->black->Release();
    ZeroMemory(b, sizeof(*b));
}

extern "C" void D2dShutdown(void)
{
    TitleLayoutCacheClear();
    /* Callers must D2dGpuPanelShutdown / FmmD2dShutdown first so no device still
       references this factory. */
    IconCacheClear();
    IconStageFree();
    if (g_dwrite) { g_dwrite->Release(); g_dwrite = nullptr; }
    if (g_d2d) { g_d2d->Release(); g_d2d = nullptr; }
    g_m.dpi = 0;
}

extern "C" void D2dInvalidateFrameBitmap(D2dOverlayState* s)
{
    if (!s) return;
    if (s->fsBmp) { reinterpret_cast<ID2D1Bitmap*>(s->fsBmp)->Release(); s->fsBmp = nullptr; }
    s->fsGen = 0; s->fsW = s->fsH = 0;
}

extern "C" void D2dReleaseOverlay(D2dOverlayState* s)
{
    if (!s) return;
    IconCacheClearForRt(s->rt);
    D2dInvalidateFrameBitmap(s);
    if (s->brushes) {
        FreeBrushes(reinterpret_cast<FrameBrushes*>(s->brushes));
        HeapFree(GetProcessHeap(), 0, s->brushes);
        s->brushes = nullptr;
    }
    if (s->rt) { reinterpret_cast<IUnknown*>(s->rt)->Release(); s->rt = nullptr; }
    if (s->tfTitle) { reinterpret_cast<IDWriteTextFormat*>(s->tfTitle)->Release(); s->tfTitle = nullptr; }
    if (s->tfSmall) { reinterpret_cast<IDWriteTextFormat*>(s->tfSmall)->Release(); s->tfSmall = nullptr; }
    if (s->tfSearch) { reinterpret_cast<IDWriteTextFormat*>(s->tfSearch)->Release(); s->tfSearch = nullptr; }
    if (s->tfGlyph) { reinterpret_cast<IDWriteTextFormat*>(s->tfGlyph)->Release(); s->tfGlyph = nullptr; }
    s->fontDpi = 0;
    s->glyphMdl = 0;
    s->boundDc = nullptr;
    s->boundW = s->boundH = 0;
    s->boundFull = 0;
}

static int EnsureFonts(D2dOverlayState* s, int dpi)
{
    if (!g_dwrite) return 0;
    if (s->tfTitle && s->fontDpi == dpi) return 1;
    TitleLayoutCacheClear(); /* dpi/face change invalidates layouts */

    auto kill = [](void*& p) {
        if (p) { reinterpret_cast<IDWriteTextFormat*>(p)->Release(); p = nullptr; }
    };
    kill(s->tfTitle); kill(s->tfSmall); kill(s->tfSearch); kill(s->tfGlyph);

    auto make = [&](const WCHAR* face, float px, IDWriteTextFormat** out) {
        return g_dwrite->CreateTextFormat(face, nullptr, DWRITE_FONT_WEIGHT_NORMAL,
            DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, px, L"en-us", out);
    };

    IDWriteTextFormat *t = nullptr, *sm = nullptr, *se = nullptr, *g = nullptr;
    HRESULT hr = make(L"Segoe UI", (float)Sc(15, dpi), &t);
    if (FAILED(hr) || !t) { if (t) t->Release(); return 0; }
    hr = make(L"Segoe UI", (float)Sc(11, dpi), &sm);
    if (FAILED(hr) || !sm) { if (sm) sm->Release(); t->Release(); return 0; }
    hr = make(L"Segoe UI", (float)Sc(14, dpi), &se);
    if (FAILED(hr) || !se) { if (se) se->Release(); t->Release(); sm->Release(); return 0; }
    /* Match GDI CloseGlyph(): MDL2 U+E8BB on Windows 10+, else U+00D7 in Segoe UI. */
    int glyphMdl = 1;
    hr = make(L"Segoe MDL2 Assets", (float)Sc(10, dpi), &g);
    if (FAILED(hr) || !g) {
        if (g) { g->Release(); g = nullptr; }
        glyphMdl = 0;
        hr = make(L"Segoe UI", (float)Sc(10, dpi), &g);
    }
    if (FAILED(hr) || !g) {
        if (g) g->Release();
        t->Release(); sm->Release(); se->Release(); return 0;
    }
    s->glyphMdl = (BYTE)glyphMdl;

    t->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
    t->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    t->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
    sm->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
    sm->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    sm->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
    se->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    se->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
    se->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
    g->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
    g->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);

    IDWriteInlineObject* ell = nullptr;
    if (SUCCEEDED(g_dwrite->CreateEllipsisTrimmingSign(t, &ell)) && ell) {
        DWRITE_TRIMMING trim = { DWRITE_TRIMMING_GRANULARITY_CHARACTER, 0, 0 };
        t->SetTrimming(&trim, ell);
    }
    if (ell) ell->Release();

    s->tfTitle = t; s->tfSmall = sm; s->tfSearch = se; s->tfGlyph = g;
    s->fontDpi = dpi;
    return 1;
}

static ID2D1DCRenderTarget* EnsureRt(D2dOverlayState* s, HDC hdc, int bw, int bh)
{
    ID2D1DCRenderTarget* rt = reinterpret_cast<ID2D1DCRenderTarget*>(s->rt);
    if (rt && s->boundDc == hdc && s->boundW == bw && s->boundH == bh)
        return rt;                                    /* already bound — hot path */

    RECT rc = { 0, 0, bw, bh };
    if (rt) {
        if (SUCCEEDED(rt->BindDC(hdc, &rc))) {
            s->boundDc = hdc; s->boundW = bw; s->boundH = bh; s->boundFull = 1;
            return rt;
        }
        /* bind failed (DIB resized): discard every RT-bound resource before trying again */
        if (s->brushes) {
            FreeBrushes(reinterpret_cast<FrameBrushes*>(s->brushes));
            HeapFree(GetProcessHeap(), 0, s->brushes);
            s->brushes = nullptr;
        }
        IconCacheClearForRt(rt);
        rt->Release();
        s->rt = nullptr;
        D2dInvalidateFrameBitmap(s);
        s->boundDc = nullptr;
        s->boundW = s->boundH = 0;
        s->boundFull = 0;
    }
    if (!g_d2d) return nullptr;

    /* hardware only: software D2D is slower than the GDI path, which is the fallback */
    {
        D2D1_RENDER_TARGET_PROPERTIES props = D2D1::RenderTargetProperties(
            D2D1_RENDER_TARGET_TYPE_HARDWARE,
            D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED),
            96.f, 96.f);
        rt = nullptr;
        if (FAILED(g_d2d->CreateDCRenderTarget(&props, &rt)) || !rt) {
            if (rt) rt->Release();
            return nullptr;
        }
        if (FAILED(rt->BindDC(hdc, &rc))) {
            rt->Release();
            return nullptr;
        }
        /* aliased geometry: antialiased edges would blend with the magenta colour key */
        rt->SetAntialiasMode(D2D1_ANTIALIAS_MODE_ALIASED);
        rt->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_CLEARTYPE);
        s->rt = rt;
        s->boundDc = hdc; s->boundW = bw; s->boundH = bh; s->boundFull = 1;
        return rt;
    }
}

static ID2D1Bitmap* BitmapFromIcon(ID2D1RenderTarget* rt, HICON icon, int px)
{
    if (!rt || !icon || px < 1 || px > 256) return nullptr;
    /* The cache key includes the owning render target; the compact hash index avoids a
       linear scan of the whole LRU for each of the two icons drawn per tile. */
    {
        int i = IconCacheFind(icon, px, rt);
        if (i >= 0) {
            g_icons[i].stamp = ++g_iconStamp;
            return g_icons[i].bmp;
        }
    }
    /* Grow-only staging keeps both thumbnail and header icon sizes in one reusable DIB. */
    if (!IconStageEnsure(px)) return nullptr;

    const SIZE_T stride = (SIZE_T)g_iconStagePx * 4;
    /* Top px rows are contiguous in the staging DIB (stride = stage width). */
    memset(g_iconStageBits, 0, (SIZE_T)px * stride);
    if (!DrawIconEx(g_iconStageDc, 0, 0, icon, px, px, 0, nullptr, DI_NORMAL)) return nullptr;
    /* DIBSection bits are read directly by D2D; flush the GDI writes before the CPU copy. */
    GdiFlush();

    /* A mask-only (no alpha channel) icon leaves every alpha byte at 0, which premultiplied
       D2D would show as invisible: rebuild the alpha from the AND mask. Early-out as soon
       as any non-zero alpha is seen (the common case for modern icons). */
    DWORD alpha = 0;
    for (int y = 0; y < px && !(alpha & 0xFF000000u); y++) {
        const DWORD* row = reinterpret_cast<const DWORD*>(g_iconStageBits + (SIZE_T)y * stride);
        for (int x = 0; x < px; x++) {
            alpha |= row[x];
            if (alpha & 0xFF000000u) break;
        }
    }
    if (!(alpha & 0xFF000000u)) {
        memset(g_iconStageBits + (SIZE_T)g_iconStagePx * stride, 0, (SIZE_T)px * stride);
        if (!DrawIconEx(g_iconStageDc, 0, g_iconStagePx, icon, px, px, 0, nullptr, DI_MASK)) return nullptr;
        GdiFlush();
        for (int y = 0; y < px; y++) {
            DWORD* row = reinterpret_cast<DWORD*>(g_iconStageBits + (SIZE_T)y * stride);
            const DWORD* mask = reinterpret_cast<const DWORD*>(g_iconStageBits + (SIZE_T)(y + g_iconStagePx) * stride);
            for (int x = 0; x < px; x++)
                row[x] = (mask[x] & 0x00FFFFFFu) ? 0 : (row[x] | 0xFF000000u);
        }
    }

    ID2D1Bitmap* bmp = nullptr;
    D2D1_BITMAP_PROPERTIES bp = D2D1::BitmapProperties(
        D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED));
    HRESULT hr = rt->CreateBitmap(D2D1::SizeU((UINT32)px, (UINT32)px),
                                  g_iconStageBits, (UINT32)(g_iconStagePx * 4), bp, &bmp);
    if (FAILED(hr) || !bmp) { if (bmp) bmp->Release(); return nullptr; }

    if (g_iconN >= ICON_CACHE_N) {
        int victim = 0;
        for (int i = 1; i < g_iconN; i++)
            if (g_icons[i].stamp < g_icons[victim].stamp) victim = i;
        if (g_icons[victim].bmp) g_icons[victim].bmp->Release();
        if (victim < g_iconN - 1)
            memmove(&g_icons[victim], &g_icons[victim + 1], sizeof(IconEnt) * (size_t)(g_iconN - victim - 1));
        g_icons[g_iconN - 1] = { icon, px, bmp, rt, ++g_iconStamp };
        IconMapRebuild();
    } else {
        g_icons[g_iconN] = { icon, px, bmp, rt, ++g_iconStamp };
        IconMapInsert(g_iconN);
        g_iconN++;
    }
    return bmp;
}

static FrameBrushes* EnsureBrushes(D2dOverlayState* s, ID2D1RenderTarget* rt, const D2dTheme* th)
{
    FrameBrushes* b = reinterpret_cast<FrameBrushes*>(s->brushes);
    if (b && b->cSel == th->tileSel && b->cUnsel == th->tileUnsel &&
        b->cText == th->text && b->cDim == th->textDim &&
        b->cRing == th->ring && b->cStroke == th->stroke && b->cThumb == th->thumbStroke)
        return b;

    if (b) {
        FreeBrushes(b);
    } else {
        b = (FrameBrushes*)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(FrameBrushes));
        if (!b) return nullptr;
        s->brushes = b;
    }

    auto mk = [&](COLORREF c, float a, ID2D1SolidColorBrush** out) -> bool {
        if (SUCCEEDED(rt->CreateSolidColorBrush(Rgb(c, a), out))) return true;
        FreeBrushes(b);
        return false;
    };
    if (!mk(th->tileSel, 1.f, &b->fillSel)) return nullptr;
    if (!mk(th->tileUnsel, 1.f, &b->fillUnsel)) return nullptr;
    if (!mk(th->text, 1.f, &b->text)) return nullptr;
    if (!mk(th->textDim, 1.f, &b->textDim)) return nullptr;
    if (!mk(th->ring, 1.f, &b->ring)) return nullptr;
    if (!mk(th->stroke, 1.f, &b->stroke)) return nullptr;
    if (!mk(RGB(193, 21, 36), 1.f, &b->close)) return nullptr;
    if (!mk(th->thumbStroke, 1.f, &b->thumb)) return nullptr;
    if (!mk(RGB(255, 255, 255), 1.f, &b->white)) return nullptr;
    if (!mk(RGB(0, 0, 0), 1.f, &b->black)) return nullptr;
    b->cSel = th->tileSel; b->cUnsel = th->tileUnsel;
    b->cText = th->text; b->cDim = th->textDim;
    b->cRing = th->ring; b->cStroke = th->stroke; b->cThumb = th->thumbStroke;
    return b;
}

/* the exclusive-fullscreen cached frame as a D2D bitmap, keyed by the frame's generation
   (bumped every time 4Tab.cpp recaptures or drops the frame). The bits pointer is a borrow
   under g_csWin: CreateBitmap copies the content in this call, so the borrow ends here. */
static ID2D1Bitmap* FsBitmapFor(ID2D1RenderTarget* rt, D2dOverlayState* s, const D2dTileDesc* td)
{
    ID2D1Bitmap* bmp = reinterpret_cast<ID2D1Bitmap*>(s->fsBmp);
    if (bmp && s->fsGen == td->fsGen && s->fsW == td->fsW && s->fsH == td->fsH)
        return bmp;
    if (bmp) { bmp->Release(); s->fsBmp = nullptr; bmp = nullptr; }
    s->fsGen = 0; s->fsW = s->fsH = 0;
    if (!td->fsBits || td->fsW < 1 || td->fsH < 1 || !rt) return nullptr;
    {
        D2D1_BITMAP_PROPERTIES bp = D2D1::BitmapProperties(
            D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_IGNORE));
        HRESULT hr = rt->CreateBitmap(D2D1::SizeU((UINT32)td->fsW, (UINT32)td->fsH),
            td->fsBits, (UINT32)(td->fsW * 4), bp, &bmp);
        if (FAILED(hr) || !bmp) { if (bmp) bmp->Release(); return nullptr; }
        s->fsBmp = bmp; s->fsGen = td->fsGen; s->fsW = td->fsW; s->fsH = td->fsH;
    }
    return bmp;
}


/* Small LRU of title layouts — hover/selection repaints hit the same strings and widths. */
enum { TITLE_LAYOUT_CACHE_N = 24 };
struct TitleLayoutEnt {
    IDWriteTextLayout* layout;
    UINT64 key;
    int dpi;
};
static TitleLayoutEnt g_titleLayouts[TITLE_LAYOUT_CACHE_N];
static int g_titleLayoutClock;

static UINT64 TitleLayoutKey(const WCHAR* title, int titleLen, float maxW, int dpi)
{
    UINT64 h = 1469598103934665603ULL;
    int i;
    for (i = 0; i < titleLen; i++) {
        h ^= (UINT64)title[i];
        h *= 1099511628211ULL;
    }
    h ^= (UINT64)(INT)(maxW * 4.f);
    h *= 1099511628211ULL;
    h ^= (UINT64)(UINT)dpi;
    h *= 1099511628211ULL;
    return h;
}

static IDWriteTextLayout* TitleLayoutGet(IDWriteTextFormat* tf, const WCHAR* title, int titleLen,
                                         float maxW, float maxH, int dpi)
{
    UINT64 key;
    int i, freeSlot = -1;
    HRESULT hr;
    IDWriteTextLayout* lay = nullptr;
    if (!g_dwrite || !tf || !title || titleLen <= 0 || maxW < 1.f) return nullptr;
    key = TitleLayoutKey(title, titleLen, maxW, dpi);
    for (i = 0; i < TITLE_LAYOUT_CACHE_N; i++) {
        if (g_titleLayouts[i].layout && g_titleLayouts[i].key == key && g_titleLayouts[i].dpi == dpi)
            return g_titleLayouts[i].layout;
        if (!g_titleLayouts[i].layout && freeSlot < 0) freeSlot = i;
    }
    hr = g_dwrite->CreateTextLayout(title, (UINT32)titleLen, tf, maxW, maxH, &lay);
    if (FAILED(hr) || !lay) return nullptr;
    if (freeSlot < 0) {
        freeSlot = g_titleLayoutClock % TITLE_LAYOUT_CACHE_N;
        g_titleLayoutClock++;
        if (g_titleLayouts[freeSlot].layout) {
            g_titleLayouts[freeSlot].layout->Release();
            g_titleLayouts[freeSlot].layout = nullptr;
        }
    }
    g_titleLayouts[freeSlot].layout = lay;
    g_titleLayouts[freeSlot].key = key;
    g_titleLayouts[freeSlot].dpi = dpi;
    return lay;
}

static void TitleLayoutCacheClear(void)
{
    int i;
    for (i = 0; i < TITLE_LAYOUT_CACHE_N; i++) {
        if (g_titleLayouts[i].layout) {
            g_titleLayouts[i].layout->Release();
            g_titleLayouts[i].layout = nullptr;
        }
        g_titleLayouts[i].key = 0;
    }
}

static void PaintTile(ID2D1RenderTarget* rt, D2dOverlayState* s, const D2dTileDesc* td, FrameBrushes* br)
{
    const RECT& t = td->tr;
    const Metrics& m = g_m;
    float rad = (float)m.R;
    int tagH = td->vdOrdinal > 0 ? m.tagH : 0;
    ID2D1SolidColorBrush* fill = td->sel ? br->fillSel : br->fillUnsel;

    /* Selection ring: match GDI PS_INSIDEFRAME pens. GDI draws the stroke entirely inside the
       expanded rect; D2D centres the stroke on the path, so inset the path by half the width. */
    if (td->sel) {
        float e = (float)(m.gap + m.dk);
        float sw = (float)m.dk;
        float inset = sw * 0.5f;
        D2D1_ROUNDED_RECT rr;
        rr.rect = D2D1::RectF(t.left - e + inset, t.top - e + inset,
                              t.right + e - inset, t.bottom + e - inset);
        rr.radiusX = rr.radiusY = rad + e - inset;
        rt->DrawRoundedRectangle(rr, br->stroke, sw);
        e += (float)m.rw;
        sw = (float)m.rw;
        inset = sw * 0.5f;
        rr.rect = D2D1::RectF(t.left - e + inset, t.top - e + inset,
                              t.right + e - inset, t.bottom + e - inset);
        rr.radiusX = rr.radiusY = rad + e - inset;
        rt->DrawRoundedRectangle(rr, br->ring, sw);
    }

    {
        D2D1_ROUNDED_RECT rr;
        rr.rect = D2D1::RectF((float)t.left, (float)t.top, (float)t.right, (float)t.bottom);
        rr.radiusX = rr.radiusY = rad;
        rt->FillRoundedRectangle(rr, fill);
    }

    {
        D2D1_RECT_F brc = { (float)(t.left + m.ins), (float)(t.top + m.hdr),
                            (float)(t.right - m.ins), (float)(t.bottom - m.ins - tagH) };
        if (td->noThumb) {
            /* exclusive fullscreen: cached frame or black + centred icon + label (GDI parity). */
            ID2D1Bitmap* fsb = td->fsBits ? FsBitmapFor(rt, s, td) : nullptr;
            if (fsb) {
                rt->DrawBitmap(fsb, brc, 1.f, D2D1_BITMAP_INTERPOLATION_MODE_LINEAR);
            } else {
                if (td->fsBits || td->fsLabel[0]) rt->FillRectangle(brc, br->black);
                if (td->icon) {
                    if (ID2D1Bitmap* ib = BitmapFromIcon(rt, td->icon, m.fb)) {
                        float x = (brc.left + brc.right - m.fb) * 0.5f;
                        float y = (brc.top + brc.bottom - m.fb) * 0.5f;
                        rt->DrawBitmap(ib, D2D1::RectF(x, y, x + m.fb, y + m.fb), 1.f,
                                       D2D1_BITMAP_INTERPOLATION_MODE_LINEAR);
                    }
                }
                if (td->fsLabel[0] && s->tfSmall) {
                    auto* tf = reinterpret_cast<IDWriteTextFormat*>(s->tfSmall);
                    tf->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
                    rt->DrawText(td->fsLabel, (UINT32)td->fsLabelLen, tf,
                                 D2D1::RectF(brc.left, brc.bottom - (brc.bottom - brc.top) / 3.f,
                                             brc.right, brc.bottom),
                                 br->textDim, D2D1_DRAW_TEXT_OPTIONS_CLIP, DWRITE_MEASURING_MODE_NATURAL);
                    tf->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
                }
            }
        }
        if (br->thumb) {
            /* Hairline frame: expand 1 px like GDI InflateRect(&br, 1, 1) + FrameRect. */
            brc.left -= 1; brc.top -= 1; brc.right += 1; brc.bottom += 1;
            rt->DrawRectangle(brc, br->thumb, 1.f);
        }
    }

    {
        float xl = (float)(t.right - m.hdr), xt = (float)t.top;
        float xr = (float)t.right, xb = (float)(t.top + m.hdr);
        if (td->hot && td->hotX)
            rt->FillRectangle(D2D1::RectF(xl, xt, xr, xb), br->close);
        if (td->hot && s->tfGlyph) {
            /* GDI CloseGlyph(): U+E8BB (MDL2) or U+00D7 (Segoe UI fallback). */
            WCHAR glyph[2] = { (WCHAR)(s->glyphMdl ? 0xE8BB : 0x00D7), 0 };
            rt->DrawText(glyph, 1, reinterpret_cast<IDWriteTextFormat*>(s->tfGlyph),
                         D2D1::RectF(xl, xt, xr, xb),
                         (td->hotX && br->white) ? br->white : br->text);
        }
    }

    if (td->icon) {
        if (ID2D1Bitmap* sm = BitmapFromIcon(rt, td->icon, m.ic)) {
            float x = (float)(t.left + m.iconX);
            float y = (float)(t.top + (m.hdr - m.ic) / 2);
            rt->DrawBitmap(sm, D2D1::RectF(x, y, x + m.ic, y + m.ic), 1.f,
                           D2D1_BITMAP_INTERPOLATION_MODE_LINEAR);
        }
    }

    {
        float titleL = (float)(t.left + m.textX);
        float titleR = (float)(t.right - m.hdr);
        float top = (float)t.top, bot = (float)(t.top + m.hdr);

        if (td->tileIdx >= 0 && td->tileIdx < 10 && s->tfSmall) {
            WCHAR num[2] = { (WCHAR)(td->tileIdx < 9 ? L'1' + td->tileIdx : L'0'), 0 };
            float nrL = titleR - (float)m.numW;
            auto* tf = reinterpret_cast<IDWriteTextFormat*>(s->tfSmall);
            tf->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_TRAILING);
            rt->DrawText(num, 1, tf, D2D1::RectF(nrL, top, titleR, bot), br->textDim);
            tf->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
            titleR = nrL - (float)m.numGap;
        }
        if (s->tfTitle && td->titleLen && titleR > titleL) {
            /* Reuse IDWriteTextLayout when title + max width + dpi are unchanged. */
            float maxW = titleR - titleL;
            IDWriteTextLayout* lay = TitleLayoutGet(
                reinterpret_cast<IDWriteTextFormat*>(s->tfTitle),
                td->title, td->titleLen, maxW, bot - top, g_m.dpi);
            if (lay) {
                rt->DrawTextLayout(D2D1::Point2F(titleL, top), lay, br->text,
                                   D2D1_DRAW_TEXT_OPTIONS_CLIP);
            } else {
                rt->DrawText(td->title, (UINT32)td->titleLen,
                             reinterpret_cast<IDWriteTextFormat*>(s->tfTitle),
                             D2D1::RectF(titleL, top, titleR, bot), br->text,
                             D2D1_DRAW_TEXT_OPTIONS_CLIP, DWRITE_MEASURING_MODE_NATURAL);
            }
        }
    }

    if (tagH && td->vdOrdinal > 0 && td->vdLabelLen && s->tfSmall) {
        auto* tf = reinterpret_cast<IDWriteTextFormat*>(s->tfSmall);
        tf->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
        rt->DrawText(td->vdLabel, (UINT32)td->vdLabelLen, tf,
                     D2D1::RectF((float)(t.left + m.ins), (float)(t.bottom - m.ins - tagH),
                                 (float)(t.right - m.ins), (float)(t.bottom - m.ins)),
                     br->textDim, D2D1_DRAW_TEXT_OPTIONS_CLIP, DWRITE_MEASURING_MODE_NATURAL);
        tf->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
    }
}

/* Dirty-region planner for the D2D-DC path. Merges nearby rects when the union is not
   much larger than the sum, so one BindDC/BeginDraw covers the work without overdraw. */
static int BuildDirtyPasses(int bw, int bh, const RECT* dirty, int nDirty, RECT pass[8])
{
    const RECT all = { 0, 0, bw, bh };
    RECT un = { 0, 0, 0, 0 };
    int nPass = 0;
    if (!dirty || nDirty <= 0 || bw < 1 || bh < 1) return 0;
    if (nDirty > 8) {
        for (int i = 0; i < nDirty; i++) {
            RECT c;
            if (!IntersectRect(&c, &dirty[i], &all)) continue;
            if (!nPass) { un = c; nPass = 1; }
            else UnionRect(&un, &un, &c);
        }
        if (nPass) pass[0] = un;
        return nPass;
    }
    {
        LONGLONG sum = 0;
        for (int i = 0; i < nDirty; i++) {
            RECT c;
            if (!IntersectRect(&c, &dirty[i], &all)) continue;
            pass[nPass++] = c;
            sum += (LONGLONG)(c.right - c.left) * (c.bottom - c.top);
            if (nPass == 1) un = c;
            else UnionRect(&un, &un, &c);
        }
        if (nPass && (LONGLONG)(un.right - un.left) * (un.bottom - un.top) <= sum + sum / 3) {
            pass[0] = un;
            nPass = 1;
        }
    }
    return nPass;
}

/* One scene painter for both backends. clip == NULL draws everything (and the empty-state
   message); otherwise only what touches clip is redrawn. */
static void PaintScene(D2dOverlayState* s, ID2D1RenderTarget* rt, FrameBrushes* br, int bw, int bh,
                       const D2dTileDesc* tiles, int nTiles,
                       const WCHAR* searchLabel, const WCHAR* emptyMsg, const RECT* clip)
{
    auto* tf = reinterpret_cast<IDWriteTextFormat*>(s->tfSearch);
    const bool search = tf && searchLabel && searchLabel[0];
    for (int i = 0; i < nTiles; i++) {
        if (clip) {
            const RECT& t = tiles[i].tr;
            if (t.right + g_m.pad <= clip->left || t.left - g_m.pad >= clip->right ||
                t.bottom + g_m.pad <= clip->top || t.top - g_m.pad >= clip->bottom)
                continue;
        }
        PaintTile(rt, s, &tiles[i], br);
    }
    if (search && (!clip || (clip->top < g_m.strip && clip->bottom > 0))) {
        rt->DrawText(searchLabel, (UINT32)wcslen(searchLabel), tf,
            D2D1::RectF((float)g_m.mx, (float)g_m.searchTop, (float)(bw - g_m.mx), (float)g_m.strip),
            br->text, D2D1_DRAW_TEXT_OPTIONS_CLIP, DWRITE_MEASURING_MODE_NATURAL);
    }
    if (!clip && tf && emptyMsg && emptyMsg[0]) {
        tf->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
        rt->DrawText(emptyMsg, (UINT32)wcslen(emptyMsg), tf,
            D2D1::RectF(0.f, search ? (float)g_m.strip : 0.f, (float)bw, (float)bh),
            br->textDim, D2D1_DRAW_TEXT_OPTIONS_NONE, DWRITE_MEASURING_MODE_NATURAL);
        tf->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
    }
}

/* Hardware D2D DC renderer. A partial BindDC establishes that rect's local origin; the
   translation restores panel coordinates for the shared painter. */
static int RenderCore(D2dOverlayState* s, HDC hdc, int bw, int bh, int dpi,
                      const D2dTheme* th, const D2dTileDesc* tiles, int nTiles,
                      const WCHAR* searchLabel, const WCHAR* emptyMsg,
                      const RECT* dirty, int nDirty)
{
    ID2D1DCRenderTarget* rt;
    FrameBrushes* br = nullptr;
    RECT passes[8];
    int passCount = 0, ok;
    if (!s || !hdc || bw < 1 || bh < 1 || bw > 16384 || bh > 16384 || !th ||
        dpi < 48 || dpi > 960 || nTiles < 0 || nTiles > 256 || (nTiles && !tiles) ||
        nDirty < 0 || nDirty > 256 || (nDirty && !dirty)) return 0;

    /* Plan once, before icon invalidation, D2D warm-up, font creation or RT binding. A dirty
       request wholly outside this surface cannot affect a pixel and is a genuine no-op. */
    if (nDirty) {
        passCount = BuildDirtyPasses(bw, bh, dirty, nDirty, passes);
        if (!passCount) return 1;
    }

    IconCacheDrainInvalidations();
    if (!D2dWarm() || !EnsureFonts(s, dpi)) return 0;
    MetricsEnsure(dpi);
    rt = EnsureRt(s, hdc, bw, bh);
    if (rt) br = EnsureBrushes(s, rt, th);
    ok = br != nullptr;
    if (ok && !passCount && !s->boundFull) {
        const RECT full = { 0, 0, bw, bh };
        ok = SUCCEEDED(rt->BindDC(hdc, &full));
        s->boundFull = ok;
    }
    for (int p = 0; ok && p < (passCount ? passCount : 1); p++) {
        const RECT* clip = passCount ? &passes[p] : nullptr;
        if (clip) {
            ok = SUCCEEDED(rt->BindDC(hdc, clip));
            s->boundFull = 0;
            if (!ok) break;
        }
        rt->BeginDraw();
        rt->SetTransform(clip ? D2D1::Matrix3x2F::Translation((float)-clip->left, (float)-clip->top)
                              : D2D1::Matrix3x2F::Identity());
        rt->Clear(D2D1::ColorF(1.f, 0.f, 1.f, 1.f));
        PaintScene(s, rt, br, bw, bh, tiles, nTiles, searchLabel, emptyMsg, clip);
        ok = SUCCEEDED(rt->EndDraw());
    }
    if (!ok) D2dReleaseOverlay(s);
    return ok;
}

extern "C" int D2dRenderPanel(D2dOverlayState* s, HDC hdc, int bw, int bh, int dpi,
                              const D2dTheme* th, const D2dTileDesc* tiles, int nTiles,
                              const WCHAR* searchLabel, const WCHAR* emptyMsg)
{
    return RenderCore(s, hdc, bw, bh, dpi, th, tiles, nTiles, searchLabel, emptyMsg, nullptr, 0);
}

extern "C" int D2dRenderDirty(D2dOverlayState* s, HDC hdc, int bw, int bh, int dpi,
                              const D2dTheme* th, const D2dTileDesc* tiles, int nTiles,
                              const RECT* dirty, int nDirty, const WCHAR* searchLabel)
{
    return RenderCore(s, hdc, bw, bh, dpi, th, tiles, nTiles, searchLabel, nullptr, dirty, nDirty);
}


/* ---- DirectComposition GPU panel (default Direct2D path) ----
   Host HWND: WS_EX_NOREDIRECTIONBITMAP, not layered. Flip-sequential premultiplied DXGI
   swapchain attached to a DirectComposition visual. D2D draws into buffer 0 via one shared
   ID2D1DeviceContext (fonts, brushes, icon cache shared across monitors). No CPU DIB,
   GetDC, BitBlt, UpdateLayeredWindow or GPU readback. UI-thread only. */
typedef HRESULT (WINAPI *PFN_D3D11CreateDevicePanel)(IDXGIAdapter*, D3D_DRIVER_TYPE, HMODULE, UINT,
    const D3D_FEATURE_LEVEL*, UINT, UINT, ID3D11Device**, D3D_FEATURE_LEVEL*, ID3D11DeviceContext**);
typedef HRESULT (WINAPI *PFN_DCompCreatePanel)(IUnknown*, REFIID, void**);

static HMODULE              g_gpuD3dMod, g_gpuDcompMod;
static ID3D11Device*        g_gpuD3d;
static ID3D11DeviceContext* g_gpuD3dCtx; /* immediate context: flushed before ResizeBuffers */
static ID2D1Device*          g_gpuD2d;
static IDCompositionDevice* g_gpuDcomp;
static IDXGIFactory2*       g_gpuFactory;
static D2dOverlayState      g_gpuPaint;   /* shared device context, fonts, brushes, fsBmp */
static UINT64               g_gpuPanelBytes;
static UINT                 g_gpuFailureStage;
static HRESULT              g_gpuFailureHr;
enum { GPU_PANEL_MAX_BYTES = 64 * 1024 * 1024 };

/* FMM composition stack — may AddRef the panel's devices when already warm. */
static ID3D11Device*        g_fmmD3d;
static ID2D1Device*         g_fmmDev;
static IDCompositionDevice* g_fmmDcomp;
static HMODULE              g_hD3d11, g_hDcomp;
static BYTE                 g_fmmSharesGpu;

extern "C" void D2dGpuPanelSetFailure(UINT stage, HRESULT hr)
{
    g_gpuFailureStage = stage;
    g_gpuFailureHr = hr;
}

extern "C" void D2dGpuPanelGetFailure(UINT* stage, HRESULT* hr)
{
    if (stage) *stage = g_gpuFailureStage;
    if (hr) *hr = g_gpuFailureHr;
}

extern "C" LPCWSTR D2dGpuPanelFailureName(UINT stage)
{
    switch (stage) {
    case D2D_GPU_FAIL_NONE: return L"none";
    case D2D_GPU_FAIL_ARGUMENT: return L"args";
    case D2D_GPU_FAIL_D2D_WARM: return L"D2D warm";
    case D2D_GPU_FAIL_D3D_LIBRARY: return L"d3d11.dll";
    case D2D_GPU_FAIL_D3D_CREATE: return L"D3D device";
    case D2D_GPU_FAIL_DXGI_DEVICE: return L"DXGI device";
    case D2D_GPU_FAIL_D2D_DEVICE: return L"D2D device";
    case D2D_GPU_FAIL_DCOMP_LIBRARY: return L"dcomp.dll";
    case D2D_GPU_FAIL_DCOMP_DEVICE: return L"DComp device";
    case D2D_GPU_FAIL_DXGI_FACTORY: return L"DXGI factory";
    case D2D_GPU_FAIL_SWAPCHAIN: return L"swapchain";
    case D2D_GPU_FAIL_DCOMP_TARGET: return L"DComp target";
    case D2D_GPU_FAIL_DCOMP_VISUAL: return L"DComp visual";
    case D2D_GPU_FAIL_DCOMP_ATTACH: return L"DComp attach";
    case D2D_GPU_FAIL_DCOMP_COMMIT: return L"DComp commit";
    case D2D_GPU_FAIL_D2D_CONTEXT: return L"D2D context";
    case D2D_GPU_FAIL_SWAPCHAIN_BUFFER: return L"GetBuffer";
    case D2D_GPU_FAIL_D2D_BITMAP: return L"D2D bitmap";
    case D2D_GPU_FAIL_RESIZE: return L"ResizeBuffers";
    case D2D_GPU_FAIL_FONTS: return L"DirectWrite";
    case D2D_GPU_FAIL_DRAW: return L"EndDraw";
    case D2D_GPU_FAIL_PRESENT: return L"Present1";
    case D2D_GPU_FAIL_MEMORY: return L"GPU memory";
    case D2D_GPU_FAIL_WINDOW_STYLE: return L"HWND style";
    case D2D_GPU_FAIL_WINDOW_SIZE: return L"client size";
    case D2D_GPU_FAIL_INPUT_REGION: return L"window region";
    case D2D_GPU_FAIL_WINDOW_RECREATE: return L"HWND recreate";
    default: return L"DComp";
    }
}

static void GpuPanelReleaseBitmap(D2dGpuPanelState* s)
{
    if (g_gpuPaint.rt)
        reinterpret_cast<ID2D1DeviceContext*>(g_gpuPaint.rt)->SetTarget(NULL);
    if (s->bitmap) {
        reinterpret_cast<ID2D1Bitmap1*>(s->bitmap)->Release();
        s->bitmap = nullptr;
    }
}

static void GpuPanelDeviceRelease(void)
{
    /* Paint resources (context, fonts, brushes, icons) must die before the D2D/D3D devices. */
    D2dReleaseOverlay(&g_gpuPaint);
    if (g_gpuFactory) { g_gpuFactory->Release(); g_gpuFactory = nullptr; }
    if (g_gpuDcomp) { g_gpuDcomp->Release(); g_gpuDcomp = nullptr; }
    if (g_gpuD2d) { g_gpuD2d->Release(); g_gpuD2d = nullptr; }
    if (g_gpuD3dCtx) { g_gpuD3dCtx->Release(); g_gpuD3dCtx = nullptr; }
    if (g_gpuD3d) { g_gpuD3d->Release(); g_gpuD3d = nullptr; }
    /* d3d11.dll/dcomp.dll may still be borrowed by Find My Mouse: its live D3D/DComp
       interfaces are implemented inside those modules, so unloading them while the
       spotlight holds references would fault the next COM call (device-loss recovery
       with the spotlight on screen). Leave them resident; FmmD2dShutdown unloads them
       when it is the last user of the borrowed stack. */
    if (!(g_fmmSharesGpu && g_fmmD3d && g_fmmDcomp)) {
        if (g_gpuDcompMod) { FreeLibrary(g_gpuDcompMod); g_gpuDcompMod = nullptr; }
        if (g_gpuD3dMod) { FreeLibrary(g_gpuD3dMod); g_gpuD3dMod = nullptr; }
    }
}

static int GpuPanelDeviceEnsure(void)
{
    HRESULT hr;
    if (g_gpuD3d && g_gpuD3dCtx && g_gpuD2d && g_gpuDcomp && g_gpuFactory) return 1;
    if (!D2dWarm()) { D2dGpuPanelSetFailure(D2D_GPU_FAIL_D2D_WARM, E_FAIL); return 0; }

    /* FMM may already own a hardware stack (user opened the spotlight first). Borrow it. */
    if (!g_gpuD3d && g_fmmD3d && g_fmmDev && g_fmmDcomp) {
        g_gpuD3d = g_fmmD3d; g_gpuD3d->AddRef();
        g_gpuD3d->GetImmediateContext(&g_gpuD3dCtx);
        if (!g_gpuD3dCtx) {
            g_gpuD3d->Release(); g_gpuD3d = nullptr;
            D2dGpuPanelSetFailure(D2D_GPU_FAIL_D3D_CREATE, E_POINTER);
            return 0;
        }
        g_gpuD2d = g_fmmDev; g_gpuD2d->AddRef();
        g_gpuDcomp = g_fmmDcomp; g_gpuDcomp->AddRef();
        {
            IDXGIDevice1* dxgi1 = nullptr;
            if (SUCCEEDED(g_gpuD3d->QueryInterface(__uuidof(IDXGIDevice1), (void**)&dxgi1)) && dxgi1) {
                dxgi1->SetMaximumFrameLatency(1);
                dxgi1->Release();
            }
        }
    }

    if (!g_gpuD3dMod && !g_gpuD3d) {
        g_gpuD3dMod = LoadLibraryExW(L"d3d11.dll", NULL, 0x800 /* LOAD_LIBRARY_SEARCH_SYSTEM32 */);
        if (!g_gpuD3dMod) { D2dGpuPanelSetFailure(D2D_GPU_FAIL_D3D_LIBRARY, HRESULT_FROM_WIN32(GetLastError())); goto fail; }
    }
    if (!g_gpuD3d) {
        PFN_D3D11CreateDevicePanel p = (PFN_D3D11CreateDevicePanel)GetProcAddress(g_gpuD3dMod, "D3D11CreateDevice");
        /* Prefer 11_1; some older runtimes reject it with E_INVALIDARG — retry without it. */
        static const D3D_FEATURE_LEVEL levels[] = {
            D3D_FEATURE_LEVEL_11_1, D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_1, D3D_FEATURE_LEVEL_10_0
        };
        static const D3D_FEATURE_LEVEL levelsCompat[] = {
            D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_1, D3D_FEATURE_LEVEL_10_0
        };
        if (!p) { D2dGpuPanelSetFailure(D2D_GPU_FAIL_D3D_LIBRARY, HRESULT_FROM_WIN32(ERROR_PROC_NOT_FOUND)); goto fail; }
        hr = p(NULL, D3D_DRIVER_TYPE_HARDWARE, NULL,
               D3D11_CREATE_DEVICE_BGRA_SUPPORT | D3D11_CREATE_DEVICE_SINGLETHREADED,
               levels, ARRAYSIZE(levels), D3D11_SDK_VERSION, &g_gpuD3d, NULL, &g_gpuD3dCtx);
        if (hr == E_INVALIDARG) {
            if (g_gpuD3d) { g_gpuD3d->Release(); g_gpuD3d = nullptr; }
            if (g_gpuD3dCtx) { g_gpuD3dCtx->Release(); g_gpuD3dCtx = nullptr; }
            hr = p(NULL, D3D_DRIVER_TYPE_HARDWARE, NULL,
                   D3D11_CREATE_DEVICE_BGRA_SUPPORT | D3D11_CREATE_DEVICE_SINGLETHREADED,
                   levelsCompat, ARRAYSIZE(levelsCompat), D3D11_SDK_VERSION, &g_gpuD3d, NULL, &g_gpuD3dCtx);
        }
        if (FAILED(hr) || !g_gpuD3d || !g_gpuD3dCtx) {
            if (g_gpuD3d) { g_gpuD3d->Release(); g_gpuD3d = nullptr; }
            if (g_gpuD3dCtx) { g_gpuD3dCtx->Release(); g_gpuD3dCtx = nullptr; }
            D2dGpuPanelSetFailure(D2D_GPU_FAIL_D3D_CREATE, FAILED(hr) ? hr : E_POINTER); goto fail;
        }
        /* The switcher is an interactive overlay, not a video player: avoid a deep queue of
           obsolete frames. IDXGIDevice1 is optional on older runtimes; failure is harmless. */
        {
            IDXGIDevice1* dxgi1 = nullptr;
            if (SUCCEEDED(g_gpuD3d->QueryInterface(__uuidof(IDXGIDevice1), (void**)&dxgi1)) && dxgi1) {
                dxgi1->SetMaximumFrameLatency(1);
                dxgi1->Release();
            }
        }
    }
    if (!g_gpuD2d) {
        IDXGIDevice* dxgi = nullptr;
        ID2D1Factory1* f1 = nullptr;
        hr = g_gpuD3d->QueryInterface(__uuidof(IDXGIDevice), (void**)&dxgi);
        if (FAILED(hr) || !dxgi) { D2dGpuPanelSetFailure(D2D_GPU_FAIL_DXGI_DEVICE, FAILED(hr) ? hr : E_POINTER); if (dxgi) dxgi->Release(); goto fail; }
        hr = g_d2d->QueryInterface(__uuidof(ID2D1Factory1), (void**)&f1);
        if (SUCCEEDED(hr) && f1) hr = f1->CreateDevice(dxgi, &g_gpuD2d);
        if (f1) f1->Release();
        dxgi->Release();
        if (FAILED(hr) || !g_gpuD2d) { D2dGpuPanelSetFailure(D2D_GPU_FAIL_D2D_DEVICE, FAILED(hr) ? hr : E_POINTER); goto fail; }
    }
    if (!g_gpuDcomp) {
        PFN_DCompCreatePanel p;
        if (!g_gpuDcompMod) {
            g_gpuDcompMod = LoadLibraryExW(L"dcomp.dll", NULL, 0x800);
            if (!g_gpuDcompMod) { D2dGpuPanelSetFailure(D2D_GPU_FAIL_DCOMP_LIBRARY, HRESULT_FROM_WIN32(GetLastError())); goto fail; }
        }
        p = (PFN_DCompCreatePanel)GetProcAddress(g_gpuDcompMod, "DCompositionCreateDevice2");
        if (!p) { D2dGpuPanelSetFailure(D2D_GPU_FAIL_DCOMP_LIBRARY, HRESULT_FROM_WIN32(ERROR_PROC_NOT_FOUND)); goto fail; }
        hr = p(g_gpuD2d, __uuidof(IDCompositionDevice), (void**)&g_gpuDcomp);
        if (FAILED(hr) || !g_gpuDcomp) { D2dGpuPanelSetFailure(D2D_GPU_FAIL_DCOMP_DEVICE, FAILED(hr) ? hr : E_POINTER); goto fail; }
    }
    if (!g_gpuFactory) {
        /* a composition swapchain must come from the factory that owns the D3D device */
        IDXGIDevice* dxgi = nullptr;
        IDXGIAdapter* adapter = nullptr;
        hr = g_gpuD3d->QueryInterface(__uuidof(IDXGIDevice), (void**)&dxgi);
        if (SUCCEEDED(hr)) hr = dxgi->GetAdapter(&adapter);
        if (SUCCEEDED(hr)) hr = adapter->GetParent(__uuidof(IDXGIFactory2), (void**)&g_gpuFactory);
        if (adapter) adapter->Release();
        if (dxgi) dxgi->Release();
        if (FAILED(hr) || !g_gpuFactory) { D2dGpuPanelSetFailure(D2D_GPU_FAIL_DXGI_FACTORY, FAILED(hr) ? hr : E_POINTER); goto fail; }
    }
    return 1;

fail:
    /* Do not keep a half-created global device chain after an unsupported driver/runtime result. */
    GpuPanelDeviceRelease();
    return 0;
}

extern "C" int D2dGpuPanelWarm(void)
{
    /* Idle warm: device chain only. Per-monitor swapchains are created at first real paint
       with the correct size, avoiding a ResizeBuffers tax on the first Alt-Tab. */
    D2dGpuPanelSetFailure(D2D_GPU_FAIL_NONE, S_OK);
    return GpuPanelDeviceEnsure();
}

/* Build 4.03: convert the session's icons into D2D bitmaps off the show path. The GPU
   prepaint cannot paint a hidden swapchain (a hidden Present1 is not reusable), so without
   this the show's first PaintPanelGpu paid every icon's DrawIconEx + staging-DIB + alpha
   scan + CreateBitmap on its latency-critical path — the exact conversions the D2D-DC/GDI
   prepaint absorbed for their sessions. Runs on the UI thread while Alt travels; strictly
   message-free (DrawIconEx never sends a message), no render target, no present. The LRU
   keys include the owning context, and this warms g_gpuPaint.rt — the same context every
   panel paint uses — so the show's PaintTile lookups hit. */
extern "C" int D2dGpuPanelPrefetchIcons(const HICON* icons, int n, int pxSmall, int pxFallback)
{
    ID2D1DeviceContext* ctx;
    int i;
    if (!icons || n < 1 || pxSmall < 1 || pxSmall > 256 || pxFallback < 1 || pxFallback > 256) return 0;
    if (!GpuPanelDeviceEnsure()) return 0;
    ctx = reinterpret_cast<ID2D1DeviceContext*>(g_gpuPaint.rt);
    if (!ctx) {
        /* Same lazy create as GpuPanelEnsureBitmap, minus the swapchain dependency: the
           context and its bitmap resources are device objects, valid with no target bound.
           GpuPanelEnsureBitmap later finds this context and reuses it as-is. */
        HRESULT hr = g_gpuD2d->CreateDeviceContext(D2D1_DEVICE_CONTEXT_OPTIONS_NONE, &ctx);
        if (FAILED(hr) || !ctx) return 0;
        g_gpuPaint.rt = ctx;
        ctx->SetDpi(96.f, 96.f);
        ctx->SetAntialiasMode(D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
        /* Grayscale: composition surfaces have no opaque backdrop for ClearType. */
        ctx->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);
    }
    IconCacheDrainInvalidations();
    /* A miss here is the full DrawIconEx + CreateBitmap conversion; a hit is one hash probe.
       Both panel sizes per icon: the header icon and the no-thumbnail centred fallback. */
    for (i = 0; i < n; i++) {
        if (!icons[i]) continue;
        BitmapFromIcon(ctx, icons[i], pxSmall);
        BitmapFromIcon(ctx, icons[i], pxFallback);
    }
    return 1;
}

static int GpuPanelCreateSwapChain(D2dGpuPanelState* s, HWND hwnd, int w, int h)
{
    DXGI_SWAP_CHAIN_DESC1 d = {};
    IDXGISwapChain1* chain = nullptr;
    IDCompositionTarget* target = nullptr;
    IDCompositionVisual* visual = nullptr;
    HRESULT hr;
    d.Width = (UINT)w;
    d.Height = (UINT)h;
    d.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    d.Stereo = FALSE;
    d.SampleDesc.Count = 1;
    d.SampleDesc.Quality = 0;
    d.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    d.BufferCount = 2;
    d.Scaling = DXGI_SCALING_STRETCH;
    d.SwapEffect = DXGI_SWAP_EFFECT_FLIP_SEQUENTIAL; /* Windows 8.1 composition-compatible flip model */
    d.AlphaMode = DXGI_ALPHA_MODE_PREMULTIPLIED;
    d.Flags = 0;
    hr = g_gpuFactory->CreateSwapChainForComposition(g_gpuD3d, &d, NULL, &chain);
    if (FAILED(hr) || !chain) { D2dGpuPanelSetFailure(D2D_GPU_FAIL_SWAPCHAIN, FAILED(hr) ? hr : E_POINTER); if (chain) chain->Release(); return 0; }
    hr = g_gpuDcomp->CreateTargetForHwnd(hwnd, TRUE, &target);
    if (FAILED(hr) || !target) { D2dGpuPanelSetFailure(D2D_GPU_FAIL_DCOMP_TARGET, FAILED(hr) ? hr : E_POINTER); if (target) target->Release(); chain->Release(); return 0; }
    hr = g_gpuDcomp->CreateVisual(&visual);
    if (FAILED(hr) || !visual) {
        D2dGpuPanelSetFailure(D2D_GPU_FAIL_DCOMP_VISUAL, FAILED(hr) ? hr : E_POINTER);
        if (visual) visual->Release(); target->Release(); chain->Release(); return 0;
    }
    hr = visual->SetContent(chain);
    if (FAILED(hr)) D2dGpuPanelSetFailure(D2D_GPU_FAIL_DCOMP_ATTACH, hr);
    if (SUCCEEDED(hr)) {
        hr = target->SetRoot(visual);
        if (FAILED(hr)) D2dGpuPanelSetFailure(D2D_GPU_FAIL_DCOMP_ATTACH, hr);
    }
    if (SUCCEEDED(hr)) {
        hr = g_gpuDcomp->Commit();
        if (FAILED(hr)) D2dGpuPanelSetFailure(D2D_GPU_FAIL_DCOMP_COMMIT, hr);
    }
    if (FAILED(hr)) {
        visual->SetContent(NULL);
        target->SetRoot(NULL);
        g_gpuDcomp->Commit();
        visual->Release(); target->Release(); chain->Release();
        return 0;
    }
    s->swapChain = chain;
    s->target = target;
    s->visual = visual;
    s->hwnd = hwnd;
    s->width = (UINT)w; s->height = (UINT)h;
    s->pending = 0;
    s->bytes = (UINT64)(UINT)w * (UINT64)(UINT)h * 4u * 2u;
    g_gpuPanelBytes += s->bytes;
    return 1;
}

/* D3D11 flip-model swapchains expose a single writable buffer: index 0 always aliases the
   current back buffer (higher indices are read-only), so one target bitmap is all there is.
   The device context is shared (g_gpuPaint); only the per-monitor target bitmap is local. */
static int GpuPanelEnsureBitmap(D2dGpuPanelState* s)
{
    ID2D1DeviceContext* ctx = reinterpret_cast<ID2D1DeviceContext*>(g_gpuPaint.rt);
    IDXGISurface* surface = nullptr;
    ID2D1Bitmap1* bitmap = nullptr;
    HRESULT hr;
    if (!ctx) {
        hr = g_gpuD2d->CreateDeviceContext(D2D1_DEVICE_CONTEXT_OPTIONS_NONE, &ctx);
        if (FAILED(hr) || !ctx) { D2dGpuPanelSetFailure(D2D_GPU_FAIL_D2D_CONTEXT, FAILED(hr) ? hr : E_POINTER); return 0; }
        g_gpuPaint.rt = ctx;
        ctx->SetDpi(96.f, 96.f);
        ctx->SetAntialiasMode(D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
        /* Grayscale: composition surfaces have no opaque backdrop for ClearType. */
        ctx->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);
    }
    if (s->bitmap) return 1;
    hr = reinterpret_cast<IDXGISwapChain1*>(s->swapChain)->GetBuffer(0, __uuidof(IDXGISurface), (void**)&surface);
    if (FAILED(hr) || !surface) { D2dGpuPanelSetFailure(D2D_GPU_FAIL_SWAPCHAIN_BUFFER, FAILED(hr) ? hr : E_POINTER); return 0; }
    D2D1_BITMAP_PROPERTIES1 bp = D2D1::BitmapProperties1(
        D2D1_BITMAP_OPTIONS_TARGET | D2D1_BITMAP_OPTIONS_CANNOT_DRAW,
        D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED),
        96.f, 96.f);
    hr = ctx->CreateBitmapFromDxgiSurface(surface, &bp, &bitmap);
    surface->Release();
    if (FAILED(hr) || !bitmap) { D2dGpuPanelSetFailure(D2D_GPU_FAIL_D2D_BITMAP, FAILED(hr) ? hr : E_POINTER); return 0; }
    s->bitmap = bitmap;
    return 1;
}

extern "C" int D2dGpuPanelRender(D2dGpuPanelState* s, HWND hwnd, int bw, int bh, int dpi,
                                  const D2dTheme* th, const D2dTileDesc* tiles, int nTiles,
                                  const WCHAR* searchLabel, const WCHAR* emptyMsg)
{
    UINT64 need;
    HRESULT hr;
    ID2D1DeviceContext* ctx;
    FrameBrushes* br;
    D2dGpuPanelSetFailure(D2D_GPU_FAIL_NONE, S_OK);
    if (!s || !hwnd || bw < 1 || bh < 1 || !th || bw > 16384 || bh > 16384 ||
        dpi < 48 || dpi > 960 || nTiles < 0 || nTiles > 256 || (nTiles && !tiles)) {
        D2dGpuPanelSetFailure(D2D_GPU_FAIL_ARGUMENT, E_INVALIDARG); return 0;
    }

    need = (UINT64)(UINT)bw * (UINT64)(UINT)bh * 8u;
    if (!GpuPanelDeviceEnsure()) return 0;
    if (s->swapChain && s->hwnd != hwnd) D2dGpuPanelFree(s);
    if (!s->swapChain || s->width != (UINT)bw || s->height != (UINT)bh) {
        /* aggregate budget over all monitors, this slot's current buffers excluded */
        UINT64 others = g_gpuPanelBytes - s->bytes;
        if (others + need > GPU_PANEL_MAX_BYTES) { D2dGpuPanelSetFailure(D2D_GPU_FAIL_MEMORY, E_OUTOFMEMORY); return 0; }
        if (!s->swapChain) {
            if (!GpuPanelCreateSwapChain(s, hwnd, bw, bh)) return 0;
        } else {
            /* ResizeBuffers rejects outstanding back buffer references */
            GpuPanelReleaseBitmap(s);
            g_gpuD3dCtx->ClearState();
            g_gpuD3dCtx->Flush();
            hr = reinterpret_cast<IDXGISwapChain1*>(s->swapChain)->ResizeBuffers(2, (UINT)bw, (UINT)bh,
                DXGI_FORMAT_B8G8R8A8_UNORM, 0);
            if (FAILED(hr)) { D2dGpuPanelSetFailure(D2D_GPU_FAIL_RESIZE, hr); return 0; }
            g_gpuPanelBytes = others + need;
            s->bytes = need;
            s->width = (UINT)bw; s->height = (UINT)bh;
        }
    }

    if (!GpuPanelEnsureBitmap(s)) return 0;
    ctx = reinterpret_cast<ID2D1DeviceContext*>(g_gpuPaint.rt);
    IconCacheDrainInvalidations();
    if (!EnsureFonts(&g_gpuPaint, dpi)) { D2dGpuPanelSetFailure(D2D_GPU_FAIL_FONTS, E_FAIL); return 0; }
    MetricsEnsure(dpi);
    br = EnsureBrushes(&g_gpuPaint, ctx, th);
    if (!br) { D2dGpuPanelSetFailure(D2D_GPU_FAIL_DRAW, E_OUTOFMEMORY); return 0; }

    ctx->SetTarget(reinterpret_cast<ID2D1Bitmap1*>(s->bitmap));
    ctx->BeginDraw();
    ctx->Clear(D2D1::ColorF(0.f, 0.f, 0.f, 0.f));
    PaintScene(&g_gpuPaint, ctx, br, bw, bh, tiles, nTiles, searchLabel, emptyMsg, nullptr);
    hr = ctx->EndDraw();
    ctx->SetTarget(NULL);
    if (FAILED(hr)) { D2dGpuPanelSetFailure(D2D_GPU_FAIL_DRAW, hr); return 0; }

    DXGI_PRESENT_PARAMETERS pp = {};
    hr = reinterpret_cast<IDXGISwapChain1*>(s->swapChain)->Present1(0, 0, &pp);
    if (FAILED(hr)) { D2dGpuPanelSetFailure(D2D_GPU_FAIL_PRESENT, hr); return 0; }
    /* OCCLUDED is a success code: rendering worked, but the frame must be presented again */
    s->pending = hr == DXGI_STATUS_OCCLUDED;
    return 1;
}


extern "C" int D2dGpuPanelRenderDirty(D2dGpuPanelState* s, HWND hwnd, int bw, int bh, int dpi,
                                      const D2dTheme* th, const D2dTileDesc* tiles, int nTiles,
                                      const WCHAR* searchLabel, const WCHAR* emptyMsg,
                                      const RECT* dirty, int nDirty)
{
    UINT64 need;
    HRESULT hr;
    ID2D1DeviceContext* ctx;
    FrameBrushes* br;
    RECT passes[8];
    int passCount, i;
    DXGI_PRESENT_PARAMETERS pp = {};
    RECT presentRects[8];
    D2dGpuPanelSetFailure(D2D_GPU_FAIL_NONE, S_OK);
    if (!dirty || nDirty <= 0)
        return D2dGpuPanelRender(s, hwnd, bw, bh, dpi, th, tiles, nTiles, searchLabel, emptyMsg);
    if (!s || !hwnd || bw < 1 || bh < 1 || !th || bw > 16384 || bh > 16384 ||
        dpi < 48 || dpi > 960 || nTiles < 0 || nTiles > 256 || (nTiles && !tiles) || nDirty > 8) {
        D2dGpuPanelSetFailure(D2D_GPU_FAIL_ARGUMENT, E_INVALIDARG); return 0;
    }
    passCount = BuildDirtyPasses(bw, bh, dirty, nDirty, passes);
    if (passCount <= 0)
        return D2dGpuPanelRender(s, hwnd, bw, bh, dpi, th, tiles, nTiles, searchLabel, emptyMsg);

    need = (UINT64)(UINT)bw * (UINT64)(UINT)bh * 8u;
    if (!GpuPanelDeviceEnsure()) return 0;
    if (s->swapChain && s->hwnd != hwnd) D2dGpuPanelFree(s);
    if (!s->swapChain || s->width != (UINT)bw || s->height != (UINT)bh) {
        /* Size change requires a full frame. */
        return D2dGpuPanelRender(s, hwnd, bw, bh, dpi, th, tiles, nTiles, searchLabel, emptyMsg);
    }
    if (!GpuPanelEnsureBitmap(s)) return 0;
    ctx = reinterpret_cast<ID2D1DeviceContext*>(g_gpuPaint.rt);
    IconCacheDrainInvalidations();
    if (!EnsureFonts(&g_gpuPaint, dpi)) { D2dGpuPanelSetFailure(D2D_GPU_FAIL_FONTS, E_FAIL); return 0; }
    MetricsEnsure(dpi);
    br = EnsureBrushes(&g_gpuPaint, ctx, th);
    if (!br) { D2dGpuPanelSetFailure(D2D_GPU_FAIL_DRAW, E_OUTOFMEMORY); return 0; }

    ctx->SetTarget(reinterpret_cast<ID2D1Bitmap1*>(s->bitmap));
    ctx->BeginDraw();
    for (i = 0; i < passCount; i++) {
        D2D1_RECT_F clip = D2D1::RectF((float)passes[i].left, (float)passes[i].top,
                                       (float)passes[i].right, (float)passes[i].bottom);
        ctx->PushAxisAlignedClip(clip, D2D1_ANTIALIAS_MODE_ALIASED);
        ctx->Clear(D2D1::ColorF(0.f, 0.f, 0.f, 0.f));
        PaintScene(&g_gpuPaint, ctx, br, bw, bh, tiles, nTiles, searchLabel, emptyMsg, &passes[i]);
        ctx->PopAxisAlignedClip();
        presentRects[i] = passes[i];
    }
    hr = ctx->EndDraw();
    ctx->SetTarget(NULL);
    if (FAILED(hr)) { D2dGpuPanelSetFailure(D2D_GPU_FAIL_DRAW, hr); return 0; }

    pp.DirtyRectsCount = (UINT)passCount;
    pp.pDirtyRects = presentRects;
    hr = reinterpret_cast<IDXGISwapChain1*>(s->swapChain)->Present1(0, 0, &pp);
    if (FAILED(hr)) { D2dGpuPanelSetFailure(D2D_GPU_FAIL_PRESENT, hr); return 0; }
    s->pending = hr == DXGI_STATUS_OCCLUDED;
    return 1;
}

extern "C" int D2dGpuPanelIsReady(const D2dGpuPanelState* s)
{
    return s && s->bitmap && !s->pending;
}

extern "C" int D2dGpuPanelNeedsPresent(const D2dGpuPanelState* s)
{
    return s && s->bitmap && s->pending;
}

extern "C" void D2dGpuPanelDeferUntilVisible(D2dGpuPanelState* s)
{
    /* LayoutOverlay can paint while a newly created host is still cloaked. Force one more
       present after reveal even when Present1 returned S_OK for the hidden HWND. */
    if (s && s->swapChain) s->pending = 1;
}

extern "C" UINT D2dGpuPanelMemoryMiB(void)
{
    UINT64 mib = g_gpuPanelBytes / (1024u * 1024u);
    return mib > 0xFFFFFFFFu ? 0xFFFFFFFFu : (UINT)mib;
}

extern "C" void D2dGpuPanelFree(D2dGpuPanelState* s)
{
    int treeChanged = 0;
    if (!s) return;
    if (s->visual) { reinterpret_cast<IDCompositionVisual*>(s->visual)->SetContent(NULL); treeChanged = 1; }
    if (s->target) { reinterpret_cast<IDCompositionTarget*>(s->target)->SetRoot(NULL); treeChanged = 1; }
    /* Empty slots are common after a monitor-filtered prepaint. Do not send an empty commit. */
    if (treeChanged && g_gpuDcomp) g_gpuDcomp->Commit();
    /* Per-monitor resources only; the shared device context / fonts / brushes stay alive. */
    GpuPanelReleaseBitmap(s);
    if (s->swapChain) { reinterpret_cast<IDXGISwapChain1*>(s->swapChain)->Release(); s->swapChain = nullptr; }
    if (s->visual) { reinterpret_cast<IDCompositionVisual*>(s->visual)->Release(); s->visual = nullptr; }
    if (s->target) { reinterpret_cast<IDCompositionTarget*>(s->target)->Release(); s->target = nullptr; }
    if (g_gpuPanelBytes >= s->bytes) g_gpuPanelBytes -= s->bytes;
    else g_gpuPanelBytes = 0;
    ZeroMemory(s, sizeof(*s));
}

extern "C" void D2dGpuPanelShutdown(void)
{
    GpuPanelDeviceRelease();
    g_gpuPanelBytes = 0;
}

extern "C" void D2dGpuPanelInvalidateFrameBitmap(void)
{
    D2dInvalidateFrameBitmap(&g_gpuPaint);
}

/* ---- Find My Mouse on the Direct2D path (Build 3.05; joined in 3.03) ----
   d3d11.dll and dcomp.dll bound at run time (Vista-clean import set); a DirectComposition
   visual per monitor renders the carve straight into the composition surface: ONE radial
   gradient fill per update rect — transparent hole, quadratic feather ramp, constant dim
   beyond (CLAMP) — so no CPU DIB is allocated, no per-pixel carve runs, and the multi-MB dim
   textures the layered window path keeps (plus the copy win32k holds for
   UpdateLayeredWindow) simply do not exist. The ramp matches the GDI carve exactly:
   alpha(d) = DIM * (d^2 - r^2) / ((r+f)^2 - r^2), d from r to r+f, f = r/3. All surfaces,
   brushes and devices are UI-thread only (the FMM callers all run on the message pump).
   Build 3.05 fixed the session protocol with dcomp.dll: the context BeginDraw returns is
   already inside its draw session (its own BeginDraw/EndDraw must never be called — only
   the surface's EndDraw closes the update), and every draw coordinate is anchored at the
   offset BeginDraw reports instead of assuming it equals the requested rect's top-left.
   Build 3.06 removed the crude hole-centre bounds that called a monitor the circle cannot
   touch a "device failure" — on multi-monitor the constant-dim render for far monitors is
   valid (CLAMP beyond the outer radius), and 3.03-3.05 turned it into spurious GDI
   fallbacks; the real placement/follow fix lives in FmmEnsure (4Tab.cpp), whose D2D branch
   never recorded the monitor rect into FmmMon.rc.
   Build 3.07 found the root cause of the moving-ball trails and the wrong-shade backdrop,
   and it is one word: SourceOver. The one-pass gradient fill COMPOSITED instead of writing
   — out = src + dst·(1−srcA) — so the gradient's transparent hole (alpha 0) could never
   erase what the previous frame left there. The old dim survived inside every new hole and
   the old feather bled under the new dim (dim α128 over feather α~64 ⇒ α~160): the ball
   seemed to smear ghost rings along its path and the backdrop carried a patch darker than
   the dim. The GDI carve never blends — FmmFillDim and FmmCarve ASSIGN pixels — so the
   D2D path now sets D2D1_PRIMITIVE_BLEND_COPY before the fill and dst := src verbatim,
   making the one-pass fill over the update rect pixel-equivalent to the GDI restore+carve.
   The fill rect is integer-aligned to the drawable region, so COPY's aliased primitive
   edges cost nothing, and the gradient interior stays per-pixel smooth. */
typedef HRESULT (WINAPI *PFN_D3D11CreateDevice)(IDXGIAdapter*, D3D_DRIVER_TYPE, HMODULE, UINT,
    const D3D_FEATURE_LEVEL*, UINT, UINT, ID3D11Device**, D3D_FEATURE_LEVEL*, ID3D11DeviceContext**);
typedef HRESULT (WINAPI *PFN_DCompCreate2)(IUnknown*, REFIID, void**);

/* Windows 8 / older D3D runtimes can return E_INVALIDARG when feature level 11_1 is
   included in the requested list. Retry the same driver with the broadly supported list. */
static HRESULT FmmCreateD3dCompat(PFN_D3D11CreateDevice p, D3D_DRIVER_TYPE type,
                                  ID3D11Device** out)
{
    static const D3D_FEATURE_LEVEL all[] = { D3D_FEATURE_LEVEL_11_1, D3D_FEATURE_LEVEL_11_0,
                                              D3D_FEATURE_LEVEL_10_1, D3D_FEATURE_LEVEL_10_0 };
    static const D3D_FEATURE_LEVEL compat[] = { D3D_FEATURE_LEVEL_11_0,
                                                 D3D_FEATURE_LEVEL_10_1, D3D_FEATURE_LEVEL_10_0 };
    HRESULT hr;
    if (!p || !out) return E_INVALIDARG;
    *out = nullptr;
    /* FMM creates, draws and releases every D3D/D2D object on the UI thread. The matching
       single-threaded flags avoid driver/runtime locking that this renderer never needs. */
    hr = p(NULL, type, NULL, D3D11_CREATE_DEVICE_BGRA_SUPPORT | D3D11_CREATE_DEVICE_SINGLETHREADED,
           all, (UINT)(sizeof(all) / sizeof(all[0])), D3D11_SDK_VERSION, out, NULL, NULL);
    if (hr == E_INVALIDARG) {
        if (*out) { (*out)->Release(); *out = nullptr; }
        hr = p(NULL, type, NULL, D3D11_CREATE_DEVICE_BGRA_SUPPORT | D3D11_CREATE_DEVICE_SINGLETHREADED,
               compat, (UINT)(sizeof(compat) / sizeof(compat[0])),
               D3D11_SDK_VERSION, out, NULL, NULL);
    }
    if (FAILED(hr) && *out) { (*out)->Release(); *out = nullptr; }
    return hr;
}

static ID2D1RadialGradientBrush*  g_fmmBr;
static int                        g_fmmBrDim = -1;
static ID2D1SolidColorBrush*      g_fmmDimBr;
static int                        g_fmmDimBrDim = -1;

extern "C" int FmmD2dWarm(void)
{
    IDXGIDevice* dxgi = nullptr;
    HRESULT hr;
    if (g_fmmDcomp) return 1;
    if (!D2dWarm()) return 0;

    /* Prefer the panel's hardware stack: one device, one driver context, less VRAM. */
    if (g_gpuD3d && g_gpuD2d && g_gpuDcomp) {
        g_fmmD3d = g_gpuD3d; g_fmmD3d->AddRef();
        g_fmmDev = g_gpuD2d; g_fmmDev->AddRef();
        g_fmmDcomp = g_gpuDcomp; g_fmmDcomp->AddRef();
        g_fmmSharesGpu = 1;
        return 1;
    }

    g_fmmSharesGpu = 0;
    if (!g_fmmD3d) {
        PFN_D3D11CreateDevice p;
        if (!g_hD3d11) {
            g_hD3d11 = LoadLibraryExW(L"d3d11.dll", NULL, 0x800 /* LOAD_LIBRARY_SEARCH_SYSTEM32 */);
            if (!g_hD3d11) { FmmD2dShutdown(); return 0; }
        }
        p = (PFN_D3D11CreateDevice)GetProcAddress(g_hD3d11, "D3D11CreateDevice");
        if (!p) { FmmD2dShutdown(); return 0; }
        hr = FmmCreateD3dCompat(p, D3D_DRIVER_TYPE_HARDWARE, &g_fmmD3d);
        /* Do not use WARP: GDI is faster than a software D2D full-monitor surface. */
        if (FAILED(hr) || !g_fmmD3d) { FmmD2dShutdown(); return 0; }
        {
            IDXGIDevice1* dxgi1 = nullptr;
            if (SUCCEEDED(g_fmmD3d->QueryInterface(__uuidof(IDXGIDevice1), (void**)&dxgi1)) && dxgi1) {
                dxgi1->SetMaximumFrameLatency(1);
                dxgi1->Release();
            }
        }
    }
    if (!g_fmmDev) {
        hr = g_fmmD3d->QueryInterface(__uuidof(IDXGIDevice), (void**)&dxgi);
        if (FAILED(hr) || !dxgi) {
            if (dxgi) dxgi->Release();
            FmmD2dShutdown(); return 0;
        }
        {
            ID2D1Factory1* f1 = nullptr;
            hr = g_d2d->QueryInterface(__uuidof(ID2D1Factory1), reinterpret_cast<void**>(&f1));
            if (SUCCEEDED(hr) && f1) { hr = f1->CreateDevice(dxgi, &g_fmmDev); f1->Release(); }
        }
        dxgi->Release();
        if (FAILED(hr) || !g_fmmDev) { FmmD2dShutdown(); return 0; }
    }
    if (!g_fmmDcomp) {
        PFN_DCompCreate2 p2;
        if (!g_hDcomp) {
            g_hDcomp = LoadLibraryExW(L"dcomp.dll", NULL, 0x800);
            if (!g_hDcomp) { FmmD2dShutdown(); return 0; }
        }
        p2 = (PFN_DCompCreate2)GetProcAddress(g_hDcomp, "DCompositionCreateDevice2");
        if (!p2) { FmmD2dShutdown(); return 0; }
        hr = p2(g_fmmDev, __uuidof(IDCompositionDevice), (void**)&g_fmmDcomp);
        if (FAILED(hr) || !g_fmmDcomp) { FmmD2dShutdown(); return 0; }
    }
    return 1;
}

extern "C" void FmmD2dShutdown(void)
{
    if (g_fmmBr) { g_fmmBr->Release(); g_fmmBr = nullptr; }
    g_fmmBrDim = -1;
    if (g_fmmDimBr) { g_fmmDimBr->Release(); g_fmmDimBr = nullptr; }
    g_fmmDimBrDim = -1;
    /* Brushes may reference the shared device; drop them before releasing the stack. */
    if (g_fmmDcomp) { g_fmmDcomp->Release(); g_fmmDcomp = nullptr; }
    if (g_fmmDev) { g_fmmDev->Release(); g_fmmDev = nullptr; }
    if (g_fmmD3d) { g_fmmD3d->Release(); g_fmmD3d = nullptr; }
    if (!g_fmmSharesGpu) {
        /* Own modules from an own hardware stack. */
        if (g_hDcomp) { FreeLibrary(g_hDcomp); g_hDcomp = nullptr; }
        if (g_hD3d11) { FreeLibrary(g_hD3d11); g_hD3d11 = nullptr; }
    } else if (!g_gpuD3d) {
        /* Borrowed panel stack whose panel chain is already gone: the panel deferred
           its module unload for this shutdown, so we were the last user. */
        if (g_gpuDcompMod) { FreeLibrary(g_gpuDcompMod); g_gpuDcompMod = nullptr; }
        if (g_gpuD3dMod) { FreeLibrary(g_gpuD3dMod); g_gpuD3dMod = nullptr; }
    }
    g_fmmSharesGpu = 0;
}

extern "C" int FmmD2dEnsure(FmmD2dMon* s, HWND hWnd, int w, int h)
{
    IDCompositionTarget* tg = nullptr;
    IDCompositionVisual* vi = nullptr;
    if (!s || !hWnd || w < 1 || h < 1 || !FmmD2dWarm()) return 0;
    if (s->target && s->visual && s->w == w && s->h == h) return 1;   /* warm */
    FmmD2dFree(s);
    /* the host window must not be WS_EX_LAYERED: CreateTargetForHwnd refuses it */
    HRESULT hr = g_fmmDcomp->CreateTargetForHwnd(hWnd, TRUE /* topmost */, &tg);
    if (FAILED(hr) || !tg) { if (tg) tg->Release(); return 0; }
    hr = g_fmmDcomp->CreateVisual(&vi);
    if (FAILED(hr) || !vi) { if (vi) vi->Release(); tg->Release(); return 0; }
    /* Do not publish a half-built composition pair. Every failed COM step releases both
       temporary interfaces here; FmmFree can then remain a simple owner teardown. */
    hr = tg->SetRoot(vi);
    if (SUCCEEDED(hr)) hr = g_fmmDcomp->Commit();
    if (FAILED(hr)) {
        tg->SetRoot(NULL);
        vi->Release();
        tg->Release();
        return 0;
    }
    s->target = tg; s->visual = vi; s->w = w; s->h = h;
    return 1;
}

/* the multi-MB surface only exists while the spotlight is up: dropped the moment it hides */
extern "C" void FmmD2dDropSurface(FmmD2dMon* s)
{
    if (!s) return;
    if (s->surface) {
        HRESULT hr = s->visual
            ? reinterpret_cast<IDCompositionVisual*>(s->visual)->SetContent(NULL) : E_FAIL;
        reinterpret_cast<IDCompositionSurface*>(s->surface)->Release();
        s->surface = nullptr;
        /* If DComp refuses to detach, the visual may still own the multi-MB surface. Tear
           down that monitor's tiny target/visual pair too; FmmEnsure recreates it next show. */
        if (FAILED(hr)) {
            if (s->visual) { reinterpret_cast<IDCompositionVisual*>(s->visual)->Release(); s->visual = nullptr; }
            if (s->target) { reinterpret_cast<IDCompositionTarget*>(s->target)->Release(); s->target = nullptr; }
            s->w = s->h = 0;
        }
    }
}

extern "C" void FmmD2dFree(FmmD2dMon* s)
{
    if (!s) return;
    FmmD2dDropSurface(s);
    if (s->visual) { reinterpret_cast<IDCompositionVisual*>(s->visual)->Release(); s->visual = nullptr; }
    if (s->target) { reinterpret_cast<IDCompositionTarget*>(s->target)->Release(); s->target = nullptr; }
    s->w = s->h = 0;
}

/* the carve brush: ONE radial gradient whose profile IS the carve, built once and scaled
   per frame. The GDI carve ramps DIM·(d²−r²)/((r+f)²−r²) with f = r/3; write d = r·(1+x/3)
   with x from 0 (hole edge) to 1 (outer feather edge) and the ramp collapses to
   DIM·(6x+x²)/7 — INDEPENDENT of r, so the stop collection is created exactly once and the
   entry zoom (a new radius every 8 ms tick) no longer rebuilds brush + stop collection up to
   125 times a second: a per-frame SetRadiusX/SetRadiusY + the caller's SetTransform is all
   a new radius costs. 65 stops interpolated in GAMMA_1_0 track the quadratic to under one
   alpha bit of the GDI ramp; the old 5 stops in GAMMA_2_2 sagged to half the true alpha
   mid-ring, so the feather's inner half was visibly more transparent than GDI's — the ring
   read as a different shade. Below the first stop CLAMP keeps the hole fully transparent
   and above the last one the full dim. The dirty area is filled with a cached solid brush,
   then this radial profile is applied only inside the spotlight/feather bounds. (The GDI feather's
   f = max(r/3, 1) only deviates from f = r/3 below r = 3; the smallest radius this feature
   can carve is Sc(30, dpi) ≥ 30, so the r-free profile always applies.) */
#define FMM_BR_STOPS 65

/* The solid dim colour covers the updated rectangle first; the radial gradient is then drawn
   only into the small circle/feather bounds. Cache brushes by intensity, but create them from
   the active BeginDraw context. Contexts created by the same ID2D1Device share a resource
   domain, so no extra persistent device context is needed just to own these small brushes. */
static ID2D1SolidColorBrush* FmmDimBrushFor(ID2D1DeviceContext* ctx, unsigned dim)
{
    if (g_fmmDimBr && g_fmmDimBrDim == (int)dim) return g_fmmDimBr;
    if (g_fmmDimBr) { g_fmmDimBr->Release(); g_fmmDimBr = nullptr; }
    if (!ctx || FAILED(ctx->CreateSolidColorBrush(
            D2D1::ColorF(0.f, 0.f, 0.f, dim / 255.0f), &g_fmmDimBr)) || !g_fmmDimBr) {
        if (g_fmmDimBr) { g_fmmDimBr->Release(); g_fmmDimBr = nullptr; }
        g_fmmDimBrDim = -1;
        return nullptr;
    }
    g_fmmDimBrDim = (int)dim;
    return g_fmmDimBr;
}

static ID2D1RadialGradientBrush* FmmBrFor(ID2D1DeviceContext* ctx, int r, unsigned dim)
{
    float ff = (float)(r / 3 ? r / 3 : 1);
    float rad = (float)r + ff;
    if (g_fmmBr && g_fmmBrDim == (int)dim) {
        g_fmmBr->SetRadiusX(rad);                     /* the profile scales, the stops never move */
        g_fmmBr->SetRadiusY(rad);
        return g_fmmBr;
    }
    if (g_fmmBr) { g_fmmBr->Release(); g_fmmBr = nullptr; }
    {
        D2D1_GRADIENT_STOP gs[FMM_BR_STOPS];
        ID2D1GradientStopCollection* sc = nullptr;
        D2D1_RADIAL_GRADIENT_BRUSH_PROPERTIES gp = { D2D1::Point2F(0.f, 0.f),
            D2D1::Point2F(0.f, 0.f), rad, rad };
        D2D1_BRUSH_PROPERTIES bp = { 1.0f, D2D1::IdentityMatrix() };
        HRESULT hr;
        int i;
        for (i = 0; i < FMM_BR_STOPS; i++) {
            float x = (float)i / (float)(FMM_BR_STOPS - 1);
            gs[i].position = (3.0f + x) / 4.0f;       /* d/(r+f) with d = r(1+x/3) — r-free */
            gs[i].color = D2D1::ColorF(0.f, 0.f, 0.f, (6.0f * x + x * x) / 7.0f * (dim / 255.0f));
        }
        if (!ctx) return nullptr;
        hr = ctx->CreateGradientStopCollection(gs, FMM_BR_STOPS, D2D1_GAMMA_1_0,
                D2D1_EXTEND_MODE_CLAMP, &sc);
        if (FAILED(hr) || !sc) { if (sc) sc->Release(); return nullptr; }
        hr = ctx->CreateRadialGradientBrush(gp, bp, sc, &g_fmmBr);
        sc->Release();
        if (FAILED(hr) || !g_fmmBr) {
            if (g_fmmBr) { g_fmmBr->Release(); g_fmmBr = nullptr; }
            return nullptr;
        }
        g_fmmBrDim = (int)dim;
    }
    return g_fmmBr;
}

/* Caller must have run FmmD2dEnsure: it warms the device before the first surface draw.
   Do not call FmmD2dWarm on this mouse-move hot path; BeginDraw supplies the active context. */
extern "C" int FmmD2dRender(FmmD2dMon* s, int cx, int cy, int r, const RECT* dirty, unsigned dim)
{
    IDCompositionSurface* sf;
    ID2D1DeviceContext* ctx = nullptr;
    ID2D1RadialGradientBrush* grBr = nullptr;
    ID2D1SolidColorBrush* dimBr;
    RECT ur, spot;
    POINT off;
    HRESULT hr;
    int fresh = 0, hasSpot, splitFill, gradientOK;
    LONGLONG dirtyArea, spotArea;
    if (!s || !s->target || !s->visual || s->w < 1 || s->h < 1 || !g_fmmDev || !g_fmmDcomp) return 0;
    if (r < 1 || dim < 1 || dim > 255) return 0;
    if (!s->surface) {
        IDCompositionSurface* ns = nullptr;
        HRESULT createHr = g_fmmDcomp->CreateSurface((UINT)s->w, (UINT)s->h, DXGI_FORMAT_B8G8R8A8_UNORM,
                DXGI_ALPHA_MODE_PREMULTIPLIED, &ns);
        if (FAILED(createHr) || !ns) {
            if (ns) ns->Release();
            return 0;
        }
        s->surface = ns;
        if (FAILED(reinterpret_cast<IDCompositionVisual*>(s->visual)->SetContent(ns))) {
            FmmD2dDropSurface(s);
            return 0;
        }
        fresh = 1;
    }
    sf = reinterpret_cast<IDCompositionSurface*>(s->surface);

    ur.left = 0; ur.top = 0; ur.right = s->w; ur.bottom = s->h;
    if (dirty && !fresh) {
        ur = *dirty;
        if (ur.left < 0) ur.left = 0;
        if (ur.top < 0) ur.top = 0;
        if (ur.right > s->w) ur.right = s->w;
        if (ur.bottom > s->h) ur.bottom = s->h;
    }
    /* Empty OR inverted after clamp is a no-op. Ordered comparisons avoid unsigned wrap when
       a malformed caller supplies a reversed rectangle. */
    if (ur.left >= ur.right || ur.top >= ur.bottom) return 1;
    hr = sf->BeginDraw(&ur, __uuidof(ID2D1DeviceContext), (void**)&ctx, &off);
    if (FAILED(hr) || !ctx) {
        if (ctx) ctx->Release();
        FmmD2dDropSurface(s);
        return 0;
    }

    {
        /* Keep the spotlight bounds in 64-bit until they are clamped to the surface rect. The
           normal radius is only a few thousand px, but this also makes corrupted/extreme inputs
           harmless instead of overflowing cx +/- radius before clipping. */
        LONGLONG feather = r / 3;
        LONGLONG l, t, rr, bb;
        if (!feather) feather = 1;
        feather += r;
        l = (LONGLONG)cx - feather; t = (LONGLONG)cy - feather;
        rr = (LONGLONG)cx + feather + 1; bb = (LONGLONG)cy + feather + 1;
        spot.left = l < ur.left ? ur.left : (l > ur.right ? ur.right : (int)l);
        spot.top = t < ur.top ? ur.top : (t > ur.bottom ? ur.bottom : (int)t);
        spot.right = rr > ur.right ? ur.right : (rr < ur.left ? ur.left : (int)rr);
        spot.bottom = bb > ur.bottom ? ur.bottom : (bb < ur.top ? ur.top : (int)bb);
    }
    hasSpot = spot.left < spot.right && spot.top < spot.bottom;
    dirtyArea = (LONGLONG)(ur.right - ur.left) * (ur.bottom - ur.top);
    spotArea = hasSpot ? (LONGLONG)(spot.right - spot.left) * (spot.bottom - spot.top) : 0;
    /* On first draw the dirty rect is the whole monitor. Use a cheap solid fill for that large
       area and evaluate the radial ramp only in its small bounding square. For normal pointer
       moves the old∪new dirty rect is already close to one spot square, so keep the original
       single radial fill and avoid an extra draw call. */
    splitFill = !hasSpot || fresh || dirtyArea > spotArea * 2;

    ctx->SetPrimitiveBlend(D2D1_PRIMITIVE_BLEND_COPY);
    ctx->SetAntialiasMode(D2D1_ANTIALIAS_MODE_ALIASED);
    /* A failed gradient still initialises the whole update rect before EndDraw: the caller
       switches to GDI, but an undefined surface is never shown. */
    if (hasSpot) grBr = FmmBrFor(ctx, r, dim);
    gradientOK = !hasSpot || grBr;
    if (splitFill || !grBr) {
        dimBr = FmmDimBrushFor(ctx, dim);
        if (dimBr)
            ctx->FillRectangle(D2D1::RectF((float)off.x, (float)off.y,
                (float)(off.x + ur.right - ur.left), (float)(off.y + ur.bottom - ur.top)), dimBr);
        else
            gradientOK = 0;
    }
    if (grBr) {
        D2D1_RECT_F dr;
        grBr->SetTransform(D2D1::Matrix3x2F::Translation(
            (float)(off.x + cx - ur.left), (float)(off.y + cy - ur.top)));
        if (splitFill) {
            dr.left = (float)(off.x + spot.left - ur.left);
            dr.top = (float)(off.y + spot.top - ur.top);
            dr.right = (float)(off.x + spot.right - ur.left);
            dr.bottom = (float)(off.y + spot.bottom - ur.top);
        } else {
            dr.left = (float)off.x; dr.top = (float)off.y;
            dr.right = (float)(off.x + ur.right - ur.left);
            dr.bottom = (float)(off.y + ur.bottom - ur.top);
        }
        ctx->FillRectangle(dr, grBr);
    }
    ctx->Release();
    hr = sf->EndDraw();
    if (FAILED(hr)) {
        FmmD2dDropSurface(s);
        return 0;
    }
    return gradientOK;
}

extern "C" int FmmD2dCommit(void)
{
    /* A successful EndDraw only closes the surface draw. The frame is not visible until the
       composition transaction commits, so callers must treat Commit failure as a lost frame. */
    return g_fmmDcomp && SUCCEEDED(g_fmmDcomp->Commit());
}
