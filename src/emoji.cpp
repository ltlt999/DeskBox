#include "emoji.h"

#include <windows.h>
#include <d2d1.h>
#include <dwrite.h>
#include <wincodec.h>
#include <gdiplus.h>

#include <map>
#include <string>

namespace {

struct Engine {
    ID2D1Factory* d2d = nullptr;
    IDWriteFactory* dw = nullptr;
    IWICImagingFactory* wic = nullptr;
    int state = 0;
};

Engine g_e;

struct Entry {
    Gdiplus::Bitmap* bmp = nullptr;
};
std::map<std::wstring, Entry> g_cache;

bool ok(HRESULT hr) { return SUCCEEDED(hr); }

bool engine_init() {
    if (g_e.state != 0) return g_e.state > 0;
    g_e.state = -1;

    HRESULT hr_ci = ::CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    if (FAILED(hr_ci) && hr_ci != RPC_E_CHANGED_MODE) return false;

    if (!ok(::D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, __uuidof(ID2D1Factory),
                                (void**)&g_e.d2d)))
        return false;
    if (!ok(::DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory),
                                  (IUnknown**)&g_e.dw)))
        return false;
    if (!ok(::CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER,
                               __uuidof(IWICImagingFactory), (void**)&g_e.wic)))
        return false;

    g_e.state = 1;
    return true;
}

BYTE* render_pixels(const std::wstring& s, int px, int w, int h) {
    IWICBitmap* wbmp = nullptr;
    ID2D1RenderTarget* rt = nullptr;
    ID2D1SolidColorBrush* brush = nullptr;
    IDWriteTextFormat* tf = nullptr;
    BYTE* buf = nullptr;

    do {
        if (!ok(g_e.wic->CreateBitmap((UINT)w, (UINT)h, GUID_WICPixelFormat32bppPBGRA,
                                      WICBitmapCacheOnLoad, &wbmp)))
            break;

        D2D1_RENDER_TARGET_PROPERTIES props = D2D1::RenderTargetProperties(
            D2D1_RENDER_TARGET_TYPE_SOFTWARE,
            D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED),
            96.0f, 96.0f);
        if (!ok(g_e.d2d->CreateWicBitmapRenderTarget(wbmp, props, &rt))) break;
        if (!ok(rt->CreateSolidColorBrush(D2D1::ColorF(0, 0, 0, 1), &brush))) break;
        if (!ok(g_e.dw->CreateTextFormat(L"Segoe UI Emoji", nullptr, DWRITE_FONT_WEIGHT_NORMAL,
                                         DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL,
                                         (float)px, L"en-us", &tf)))
            break;

        tf->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
        tf->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);

        rt->BeginDraw();
        rt->Clear(D2D1::ColorF(0, 0.0f));
        rt->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);

        rt->DrawTextW(s.c_str(), (UINT32)s.size(), tf, D2D1::RectF(0, 0, (float)w, (float)h),
                      brush, D2D1_DRAW_TEXT_OPTIONS_ENABLE_COLOR_FONT,
                      DWRITE_MEASURING_MODE_NATURAL);
        if (!ok(rt->EndDraw())) break;

        buf = new BYTE[(size_t)w * h * 4];
        WICRect rc{0, 0, w, h};
        if (!ok(wbmp->CopyPixels(&rc, (UINT)w * 4, (UINT)((size_t)w * h * 4), buf))) {
            delete[] buf;
            buf = nullptr;
        }
    } while (false);

    if (tf) tf->Release();
    if (brush) brush->Release();
    if (rt) rt->Release();
    if (wbmp) wbmp->Release();
    return buf;
}

bool has_color(const BYTE* buf, int w, int h, int* out_ink) {
    long colored = 0, ink = 0;
    for (int i = 0; i < w * h; ++i) {
        const BYTE b = buf[i * 4 + 0], g = buf[i * 4 + 1], r = buf[i * 4 + 2],
                   a = buf[i * 4 + 3];
        if (a < 128) continue;
        ++ink;
        int mx = r, mn = r;
        if (g > mx) mx = g;
        if (g < mn) mn = g;
        if (b > mx) mx = b;
        if (b < mn) mn = b;
        if (mx - mn > 24) ++colored;
    }
    if (out_ink) *out_ink = (int)ink;

    return ink > 0 && colored * 100 >= ink * 2;
}

Gdiplus::Bitmap* crop_to_ink(const BYTE* buf, int w, int h) {
    int x0 = w, y0 = h, x1 = -1, y1 = -1;
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            if (buf[(y * w + x) * 4 + 3] < 8) continue;
            if (x < x0) x0 = x;
            if (x > x1) x1 = x;
            if (y < y0) y0 = y;
            if (y > y1) y1 = y;
        }
    if (x1 < x0 || y1 < y0) return nullptr;
    const int cw = x1 - x0 + 1, ch = y1 - y0 + 1;

    Gdiplus::Bitmap* bmp = new Gdiplus::Bitmap(cw, ch, PixelFormat32bppPARGB);
    Gdiplus::Rect lock(0, 0, cw, ch);
    Gdiplus::BitmapData bd{};
    if (bmp->LockBits(&lock, Gdiplus::ImageLockModeWrite, PixelFormat32bppPARGB, &bd) !=
        Gdiplus::Ok) {
        delete bmp;
        return nullptr;
    }
    for (int y = 0; y < ch; ++y)
        memcpy((BYTE*)bd.Scan0 + (size_t)y * bd.Stride,
               buf + ((size_t)(y + y0) * w + x0) * 4, (size_t)cw * 4);
    bmp->UnlockBits(&bd);
    return bmp;
}

}

namespace emoji {

bool engine_ok() { return engine_init(); }

Gdiplus::Bitmap* colored_glyph(const std::wstring& s, int px) {
    if (s.empty() || px <= 0) return nullptr;
    const std::wstring key = s + L"\x1f" + std::to_wstring(px);
    auto it = g_cache.find(key);
    if (it != g_cache.end()) return it->second.bmp;

    Entry e;
    do {
        if (!engine_init()) break;

        const int cw = px + px / 2 + 8;
        const int ch = px + px / 3 + 8;
        BYTE* buf = render_pixels(s, px, cw, ch);
        if (!buf) break;
        int ink = 0;
        const bool color = has_color(buf, cw, ch, &ink);
        if (color) e.bmp = crop_to_ink(buf, cw, ch);
        delete[] buf;
    } while (false);

    g_cache[key] = e;
    return e.bmp;
}

void shutdown() {
    for (auto& kv : g_cache)
        if (kv.second.bmp) delete kv.second.bmp;
    g_cache.clear();
    if (g_e.wic) { g_e.wic->Release(); g_e.wic = nullptr; }
    if (g_e.dw) { g_e.dw->Release(); g_e.dw = nullptr; }
    if (g_e.d2d) { g_e.d2d->Release(); g_e.d2d = nullptr; }
    g_e.state = -1;
}

}
