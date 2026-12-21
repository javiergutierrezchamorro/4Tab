/* 4TabD2D.cpp — fast D2D chrome into the COLORKEY panel DIB
   Hot path: cached brushes, cached metrics, icon LRU, BindDC skip, dirty clips, and the
   typing path repaints band + moved tiles only. The Win11 geometry constants come from
   4TabD2D.h — the same definitions 4Tab.cpp uses.
   Find My Mouse rides the same module when the D2D option is on (Build 3.03): a
   DirectComposition visual per monitor whose surface is drawn with D2D — the dim + radial
   hole never exist as a CPU DIB and the per-pixel carve disappears. d3d11.dll and
   dcomp.dll are bound at run time (LoadLibraryExW + GetProcAddress), so the load-time
   import set stays Vista-clean; without them (or on any failure) the caller falls back to
   the classic layered-window path for the whole session. */
#include "4TabD2D.h"
#include <d2d1.h>
#include <dwrite.h>
#include <d3d11.h>
#include <dxgi.h>
#include <dcomp.h>
#include <string.h>

#pragma comment(lib, "d2d1.lib")
#pragma comment(lib, "dwrite.lib")

#define RING_PAD_D       (RING_GAP_D + RING_DARK_D + RING_W_D + 3)

static ID2D1Factory*   g_d2d;
static IDWriteFactory* g_dwrite;
static int             g_d2dForceSoftware;   /* hardware/default resource or EndDraw failed: safe mode for this session */
static BYTE            g_d2dRejectedModes;    /* failed DC target modes are not reprobed on every monitor */

/* One UI-thread staging DIB is reused for every D2D icon cache miss. Previously every miss
   created/deleted a memory DC and DIB before copying its pixels into an RT bitmap. Icon sizes
   are stable for a panel session, so keeping one tiny (usually 20–48 px) staging surface removes
   handle churn and allocator work from the cold-icon path without adding a per-monitor surface. */
static HDC     g_iconStageDc;
static HBITMAP g_iconStageDib;
static HGDIOBJ g_iconStageOld;
static BYTE*   g_iconStageBits;
static int     g_iconStagePx;

/* ---- icon LRU (bitmaps tied to their owning RT) ---- */
enum { ICON_CACHE_N = 96, ICON_MAP_N = 256 };
struct IconEnt { HICON h; int px; ID2D1Bitmap* bmp; void* rt; ULONGLONG stamp; };
static IconEnt g_icons[ICON_CACHE_N];
static BYTE    g_iconMap[ICON_MAP_N];   /* slot -> compact cache index + 1; rebuilt after removals */
static int     g_iconN;
static ULONGLONG g_iconStamp;
/* Icon handles are retired by the collector thread, but their D2D bitmaps belong to the UI
   thread's single-threaded factory/render targets. Queue handle invalidations here and release
   the COM bitmaps at the start of the next UI render instead of calling Release cross-thread. */
/* The queue only needs to cover the cache: more than 96 distinct retirements cannot all be
   represented by the 96-entry LRU, so overflow safely becomes one full cache flush. */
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
    bi.bmiHeader.biHeight = -cap;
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

static void IconCacheInvalidateHandle(HICON icon)
{
    int i = 0, changed = 0;
    while (i < g_iconN) {
        if (g_icons[i].h == icon) {
            if (g_icons[i].bmp) g_icons[i].bmp->Release();
            if (i < g_iconN - 1)
                memmove(&g_icons[i], &g_icons[i + 1], sizeof(IconEnt) * (size_t)(g_iconN - i - 1));
            g_icons[--g_iconN] = {};
            changed = 1;
        } else ++i;
    }
    if (changed) IconMapRebuild();
}

static void IconCacheDrainInvalidations(void)
{
    HICON pending[ICON_INVALIDATE_N];
    unsigned n, i;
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
    for (i = 0; i < n; i++) IconCacheInvalidateHandle(pending[i]);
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
    int dpi, hdr, R, ic, ins, gap, dk, rw, tagH, pad, fb, iconX, textX, numW, numGap, strip, mx;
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
    IconCacheClear();
    IconStageFree();
    if (g_dwrite) { g_dwrite->Release(); g_dwrite = nullptr; }
    if (g_d2d) { g_d2d->Release(); g_d2d = nullptr; }
    g_d2dForceSoftware = 0;
    g_d2dRejectedModes = 0;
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
    if (s->rt) { reinterpret_cast<ID2D1DCRenderTarget*>(s->rt)->Release(); s->rt = nullptr; }
    if (s->tfTitle) { reinterpret_cast<IDWriteTextFormat*>(s->tfTitle)->Release(); s->tfTitle = nullptr; }
    if (s->tfSmall) { reinterpret_cast<IDWriteTextFormat*>(s->tfSmall)->Release(); s->tfSmall = nullptr; }
    if (s->tfSearch) { reinterpret_cast<IDWriteTextFormat*>(s->tfSearch)->Release(); s->tfSearch = nullptr; }
    if (s->tfGlyph) { reinterpret_cast<IDWriteTextFormat*>(s->tfGlyph)->Release(); s->tfGlyph = nullptr; }
    s->fontDpi = 0;
    s->brushEpoch = 0;
    s->boundDc = nullptr;
    s->boundW = s->boundH = 0;
    s->rtType = 0;
}

static int EnsureFonts(D2dOverlayState* s, int dpi)
{
    if (!g_dwrite) return 0;
    if (s->tfTitle && s->fontDpi == dpi) return 1;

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
    hr = make(L"Segoe MDL2 Assets", (float)Sc(10, dpi), &g);
    if (FAILED(hr) || !g) {
        if (g) { g->Release(); g = nullptr; }
        hr = make(L"Segoe UI", (float)Sc(10, dpi), &g);
    }
    if (FAILED(hr) || !g) {
        if (g) g->Release();
        t->Release(); sm->Release(); se->Release(); return 0;
    }

    t->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
    t->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    t->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
    sm->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
    sm->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    se->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    se->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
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
    /* A failure on one monitor pins SOFTWARE for the whole session. Other overlays may still
       own perfectly valid hardware targets, so retire those lazily before their next paint. */
    if (rt && g_d2dForceSoftware &&
        s->rtType != (int)D2D1_RENDER_TARGET_TYPE_SOFTWARE) {
        if (s->brushes) {
            FreeBrushes(reinterpret_cast<FrameBrushes*>(s->brushes));
            HeapFree(GetProcessHeap(), 0, s->brushes);
            s->brushes = nullptr;
        }
        IconCacheClearForRt(rt);
        rt->Release();
        s->rt = nullptr;
        s->rtType = 0;
        D2dInvalidateFrameBitmap(s);
        s->boundDc = nullptr;
        rt = nullptr;
    }
    if (rt && s->boundDc == hdc && s->boundW == bw && s->boundH == bh)
        return rt;                                    /* already bound — hot path */

    RECT rc = { 0, 0, bw, bh };
    if (rt) {
        if (SUCCEEDED(rt->BindDC(hdc, &rc))) {
            s->boundDc = hdc; s->boundW = bw; s->boundH = bh;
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
        s->rtType = 0;
        D2dInvalidateFrameBitmap(s);
        s->boundDc = nullptr;
    }
    if (!g_d2d) return nullptr;

    /* A DC render target can use the hardware backend. Prefer it for the panel; some drivers
       reject GDI-compatible hardware targets, so retry DEFAULT (automatic hardware when
       available) and finally SOFTWARE. A later EndDraw error pins software for this session. */
    {
        static const D2D1_RENDER_TARGET_TYPE modes[] = {
            D2D1_RENDER_TARGET_TYPE_HARDWARE,
            D2D1_RENDER_TARGET_TYPE_DEFAULT,
            D2D1_RENDER_TARGET_TYPE_SOFTWARE
        };
        int first = g_d2dForceSoftware ? 2 : 0;
        for (int i = first; i < 3; i++) {
            const BYTE bit = (BYTE)(1u << i);
            D2D1_RENDER_TARGET_PROPERTIES props;
            HRESULT hr;
            if (g_d2dRejectedModes & bit) continue;  /* do not repeat a known driver/runtime failure per overlay */
            props = D2D1::RenderTargetProperties(
                modes[i],
                D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED),
                96.f, 96.f, D2D1_RENDER_TARGET_USAGE_GDI_COMPATIBLE, D2D1_FEATURE_LEVEL_DEFAULT);
            rt = nullptr;
            hr = g_d2d->CreateDCRenderTarget(&props, &rt);
            if (FAILED(hr) || !rt) {
                if (rt) { rt->Release(); rt = nullptr; }
                g_d2dRejectedModes |= bit;
                continue;
            }
            hr = rt->BindDC(hdc, &rc);
            if (FAILED(hr)) {
                rt->Release(); rt = nullptr;
                g_d2dRejectedModes |= bit;
                continue;
            }
            rt->SetAntialiasMode(D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
            rt->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_CLEARTYPE);
            s->rt = rt;
            s->rtType = (int)modes[i];
            s->boundDc = hdc; s->boundW = bw; s->boundH = bh;
            return rt;
        }
    }
    return nullptr;
}

static ID2D1Bitmap* BitmapFromIcon(ID2D1RenderTarget* rt, HICON icon, int px)
{
    if (!rt || !icon || px < 1 || px > 256) return nullptr;
    /* The cache key includes the owning render target; the compact hash index avoids a 96-entry
       linear scan for each of the two icons drawn per tile. The LRU array remains compact. */
    {
        int i = IconCacheFind(icon, px, rt);
        if (i >= 0) {
            g_icons[i].stamp = ++g_iconStamp;
            return g_icons[i].bmp;
        }
    }
    /* Grow-only staging keeps both thumbnail and header icon sizes in one reusable DIB. */
    if (!IconStageEnsure(px)) return nullptr;

    for (int y = 0; y < px; y++)
        memset(g_iconStageBits + (SIZE_T)y * (SIZE_T)g_iconStagePx * 4, 0, (SIZE_T)px * 4);
    if (!DrawIconEx(g_iconStageDc, 0, 0, icon, px, px, 0, nullptr, DI_NORMAL)) return nullptr;
    /* DIBSection bits are read directly by D2D; flush the GDI writes before the CPU copy. */
    GdiFlush();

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

static void PaintTile(ID2D1RenderTarget* rt, D2dOverlayState* s, const D2dTileDesc* td, FrameBrushes* br)
{
    const RECT& t = td->tr;
    const Metrics& m = g_m;
    float rad = (float)m.R;
    int tagH = td->vdOrdinal > 0 ? m.tagH : 0;
    ID2D1SolidColorBrush* fill = td->sel ? br->fillSel : br->fillUnsel;

    if (td->sel) {
        float e = (float)(m.gap + m.dk);
        D2D1_ROUNDED_RECT rr;
        rr.rect = D2D1::RectF(t.left - e, t.top - e, t.right + e, t.bottom + e);
        rr.radiusX = rr.radiusY = rad + e;
        rt->DrawRoundedRectangle(rr, br->stroke, (float)m.dk);
        e += (float)m.rw;
        rr.rect = D2D1::RectF(t.left - e, t.top - e, t.right + e, t.bottom + e);
        rr.radiusX = rr.radiusY = rad + e;
        rt->DrawRoundedRectangle(rr, br->ring, (float)m.rw);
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
            /* exclusive fullscreen (fsClass == 2): the cached frame when the opt-in captured
               one, else the black tile labelled "Fullscreen app" with the app icon centred —
               the same content the GDI path paints (parity, Build 3.03). A plain noThumb tile
               (DWM gave no thumbnail) keeps the centred icon only. */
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
                    rt->DrawText(td->fsLabel, (UINT32)td->fsLabelLen, tf,
                                 D2D1::RectF(brc.left, brc.bottom - (brc.bottom - brc.top) / 3.f,
                                             brc.right, brc.bottom),
                                 br->textDim, D2D1_DRAW_TEXT_OPTIONS_CLIP, DWRITE_MEASURING_MODE_NATURAL);
                }
            }
        } else if (td->icon) {
            if (ID2D1Bitmap* ib = BitmapFromIcon(rt, td->icon, m.fb)) {
                float x = (brc.left + brc.right - m.fb) * 0.5f;
                float y = (brc.top + brc.bottom - m.fb) * 0.5f;
                rt->DrawBitmap(ib, D2D1::RectF(x, y, x + m.fb, y + m.fb), 1.f,
                               D2D1_BITMAP_INTERPOLATION_MODE_LINEAR);
            }
        }
        if (br->thumb) {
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
            static const WCHAR glyph[] = { 0xE8BB, 0 };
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
            rt->DrawText(td->title, (UINT32)td->titleLen,
                         reinterpret_cast<IDWriteTextFormat*>(s->tfTitle),
                         D2D1::RectF(titleL, top, titleR, bot), br->text,
                         D2D1_DRAW_TEXT_OPTIONS_CLIP, DWRITE_MEASURING_MODE_NATURAL);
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

static int RenderCore(D2dOverlayState* s, HDC hdc, int bw, int bh, int dpi,
                      const D2dTheme* th, const D2dTileDesc* tiles, int nTiles,
                      const WCHAR* searchLabel, const WCHAR* emptyMsg,
                      const RECT* dirty, int nDirty)
{
    ID2D1DCRenderTarget* rt;
    FrameBrushes* br;
    if (!s || !hdc || bw < 1 || bh < 1 || !th) return 0;
    IconCacheDrainInvalidations();               /* COM bitmap releases stay on the rendering/UI thread */
    if (!D2dWarm() || !EnsureFonts(s, dpi)) return 0;
    MetricsEnsure(dpi);
    rt = EnsureRt(s, hdc, bw, bh);
    if (!rt) return 0;
    br = EnsureBrushes(s, rt, th);
    if (!br) {
        /* A driver can create the target but still fail a small GPU resource allocation.
           Give software one attempt before abandoning the D2D frame. */
        int retrySoftware = s->rtType != (int)D2D1_RENDER_TARGET_TYPE_SOFTWARE &&
                            !g_d2dForceSoftware;
        if (retrySoftware) { g_d2dForceSoftware = 1; g_d2dRejectedModes |= 0x03; }
        D2dReleaseOverlay(s);
        if (retrySoftware)
            return RenderCore(s, hdc, bw, bh, dpi, th, tiles, nTiles,
                              searchLabel, emptyMsg, dirty, nDirty);
        return 0;
    }

    rt->BeginDraw();

    const D2D1_COLOR_F key = D2D1::ColorF(1.f, 0.f, 1.f, 1.f);
    if (nDirty <= 0 || !dirty) {
        rt->Clear(key);
    } else {
        for (int i = 0; i < nDirty; i++) {
            D2D1_RECT_F r = { (float)dirty[i].left, (float)dirty[i].top,
                              (float)dirty[i].right, (float)dirty[i].bottom };
            /* PER_PRIMITIVE: aliased clips left 1px KEY holes next to rounded tiles */
            rt->PushAxisAlignedClip(r, D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
            rt->Clear(key);
            rt->PopAxisAlignedClip();
        }
    }

    if (nDirty > 0 && dirty) {
        /* D2dFillTiles has already filtered this list against the exact D2D paint margin.
           Repeating InflateRect + IntersectRect here added two USER/GDI calls per candidate
           tile on every hover/selection change without changing the result. */
        for (int i = 0; i < nTiles; i++)
            PaintTile(rt, s, &tiles[i], br);
    } else if (nTiles > 0) {
        for (int i = 0; i < nTiles; i++)
            PaintTile(rt, s, &tiles[i], br);
    }

    if (!(nDirty > 0 && dirty) && emptyMsg && emptyMsg[0]) {
        /* empty session on a full frame — parity with the GDI RenderFull (Build 3.09): the
           search band is part of the chrome at every size (it was not drawn here before),
           and the message centres BELOW it while a filter is active, not floating over the
           whole panel from the top */
        if (searchLabel && searchLabel[0] && s->tfSearch) {
            auto* tf = reinterpret_cast<IDWriteTextFormat*>(s->tfSearch);
            rt->DrawText(searchLabel, (UINT32)wcslen(searchLabel), tf,
                         D2D1::RectF((float)g_m.mx, (float)Sc(8, dpi),
                                     (float)(bw - g_m.mx), (float)g_m.strip),
                         br->text, D2D1_DRAW_TEXT_OPTIONS_CLIP, DWRITE_MEASURING_MODE_NATURAL);
        }
        if (s->tfSearch) {
            auto* tf = reinterpret_cast<IDWriteTextFormat*>(s->tfSearch);
            tf->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
            rt->DrawText(emptyMsg, (UINT32)wcslen(emptyMsg), tf,
                         D2D1::RectF(0.f, (searchLabel && searchLabel[0]) ? (float)g_m.strip : 0.f,
                                     (float)bw, (float)bh),
                         br->textDim, D2D1_DRAW_TEXT_OPTIONS_NONE, DWRITE_MEASURING_MODE_NATURAL);
            tf->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
        }
    } else if (searchLabel && searchLabel[0] && s->tfSearch) {
    /* the search band redraws with the dirty frame when the dirty region touches it (the
       typing path repaints band + moved tiles in one pass); a full frame always draws it */
        int bandHit = (nDirty <= 0 || !dirty);
        if (!bandHit) {
            D2D1_RECT_F band = { (float)g_m.mx, (float)Sc(8, dpi),
                                 (float)(bw - g_m.mx), (float)g_m.strip };
            for (int i = 0; i < nDirty && !bandHit; i++)
                bandHit = dirty[i].right > (int)band.left && dirty[i].left < (int)band.right &&
                          dirty[i].bottom > (int)band.top && dirty[i].top < (int)band.bottom;
        }
        if (bandHit) {
            rt->DrawText(searchLabel, (UINT32)wcslen(searchLabel),
                         reinterpret_cast<IDWriteTextFormat*>(s->tfSearch),
                         D2D1::RectF((float)g_m.mx, (float)Sc(8, dpi),
                                     (float)(bw - g_m.mx), (float)g_m.strip),
                         br->text, D2D1_DRAW_TEXT_OPTIONS_CLIP, DWRITE_MEASURING_MODE_NATURAL);
        }
    }

    {
        HRESULT hr = rt->EndDraw();
        if (FAILED(hr)) {
            /* Hardware/default can fail on remote sessions, hybrid GPUs or a driver reset.
               Retry the same frame once through software before exposing the GDI fallback;
               the session then stays on the known-safe backend rather than paying this twice. */
            int retrySoftware = s->rtType != (int)D2D1_RENDER_TARGET_TYPE_SOFTWARE &&
                                !g_d2dForceSoftware;
            if (retrySoftware) { g_d2dForceSoftware = 1; g_d2dRejectedModes |= 0x03; }
            D2dReleaseOverlay(s);
            if (retrySoftware)
                return RenderCore(s, hdc, bw, bh, dpi, th, tiles, nTiles,
                                  searchLabel, emptyMsg, dirty, nDirty);
            return 0;
        }
        return 1;
    }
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
    hr = p(NULL, type, NULL, D3D11_CREATE_DEVICE_BGRA_SUPPORT,
           all, (UINT)(sizeof(all) / sizeof(all[0])), D3D11_SDK_VERSION, out, NULL, NULL);
    if (hr == E_INVALIDARG) {
        if (*out) { (*out)->Release(); *out = nullptr; }
        hr = p(NULL, type, NULL, D3D11_CREATE_DEVICE_BGRA_SUPPORT,
               compat, (UINT)(sizeof(compat) / sizeof(compat[0])),
               D3D11_SDK_VERSION, out, NULL, NULL);
    }
    if (FAILED(hr) && *out) { (*out)->Release(); *out = nullptr; }
    return hr;
}

static ID3D11Device*        g_fmmD3d;
static ID2D1Device*         g_fmmDev;
static ID2D1DeviceContext*  g_fmmCtx;     /* persistent: owns the cached FMM brushes */
static IDCompositionDevice* g_fmmDcomp;
static HMODULE              g_hD3d11, g_hDcomp;
static ID2D1RadialGradientBrush*  g_fmmBr;
static int                        g_fmmBrDim = -1;

extern "C" int FmmD2dWarm(void)
{
    ID2D1Factory1* f1 = nullptr;
    IDXGIDevice* dxgi = nullptr;
    HRESULT hr;
    if (g_fmmDcomp) return 1;
    if (!D2dWarm()) return 0;
    /* the panel factory must be a D2D 1.1 factory (Windows 8's d2d1.dll has no ID2D1Factory1:
       the spotlight then keeps the classic layered-window path) */
    hr = g_d2d->QueryInterface(__uuidof(ID2D1Factory1), (void**)&f1);
    if (FAILED(hr) || !f1) {
        if (f1) f1->Release();
        FmmD2dShutdown();
        return 0;
    }

    if (!g_fmmD3d) {
        PFN_D3D11CreateDevice p;
        if (!g_hD3d11) {
            g_hD3d11 = LoadLibraryExW(L"d3d11.dll", NULL, 0x800 /* LOAD_LIBRARY_SEARCH_SYSTEM32 */);
            if (!g_hD3d11) { f1->Release(); FmmD2dShutdown(); return 0; }
        }
        p = (PFN_D3D11CreateDevice)GetProcAddress(g_hD3d11, "D3D11CreateDevice");
        if (!p) { f1->Release(); FmmD2dShutdown(); return 0; }
        hr = FmmCreateD3dCompat(p, D3D_DRIVER_TYPE_HARDWARE, &g_fmmD3d);
        if (FAILED(hr))                      /* no GPU driver (RDP, VM): WARP renders, same API */
            hr = FmmCreateD3dCompat(p, D3D_DRIVER_TYPE_WARP, &g_fmmD3d);
        if (FAILED(hr) || !g_fmmD3d) { f1->Release(); FmmD2dShutdown(); return 0; }
    }
    if (!g_fmmDev) {
        hr = g_fmmD3d->QueryInterface(__uuidof(IDXGIDevice), (void**)&dxgi);
        if (FAILED(hr) || !dxgi) {
            if (dxgi) dxgi->Release();
            f1->Release(); FmmD2dShutdown(); return 0;
        }
        hr = f1->CreateDevice(dxgi, &g_fmmDev);
        dxgi->Release();
        if (FAILED(hr) || !g_fmmDev) { f1->Release(); FmmD2dShutdown(); return 0; }
    }
    if (!g_fmmCtx) {
        if (FAILED(g_fmmDev->CreateDeviceContext(D2D1_DEVICE_CONTEXT_OPTIONS_NONE, &g_fmmCtx)) ||
            !g_fmmCtx) {
            f1->Release(); FmmD2dShutdown(); return 0;
        }
        g_fmmBr = nullptr;
        g_fmmBrDim = -1;
    }
    if (!g_fmmDcomp) {
        PFN_DCompCreate2 p2;
        if (!g_hDcomp) {
            g_hDcomp = LoadLibraryExW(L"dcomp.dll", NULL, 0x800);
            if (!g_hDcomp) { f1->Release(); FmmD2dShutdown(); return 0; }
        }
        p2 = (PFN_DCompCreate2)GetProcAddress(g_hDcomp, "DCompositionCreateDevice2");
        if (!p2) { f1->Release(); FmmD2dShutdown(); return 0; }
        hr = p2(g_fmmDev, __uuidof(IDCompositionDevice), (void**)&g_fmmDcomp);
        if (FAILED(hr) || !g_fmmDcomp) { f1->Release(); FmmD2dShutdown(); return 0; }
    }
    f1->Release();
    return 1;
}

extern "C" void FmmD2dShutdown(void)
{
    if (g_fmmBr) { g_fmmBr->Release(); g_fmmBr = nullptr; }
    g_fmmBrDim = -1;
    if (g_fmmCtx) { g_fmmCtx->Release(); g_fmmCtx = nullptr; }
    if (g_fmmDev) { g_fmmDev->Release(); g_fmmDev = nullptr; }
    if (g_fmmDcomp) { g_fmmDcomp->Release(); g_fmmDcomp = nullptr; }
    if (g_fmmD3d) { g_fmmD3d->Release(); g_fmmD3d = nullptr; }
    if (g_hDcomp) { FreeLibrary(g_hDcomp); g_hDcomp = nullptr; }
    if (g_hD3d11) { FreeLibrary(g_hD3d11); g_hD3d11 = nullptr; }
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
    if (FAILED(vi->SetContent(NULL)) || FAILED(tg->SetRoot(vi)) || FAILED(g_fmmDcomp->Commit())) {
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
   and above the last one the full dim, so the one COPY fill of FmmD2dRender covers the
   whole profile, exactly like FmmFillDim + FmmCarve on the GDI path. (The GDI feather's
   f = max(r/3, 1) only deviates from f = r/3 below r = 3; the smallest radius this feature
   can carve is Sc(30, dpi) ≥ 30, so the r-free profile always applies.) */
#define FMM_BR_STOPS 65
static ID2D1RadialGradientBrush* FmmBrFor(int r, unsigned dim)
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
        hr = g_fmmCtx->CreateGradientStopCollection(gs, FMM_BR_STOPS, D2D1_GAMMA_1_0,
                D2D1_EXTEND_MODE_CLAMP, &sc);
        if (FAILED(hr) || !sc) { if (sc) sc->Release(); return nullptr; }
        hr = g_fmmCtx->CreateRadialGradientBrush(gp, bp, sc, &g_fmmBr);
        sc->Release();
        if (FAILED(hr) || !g_fmmBr) {
            if (g_fmmBr) { g_fmmBr->Release(); g_fmmBr = nullptr; }
            return nullptr;
        }
        g_fmmBrDim = (int)dim;
    }
    return g_fmmBr;
}

extern "C" int FmmD2dRender(FmmD2dMon* s, int cx, int cy, int r, const RECT* dirty, unsigned dim)
{
    IDCompositionSurface* sf;
    ID2D1DeviceContext* ctx = nullptr;
    ID2D1RadialGradientBrush* grBr;
    RECT ur;
    POINT off;
    HRESULT hr;
    int fresh = 0;
    if (!s || !s->target || !s->visual || s->w < 1 || s->h < 1 || !FmmD2dWarm() || !g_fmmCtx) return 0;
    if (r < 1 || dim < 1 || dim > 255) return 0;
    /* Build 3.06: the old crude bounds (hole centre within 2r of the surface) treated a
       monitor the circle cannot touch as a DEVICE FAILURE — returning 0 counted three such
       frames as a lost chain and one-shot-fell back to GDI. On any multi-monitor layout a
       cursor more than ~2 radii away from another monitor tripped it, so the D2D path kept
       collapsing for no reason. The radial gradient is valid for ANY (cx, cy): a centre far
       outside the update rect leaves every pixel beyond the outer radius, where CLAMP paints
       the constant dim — exactly what an untouched monitor must show (dim, no hole). Only a
       real session failure returns 0 below. */
    /* the surface is created at first draw (nothing resident while idle); a stale or lost
       device drops it here and the next show recreates it — a persistently broken chain is
       the caller's business (FmmUpdate's failure counter rebuilds on the layered path) */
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
        /* Build 3.07: no Commit here. The old immediate Commit published a fresh TRANSPARENT
           surface mid-session (the monitor blinked undimmed for a frame after every dropped
           surface) and — worse — flushed every OTHER monitor's still-pending update out of
           order with its draws. SetContent alone is a pending property change: the caller's
           single Commit after the pass publishes the new content and the new pixels
           atomically, in one composition frame. */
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
    if (ur.left >= ur.right || ur.top >= ur.bottom) return 1;        /* nothing on this monitor */
    hr = sf->BeginDraw(&ur, __uuidof(ID2D1DeviceContext), (void**)&ctx, &off);
    if (FAILED(hr) || !ctx) {
        if (ctx) ctx->Release();
        FmmD2dDropSurface(s);                                        /* stale surface: recreate next show */
        return 0;
    }
    /* Build 3.07: a freshly created surface's FIRST BeginDraw must cover the whole surface
       (the docs require it "to provide an initial value for every pixel") — the partial
       update rects a mid-session recreation used to violate it, leaving the untouched rest
       of the tile undefined on some drivers. The gradient fill covers any rect, so forcing
       the full surface costs one extra GPU fill and makes the recovery frame exact. */
    /* ONE fill does the whole carve: the brush's radial profile around the hole centre is the
       transparent hole, the quadratic feather ramp and the constant dim beyond (CLAMP), and
       the surface is transparent where the desktop must show through. BeginDraw already put
       the returned context in a draw session — calling its own EndDraw (or BeginDraw) is
       forbidden by the API and silently breaks the pairing: the surface's EndDraw below is
       the one that closes the session, and until it succeeds the compositor keeps showing
       the previous content, which is exactly the frozen-circle bug of 3.04. The context's
       drawing space anchors the update rect AT the returned offset with the requested size
       (dcomp.dll locks a tile region of its own choosing; the docs warn the offset "is not
       necessarily the same as the top-left corner of the requested update rectangle" and can
       be non-(0,0) even for a full-surface update). The hole centre therefore rides the same
       anchor: when the offset matches the request the translation is exactly (cx, cy), and
       when dcomp.dll shifts it the spotlight stays under the cursor instead of drifting with
       the update rect — the misplaced-layer half of the 3.04 bug. */
    /* Build 3.07 — the trails/wrong-shade fix. D2D's default SourceOver composites
       (out = src + dst·(1−srcA)), so the gradient's transparent hole could not erase what
       the previous frame left there: the old dim survived inside every new hole and the old
       feather bled under the new dim (α128 over α~64 ⇒ α~160). The GDI carve never blends —
       FmmFillDim and FmmCarve ASSIGN pixels — so this path must not either: COPY blend
       writes src over dst verbatim, making the one-pass fill over the update rect
       pixel-equivalent to the GDI restore+carve. The fill rect is integer-aligned to the
       drawable region, so COPY's aliased primitive edges cost nothing, and the gradient
       interior stays per-pixel smooth. Set every frame: dcomp may hand back a cached
       context object, and the blend must never depend on what ran before it. */
    ctx->SetPrimitiveBlend(D2D1_PRIMITIVE_BLEND_COPY);
    ctx->SetAntialiasMode(D2D1_ANTIALIAS_MODE_ALIASED);   /* the fill rect is integer-aligned to the
                                                             drawable region: aliasing writes every
                                                             pixel verbatim — PER_PRIMITIVE AA under
                                                             COPY could part-cover edge pixels and
                                                             seam the update rect; the gradient
                                                             interior is per-pixel either way */
    grBr = FmmBrFor(r, dim);
    if (grBr) {
        grBr->SetTransform(D2D1::Matrix3x2F::Translation(
            (float)(off.x + cx - ur.left), (float)(off.y + cy - ur.top)));
        ctx->FillRectangle(D2D1::RectF((float)off.x, (float)off.y,
            (float)(off.x + (ur.right - ur.left)), (float)(off.y + (ur.bottom - ur.top))), grBr);
    } else {
        /* BeginDraw's contract: every pixel of the update rect must be written or its
           content is undefined — a failed gradient degrades to the plain dim through a
           COPY solid fill, never to Clear (Clear would also hit pixels OUTSIDE the update
           rect, which the docs forbid and EndDraw punishes) */
        ID2D1SolidColorBrush* dimBr = nullptr;
        hr = ctx->CreateSolidColorBrush(D2D1::ColorF(0.f, 0.f, 0.f, dim / 255.0f), &dimBr);
        if (SUCCEEDED(hr) && dimBr) {
            ctx->FillRectangle(D2D1::RectF((float)off.x, (float)off.y,
                (float)(off.x + (ur.right - ur.left)), (float)(off.y + (ur.bottom - ur.top))), dimBr);
        }
        if (dimBr) dimBr->Release();
    }
    ctx->Release();
    hr = sf->EndDraw();
    if (FAILED(hr)) {
        FmmD2dDropSurface(s);
        return 0;
    }
    return grBr != nullptr;
}

extern "C" int FmmD2dCommit(void)
{
    /* A successful EndDraw only closes the surface draw. The frame is not visible until the
       composition transaction commits, so callers must treat Commit failure as a lost frame. */
    return g_fmmDcomp && SUCCEEDED(g_fmmDcomp->Commit());
}
