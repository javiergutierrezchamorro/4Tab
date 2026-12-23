/* 4TabD2D.cpp — Direct2D renderers (product release 3.51).
   Build 4.20: icon and snapshot bitmap lookups check the last-hit slot before scanning the
   bounded upload caches; cache ownership and eviction limits are unchanged. No device,
   render-target or composition protocol is altered.
   Panel 4.08: the UseScrollbar strip is Windows 11's overlay scrollbar — the theme carries the
   DRAW rects (a thin capsule, no track at rest, full width only while hot) and the scrollbar's
   colour pair; ScrollbarDrawRects in 4Tab.cpp is the one geometry source for the GDI paint, the
   D2D paint and the click hit-test. Full paints draw it, dirty passes carry sbOn = 0 and never
   cross the strip; ScrollbarRepaint sends strip-only passes with it set.
   Panel 4.06: the UseScrollbar strip joins PaintScene — the D2dTheme carries the track and
   thumb rects (ScrollbarRects in 4Tab.cpp is the one geometry source for the GDI paint, the
   D2D paint and the click hit-test); full paints draw it, dirty passes carry sbOn = 0 and
   never cross the strip.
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
#include <dxgi1_3.h>
#include <dcomp.h>
#include <string.h>

#pragma comment(lib, "d2d1.lib")
#pragma comment(lib, "dwrite.lib")

#define RING_PAD_D       (RING_GAP_D + RING_DARK_D + RING_W_D + 3)

static ID2D1Factory*   g_d2d;
static IDWriteFactory* g_dwrite;
static void TitleLayoutCacheClear(void);
static void SnapCacheClear(D2dOverlayState* s);



/* icon pixel layout made by the collector (4Tab.cpp IconPixelsMake): one heap block per
   window holding a 32 px header icon followed by a 64 px fallback icon, top-down BGRA
   premultiplied, stride = px * 4. Sizes are fixed, not dpi-scaled: DrawIconEx already
   picked the best source frame at conversion time, and D2D scales the rest. */
enum { ICON_PX_SMALL = 32, ICON_PX_BIG = 64 };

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
    ID2D1SolidColorBrush *sbThumb, *sbTrack;   /* Build 4.08: the Windows 11 overlay scrollbar */
    COLORREF cSel, cUnsel, cText, cDim, cRing, cStroke, cThumb;
    COLORREF cSbThumb, cSbTrack;               /* the scrollbar brush pair's cache key */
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
    if (b->sbThumb) b->sbThumb->Release();
    if (b->sbTrack) b->sbTrack->Release();
    ZeroMemory(b, sizeof(*b));
}

extern "C" void D2dShutdown(void)
{
    TitleLayoutCacheClear();
    /* Callers must D2dGpuPanelShutdown / FmmD2dShutdown first so no device still
       references this factory. */
    if (g_dwrite) { g_dwrite->Release(); g_dwrite = nullptr; }
    if (g_d2d) { g_d2d->Release(); g_d2d = nullptr; }
    g_m.dpi = 0;
}

extern "C" void D2dInvalidateFrameBitmap(D2dOverlayState* s)
{
    int i;
    if (!s) return;
    for (i = 0; i < FS_BMP_RING; i++) {
        if (s->fsRing[i].bmp) {
            reinterpret_cast<ID2D1Bitmap*>(s->fsRing[i].bmp)->Release();
            s->fsRing[i].bmp = nullptr;
        }
        s->fsRing[i].gen = 0;
        s->fsRing[i].w = s->fsRing[i].h = 0;
    }
    s->fsClock = 0;
    SnapCacheClear(s);    /* Build 4.14: screen content too, it must not outlive the session in VRAM */
}

/* the icon upload cache dies with its RT: bitmaps created by a dead target must not
   outlive it, and a fresh RT must never serve the old device's bitmaps (Build 4.05) */
static void IconCacheClear(D2dOverlayState* s)
{
    int i;
    for (i = 0; i < 96; i++) {
        if (s->iconCache[i].bmp)
            reinterpret_cast<ID2D1Bitmap*>(s->iconCache[i].bmp)->Release();
        s->iconCache[i].px = nullptr; s->iconCache[i].ser = 0;
        s->iconCache[i].bmp = nullptr;
    }
    s->iconClock = 0;
    s->iconMru = -1;
}

/* Build 4.12: the foreign-desktop snapshot upload cache dies with its RT too */
static void SnapCacheClear(D2dOverlayState* s)
{
    int i;
    for (i = 0; i < SNAP_BMP_N; i++) {
        if (s->snapCache[i].bmp)
            reinterpret_cast<ID2D1Bitmap*>(s->snapCache[i].bmp)->Release();
        s->snapCache[i].px = nullptr; s->snapCache[i].ser = 0;
        s->snapCache[i].w = s->snapCache[i].h = 0;
        s->snapCache[i].bmp = nullptr;
    }
    s->snapClock = 0;
    s->snapMru = -1;
}

extern "C" void D2dReleaseOverlay(D2dOverlayState* s)
{
    if (!s) return;
    /* D2dInvalidateFrameBitmap also releases the snapshot upload cache. */
    D2dInvalidateFrameBitmap(s);
    IconCacheClear(s);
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
    for (int i = 0; i < 4; i++)
        if (s->altTf[i]) { reinterpret_cast<IDWriteTextFormat*>(s->altTf[i])->Release(); s->altTf[i] = nullptr; }
    s->altDpi = 0;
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
    /* Build 4.16: monitors with different DPI alternate here on every paint, which used to
       rebuild four formats and empty the layout cache each time. Keep both sets; layouts are
       keyed by DPI and stay valid. */
    {
        void** cur[4] = { &s->tfTitle, &s->tfSmall, &s->tfSearch, &s->tfGlyph };
        const int hit = s->altTf[0] && s->altDpi == dpi;
        for (int i = 0; i < 4; i++) {
            void* p = *cur[i];
            *cur[i] = s->altTf[i];
            s->altTf[i] = p;
        }
        const int oldDpi = s->fontDpi;
        const BYTE oldMdl = s->glyphMdl;
        s->fontDpi = s->altDpi;
        s->glyphMdl = s->altGlyphMdl;
        s->altDpi = oldDpi;
        s->altGlyphMdl = oldMdl;
        if (hit) return 1;
    }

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
        IconCacheClear(s);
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

/* Build 4.04, revised 4.05: the collector delivers premultiplied BGRA pixels (a
   [32 px][64 px] block per window); the renderer uploads them straight into an RT bitmap —
   no DrawIconEx, no staging DIB, no handle-reuse invalidation queue. Uploads are cached
   per RT keyed by (block pointer, commit serial): a hover move, a selection step or an
   audio tick reuses the bitmaps instead of re-uploading every icon on every repaint. */
/* Upload (and cache) one half of a collector pixel block as a D2D bitmap, at its NATIVE
   size (32 px header icon / 64 px fallback). Keyed by the block pointer + its commit serial
   (4Tab.cpp bumps the serial on every conversion), so a heap-recycled address can never
   serve a stale bitmap, and the two halves cache independently. Build 4.05 fixes two 4.04
   defects on the way: the callers used to pass the DRAW size (m.ic / m.fb) as the bitmap
   size, which cropped the block's top-left corner instead of scaling it — and at high dpi
   (draw size > source size) it also read past the end of the block.
   Cache life: bitmaps belong to the RT that created them; D2dReleaseOverlay drops the whole
   array together with the RT. */
static ID2D1Bitmap* BitmapFromPixels(D2dOverlayState* s, ID2D1RenderTarget* rt,
                                     const void* bits, UINT32 ser, UINT32 size)
{
    ID2D1Bitmap* bmp = nullptr;
    D2D1_BITMAP_PROPERTIES bp = D2D1::BitmapProperties(
        D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED));
    int i, slot = -1;
    if (!s || !rt || !bits || size < 1 || size > 256) return nullptr;
    if (s->iconMru >= 0 && s->iconMru < 96) {
        const int mru = s->iconMru;
        if (s->iconCache[mru].bmp && s->iconCache[mru].px == bits && s->iconCache[mru].ser == ser)
            return reinterpret_cast<ID2D1Bitmap*>(s->iconCache[mru].bmp);
    }
    for (i = 0; i < 96; i++) {
        if (s->iconCache[i].bmp && s->iconCache[i].px == bits && s->iconCache[i].ser == ser) {
            s->iconMru = i;
            return reinterpret_cast<ID2D1Bitmap*>(s->iconCache[i].bmp);
        }
    }
    if (FAILED(rt->CreateBitmap(D2D1::SizeU(size, size), bits, size * 4u, bp, &bmp)))
        return nullptr;
    for (i = 0; i < 96 && slot < 0; i++)                 /* prefer a stale entry of this block */
        if (s->iconCache[i].px == bits) slot = i;
    for (i = 0; i < 96 && slot < 0; i++)                 /* else a free slot */
        if (!s->iconCache[i].bmp) slot = i;
    if (slot < 0) slot = (int)(s->iconClock++ % 96u);    /* full: the clock's victim */
    if (s->iconCache[slot].bmp)                          /* whatever leaves the slot is released */
        reinterpret_cast<ID2D1Bitmap*>(s->iconCache[slot].bmp)->Release();
    s->iconCache[slot].px = bits; s->iconCache[slot].ser = ser;
    s->iconCache[slot].bmp = bmp;
    s->iconMru = slot;
    return bmp;
}

static FrameBrushes* EnsureBrushes(D2dOverlayState* s, ID2D1RenderTarget* rt, const D2dTheme* th)
{
    FrameBrushes* b = reinterpret_cast<FrameBrushes*>(s->brushes);
    if (b && b->cSel == th->tileSel && b->cUnsel == th->tileUnsel &&
        b->cText == th->text && b->cDim == th->textDim &&
        b->cRing == th->ring && b->cStroke == th->stroke && b->cThumb == th->thumbStroke &&
        b->cSbThumb == th->sbThumbC && b->cSbTrack == th->sbTrackC)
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
    if (!mk(th->sbThumbC, 1.f, &b->sbThumb)) return nullptr;   /* Build 4.08: pre-blended solids, */
    if (!mk(th->sbTrackC, 1.f, &b->sbTrack)) return nullptr;   /* exactly the GDI pair's colours */
    b->cSel = th->tileSel; b->cUnsel = th->tileUnsel;
    b->cText = th->text; b->cDim = th->textDim;
    b->cRing = th->ring; b->cStroke = th->stroke; b->cThumb = th->thumbStroke;
    b->cSbThumb = th->sbThumbC; b->cSbTrack = th->sbTrackC;
    return b;
}

/* Build 4.12: the foreign-desktop snapshot as a D2D bitmap, keyed by the DIB's pointer plus
   its commit serial (4Tab.cpp bumps snapSer on every capture — the DIB pool recycles
   addresses, so the pointer alone could serve a stale image). A panel can show
   several foreign tiles and the scroll glide repaints every step. ALPHA_MODE_IGNORE: the
   captured DIB carries opaque window content; PrintWindow leaves the alpha byte undefined.
   Build 4.14: SNAP_BMP_N slots, only the used ones cost VRAM; with eight, a ninth foreign
   tile made every full paint re-upload all of them. */
static ID2D1Bitmap* SnapBitmapFor(ID2D1RenderTarget* rt, D2dOverlayState* s, const D2dTileDesc* td,
                                  int dw, int dh)
{
    ID2D1Bitmap* bmp = nullptr;
    D2D1_BITMAP_PROPERTIES bp = D2D1::BitmapProperties(
        D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_IGNORE));
    int i, slot = -1;
    int uw = dw < td->snapW ? dw : td->snapW;             /* never upload more than gets drawn */
    int uh = dh < td->snapH ? dh : td->snapH;
    if (!td->snapBits || td->snapW < 1 || td->snapH < 1 || td->snapW > 4096 || td->snapH > 4096 || uw < 1 || uh < 1 || !rt || !s)
        return nullptr;
    if (s->snapMru >= 0 && s->snapMru < SNAP_BMP_N) {
        const int mru = s->snapMru;
        if (s->snapCache[mru].bmp && s->snapCache[mru].px == td->snapBits &&
            s->snapCache[mru].ser == td->snapSer && s->snapCache[mru].w == uw &&
            s->snapCache[mru].h == uh)
            return reinterpret_cast<ID2D1Bitmap*>(s->snapCache[mru].bmp);
    }
    for (i = 0; i < SNAP_BMP_N; i++) {
        if (s->snapCache[i].bmp && s->snapCache[i].px == td->snapBits &&
            s->snapCache[i].ser == td->snapSer && s->snapCache[i].w == uw &&
            s->snapCache[i].h == uh) {
            s->snapMru = i;
            return reinterpret_cast<ID2D1Bitmap*>(s->snapCache[i].bmp);
        }
    }
    if (FAILED(rt->CreateBitmap(D2D1::SizeU((UINT32)td->snapW, (UINT32)td->snapH),
        td->snapBits, (UINT32)(td->snapW * 4), bp, &bmp)))
        return nullptr;
    if (uw < td->snapW || uh < td->snapH) {               /* same single bilinear pass as FsBitmapFor */
        ID2D1BitmapRenderTarget* srt = nullptr;
        ID2D1Bitmap* scaled = nullptr;
        if (SUCCEEDED(rt->CreateCompatibleRenderTarget(D2D1::SizeF((float)uw, (float)uh),
                D2D1::SizeU((UINT32)uw, (UINT32)uh),
                D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED),
                D2D1_COMPATIBLE_RENDER_TARGET_OPTIONS_NONE, &srt)) && srt) {
            srt->BeginDraw();
            srt->DrawBitmap(bmp, D2D1::RectF(0.f, 0.f, (float)uw, (float)uh), 1.f,
                            D2D1_BITMAP_INTERPOLATION_MODE_LINEAR);
            if (SUCCEEDED(srt->EndDraw()) && FAILED(srt->GetBitmap(&scaled))) scaled = nullptr;
            srt->Release();
        }
        bmp->Release();
        if (!scaled) return nullptr;
        bmp = scaled;
    }
    for (i = 0; i < SNAP_BMP_N && slot < 0; i++)          /* prefer an outdated capture of this DIB */
        if (s->snapCache[i].px == td->snapBits && s->snapCache[i].ser != td->snapSer) slot = i;
    for (i = 0; i < SNAP_BMP_N && slot < 0; i++)                   /* else a free slot */
        if (!s->snapCache[i].bmp) slot = i;
    if (slot < 0) slot = (int)(s->snapClock++ % SNAP_BMP_N);      /* full: the clock's victim */
    if (s->snapCache[slot].bmp)                           /* whatever leaves the slot is released */
        reinterpret_cast<ID2D1Bitmap*>(s->snapCache[slot].bmp)->Release();
    s->snapCache[slot].px = td->snapBits; s->snapCache[slot].ser = td->snapSer;
    s->snapCache[slot].w = uw; s->snapCache[slot].h = uh;
    s->snapCache[slot].bmp = bmp;
    s->snapMru = slot;
    return bmp;
}

/* the exclusive-fullscreen cached frame as a D2D bitmap. Build 4.12 (VRAM): the upload is
   scaled to the tile's DRAW size through a compatible render target — one bilinear pass at
   upload, exactly what the per-paint full-frame draw used to do — then cached per
   (frame generation, draw size). Every later paint of that tile is a 1:1 DrawBitmap and the
   resident bitmap is a fraction of the panel instead of the whole monitor (33 MB → ~3 MB at
   2160p); the full-res source lives only inside this rebuild. The bits pointer is a borrow
   under g_csWin: CreateBitmap copies the content in this call, so the borrow ends here. */
static ID2D1Bitmap* FsBitmapFor(ID2D1RenderTarget* rt, D2dOverlayState* s, const D2dTileDesc* td,
                                const D2D1_RECT_F& brc)
{
    int bw = (int)(brc.right - brc.left), bh = (int)(brc.bottom - brc.top);
    int i, slot;
    ID2D1Bitmap* bmp = nullptr;
    ID2D1Bitmap* src = nullptr;
    ID2D1BitmapRenderTarget* srt = nullptr;
    D2D1_BITMAP_PROPERTIES bp = D2D1::BitmapProperties(
        D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_IGNORE));
    D2D1_PIXEL_FORMAT pf;
    HRESULT hr;
    if (bw < 1 || bh < 1 || !rt) return nullptr;
    for (i = 0; i < FS_BMP_RING; i++)
        if (s->fsRing[i].bmp && s->fsRing[i].gen == td->fsGen &&
            s->fsRing[i].w == bw && s->fsRing[i].h == bh)
            return reinterpret_cast<ID2D1Bitmap*>(s->fsRing[i].bmp);
    if (!td->fsBits || td->fsW < 1 || td->fsH < 1) return nullptr;
    hr = rt->CreateBitmap(D2D1::SizeU((UINT32)td->fsW, (UINT32)td->fsH),
        td->fsBits, (UINT32)(td->fsW * 4), bp, &src);
    if (FAILED(hr) || !src) { if (src) src->Release(); return nullptr; }
    pf = rt->GetPixelFormat();
    hr = rt->CreateCompatibleRenderTarget(
        D2D1::SizeF((float)bw, (float)bh), D2D1::SizeU((UINT32)bw, (UINT32)bh),
        D2D1::PixelFormat(pf.format, D2D1_ALPHA_MODE_PREMULTIPLIED),
        D2D1_COMPATIBLE_RENDER_TARGET_OPTIONS_NONE, &srt);
    if (SUCCEEDED(hr) && srt) {
        srt->BeginDraw();
        srt->DrawBitmap(src, D2D1::RectF(0.f, 0.f, (float)bw, (float)bh), 1.f,
                        D2D1_BITMAP_INTERPOLATION_MODE_LINEAR);
        hr = srt->EndDraw();
        if (SUCCEEDED(hr)) {
            hr = srt->GetBitmap(&bmp);
            if (FAILED(hr)) { bmp = nullptr; }
        }
        srt->Release();
    }
    src->Release();
    if (!bmp) return nullptr;
    slot = (int)(s->fsClock++ % FS_BMP_RING);
    if (s->fsRing[slot].bmp)                            /* whatever leaves the slot is released */
        reinterpret_cast<ID2D1Bitmap*>(s->fsRing[slot].bmp)->Release();
    s->fsRing[slot].bmp = bmp;
    s->fsRing[slot].gen = td->fsGen;
    s->fsRing[slot].w = bw;
    s->fsRing[slot].h = bh;
    return bmp;
}


/* Small LRU of title layouts — hover/selection repaints hit the same strings and widths.
   Build 4.12 (optimised): the small labels join the cache (search band, empty state, the
   "Desktop N" strips and the fullscreen label). Every DrawText call pays a fresh DirectWrite
   layout analysis per paint; a full paint runs several of those, and a scroll glide runs a
   full paint per 16 ms step — the cached layouts turn the steady-state cost into a lookup.
   The alignment folds into the key: the helper bakes it into the layout at creation time
   (the format's alignment is only read then), so one shared format can serve LEADING and
   CENTER labels without call-site toggling racing the cache. */
enum { TITLE_LAYOUT_CACHE_N = 128 };     /* 4.16: with more strings than slots every paint missed */
struct TitleLayoutEnt {
    IDWriteTextLayout* layout;
    UINT64 key;
    int dpi;
};
static TitleLayoutEnt g_titleLayouts[TITLE_LAYOUT_CACHE_N];
static int g_titleLayoutClock;

/* 4.17: the box height and the format's size are part of the key, since labels, digits and
   glyphs share the cache and a layout bakes both in. */
static UINT64 TitleLayoutKey(const WCHAR* title, int titleLen, float maxW, float maxH,
                             float fontPx, int dpi, UINT al)
{
    UINT64 h = 1469598103934665603ULL;
    int i;
    for (i = 0; i < titleLen; i++) {
        h ^= (UINT64)title[i];
        h *= 1099511628211ULL;
    }
    h ^= (UINT64)(INT)(maxW * 4.f);
    h *= 1099511628211ULL;
    h ^= (UINT64)(INT)(maxH * 4.f);
    h *= 1099511628211ULL;
    h ^= (UINT64)(INT)(fontPx * 4.f);
    h *= 1099511628211ULL;
    h ^= (UINT64)(UINT)dpi;
    h *= 1099511628211ULL;
    h ^= (UINT64)al;
    h *= 1099511628211ULL;
    return h;
}

static int g_titleLayoutMru = -1;   /* 4.18: last hit — sequential paints of the same title skip the scan */

static IDWriteTextLayout* TitleLayoutGet(IDWriteTextFormat* tf, const WCHAR* title, int titleLen,
                                         float maxW, float maxH, int dpi, UINT al)
{
    UINT64 key;
    int i, freeSlot = -1;
    HRESULT hr;
    IDWriteTextLayout* lay = nullptr;
    if (!g_dwrite || !tf || !title || titleLen <= 0 || maxW < 1.f) return nullptr;
    key = TitleLayoutKey(title, titleLen, maxW, maxH, tf->GetFontSize(), dpi, al);
    /* MRU first: a full paint draws the same title/maxW many times across hover/select refreshes */
    if (g_titleLayoutMru >= 0 && g_titleLayoutMru < TITLE_LAYOUT_CACHE_N) {
        TitleLayoutEnt* e = &g_titleLayouts[g_titleLayoutMru];
        if (e->layout && e->key == key && e->dpi == dpi) return e->layout;
    }
    for (i = 0; i < TITLE_LAYOUT_CACHE_N; i++) {
        if (g_titleLayouts[i].layout && g_titleLayouts[i].key == key && g_titleLayouts[i].dpi == dpi) {
            g_titleLayoutMru = i;
            return g_titleLayouts[i].layout;
        }
        if (!g_titleLayouts[i].layout && freeSlot < 0) freeSlot = i;
    }
    tf->SetTextAlignment((DWRITE_TEXT_ALIGNMENT)al);  /* only read while the layout is built */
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
    g_titleLayoutMru = freeSlot;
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
    g_titleLayoutMru = -1;
}

/* 4.17: digits and glyphs go through the layout cache too. DrawText built and threw away a
   DirectWrite layout for each of them on every paint, a dozen or more per scroll step. */
static void DrawCached(ID2D1RenderTarget* rt, IDWriteTextFormat* tf, const WCHAR* str,
                       const D2D1_RECT_F& r, ID2D1Brush* br, DWRITE_TEXT_ALIGNMENT al)
{
    IDWriteTextLayout* lay = TitleLayoutGet(tf, str, 1, r.right - r.left, r.bottom - r.top, g_m.dpi, al);
    if (lay) {
        rt->DrawTextLayout(D2D1::Point2F(r.left, r.top), lay, br);
    } else {
        tf->SetTextAlignment(al);
        rt->DrawText(str, 1, tf, r, br);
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
            /* exclusive fullscreen: cached frame stretched over the area (monitor aspect);
               foreign desktop (Build 4.12): the snapshot aspect-fit and centred, the way
               UpdateThumbs places a live thumbnail; otherwise the centred app icon and,
               for fullscreen only, the black tile + label (GDI parity). */
            ID2D1Bitmap* fsb = td->fsBits ? FsBitmapFor(rt, s, td, brc) : nullptr;
            ID2D1Bitmap* snb = nullptr;
            int dw = 0, dh = 0;
            if (!fsb && td->snapBits && td->snapW > 0 && td->snapH > 0) {
                int bw = (int)(brc.right - brc.left), bh = (int)(brc.bottom - brc.top);
                dw = bw; dh = bh;                                  /* aspect fit, whole pixels */
                if ((LONGLONG)td->snapW * bh > (LONGLONG)td->snapH * bw) dh = (int)((LONGLONG)td->snapH * bw / td->snapW);
                else dw = (int)((LONGLONG)td->snapW * bh / td->snapH);
                snb = SnapBitmapFor(rt, s, td, dw, dh);
            }
            if (fsb) {
                rt->DrawBitmap(fsb, brc, 1.f, D2D1_BITMAP_INTERPOLATION_MODE_LINEAR);
            } else if (snb) {
                float x = brc.left + (float)(((int)(brc.right - brc.left) - dw) / 2);
                float y = brc.top + (float)(((int)(brc.bottom - brc.top) - dh) / 2);
                rt->DrawBitmap(snb, D2D1::RectF(x, y, x + (float)dw, y + (float)dh), 1.f,
                               D2D1_BITMAP_INTERPOLATION_MODE_LINEAR);
            } else {
                if (td->fsBits || (td->fsLabel && td->fsLabel[0])) rt->FillRectangle(brc, br->black);
                if (td->iconPxF) {
                    if (ID2D1Bitmap* ib = BitmapFromPixels(s, rt, td->iconPxF, td->iconSer, ICON_PX_BIG)) {
                        float x = (brc.left + brc.right - m.fb) * 0.5f;
                        float y = (brc.top + brc.bottom - m.fb) * 0.5f;
                        rt->DrawBitmap(ib, D2D1::RectF(x, y, x + m.fb, y + m.fb), 1.f,
                                       D2D1_BITMAP_INTERPOLATION_MODE_LINEAR);
                    }
                }
                if (td->fsLabel && td->fsLabel[0] && s->tfSmall) {
                    auto* tf = reinterpret_cast<IDWriteTextFormat*>(s->tfSmall);
                    float lh = (brc.bottom - brc.top) / 3.f;
                    IDWriteTextLayout* lay = TitleLayoutGet(tf, td->fsLabel, td->fsLabelLen,
                                                            brc.right - brc.left, lh, g_m.dpi,
                                                            DWRITE_TEXT_ALIGNMENT_CENTER);
                    if (lay) {
                        rt->DrawTextLayout(D2D1::Point2F(brc.left, brc.bottom - lh), lay,
                                           br->textDim, D2D1_DRAW_TEXT_OPTIONS_CLIP);
                    } else {
                        tf->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
                        rt->DrawText(td->fsLabel, (UINT32)td->fsLabelLen, tf,
                                     D2D1::RectF(brc.left, brc.bottom - lh, brc.right, brc.bottom),
                                     br->textDim, D2D1_DRAW_TEXT_OPTIONS_CLIP, DWRITE_MEASURING_MODE_NATURAL);
                    }
                }
            }
        }
        if (br->thumb) {
            /* Hairline frame: expand 1 px like GDI InflateRect(&br, 1, 1) + FrameRect. */
            brc.left -= 1; brc.top -= 1; brc.right += 1; brc.bottom += 1;
            rt->DrawRectangle(brc, br->thumb, 1.f);
        }
    }

    if (td->audio && s->tfGlyph) {
        /* Speaker badge left of the close box (Win11 puts the audio glyph there too); the
           title rect already shrank by the same width in 4Tab.cpp's D2dFillTiles caller.
           Build 4.05: the badge is the mute toggle — muted tiles draw the MDL2 mute glyph
           or strike through the note fallback, exactly like the GDI paint. */
        RECT ar;
        AudioBadgeRect(&t, m.hdr, m.numW, &ar);
        WCHAR aglyph[2] = { (WCHAR)(s->glyphMdl ? (td->audioMuted ? 0xE74F : 0xE768) : 0x266A), 0 };
        DrawCached(rt, reinterpret_cast<IDWriteTextFormat*>(s->tfGlyph), aglyph,
                   D2D1::RectF((float)ar.left, (float)ar.top, (float)ar.right, (float)ar.bottom),
                   br->textDim, DWRITE_TEXT_ALIGNMENT_CENTER);
        if (td->audioMuted && !s->glyphMdl)               /* pre-Win10: strike the note */
            rt->DrawLine(D2D1::Point2F((float)ar.left + (ar.right - ar.left) * 0.25f,
                                       (float)ar.bottom - 2.f),
                         D2D1::Point2F((float)ar.right - (ar.right - ar.left) * 0.25f,
                                       (float)ar.top + 2.f),
                         br->textDim, 1.f);
    }

    {
        float xl = (float)(t.right - m.hdr), xt = (float)t.top;
        float xr = (float)t.right, xb = (float)(t.top + m.hdr);
        if (td->hot && td->hotX)
            rt->FillRectangle(D2D1::RectF(xl, xt, xr, xb), br->close);
        if (td->hot && s->tfGlyph) {
            /* GDI CloseGlyph(): U+E8BB (MDL2) or U+00D7 (Segoe UI fallback). */
            WCHAR glyph[2] = { (WCHAR)(s->glyphMdl ? 0xE8BB : 0x00D7), 0 };
            DrawCached(rt, reinterpret_cast<IDWriteTextFormat*>(s->tfGlyph), glyph,
                       D2D1::RectF(xl, xt, xr, xb),
                       (td->hotX && br->white) ? br->white : br->text, DWRITE_TEXT_ALIGNMENT_CENTER);
        }
    }

    if (td->iconPxS) {
        if (ID2D1Bitmap* sm = BitmapFromPixels(s, rt, td->iconPxS, td->iconSer, ICON_PX_SMALL)) {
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

        if (td->audio) {
            /* the speaker badge hugs the close box: everything textual shifts left of it */
            titleR -= (float)(m.numW + m.numGap);
        }
        if (td->tileIdx >= 0 && td->tileIdx < 10 && s->tfSmall) {
            WCHAR num[2] = { (WCHAR)(td->tileIdx < 9 ? L'1' + td->tileIdx : L'0'), 0 };
            float nrL = titleR - (float)m.numW;
            auto* tf = reinterpret_cast<IDWriteTextFormat*>(s->tfSmall);
            DrawCached(rt, tf, num, D2D1::RectF(nrL, top, titleR, bot), br->textDim,
                       DWRITE_TEXT_ALIGNMENT_TRAILING);
            titleR = nrL - (float)m.numGap;
        }
        if (s->tfTitle && td->titleLen && titleR > titleL) {
            /* Reuse IDWriteTextLayout when title + max width + dpi + alignment are unchanged. */
            float maxW = titleR - titleL;
            IDWriteTextLayout* lay = TitleLayoutGet(
                reinterpret_cast<IDWriteTextFormat*>(s->tfTitle),
                td->title, td->titleLen, maxW, bot - top, g_m.dpi,
                DWRITE_TEXT_ALIGNMENT_LEADING);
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
        /* cached like the title: a full paint draws one of these per foreign tile, and the
           strings repeat across every repaint of the session */
        auto* tf = reinterpret_cast<IDWriteTextFormat*>(s->tfSmall);
        float maxW = (float)(t.right - t.left - 2 * m.ins);
        IDWriteTextLayout* lay = TitleLayoutGet(tf, td->vdLabel, td->vdLabelLen, maxW,
                                                (float)tagH, g_m.dpi, DWRITE_TEXT_ALIGNMENT_CENTER);
        if (lay) {
            rt->DrawTextLayout(D2D1::Point2F((float)(t.left + m.ins), (float)(t.bottom - m.ins - tagH)),
                               lay, br->textDim, D2D1_DRAW_TEXT_OPTIONS_CLIP);
        } else {
            tf->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
            rt->DrawText(td->vdLabel, (UINT32)td->vdLabelLen, tf,
                         D2D1::RectF((float)(t.left + m.ins), (float)(t.bottom - m.ins - tagH),
                                     (float)(t.right - m.ins), (float)(t.bottom - m.ins)),
                         br->textDim, D2D1_DRAW_TEXT_OPTIONS_CLIP, DWRITE_MEASURING_MODE_NATURAL);
        }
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
   message); otherwise only what touches clip is redrawn. th carries the Build 4.06
   scrollbar strip (sbOn zeroed by FillD2dTheme on every path without an Overlay). */
static void PaintScene(D2dOverlayState* s, ID2D1RenderTarget* rt, FrameBrushes* br, int bw, int bh,
                       const D2dTileDesc* tiles, int nTiles,
                       const WCHAR* searchLabel, const WCHAR* emptyMsg, const RECT* clip,
                       const D2dTheme* th)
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
    /* Build 4.08: the UseScrollbar strip, Windows 11 style — a thin capsule, no track at rest,
       both drawn only when the theme carries them (full paints set sbOn; a dirty pass's theme
       has it zeroed and never crosses the strip; ScrollbarRepaint sends a strip-only pass). */
    if (th && th->sbOn) {
        D2D1_ROUNDED_RECT rr;
        if (th->sbHot && th->sbTrack.right > th->sbTrack.left) {
            const float r = (float)(th->sbTrack.right - th->sbTrack.left) / 2;
            rr.radiusX = rr.radiusY = r;
            rr.rect = D2D1::RectF((float)th->sbTrack.left, (float)th->sbTrack.top,
                                  (float)th->sbTrack.right, (float)th->sbTrack.bottom);
            rt->FillRoundedRectangle(&rr, br->sbTrack);
        }
        if (th->sbThumb.right > th->sbThumb.left) {
            const float r = (float)(th->sbThumb.right - th->sbThumb.left) / 2;
            rr.radiusX = rr.radiusY = r;
            rr.rect = D2D1::RectF((float)th->sbThumb.left, (float)th->sbThumb.top,
                                  (float)th->sbThumb.right, (float)th->sbThumb.bottom);
            rt->FillRoundedRectangle(&rr, br->sbThumb);
        }
    }
    if (search && (!clip || (clip->top < g_m.strip && clip->bottom > 0))) {
        /* cached layout: the label is constant across repaints until the next keystroke */
        int len = (int)wcslen(searchLabel);
        float maxW = (float)(bw - 2 * g_m.mx);
        IDWriteTextLayout* lay = TitleLayoutGet(tf, searchLabel, len, maxW,
                                                (float)(g_m.strip - g_m.searchTop), g_m.dpi,
                                                DWRITE_TEXT_ALIGNMENT_LEADING);
        if (lay) {
            rt->DrawTextLayout(D2D1::Point2F((float)g_m.mx, (float)g_m.searchTop), lay,
                               br->text, D2D1_DRAW_TEXT_OPTIONS_CLIP);
        } else {
            rt->DrawText(searchLabel, (UINT32)len, tf,
                D2D1::RectF((float)g_m.mx, (float)g_m.searchTop, (float)(bw - g_m.mx), (float)g_m.strip),
                br->text, D2D1_DRAW_TEXT_OPTIONS_CLIP, DWRITE_MEASURING_MODE_NATURAL);
        }
    }
    if (!clip && tf && emptyMsg && emptyMsg[0]) {
        /* cached layout: the empty state is drawn on every full paint of an empty panel */
        int len = (int)wcslen(emptyMsg);
        float top = search ? (float)g_m.strip : 0.f;
        float maxH = (float)bh - top;
        IDWriteTextLayout* lay = TitleLayoutGet(tf, emptyMsg, len, (float)bw, maxH, g_m.dpi,
                                                DWRITE_TEXT_ALIGNMENT_CENTER);
        if (lay) {
            rt->DrawTextLayout(D2D1::Point2F(0.f, top), lay, br->textDim, D2D1_DRAW_TEXT_OPTIONS_NONE);
        } else {
            tf->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
            rt->DrawText(emptyMsg, (UINT32)len, tf,
                D2D1::RectF(0.f, top, (float)bw, (float)bh),
                br->textDim, D2D1_DRAW_TEXT_OPTIONS_NONE, DWRITE_MEASURING_MODE_NATURAL);
        }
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
        PaintScene(s, rt, br, bw, bh, tiles, nTiles, searchLabel, emptyMsg, clip, th);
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
static D2dOverlayState      g_gpuPaint;   /* shared device context, fonts, brushes, fsRing */
static UINT64               g_gpuPanelBytes;
static UINT                 g_gpuFailureStage;
static HRESULT              g_gpuFailureHr;
/* Build 4.08: the composed buffers' aggregate budget rises 64 → 256 MiB. The old cap could not
   even hold two 4K monitors (each flip-sequential chain costs width×height×4 B×2 ≈ 66 MB), so
   a perfectly healthy multi-monitor session silently failed D2D_GPU_FAIL_MEMORY and fell back
   to the CPU-side renderer — exactly the "4Tab feels slower than it should" this renderer is
   here to prevent. The budget still guards against runaway allocations; every idle surface is
   handed back by the watchdog (PanelGpuAge) after 15 s. */
enum { GPU_PANEL_MAX_BYTES = 256 * 1024 * 1024 };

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

    /* FMM may already own a hardware stack (user opened the spotlight first). Borrow it.
       COM AddRef keeps the objects alive, but not the DLLs implementing their vtables. Hold
       our own system32 module references as well: FmmD2dShutdown may otherwise FreeLibrary
       its modules while this panel still uses the borrowed interfaces. */
    if (!g_gpuD3d && g_fmmD3d && g_fmmDev && g_fmmDcomp) {
        if (!g_gpuD3dMod) g_gpuD3dMod = LoadLibraryExW(L"d3d11.dll", NULL, 0x800 /* SYSTEM32 */);
        if (!g_gpuD3dMod) { D2dGpuPanelSetFailure(D2D_GPU_FAIL_D3D_LIBRARY, HRESULT_FROM_WIN32(GetLastError())); goto fail; }
        if (!g_gpuDcompMod) g_gpuDcompMod = LoadLibraryExW(L"dcomp.dll", NULL, 0x800 /* SYSTEM32 */);
        if (!g_gpuDcompMod) { D2dGpuPanelSetFailure(D2D_GPU_FAIL_DCOMP_LIBRARY, HRESULT_FROM_WIN32(GetLastError())); goto fail; }
        g_gpuD3d = g_fmmD3d; g_gpuD3d->AddRef();
        g_gpuD3d->GetImmediateContext(&g_gpuD3dCtx);
        if (!g_gpuD3dCtx) {
            g_gpuD3d->Release(); g_gpuD3d = nullptr;
            D2dGpuPanelSetFailure(D2D_GPU_FAIL_D3D_CREATE, E_POINTER);
            goto fail; /* release the module pins acquired above as well */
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
               D3D11_CREATE_DEVICE_BGRA_SUPPORT | D3D11_CREATE_DEVICE_SINGLETHREADED |
                   D3D11_CREATE_DEVICE_PREVENT_INTERNAL_THREADING_OPTIMIZATIONS,
               levels, ARRAYSIZE(levels), D3D11_SDK_VERSION, &g_gpuD3d, NULL, &g_gpuD3dCtx);
        if (hr == E_INVALIDARG) {
            if (g_gpuD3d) { g_gpuD3d->Release(); g_gpuD3d = nullptr; }
            if (g_gpuD3dCtx) { g_gpuD3dCtx->Release(); g_gpuD3dCtx = nullptr; }
            hr = p(NULL, D3D_DRIVER_TYPE_HARDWARE, NULL,
                   D3D11_CREATE_DEVICE_BGRA_SUPPORT | D3D11_CREATE_DEVICE_SINGLETHREADED |
                   D3D11_CREATE_DEVICE_PREVENT_INTERNAL_THREADING_OPTIMIZATIONS,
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
        if (visual) visual->Release();
        target->Release(); chain->Release(); return 0;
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
    if (!EnsureFonts(&g_gpuPaint, dpi)) { D2dGpuPanelSetFailure(D2D_GPU_FAIL_FONTS, E_FAIL); return 0; }
    MetricsEnsure(dpi);
    br = EnsureBrushes(&g_gpuPaint, ctx, th);
    if (!br) { D2dGpuPanelSetFailure(D2D_GPU_FAIL_DRAW, E_OUTOFMEMORY); return 0; }

    ctx->SetTarget(reinterpret_cast<ID2D1Bitmap1*>(s->bitmap));
    ctx->BeginDraw();
    ctx->Clear(D2D1::ColorF(0.f, 0.f, 0.f, 0.f));
    PaintScene(&g_gpuPaint, ctx, br, bw, bh, tiles, nTiles, searchLabel, emptyMsg, nullptr, th);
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

    if (!GpuPanelDeviceEnsure()) return 0;
    if (s->swapChain && s->hwnd != hwnd) D2dGpuPanelFree(s);
    if (!s->swapChain || s->width != (UINT)bw || s->height != (UINT)bh) {
        /* Size change requires a full frame. */
        return D2dGpuPanelRender(s, hwnd, bw, bh, dpi, th, tiles, nTiles, searchLabel, emptyMsg);
    }
    if (!GpuPanelEnsureBitmap(s)) return 0;
    ctx = reinterpret_cast<ID2D1DeviceContext*>(g_gpuPaint.rt);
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
        PaintScene(&g_gpuPaint, ctx, br, bw, bh, tiles, nTiles, searchLabel, emptyMsg, &passes[i], th);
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

/* Build 4.14: releasing a swapchain leaves D2D caches and driver scratch buffers behind.
   Drop them once the panel has been idle; our own bitmaps and brushes stay alive. */
extern "C" void D2dGpuPanelTrim(void)
{
    IDXGIDevice3* dxgi3 = nullptr;
    if (!g_gpuD2d || !g_gpuD3d || !g_gpuD3dCtx) return;
    g_gpuD2d->ClearResources(0);
    g_gpuD3dCtx->ClearState();
    g_gpuD3dCtx->Flush();
    if (SUCCEEDED(g_gpuD3d->QueryInterface(__uuidof(IDXGIDevice3), (void**)&dxgi3)) && dxgi3) {  /* Windows 8.1+ */
        dxgi3->Trim();
        dxgi3->Release();
    }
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
    hr = p(NULL, type, NULL, D3D11_CREATE_DEVICE_BGRA_SUPPORT | D3D11_CREATE_DEVICE_SINGLETHREADED |
                   D3D11_CREATE_DEVICE_PREVENT_INTERNAL_THREADING_OPTIMIZATIONS,
           all, (UINT)(sizeof(all) / sizeof(all[0])), D3D11_SDK_VERSION, out, NULL, NULL);
    if (hr == E_INVALIDARG) {
        if (*out) { (*out)->Release(); *out = nullptr; }
        hr = p(NULL, type, NULL, D3D11_CREATE_DEVICE_BGRA_SUPPORT | D3D11_CREATE_DEVICE_SINGLETHREADED |
                   D3D11_CREATE_DEVICE_PREVENT_INTERNAL_THREADING_OPTIMIZATIONS,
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

/* the surfaces only exist while the spotlight is up: dropped the moment it hides */
extern "C" void FmmD2dDropSurface(FmmD2dMon* s)
{
    HRESULT hr = S_OK;
    int i;
    if (!s) return;
    if (s->visual && s->part[0]) hr = reinterpret_cast<IDCompositionVisual*>(s->visual)->RemoveAllVisuals();
    for (i = 0; i < 5; i++)
        if (s->part[i]) { reinterpret_cast<IDCompositionVisual*>(s->part[i])->Release(); s->part[i] = nullptr; }
    if (s->spot) { reinterpret_cast<IDCompositionSurface*>(s->spot)->Release(); s->spot = nullptr; }
    if (s->tile) { reinterpret_cast<IDCompositionSurface*>(s->tile)->Release(); s->tile = nullptr; }
    s->half = 0;
    s->dim = 0;
    /* If DComp refuses to detach, tear down that monitor's target/root pair too; FmmEnsure
       recreates it next show. */
    if (FAILED(hr)) {
        if (s->visual) { reinterpret_cast<IDCompositionVisual*>(s->visual)->Release(); s->visual = nullptr; }
        if (s->target) { reinterpret_cast<IDCompositionTarget*>(s->target)->Release(); s->target = nullptr; }
        s->w = s->h = 0;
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

/* Brushes are cached by intensity and created from the active BeginDraw context: contexts
   made by the same ID2D1Device share a resource domain. */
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

/* the sprite is capped: a larger (entry zoom) radius is the same smooth profile scaled up */
#define FMM_SPOT_MAX_HALF 512
#define FMM_TILE 16

/* one dim surface: solid colour, or (half != 0) the hole + feather sprite of side 2*half */
static IDCompositionSurface* FmmSurfaceMake(int side, int half, int r, unsigned dim)
{
    IDCompositionSurface* sf = nullptr;
    ID2D1DeviceContext* ctx = nullptr;
    RECT all = { 0, 0, side, side };
    POINT off;
    int ok = 0;
    if (FAILED(g_fmmDcomp->CreateSurface((UINT)side, (UINT)side, DXGI_FORMAT_B8G8R8A8_UNORM,
            DXGI_ALPHA_MODE_PREMULTIPLIED, &sf)) || !sf) {
        if (sf) sf->Release();
        return nullptr;
    }
    if (FAILED(sf->BeginDraw(&all, __uuidof(ID2D1DeviceContext), (void**)&ctx, &off)) || !ctx) {
        if (ctx) ctx->Release();
        sf->Release();
        return nullptr;
    }
    D2D1_RECT_F dr = D2D1::RectF((float)off.x, (float)off.y, (float)(off.x + side), (float)(off.y + side));
    ctx->SetPrimitiveBlend(D2D1_PRIMITIVE_BLEND_COPY);        /* write, never composite: the hole is alpha 0 */
    ctx->SetAntialiasMode(D2D1_ANTIALIAS_MODE_ALIASED);
    if (half) {
        ID2D1RadialGradientBrush* br = FmmBrFor(ctx, r, dim);
        if (br) {
            br->SetRadiusX((float)half);
            br->SetRadiusY((float)half);
            br->SetTransform(D2D1::Matrix3x2F::Translation((float)(off.x + half), (float)(off.y + half)));
            ctx->FillRectangle(dr, br);
            ok = 1;
        }
    } else {
        ID2D1SolidColorBrush* br = FmmDimBrushFor(ctx, dim);
        if (br) {
            ctx->FillRectangle(dr, br);
            ok = 1;
        }
    }
    ctx->Release();
    if (FAILED(sf->EndDraw()) || !ok) {
        sf->Release();
        return nullptr;
    }
    return sf;
}

/* Build 4.14: no monitor-sized surface any more (8 MB at 1080p, 33 MB at 2160p, per monitor).
   A sprite holds the hole and its feather and four scaled copies of a 16 px dim tile cover
   the rest, so a pointer move only changes offsets and scales: no BeginDraw, no pixel is
   rendered again. All edges are whole pixels with hard borders, so the parts never overlap
   or leave seams. Caller must have run FmmD2dEnsure and calls FmmD2dCommit afterwards.
   dirty is not needed: DWM recomposes what moved. */
extern "C" int FmmD2dRender(FmmD2dMon* s, int cx, int cy, int r, const RECT* dirty, unsigned dim)
{
    IDCompositionVisual* v;
    int i, half, want;
    (void)dirty;
    if (!s || !s->target || !s->visual || s->w < 1 || s->h < 1 || !g_fmmDev || !g_fmmDcomp) return 0;
    if (r < 1 || r > 0x100000 || dim < 1 || dim > 255) return 0;
    half = r + (r / 3 ? r / 3 : 1);
    want = half > FMM_SPOT_MAX_HALF ? FMM_SPOT_MAX_HALF : half;

    if (s->part[0] && s->dim != dim) FmmD2dDropSurface(s);
    if (!s->part[0]) {
        IDCompositionSurface* tile = FmmSurfaceMake(FMM_TILE, 0, r, dim);
        if (!tile) return 0;
        s->tile = tile;
        s->dim = dim;
        for (i = 0; i < 5; i++) {
            IDCompositionVisual* nv = nullptr;
            if (FAILED(g_fmmDcomp->CreateVisual(&nv)) || !nv) { FmmD2dDropSurface(s); return 0; }
            s->part[i] = nv;
            if (FAILED(nv->SetBorderMode(DCOMPOSITION_BORDER_MODE_HARD)) ||
                FAILED(nv->SetBitmapInterpolationMode(i ? DCOMPOSITION_BITMAP_INTERPOLATION_MODE_NEAREST_NEIGHBOR
                                                        : DCOMPOSITION_BITMAP_INTERPOLATION_MODE_LINEAR)) ||
                (i && FAILED(nv->SetContent(tile))) ||
                FAILED(reinterpret_cast<IDCompositionVisual*>(s->visual)->AddVisual(nv, TRUE, NULL))) {
                FmmD2dDropSurface(s);
                return 0;
            }
        }
    }
    /* A monitor the circle does not touch needs no sprite, the four bands cover it. An existing
       one is rendered again only past 2x magnification or 1.25x reduction, so the 200 % entry
       zoom does not leave a sprite four times too big for the rest of the session. */
    if (cx + half > 0 && cx - half < s->w && cy + half > 0 && cy - half < s->h &&
        (!s->spot || want > s->half * 2 || want * 5 < s->half * 4)) {
        IDCompositionSurface* spot = FmmSurfaceMake(want * 2, want, r, dim);
        if (!spot) { FmmD2dDropSurface(s); return 0; }
        if (FAILED(reinterpret_cast<IDCompositionVisual*>(s->part[0])->SetContent(spot))) {
            spot->Release();
            FmmD2dDropSurface(s);
            return 0;
        }
        if (s->spot) reinterpret_cast<IDCompositionSurface*>(s->spot)->Release();
        s->spot = spot;
        s->half = want;
    }

    v = reinterpret_cast<IDCompositionVisual*>(s->part[0]);
    if (s->spot) {
        float k = (float)half / (float)s->half;
        if (FAILED(v->SetTransform(D2D1::Matrix3x2F::Scale(k, k))) ||
            FAILED(v->SetOffsetX((float)(cx - half))) || FAILED(v->SetOffsetY((float)(cy - half)))) return 0;
    }
    {
        /* the spotlight square clamped to the monitor, then the four bands around it */
        LONG l = cx - half, t = cy - half, rr = cx + half, b = cy + half;
        l = l < 0 ? 0 : (l > s->w ? s->w : l);
        rr = rr < 0 ? 0 : (rr > s->w ? s->w : rr);
        t = t < 0 ? 0 : (t > s->h ? s->h : t);
        b = b < 0 ? 0 : (b > s->h ? s->h : b);
        const RECT band[4] = { { 0, 0, s->w, t }, { 0, b, s->w, s->h }, { 0, t, l, b }, { rr, t, s->w, b } };
        for (i = 0; i < 4; i++) {
            v = reinterpret_cast<IDCompositionVisual*>(s->part[i + 1]);
            if (FAILED(v->SetTransform(D2D1::Matrix3x2F::Scale((float)(band[i].right - band[i].left) / FMM_TILE,
                                                               (float)(band[i].bottom - band[i].top) / FMM_TILE))) ||
                FAILED(v->SetOffsetX((float)band[i].left)) || FAILED(v->SetOffsetY((float)band[i].top))) return 0;
        }
    }
    return 1;
}

extern "C" int FmmD2dCommit(void)
{
    /* A successful EndDraw only closes the surface draw. The frame is not visible until the
       composition transaction commits, so callers must treat Commit failure as a lost frame. */
    return g_fmmDcomp && SUCCEEDED(g_fmmDcomp->Commit());
}
