#include <cstring>
#include <vector>

#include "gpu.h"
#include "hyperglass.h"
#include "ui.h"

namespace gd {

bool Canvas::create(int width, int height) {
    destroy();
    w = width;
    h = height;
    if (w <= 0 || h <= 0) return false;

    BITMAPINFO bi{};
    bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bi.bmiHeader.biWidth = w;
    bi.bmiHeader.biHeight = -h;
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    bi.bmiHeader.biCompression = BI_RGB;

    dc = ::CreateCompatibleDC(nullptr);
    bmp = ::CreateDIBSection(dc, &bi, DIB_RGB_COLORS, &bits, nullptr, 0);
    if (!bmp || !bits) {
        destroy();
        return false;
    }
    old_bmp = ::SelectObject(dc, bmp);
    g = std::make_unique<UiGfx>();
    if (!g->create(dc, w, h)) {
        destroy();
        return false;
    }
    return true;
}

void Canvas::destroy() {
    g.reset();
    if (dc) {
        if (old_bmp) ::SelectObject(dc, old_bmp);
        ::DeleteDC(dc);
    }
    if (bmp) ::DeleteObject(bmp);
    dc = nullptr;
    bmp = nullptr;
    old_bmp = nullptr;
    bits = nullptr;
    w = h = 0;
}

void present(HWND hwnd, int w, int h, void* bits, BYTE global_alpha) {
    if (!bits || w <= 0 || h <= 0) return;

    if (gpu::present(hwnd, bits, w, w, h, global_alpha)) return;
    HDC screen = ::GetDC(nullptr);
    HDC mem = ::CreateCompatibleDC(screen);
    BITMAPINFO bi{};
    bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bi.bmiHeader.biWidth = w;
    bi.bmiHeader.biHeight = -h;
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    bi.bmiHeader.biCompression = BI_RGB;
    void* dst_bits = nullptr;
    HBITMAP bmp = ::CreateDIBSection(screen, &bi, DIB_RGB_COLORS, &dst_bits, nullptr, 0);
    if (bmp && dst_bits) {
        memcpy(dst_bits, bits, (size_t)w * h * 4);
        HGDIOBJ old = ::SelectObject(mem, bmp);
        POINT src{0, 0};
        SIZE size{w, h};
        BLENDFUNCTION bf{AC_SRC_OVER, 0, global_alpha, AC_SRC_ALPHA};
        ::UpdateLayeredWindow(hwnd, screen, nullptr, &size, mem, &src, 0, &bf, ULW_ALPHA);
        ::SelectObject(mem, old);
    }
    if (bmp) ::DeleteObject(bmp);
    ::DeleteDC(mem);
    ::ReleaseDC(nullptr, screen);
}

bool present_canvas(HWND hwnd, Canvas& cv, int tw, int th, BYTE global_alpha, const RECT* dirty) {
    if (tw <= 0) tw = cv.w;
    if (th <= 0) th = cv.h;

    if (gpu::hosted(hwnd)) return gpu::present(hwnd, cv.bits, cv.w, tw, th, global_alpha);
    if (!cv.dc || !cv.bits || tw <= 0 || th <= 0) return false;
    HDC screen = ::GetDC(nullptr);
    POINT src{0, 0};
    SIZE size{tw, th};
    BLENDFUNCTION bf{AC_SRC_OVER, 0, global_alpha, AC_SRC_ALPHA};

    (void)dirty;
    BOOL ok = ::UpdateLayeredWindow(hwnd, screen, nullptr, &size, cv.dc, &src, 0, &bf,
                                    ULW_ALPHA);
    ::ReleaseDC(nullptr, screen);
    return ok != FALSE;
}

namespace {

void blur_tail(BYTE* dst, int w, int h, int f, const BYTE* sq, int sw, int sh, int alpha,
               int dark, float mix) {
    float tint_r, tint_g, tint_b;
    if (dark) {
        tint_r = 0.086f; tint_g = 0.102f; tint_b = 0.133f;
    } else {
        tint_r = 0.98f; tint_g = 0.98f; tint_b = 0.99f;
    }
    if (mix < 0.0f) mix = dark ? 0.62f : 0.55f;
    if (mix > 1.0f) mix = 1.0f;

    const float tints[3] = {tint_r, tint_g, tint_b};
    BYTE lut[3][256];
    for (int c = 0; c < 3; ++c)
        for (int q = 0; q < 256; ++q) {
            float v = q / 255.0f;
            float out = (v * (1.0f - mix) + tints[c] * mix) * (float)alpha;
            if (out < 0.0f) out = 0.0f;
            if (out > 255.0f) out = 255.0f;
            lut[c][q] = (BYTE)out;
        }

    const BYTE a8 = (BYTE)alpha;
    for (int y = 0; y < h; ++y) {
        int syi = y / f;
        if (syi >= sh) syi = sh - 1;
        const BYTE* srow = sq + (size_t)syi * sw * 3;
        BYTE* p = dst + (size_t)y * w * 4;
        for (int x = 0; x < w; ++x) {
            int sxi = x / f;
            if (sxi >= sw) sxi = sw - 1;
            const BYTE* o = srow + (size_t)sxi * 3;
            p[0] = lut[2][o[2]];
            p[1] = lut[1][o[1]];
            p[2] = lut[0][o[0]];
            p[3] = a8;
            p += 4;
        }
    }
}

}

void capture_blur(BYTE* dst, int w, int h, int sx, int sy, int alpha, int dark, float mix) {
    if (!dst || w <= 0 || h <= 0) return;

    if (mix >= 0.999f) {
        hg::note_hidden();
        const float tr = dark ? 0.086f : 0.980f;
        const float tg = dark ? 0.102f : 0.980f;
        const float tb = dark ? 0.133f : 0.990f;
        auto qt = [](float v) {
            if (v < 0.0f) v = 0.0f;
            if (v > 255.0f) v = 255.0f;
            return (BYTE)(v + 0.5f);
        };
        const BYTE pb = qt(tb * (float)alpha);
        const BYTE pg = qt(tg * (float)alpha);
        const BYTE pr = qt(tr * (float)alpha);
        const BYTE a8 = (BYTE)alpha;
        for (size_t i = 0, n = (size_t)w * h; i < n; ++i) {
            dst[i * 4 + 0] = pb;
            dst[i * 4 + 1] = pg;
            dst[i * 4 + 2] = pr;
            dst[i * 4 + 3] = a8;
        }
        return;
    }

    const int f = 6;
    int sw = (w + f - 1) / f, sh = (h + f - 1) / f;
    if (sw < 1) sw = 1;
    if (sh < 1) sh = 1;

    {
        std::vector<BYTE> hg_small;
        if (hg::small_blur(hg_small, w, h, sx, sy)) {
            blur_tail(dst, w, h, f, hg_small.data(), sw, sh, alpha, dark, mix);
            return;
        }
    }

    BITMAPINFO bi{};
    bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bi.bmiHeader.biWidth = sw;
    bi.bmiHeader.biHeight = -sh;
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    bi.bmiHeader.biCompression = BI_RGB;

    HDC screen = ::GetDC(nullptr);
    void* src_bits = nullptr;
    HBITMAP src = ::CreateDIBSection(screen, &bi, DIB_RGB_COLORS, &src_bits, nullptr, 0);
    HDC mem = ::CreateCompatibleDC(screen);
    HGDIOBJ old = ::SelectObject(mem, src);
    BOOL ok = FALSE;
    if (src_bits) {
        ::SetStretchBltMode(mem, HALFTONE);
        ::SetBrushOrgEx(mem, 0, 0, nullptr);
        ok = ::StretchBlt(mem, 0, 0, sw, sh, screen, sx, sy, w, h, SRCCOPY | CAPTUREBLT);
    }
    ::SelectObject(mem, old);

    if (!ok || !src_bits) {
        for (int y = 0; y < h; ++y)
            for (int x = 0; x < w; ++x) {
                BYTE* p = dst + ((size_t)y * w + x) * 4;
                p[0] = 24; p[1] = 22; p[2] = 20; p[3] = (BYTE)alpha;
            }
        if (src) ::DeleteObject(src);
        ::DeleteDC(mem);
        ::ReleaseDC(nullptr, screen);
        return;
    }

    std::vector<float> small((size_t)sw * sh * 3, 0.0f);
    const BYTE* s = (const BYTE*)src_bits;
    for (size_t i = 0, n = (size_t)sw * sh; i < n; ++i) {
        small[i * 3 + 0] = (float)s[i * 4 + 2];
        small[i * 3 + 1] = (float)s[i * 4 + 1];
        small[i * 3 + 2] = (float)s[i * 4 + 0];
    }

    std::vector<float> tmp(small.size());
    for (int pass = 0; pass < 3; ++pass) {
        for (int y = 0; y < sh; ++y)
            for (int x = 0; x < sw; ++x)
                for (int c = 0; c < 3; ++c) {
                    float s2 = 0;
                    int n = 0;
                    for (int dy = -1; dy <= 1; ++dy) {
                        int py = y + dy;
                        if (py < 0 || py >= sh) continue;
                        for (int dx = -1; dx <= 1; ++dx) {
                            int px = x + dx;
                            if (px < 0 || px >= sw) continue;
                            s2 += small[((size_t)py * sw + px) * 3 + c];
                            ++n;
                        }
                    }
                    tmp[((size_t)y * sw + x) * 3 + c] = n ? s2 / n : 0;
                }
        small.swap(tmp);
    }

    std::vector<BYTE> sq((size_t)sw * sh * 3);
    for (size_t k = 0; k < sq.size(); ++k) {
        int q = (int)(small[k] + 0.5f);
        if (q < 0) q = 0;
        if (q > 255) q = 255;
        sq[k] = (BYTE)q;
    }
    blur_tail(dst, w, h, f, sq.data(), sw, sh, alpha, dark, mix);

    if (src) ::DeleteObject(src);
    ::DeleteDC(mem);
    ::ReleaseDC(nullptr, screen);
}

}
