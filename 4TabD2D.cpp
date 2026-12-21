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

/* ---- icon LRU (bitmaps tied to their owning RT) ---- */
enum { ICON_CACHE_N = 96 };
struct IconEnt { HICON h; int px; ID2D1Bitmap* bmp; void* rt; };
static IconEnt g_icons[ICON_CACHE_N];
static int     g_iconN;

static void IconCacheClear(void)
{
    for (int i = 0; i < g_iconN; i++) {
        if (g_icons[i].bmp) g_icons[i].bmp->Release();
        g_icons[i] = {};
    }
    g_iconN = 0;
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
        if (FAILED(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, __uuidof(ID2D1Factory1),
                &fo, reinterpret_cast<void**>(&g_d2d))) || !g_d2d) {
            if (FAILED(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, __uuidof(ID2D1Factory),
                    &fo, reinterpret_cast<void**>(&g_d2d))) || !g_d2d)
                return 0;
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
    if (g_dwrite) { g_dwrite->Release(); g_dwrite = nullptr; }
    if (g_d2d) { g_d2d->Release(); g_d2d = nullptr; }
    g_m.dpi = 0;
}

extern "C" void D2dReleaseOverlay(D2dOverlayState* s)
{
    if (!s) return;
    IconCacheClear();
    if (s->fsBmp) { reinterpret_cast<ID2D1Bitmap*>(s->fsBmp)->Release(); s->fsBmp = nullptr; }
    s->fsGen = 0; s->fsW = s->fsH = 0;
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
    if (FAILED(make(L"Segoe UI", (float)Sc(15, dpi), &t))) return 0;
    if (FAILED(make(L"Segoe UI", (float)Sc(11, dpi), &sm))) { t->Release(); return 0; }
    if (FAILED(make(L"Segoe UI", (float)Sc(14, dpi), &se))) { t->Release(); sm->Release(); return 0; }
    if (FAILED(make(L"Segoe MDL2 Assets", (float)Sc(10, dpi), &g)) &&
        FAILED(make(L"Segoe UI", (float)Sc(10, dpi), &g))) {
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
        ell->Release();
    }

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
            s->boundDc = hdc; s->boundW = bw; s->boundH = bh;
            return rt;
        }
        /* bind failed (DIB resized): recreate */
        if (s->brushes) {
            FreeBrushes(reinterpret_cast<FrameBrushes*>(s->brushes));
            HeapFree(GetProcessHeap(), 0, s->brushes);
            s->brushes = nullptr;
        }
        rt->Release();
        s->rt = nullptr;
        IconCacheClear();
        if (s->fsBmp) { reinterpret_cast<ID2D1Bitmap*>(s->fsBmp)->Release(); s->fsBmp = nullptr; }
        s->fsGen = 0; s->fsW = s->fsH = 0;
        s->boundDc = nullptr;
    }
    if (!g_d2d) return nullptr;
    D2D1_RENDER_TARGET_PROPERTIES props = D2D1::RenderTargetProperties(
        D2D1_RENDER_TARGET_TYPE_SOFTWARE,     /* a DC target gains nothing from the GPU, and
                                                 the vendor driver costs tens of MB private */
        D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED),
        96.f, 96.f, D2D1_RENDER_TARGET_USAGE_GDI_COMPATIBLE, D2D1_FEATURE_LEVEL_DEFAULT);
    if (FAILED(g_d2d->CreateDCRenderTarget(&props, &rt)) || !rt) return nullptr;
    if (FAILED(rt->BindDC(hdc, &rc))) { rt->Release(); return nullptr; }
    rt->SetAntialiasMode(D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
    rt->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_CLEARTYPE);
    s->rt = rt;
    s->boundDc = hdc; s->boundW = bw; s->boundH = bh;
    return rt;
}

static ID2D1Bitmap* BitmapFromIcon(ID2D1RenderTarget* rt, HICON icon, int px)
{
    if (!rt || !icon || px < 1) return nullptr;
    /* per-entry rt: one GLOBAL "current rt" key made the two overlays thrash each other on
       multimon — every paint of overlay B cleared (and then recreated, DrawIconEx +
       CreateDIBSection + CreateBitmap per tile) the bitmaps overlay A had just built.
       Entries now carry their own rt, so both overlays share the LRU without clearing
       each other (Build 3.08c). */
    for (int i = 0; i < g_iconN; i++)
        if (g_icons[i].h == icon && g_icons[i].px == px && g_icons[i].rt == rt && g_icons[i].bmp) {
            /* true LRU on hit: the entry rides to the end, so a full cache evicts the icon
               that was actually LEAST recently drawn, not merely the oldest insert — with
               two overlays x two sizes per icon the set outgrew 96 entries and the old
               FIFO evicted the tiles the user was looking at (Build 3.10) */
            if (i < g_iconN - 1) {
                IconEnt e = g_icons[i];
                memmove(&g_icons[i], &g_icons[i + 1], sizeof(IconEnt) * (size_t)(g_iconN - 1 - i));
                g_icons[g_iconN - 1] = e;
            }
            return g_icons[g_iconN - 1].bmp;
        }

    BITMAPINFO bi = {};
    bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bi.bmiHeader.biWidth = px;
    bi.bmiHeader.biHeight = -px;
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    bi.bmiHeader.biCompression = BI_RGB;
    void* bits = nullptr;
    HDC sdc = GetDC(nullptr);
    HDC mdc = CreateCompatibleDC(sdc);
    HBITMAP hb = CreateDIBSection(sdc, &bi, DIB_RGB_COLORS, &bits, nullptr, 0);
    if (!mdc || !hb || !bits) {
        if (hb) DeleteObject(hb);
        if (mdc) DeleteDC(mdc);
        if (sdc) ReleaseDC(nullptr, sdc);
        return nullptr;
    }
    HGDIOBJ old = SelectObject(mdc, hb);
    DrawIconEx(mdc, 0, 0, icon, px, px, 0, nullptr, DI_NORMAL);
    SelectObject(mdc, old);
    DeleteDC(mdc);
    ReleaseDC(nullptr, sdc);

    ID2D1Bitmap* bmp = nullptr;
    D2D1_BITMAP_PROPERTIES bp = D2D1::BitmapProperties(
        D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED));
    HRESULT hr = rt->CreateBitmap(D2D1::SizeU((UINT32)px, (UINT32)px), bits, (UINT32)(px * 4), bp, &bmp);
    DeleteObject(hb);
    if (FAILED(hr) || !bmp) return nullptr;

    if (g_iconN >= ICON_CACHE_N) {
        if (g_icons[0].bmp) g_icons[0].bmp->Release();
        memmove(&g_icons[0], &g_icons[1], sizeof(g_icons[0]) * (ICON_CACHE_N - 1));
        g_iconN = ICON_CACHE_N - 1;
    }
    g_icons[g_iconN++] = { icon, px, bmp, rt };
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
    if (bmp) { bmp->Release(); s->fsBmp = nullptr; }
    s->fsGen = 0; s->fsW = s->fsH = 0;
    if (!td->fsBits || td->fsW < 1 || td->fsH < 1 || !rt) return nullptr;
    {
        D2D1_BITMAP_PROPERTIES bp = D2D1::BitmapProperties(
            D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_IGNORE));
        HRESULT hr = rt->CreateBitmap(D2D1::SizeU((UINT32)td->fsW, (UINT32)td->fsH),
            td->fsBits, (UINT32)(td->fsW * 4), bp, &bmp);
        if (FAILED(hr) || !bmp) return nullptr;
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
                    rt->DrawText(td->fsLabel, (UINT32)wcslen(td->fsLabel), tf,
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
        if (s->tfTitle && td->title[0] && titleR > titleL) {
            rt->DrawText(td->title, (UINT32)wcslen(td->title),
                         reinterpret_cast<IDWriteTextFormat*>(s->tfTitle),
                         D2D1::RectF(titleL, top, titleR, bot), br->text,
                         D2D1_DRAW_TEXT_OPTIONS_CLIP, DWRITE_MEASURING_MODE_NATURAL);
        }
    }

    if (tagH && td->vdOrdinal > 0 && td->vdLabel[0] && s->tfSmall) {
        auto* tf = reinterpret_cast<IDWriteTextFormat*>(s->tfSmall);
        tf->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
        rt->DrawText(td->vdLabel, (UINT32)wcslen(td->vdLabel), tf,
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
    if (!D2dWarm() || !EnsureFonts(s, dpi)) return 0;
    MetricsEnsure(dpi);
    rt = EnsureRt(s, hdc, bw, bh);
    if (!rt) return 0;
    br = EnsureBrushes(s, rt, th);
    if (!br) return 0;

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
        const int pad = g_m.pad;
        for (int i = 0; i < nTiles; i++) {
            RECT tr = tiles[i].tr;
            InflateRect(&tr, pad, pad);
            for (int d = 0; d < nDirty; d++) {
                RECT hit;
                if (IntersectRect(&hit, &tr, &dirty[d])) {
                    PaintTile(rt, s, &tiles[i], br);
                    break;
                }
            }
        }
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
    } else if (searchLabel && searchLabel[0] && s->tfSearch && nTiles > 0) {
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
        if (hr == D2DERR_RECREATE_TARGET) {
            /* device lost: drop RT so the next frame recreates cleanly */
            if (s->brushes) {
                FreeBrushes(reinterpret_cast<FrameBrushes*>(s->brushes));
                HeapFree(GetProcessHeap(), 0, s->brushes);
                s->brushes = nullptr;
            }
            rt->Release();
            s->rt = nullptr;
            s->boundDc = nullptr;
            s->boundW = s->boundH = 0;
            IconCacheClear();
            if (s->fsBmp) { reinterpret_cast<ID2D1Bitmap*>(s->fsBmp)->Release(); s->fsBmp = nullptr; }
            s->fsGen = 0; s->fsW = s->fsH = 0;
            return 0;
        }
        return SUCCEEDED(hr);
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
    if (FAILED(g_d2d->QueryInterface(__uuidof(ID2D1Factory1), (void**)&f1)) || !f1) return 0;

    if (!g_fmmD3d) {
        PFN_D3D11CreateDevice p;
        static const D3D_FEATURE_LEVEL fl[] = { D3D_FEATURE_LEVEL_11_1, D3D_FEATURE_LEVEL_11_0,
                                                D3D_FEATURE_LEVEL_10_1, D3D_FEATURE_LEVEL_10_0 };
        if (!g_hD3d11) {
            g_hD3d11 = LoadLibraryExW(L"d3d11.dll", NULL, 0x800 /* LOAD_LIBRARY_SEARCH_SYSTEM32 */);
            if (!g_hD3d11) { f1->Release(); return 0; }
        }
        p = (PFN_D3D11CreateDevice)GetProcAddress(g_hD3d11, "D3D11CreateDevice");
        if (!p) { f1->Release(); return 0; }
        hr = p(NULL, D3D_DRIVER_TYPE_HARDWARE, NULL, D3D11_CREATE_DEVICE_BGRA_SUPPORT,
               fl, 4, D3D11_SDK_VERSION, &g_fmmD3d, NULL, NULL);
        if (FAILED(hr))                      /* no GPU driver (RDP, VM): WARP renders, same API */
            hr = p(NULL, D3D_DRIVER_TYPE_WARP, NULL, D3D11_CREATE_DEVICE_BGRA_SUPPORT,
                   fl, 4, D3D11_SDK_VERSION, &g_fmmD3d, NULL, NULL);
        if (FAILED(hr) || !g_fmmD3d) { f1->Release(); return 0; }
    }
    if (!g_fmmDev) {
        if (FAILED(g_fmmD3d->QueryInterface(__uuidof(IDXGIDevice), (void**)&dxgi)) || !dxgi) {
            f1->Release(); return 0;
        }
        hr = f1->CreateDevice(dxgi, &g_fmmDev);
        dxgi->Release();
        if (FAILED(hr) || !g_fmmDev) { f1->Release(); return 0; }
    }
    if (!g_fmmCtx) {
        if (FAILED(g_fmmDev->CreateDeviceContext(D2D1_DEVICE_CONTEXT_OPTIONS_NONE, &g_fmmCtx)) ||
            !g_fmmCtx) {
            f1->Release(); return 0;
        }
        g_fmmBr = nullptr;
        g_fmmBrDim = -1;
    }
    if (!g_fmmDcomp) {
        PFN_DCompCreate2 p2;
        if (!g_hDcomp) {
            g_hDcomp = LoadLibraryExW(L"dcomp.dll", NULL, 0x800);
            if (!g_hDcomp) { f1->Release(); return 0; }
        }
        p2 = (PFN_DCompCreate2)GetProcAddress(g_hDcomp, "DCompositionCreateDevice2");
        if (!p2) { f1->Release(); return 0; }
        hr = p2(g_fmmDev, __uuidof(IDCompositionDevice), (void**)&g_fmmDcomp);
        if (FAILED(hr) || !g_fmmDcomp) { f1->Release(); return 0; }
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
    IDCompositionTarget* tg;
    IDCompositionVisual* vi;
    if (!s || !hWnd || w < 1 || h < 1 || !FmmD2dWarm()) return 0;
    if (s->target && s->visual && s->w == w && s->h == h) return 1;   /* warm */
    FmmD2dFree(s);
    /* the host window must not be WS_EX_LAYERED: CreateTargetForHwnd refuses it */
    if (FAILED(g_fmmDcomp->CreateTargetForHwnd(hWnd, TRUE /* topmost */, &tg)) || !tg) return 0;
    if (FAILED(g_fmmDcomp->CreateVisual(&vi)) || !vi) { tg->Release(); return 0; }
    vi->SetContent(NULL);
    tg->SetRoot(vi);
    g_fmmDcomp->Commit();
    s->target = tg; s->visual = vi; s->w = w; s->h = h;
    return 1;
}

/* the multi-MB surface only exists while the spotlight is up: dropped the moment it hides */
extern "C" void FmmD2dDropSurface(FmmD2dMon* s)
{
    if (!s) return;
    if (s->surface) {
        if (s->visual) reinterpret_cast<IDCompositionVisual*>(s->visual)->SetContent(NULL);
        reinterpret_cast<IDCompositionSurface*>(s->surface)->Release();
        s->surface = nullptr;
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
        if (FAILED(g_fmmCtx->CreateGradientStopCollection(gs, FMM_BR_STOPS, D2D1_GAMMA_1_0,
                D2D1_EXTEND_MODE_CLAMP, &sc)) || !sc) return nullptr;
        hr = g_fmmCtx->CreateRadialGradientBrush(gp, bp, sc, &g_fmmBr);
        sc->Release();
        if (FAILED(hr) || !g_fmmBr) return nullptr;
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
        if (FAILED(g_fmmDcomp->CreateSurface((UINT)s->w, (UINT)s->h, DXGI_FORMAT_B8G8R8A8_UNORM,
                DXGI_ALPHA_MODE_PREMULTIPLIED, &ns)) || !ns) return 0;
        s->surface = ns;
        reinterpret_cast<IDCompositionVisual*>(s->visual)->SetContent(ns);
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
    if (FAILED(sf->BeginDraw(&ur, __uuidof(ID2D1DeviceContext), (void**)&ctx, &off)) || !ctx) {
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
        if (SUCCEEDED(ctx->CreateSolidColorBrush(
                D2D1::ColorF(0.f, 0.f, 0.f, dim / 255.0f), &dimBr)) && dimBr) {
            ctx->FillRectangle(D2D1::RectF((float)off.x, (float)off.y,
                (float)(off.x + (ur.right - ur.left)), (float)(off.y + (ur.bottom - ur.top))), dimBr);
            dimBr->Release();
        }
    }
    ctx->Release();
    hr = sf->EndDraw();
    if (FAILED(hr)) {
        FmmD2dDropSurface(s);
        return 0;
    }
    return grBr != nullptr;
}

extern "C" void FmmD2dCommit(void)
{
    if (g_fmmDcomp) g_fmmDcomp->Commit();
}
