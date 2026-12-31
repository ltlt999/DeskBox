#include "d2d_layer.h"

#include <d2d1.h>
#include <d2d1helper.h>
#include <dwrite.h>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <map>
#include <string>
#include <tuple>
#include <unordered_map>
#include <vector>

#include "core.h"

namespace {

const float kPi = 3.14159265358979323846f;

struct Engine {
    int state = 0;
    ID2D1Factory* factory = nullptr;
    IDWriteFactory* dwrite = nullptr;
    ID2D1DCRenderTarget* rt = nullptr;
    ID2D1SolidColorBrush* brush = nullptr;
    bool in_frame = false;
    int clip_depth = 0;
    std::wstring info;
};

Engine g;

struct GeomKey {
    int l, t, r, b;
    int tl, tr, br, bl;
    bool operator<(const GeomKey& o) const {
        return std::tie(l, t, r, b, tl, tr, br, bl) <
               std::tie(o.l, o.t, o.r, o.b, o.tl, o.tr, o.br, o.bl);
    }
};
std::map<GeomKey, ID2D1PathGeometry*> g_geoms;

struct LayoutEntry {
    IDWriteTextLayout* layout = nullptr;
    float inset_x = 0.0f;
};
struct FontEntry {
    IDWriteTextFormat* fmt = nullptr;
    std::map<std::wstring, LayoutEntry> layouts;
};
std::map<HFONT, FontEntry> g_fonts;
uint64_t g_font_gen = 0;

struct IconEntry {
    ID2D1Bitmap* bmp = nullptr;
    int w = 0, h = 0;
};
std::unordered_map<std::wstring, IconEntry> g_icons;

struct GlyphEntry {
    ID2D1Bitmap* bmp = nullptr;
    int w = 0, h = 0;
};
std::unordered_map<Gdiplus::Bitmap*, GlyphEntry> g_glyphs;

inline D2D1_COLOR_F to_d2d(const Gdiplus::Color& c) {
    D2D1_COLOR_F col;
    col.r = (float)c.GetR() / 255.0f;
    col.g = (float)c.GetG() / 255.0f;
    col.b = (float)c.GetB() / 255.0f;
    col.a = (float)c.GetA() / 255.0f;
    return col;
}

inline void use_color(const Gdiplus::Color& c) {
    if (g.brush) g.brush->SetColor(to_d2d(c));
}

D2D1_POINT_2F pt(float x, float y) {
    D2D1_POINT_2F p;
    p.x = x;
    p.y = y;
    return p;
}

D2D1_RECT_F rectf(float l, float t, float r, float b) {
    D2D1_RECT_F rc;
    rc.left = l;
    rc.top = t;
    rc.right = r;
    rc.bottom = b;
    return rc;
}

inline D2D1_RECT_F rect_adj(const RECT& r) {
    return rectf((float)r.left, (float)r.top, (float)(r.right - 1), (float)(r.bottom - 1));
}

D2D1_ARC_SEGMENT arc_seg(D2D1_POINT_2F end, float rx, float ry, bool cw, bool large) {
    D2D1_ARC_SEGMENT s;
    s.point = end;
    s.size.width = rx;
    s.size.height = ry;
    s.rotationAngle = 0.0f;
    s.sweepDirection = cw ? D2D1_SWEEP_DIRECTION_CLOCKWISE : D2D1_SWEEP_DIRECTION_COUNTER_CLOCKWISE;
    s.arcSize = large ? D2D1_ARC_SIZE_LARGE : D2D1_ARC_SIZE_SMALL;
    return s;
}

void release_target() {
    for (auto& kv : g_geoms)
        if (kv.second) kv.second->Release();
    g_geoms.clear();
    for (auto& kv : g_fonts) {
        for (auto& kv2 : kv.second.layouts)
            if (kv2.second.layout) kv2.second.layout->Release();
        if (kv.second.fmt) kv.second.fmt->Release();
    }
    g_fonts.clear();
    g_font_gen = 0;
    for (auto& kv : g_icons)
        if (kv.second.bmp) kv.second.bmp->Release();
    g_icons.clear();
    for (auto& kv : g_glyphs)
        if (kv.second.bmp) kv.second.bmp->Release();
    g_glyphs.clear();
    if (g.brush) {
        g.brush->Release();
        g.brush = nullptr;
    }
    if (g.rt) {
        g.rt->Release();
        g.rt = nullptr;
    }
    g.clip_depth = 0;
}

bool init_engine() {
    if (g.state != 0) return g.state > 0;
    g.state = -1;

    wchar_t env[16]{};
    if (::GetEnvironmentVariableW(L"DOCKBOX_D2D", env, 16) > 0 && std::wstring(env) == L"0") {
        g.info = L"环境变量 DOCKBOX_D2D=0 强制关闭";
        return false;
    }

    const HRESULT hr_ci = ::CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    if (FAILED(hr_ci) && hr_ci != RPC_E_CHANGED_MODE) {
        g.info = L"CoInitializeEx 失败";
        return false;
    }
    HRESULT hr = ::D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, __uuidof(ID2D1Factory),
                                     nullptr, (void**)&g.factory);
    if (FAILED(hr) || !g.factory) {
        g.info = L"Direct2D 工厂创建失败";
        return false;
    }
    hr = ::DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory),
                               (IUnknown**)&g.dwrite);
    if (FAILED(hr) || !g.dwrite) {
        g.info = L"DirectWrite 工厂创建失败";
        return false;
    }

    D2D1_RENDER_TARGET_PROPERTIES props{};
    props.type = D2D1_RENDER_TARGET_TYPE_DEFAULT;
    props.pixelFormat.format = DXGI_FORMAT_B8G8R8A8_UNORM;
    props.pixelFormat.alphaMode = D2D1_ALPHA_MODE_PREMULTIPLIED;
    props.dpiX = 96.0f;
    props.dpiY = 96.0f;
    props.usage = D2D1_RENDER_TARGET_USAGE_NONE;
    props.minLevel = D2D1_FEATURE_LEVEL_DEFAULT;
    hr = g.factory->CreateDCRenderTarget(&props, &g.rt);
    if (FAILED(hr) || !g.rt) {
        g.info = L"DC 渲染目标创建失败";
        return false;
    }
    g.info = L"Direct2D DC 渲染目标 + DirectWrite 文字";
    g.state = 1;
    return true;
}

bool ensure_target() {
    if (g.rt) return true;
    if (!g.factory) return false;
    D2D1_RENDER_TARGET_PROPERTIES props{};
    props.type = D2D1_RENDER_TARGET_TYPE_DEFAULT;
    props.pixelFormat.format = DXGI_FORMAT_B8G8R8A8_UNORM;
    props.pixelFormat.alphaMode = D2D1_ALPHA_MODE_PREMULTIPLIED;
    props.dpiX = 96.0f;
    props.dpiY = 96.0f;
    props.usage = D2D1_RENDER_TARGET_USAGE_NONE;
    props.minLevel = D2D1_FEATURE_LEVEL_DEFAULT;
    const HRESULT hr = g.factory->CreateDCRenderTarget(&props, &g.rt);
    if (FAILED(hr) || !g.rt) {
        g.rt = nullptr;
        return false;
    }
    return true;
}

ID2D1PathGeometry* geom_c(const RECT& r, float tl, float tr, float br, float bl) {
    auto q = [](float v) { return (int)std::lround(v * 2.0f); };
    GeomKey k{r.left, r.top, r.right, r.bottom, q(tl), q(tr), q(br), q(bl)};
    auto it = g_geoms.find(k);
    if (it != g_geoms.end()) return it->second;
    if (g_geoms.size() > 512) {
        for (auto& kv : g_geoms)
            if (kv.second) kv.second->Release();
        g_geoms.clear();
    }
    ID2D1PathGeometry* geo = nullptr;
    if (!g.factory || FAILED(g.factory->CreatePathGeometry(&geo)) || !geo) return nullptr;
    ID2D1GeometrySink* sink = nullptr;
    if (FAILED(geo->Open(&sink)) || !sink) {
        geo->Release();
        return nullptr;
    }
    const float L = (float)r.left, T = (float)r.top;
    const float R = (float)r.right - 1.0f, B = (float)r.bottom - 1.0f;
    const float maxd = (float)std::min(r.right - r.left, r.bottom - r.top);
    auto rr = [maxd](float radius) {
        float rad = radius < 0 ? 0.0f : radius;

        if (rad * 2.0f > maxd) rad = maxd * 0.5f;
        return rad;
    };
    const float r_tl = rr(tl), r_tr = rr(tr), r_br = rr(br), r_bl = rr(bl);

    sink->SetFillMode(D2D1_FILL_MODE_ALTERNATE);
    sink->BeginFigure(pt(L, T), D2D1_FIGURE_BEGIN_FILLED);
    sink->AddLine(pt(R - r_tr, T));
    if (r_tr > 0) sink->AddArc(arc_seg(pt(R, T + r_tr), r_tr, r_tr, true, false));
    sink->AddLine(pt(R, B - r_br));
    if (r_br > 0) sink->AddArc(arc_seg(pt(R - r_br, B), r_br, r_br, true, false));
    sink->AddLine(pt(L + r_bl, B));
    if (r_bl > 0) sink->AddArc(arc_seg(pt(L, B - r_bl), r_bl, r_bl, true, false));
    sink->AddLine(pt(L, T + r_tl));
    if (r_tl > 0) sink->AddArc(arc_seg(pt(L + r_tl, T), r_tl, r_tl, true, false));
    sink->EndFigure(D2D1_FIGURE_END_CLOSED);
    sink->Close();
    sink->Release();
    g_geoms[k] = geo;
    return geo;
}

FontEntry* font_entry(HFONT font) {
    if (!font) return nullptr;
    auto it = g_fonts.find(font);
    if (it != g_fonts.end()) return &it->second;
    LOGFONTW lf{};
    if (!::GetObjectW(font, sizeof(lf), &lf)) return nullptr;
    int px = lf.lfHeight < 0 ? -lf.lfHeight : (lf.lfHeight > 0 ? lf.lfHeight : 14);
    if (px < 1) px = 1;
    wchar_t face[LF_FACESIZE];
    wcscpy(face, lf.lfFaceName);
    FontEntry fe;
    HRESULT hr = g.dwrite->CreateTextFormat(
        face, nullptr, (DWRITE_FONT_WEIGHT)(lf.lfWeight > 0 ? lf.lfWeight : 400),
        DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, (float)px, L"zh-cn", &fe.fmt);
    if (FAILED(hr) || !fe.fmt) return nullptr;
    fe.fmt->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
    fe.fmt->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_NEAR);
    fe.fmt->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
    auto res = g_fonts.emplace(font, std::move(fe));
    return &res.first->second;
}

BYTE* premultiply(const BYTE* px, int w, int h) {
    const size_t n = (size_t)w * h;
    BYTE* out = new BYTE[n * 4];
    for (size_t i = 0; i < n; ++i) {
        const BYTE a = px[i * 4 + 3];
        if (a == 255) {
            memcpy(out + i * 4, px + i * 4, 4);
        } else if (a == 0) {
            memset(out + i * 4, 0, 4);
        } else {
            out[i * 4 + 0] = (BYTE)((px[i * 4 + 0] * a + 127) / 255);
            out[i * 4 + 1] = (BYTE)((px[i * 4 + 1] * a + 127) / 255);
            out[i * 4 + 2] = (BYTE)((px[i * 4 + 2] * a + 127) / 255);
            out[i * 4 + 3] = a;
        }
    }
    return out;
}

ID2D1Bitmap* make_bitmap(const BYTE* pm, int w, int h) {
    if (!g.rt) return nullptr;
    D2D1_BITMAP_PROPERTIES bp{};
    bp.pixelFormat.format = DXGI_FORMAT_B8G8R8A8_UNORM;
    bp.pixelFormat.alphaMode = D2D1_ALPHA_MODE_PREMULTIPLIED;
    bp.dpiX = 96.0f;
    bp.dpiY = 96.0f;
    ID2D1Bitmap* bmp = nullptr;
    const HRESULT hr = g.rt->CreateBitmap(D2D1::SizeU((UINT32)w, (UINT32)h), pm, (UINT32)w * 4, &bp,
                                          &bmp);
    if (FAILED(hr)) return nullptr;
    return bmp;
}

}

namespace d2d {

bool available() { return init_engine(); }

std::wstring info() { return g.info; }

void shutdown() {
    release_target();
    if (g.dwrite) {
        g.dwrite->Release();
        g.dwrite = nullptr;
    }
    if (g.factory) {
        g.factory->Release();
        g.factory = nullptr;
    }
    g.in_frame = false;
    g.state = -1;
}

bool in_frame() { return g.in_frame; }

bool frame_begin(HDC dc, int w, int h) {
    if (!init_engine()) return false;
    if (g.in_frame) frame_end();
    if (!dc || w <= 0 || h <= 0) return false;
    if (!ensure_target()) return false;
    RECT rc{0, 0, w, h};
    if (FAILED(g.rt->BindDC(dc, &rc))) return false;
    if (!g.brush &&
        FAILED(g.rt->CreateSolidColorBrush(D2D1::ColorF(1, 1, 1, 1), &g.brush)))
        return false;
    g.rt->BeginDraw();
    g.rt->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);
    g.rt->SetAntialiasMode(D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
    g.clip_depth = 0;
    g.in_frame = true;
    return true;
}

bool frame_end() {
    if (!g.in_frame || !g.rt) {
        g.in_frame = false;
        return true;
    }
    while (g.clip_depth > 0) {
        g.rt->PopAxisAlignedClip();
        --g.clip_depth;
    }
    const HRESULT hr = g.rt->EndDraw();
    g.in_frame = false;
    if (hr == D2DERR_RECREATE_TARGET) {

        log_line(L"D2D 绘制层：设备丢失（D2DERR_RECREATE_TARGET），已重建渲染目标");
        release_target();
        ensure_target();
        return false;
    }
    if (FAILED(hr)) {
        wchar_t hbuf[32];
        swprintf(hbuf, 32, L"%08lX", (unsigned long)hr);
        log_line(std::wstring(L"D2D 绘制层：EndDraw 失败 hr=") + hbuf);
        return false;
    }
    return true;
}

void clear(const Gdiplus::Color& c) {
    if (!g.rt) return;
    g.rt->Clear(to_d2d(c));
}

void set_clip(const RECT& r) {
    if (!g.rt) return;
    clear_clip();
    push_clip(r);
}
void clear_clip() {
    if (!g.rt) return;
    while (g.clip_depth > 0) {
        g.rt->PopAxisAlignedClip();
        --g.clip_depth;
    }
}
void push_clip(const RECT& r) {
    if (!g.rt) return;
    g.rt->PushAxisAlignedClip(rectf((float)r.left, (float)r.top, (float)r.right, (float)r.bottom),
                              D2D1_ANTIALIAS_MODE_ALIASED);
    ++g.clip_depth;
}
void pop_clip() {
    if (!g.rt || g.clip_depth <= 0) return;
    g.rt->PopAxisAlignedClip();
    --g.clip_depth;
}

void fill_round_rect(const RECT& r, float radius, const Gdiplus::Color& fill) {
    if (!g.rt) return;
    if (r.right <= r.left || r.bottom <= r.top) return;
    const float rw = (float)(r.right - r.left), rh = (float)(r.bottom - r.top);
    float d = radius * 2.0f;
    if (d <= 0) {
        use_color(fill);
        g.rt->FillRectangle(rectf((float)r.left, (float)r.top, (float)r.right, (float)r.bottom),
                            g.brush);
        return;
    }
    if (d > rw) d = rw;
    if (d > rh) d = rh;
    const float rad = d * 0.5f;
    use_color(fill);
    D2D1_ROUNDED_RECT rr;
    rr.rect = rect_adj(r);
    rr.radiusX = rad;
    rr.radiusY = rad;
    g.rt->FillRoundedRectangle(&rr, g.brush);
}

void stroke_round_rect(const RECT& r, float radius, const Gdiplus::Color& line_c, float width) {
    if (!g.rt) return;
    if (r.right <= r.left || r.bottom <= r.top) return;
    const float rw = (float)(r.right - r.left), rh = (float)(r.bottom - r.top);
    float d = radius * 2.0f;
    if (d > rw) d = rw;
    if (d > rh) d = rh;
    use_color(line_c);
    if (d <= 0) {
        g.rt->DrawRectangle(rect_adj(r), g.brush, width);
        return;
    }
    const float rad = d * 0.5f;
    D2D1_ROUNDED_RECT rr;
    rr.rect = rect_adj(r);
    rr.radiusX = rad;
    rr.radiusY = rad;
    g.rt->DrawRoundedRectangle(&rr, g.brush, width);
}

void fill_rect(const RECT& r, const Gdiplus::Color& fill) {
    if (!g.rt) return;
    if (r.right <= r.left || r.bottom <= r.top) return;
    use_color(fill);
    g.rt->FillRectangle(rectf((float)r.left, (float)r.top, (float)r.right, (float)r.bottom),
                        g.brush);
}

void fill_round_rect_c(const RECT& r, float tl, float tr, float br, float bl,
                       const Gdiplus::Color& fill) {
    if (!g.rt) return;
    if (r.right <= r.left || r.bottom <= r.top) return;
    if (tl <= 0 && tr <= 0 && br <= 0 && bl <= 0) {
        fill_rect(r, fill);
        return;
    }
    ID2D1PathGeometry* geo = geom_c(r, tl, tr, br, bl);
    if (!geo) return;
    use_color(fill);
    g.rt->FillGeometry(geo, g.brush);
}

void stroke_round_rect_c(const RECT& r, float tl, float tr, float br, float bl,
                         const Gdiplus::Color& line_c, float width) {
    if (!g.rt) return;
    if (r.right <= r.left || r.bottom <= r.top) return;
    if (tl <= 0 && tr <= 0 && br <= 0 && bl <= 0) {
        use_color(line_c);
        g.rt->DrawRectangle(rect_adj(r), g.brush, width);
        return;
    }
    ID2D1PathGeometry* geo = geom_c(r, tl, tr, br, bl);
    if (!geo) return;
    use_color(line_c);
    g.rt->DrawGeometry(geo, g.brush, width);
}

void line(int x1, int y1, int x2, int y2, const Gdiplus::Color& c, float w) {
    if (!g.rt) return;
    use_color(c);
    g.rt->DrawLine(pt((float)x1, (float)y1), pt((float)x2, (float)y2), g.brush, w);
}

void arc(float x, float y, float w, float h, float start, float sweep, const Gdiplus::Color& c,
         float width) {
    if (!g.rt || !g.factory) return;
    const float cx = x + w * 0.5f, cy = y + h * 0.5f;
    const float rx = w * 0.5f, ry = h * 0.5f;
    const float a0 = start * kPi / 180.0f;
    const float a1 = (start + sweep) * kPi / 180.0f;
    const D2D1_POINT_2F p0 = pt(cx + rx * std::cos(a0), cy + ry * std::sin(a0));
    const D2D1_POINT_2F p1 = pt(cx + rx * std::cos(a1), cy + ry * std::sin(a1));
    ID2D1PathGeometry* geo = nullptr;
    if (FAILED(g.factory->CreatePathGeometry(&geo)) || !geo) return;
    ID2D1GeometrySink* sink = nullptr;
    if (FAILED(geo->Open(&sink)) || !sink) {
        geo->Release();
        return;
    }
    sink->BeginFigure(p0, D2D1_FIGURE_BEGIN_HOLLOW);
    sink->AddArc(arc_seg(p1, rx, ry, sweep >= 0, std::fabs(sweep) > 180.0f));
    sink->EndFigure(D2D1_FIGURE_END_OPEN);
    sink->Close();
    sink->Release();
    use_color(c);
    g.rt->DrawGeometry(geo, g.brush, width);
    geo->Release();
}

void draw_text(const std::wstring& s, float x, float y, HFONT font, const Gdiplus::Color& c,
               uint64_t font_gen) {
    if (!g.rt || !g.dwrite || s.empty() || !font) return;
    if (font_gen != g_font_gen) {

        for (auto& kv : g_fonts) {
            for (auto& kv2 : kv.second.layouts)
                if (kv2.second.layout) kv2.second.layout->Release();
            if (kv.second.fmt) kv.second.fmt->Release();
        }
        g_fonts.clear();
        g_font_gen = font_gen;
    }
    FontEntry* fe = font_entry(font);
    if (!fe || !fe->fmt) return;
    auto it = fe->layouts.find(s);
    if (it == fe->layouts.end()) {
        if (fe->layouts.size() > 4000) {
            for (auto& kv : fe->layouts)
                if (kv.second.layout) kv.second.layout->Release();
            fe->layouts.clear();
        }
        LayoutEntry le;
        if (SUCCEEDED(g.dwrite->CreateTextLayout(s.c_str(), (UINT32)s.size(), fe->fmt, 65536.0f,
                                                 4096.0f, &le.layout)) &&
            le.layout) {
            LOGFONTW lf{};
            int px = 14;
            if (::GetObjectW(font, sizeof(lf), &lf)) {
                px = lf.lfHeight < 0 ? -lf.lfHeight : (lf.lfHeight > 0 ? lf.lfHeight : 14);
            }

            le.inset_x = (float)std::lround((double)px / 6.0);
        }
        it = fe->layouts.emplace(s, le).first;
    }
    if (!it->second.layout) return;
    use_color(c);
    g.rt->DrawTextLayout(pt(x + it->second.inset_x, y), it->second.layout, g.brush);
}

void draw_icon(const std::wstring& cache_key, const BYTE* px, int w, int h, const RECT& dest,
               bool hq) {
    if (!g.rt || !px || w <= 0 || h <= 0) return;
    auto it = g_icons.find(cache_key);
    if (it == g_icons.end()) {
        if (g_icons.size() > 512) {
            for (auto& kv : g_icons)
                if (kv.second.bmp) kv.second.bmp->Release();
            g_icons.clear();
        }
        IconEntry e;
        BYTE* pm = premultiply(px, w, h);
        e.bmp = make_bitmap(pm, w, h);
        delete[] pm;
        e.w = w;
        e.h = h;
        it = g_icons.emplace(cache_key, e).first;
    }
    if (!it->second.bmp) return;
    g.rt->DrawBitmap(it->second.bmp,
                     rectf((float)dest.left, (float)dest.top, (float)dest.right,
                           (float)dest.bottom),
                     1.0f,
                     hq ? D2D1_BITMAP_INTERPOLATION_MODE_LINEAR
                        : D2D1_BITMAP_INTERPOLATION_MODE_NEAREST_NEIGHBOR);
}

void draw_glyph_bitmap(Gdiplus::Bitmap* bm, float x, float y) {
    if (!g.rt || !bm) return;
    auto it = g_glyphs.find(bm);
    if (it == g_glyphs.end()) {
        const int w = (int)bm->GetWidth(), h = (int)bm->GetHeight();
        GlyphEntry e;
        e.w = w;
        e.h = h;
        if (w > 0 && h > 0) {
            Gdiplus::Rect rc(0, 0, w, h);
            Gdiplus::BitmapData bd{};
            if (bm->LockBits(&rc, Gdiplus::ImageLockModeRead, PixelFormat32bppPARGB, &bd) ==
                Gdiplus::Ok) {
                if (bd.Stride > 0) {
                    std::vector<BYTE> buf((size_t)w * h * 4);
                    for (int row = 0; row < h; ++row)
                        memcpy(&buf[(size_t)row * w * 4],
                               (const BYTE*)bd.Scan0 + (size_t)row * bd.Stride, (size_t)w * 4);
                    e.bmp = make_bitmap(buf.data(), w, h);
                } else {
                    e.bmp = make_bitmap((const BYTE*)bd.Scan0, w, h);
                }
                bm->UnlockBits(&bd);
            }
        }
        it = g_glyphs.emplace(bm, e).first;
        if (g_glyphs.size() > 512) {

        }
    }
    if (!it->second.bmp) return;
    g.rt->DrawBitmap(it->second.bmp,
                     rectf(x, y, x + (float)it->second.w, y + (float)it->second.h), 1.0f,
                     D2D1_BITMAP_INTERPOLATION_MODE_NEAREST_NEIGHBOR);
}

void forget_icons() {
    for (auto& kv : g_icons)
        if (kv.second.bmp) kv.second.bmp->Release();
    g_icons.clear();
}

}
