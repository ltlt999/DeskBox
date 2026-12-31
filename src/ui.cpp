#include "ui.h"

#include <dwmapi.h>
#include <shellscalingapi.h>
#include <windowsx.h>

#include <algorithm>
#include <cmath>
#include <map>

#include "d2d_layer.h"
#include "sys.h"
#include "emoji.h"
#include "i18n.h"

int g_dpi = 96;
float g_scale = 1.0f;
Theme g_theme;
bool g_dark_theme = true;

void dpi_init(HWND hwnd_hint) {
    g_dpi = 96;
    typedef HRESULT(WINAPI * PFN_GetDpiForWindow)(HWND);
    HMODULE u32 = ::GetModuleHandleW(L"user32.dll");
    if (u32) {
        PFN_GetDpiForWindow p = (PFN_GetDpiForWindow)::GetProcAddress(u32, "GetDpiForWindow");
        if (p && hwnd_hint && ::IsWindow(hwnd_hint)) {
            UINT d = p(hwnd_hint);
            if (d >= 72 && d <= 480) g_dpi = (int)d;
        }
    }
    if (g_dpi == 96) {
        HDC hdc = ::GetDC(nullptr);
        if (hdc) {
            int d = ::GetDeviceCaps(hdc, LOGPIXELSY);
            if (d >= 72 && d <= 480) g_dpi = d;
            ::ReleaseDC(nullptr, hdc);
        }
    }
    g_scale = g_dpi / 96.0f;
}

int dp(int v) { return (int)std::lround(v * g_scale); }
int undp(int v) { return (int)std::lround(v / g_scale); }

void dpi_set(int dpi) {
    if (dpi < 72 || dpi > 480) return;
    if (dpi == g_dpi) return;
    g_dpi = dpi;
    g_scale = dpi / 96.0f;
}

int dpi_of_window(HWND hwnd) {
    typedef UINT(WINAPI * PFN_GetDpiForWindow)(HWND);
    static const PFN_GetDpiForWindow fn = []() -> PFN_GetDpiForWindow {
        HMODULE u32 = ::GetModuleHandleW(L"user32.dll");
        if (!u32) return nullptr;
        return reinterpret_cast<PFN_GetDpiForWindow>(
            reinterpret_cast<void*>(::GetProcAddress(u32, "GetDpiForWindow")));
    }();
    if (fn && hwnd && ::IsWindow(hwnd)) {
        UINT d = fn(hwnd);
        if (d >= 72 && d <= 480) return (int)d;
    }
    return g_dpi;
}

std::wstring g_font_face = L"Microsoft YaHei UI";
int g_font_scale_pct = 100;

uint64_t g_font_gen = 1;

const wchar_t* ui_font_face() { return g_font_face.c_str(); }
int ui_font_scale() { return g_font_scale_pct; }
uint64_t ui_font_generation() { return g_font_gen; }

int font_scaled(int pt_or_px) {
    int v = (int)std::lround(pt_or_px * g_font_scale_pct / 100.0);
    return v < 1 ? 1 : v;
}

namespace {
std::map<uint64_t, HFONT> g_fonts;

HFONT make_font(int pt_or_px, bool bold, bool by_px) {
    LOGFONTW lf{};
    if (by_px)
        lf.lfHeight = -dp(pt_or_px);
    else
        lf.lfHeight = -(int)std::lround(pt_or_px * g_dpi / 72.0);
    lf.lfWeight = bold ? FW_SEMIBOLD : FW_NORMAL;
    lf.lfCharSet = DEFAULT_CHARSET;
    lf.lfQuality = CLEARTYPE_QUALITY;
    wcscpy(lf.lfFaceName, ui_font_face());
    return ::CreateFontIndirectW(&lf);
}
}

HFONT font_ui(int pt, bool bold) {
    const int ept = font_scaled(pt);

    uint64_t key = (g_font_gen << 40) ^ ((uint64_t)g_dpi << 16) ^
                   ((uint64_t)(ept + 100) << 8) ^ (bold ? 1u : 0u);
    auto it = g_fonts.find(key);
    if (it != g_fonts.end()) return it->second;
    HFONT f = make_font(ept, bold, false);
    g_fonts[key] = f;
    return f;
}

HFONT font_icon(int px) {
    const int epx = font_scaled(px);
    uint64_t key = (g_font_gen << 40) ^ ((uint64_t)g_dpi << 16) ^
                   ((uint64_t)(epx + 100) << 8) ^ 0x80u;
    auto it = g_fonts.find(key);
    if (it != g_fonts.end()) return it->second;
    LOGFONTW lf{};
    lf.lfHeight = -dp(epx);
    lf.lfWeight = FW_NORMAL;
    lf.lfCharSet = DEFAULT_CHARSET;
    lf.lfQuality = CLEARTYPE_QUALITY;
    wcscpy(lf.lfFaceName, L"Segoe UI Emoji");
    HFONT f = ::CreateFontIndirectW(&lf);
    g_fonts[key] = f;
    return f;
}

static void clear_font_cache();

void fonts_dispose() {
    clear_font_cache();
    for (auto& kv : g_fonts)
        if (kv.second) ::DeleteObject(kv.second);
    g_fonts.clear();
}

void ui_font_set(const std::wstring& face, int scale_pct) {
    if (scale_pct < 100) scale_pct = 100;
    if (scale_pct > 200) scale_pct = 200;
    std::wstring f = face.empty() ? std::wstring(L"Microsoft YaHei UI") : face;
    if (f == g_font_face && scale_pct == g_font_scale_pct) return;
    g_font_face = f;
    g_font_scale_pct = scale_pct;
    ++g_font_gen;
    clear_font_cache();
    for (auto& kv : g_fonts)
        if (kv.second) ::DeleteObject(kv.second);
    g_fonts.clear();
}

namespace {

bool font_has_cjk_glyph(HDC dc, const wchar_t* face) {
    if (!dc || !face || !*face) return false;
    LOGFONTW lf{};
    lf.lfHeight = -dp(12);
    lf.lfCharSet = DEFAULT_CHARSET;
    lf.lfQuality = CLEARTYPE_QUALITY;
    wcsncpy(lf.lfFaceName, face, LF_FACESIZE - 1);
    HFONT f = ::CreateFontIndirectW(&lf);
    if (!f) return false;
    HGDIOBJ old = ::SelectObject(dc, f);
    WORD gi = 0;
    const DWORD n = ::GetGlyphIndicesW(dc, L"国", 1, &gi, GGI_MARK_NONEXISTING_GLYPHS);
    const bool ok = (n == 1 && gi != 0xFFFF && gi != 0);
    if (old) ::SelectObject(dc, old);
    ::DeleteObject(f);
    return ok;
}

int CALLBACK enum_font_proc(const LOGFONTW* lf, const TEXTMETRICW*, DWORD, LPARAM lp) {
    auto* ctx = reinterpret_cast<std::pair<HDC, std::vector<std::wstring>*>*>(lp);
    if (!lf || !ctx || !ctx->second) return 1;
    std::wstring n = lf->lfFaceName;
    if (n.empty()) return 1;
    if (n[0] == L'@') return 1;
    if (lf->lfCharSet != GB2312_CHARSET) return 1;
    auto& out = *ctx->second;
    if (std::find(out.begin(), out.end(), n) != out.end()) return 1;
    if (!font_has_cjk_glyph(ctx->first, n.c_str())) return 1;
    out.push_back(n);
    return 1;
}
}

std::vector<std::wstring> installed_ui_fonts() {
    std::vector<std::wstring> out;
    HDC dc = ::CreateCompatibleDC(nullptr);
    if (!dc) return out;
    LOGFONTW lf{};
    lf.lfCharSet = GB2312_CHARSET;
    lf.lfFaceName[0] = 0;
    std::pair<HDC, std::vector<std::wstring>*> ctx{dc, &out};
    ::EnumFontFamiliesExW(dc, &lf, (FONTENUMPROCW)enum_font_proc, (LPARAM)&ctx, 0);
    ::DeleteDC(dc);
    std::sort(out.begin(), out.end());
    return out;
}

namespace {
HDC g_ref_dc = nullptr;
std::map<HFONT, std::unique_ptr<Gdiplus::Font>> g_gdip_fonts;
std::map<HFONT, HFONT> g_emoji_fonts;

HDC ref_dc() {
    if (!g_ref_dc) g_ref_dc = ::CreateCompatibleDC(nullptr);
    return g_ref_dc;
}

Gdiplus::Font* gdip_font_of(HFONT f) {
    if (!f) return nullptr;
    auto it = g_gdip_fonts.find(f);
    if (it != g_gdip_fonts.end()) return it->second.get();
    auto fp = std::make_unique<Gdiplus::Font>(ref_dc(), f);
    if (fp->GetLastStatus() != Gdiplus::Ok) return nullptr;
    Gdiplus::Font* raw = fp.get();
    g_gdip_fonts[f] = std::move(fp);
    return raw;
}

Gdiplus::StringFormat* text_string_format() {
    static Gdiplus::StringFormat* const sf = [] {
        Gdiplus::StringFormat* f = new Gdiplus::StringFormat(
            Gdiplus::StringFormatFlagsNoWrap | Gdiplus::StringFormatFlagsMeasureTrailingSpaces);
        f->SetAlignment(Gdiplus::StringAlignmentNear);
        f->SetLineAlignment(Gdiplus::StringAlignmentNear);
        f->SetTrimming(Gdiplus::StringTrimmingNone);
        return f;
    }();
    return sf;
}

bool is_emoji_cp(wchar_t c) {

    return (c >= 0x2190 && c <= 0x21FF) ||
           (c >= 0x2300 && c <= 0x23FF) ||
           (c >= 0x25A0 && c <= 0x27BF) ||
           (c >= 0x2B00 && c <= 0x2BFF) ||
           c == 0x200D || c == 0x20E3 || c == 0xFE0F || c == 0xFE0E ||
           (c >= 0xD800 && c <= 0xDFFF);
}

HFONT emoji_font_of(HFONT base) {
    auto it = g_emoji_fonts.find(base);
    if (it != g_emoji_fonts.end()) return it->second;
    LOGFONTW lf{};
    if (base) {
        ::GetObjectW(base, sizeof(lf), &lf);
    } else {
        lf.lfHeight = -dp(14);
    }
    lf.lfWeight = FW_NORMAL;
    lf.lfCharSet = DEFAULT_CHARSET;
    lf.lfQuality = CLEARTYPE_QUALITY;
    wcscpy(lf.lfFaceName, L"Segoe UI Emoji");
    HFONT f = ::CreateFontIndirectW(&lf);
    if (!f) f = base;
    g_emoji_fonts[base] = f;
    return f;
}

int emoji_px_of(HFONT emoji_font) {
    LOGFONTW lf{};
    if (emoji_font) ::GetObjectW(emoji_font, sizeof(lf), &lf);
    int px = lf.lfHeight < 0 ? -lf.lfHeight : (lf.lfHeight > 0 ? lf.lfHeight : dp(14));
    return px < 1 ? 1 : px;
}

std::map<HFONT, std::map<std::wstring, SIZE>> g_text_size_cache;

SIZE text_extent_cached(const std::wstring& s, HFONT f) {
    auto& inner = g_text_size_cache[f];
    auto it = inner.find(s);
    if (it != inner.end()) return it->second;
    HDC dc = ref_dc();
    HGDIOBJ old = ::SelectObject(dc, f);
    SIZE sz{};
    ::GetTextExtentPoint32W(dc, s.c_str(), (int)s.size(), &sz);
    ::SelectObject(dc, old);
    if (inner.size() > 8000) inner.clear();
    inner[s] = sz;
    return sz;
}

int run_width(const std::wstring& s, HFONT f) {
    if (s.empty()) return 0;
    return text_extent_cached(s, f).cx;
}
}

void clear_font_cache() {
    for (auto& kv : g_emoji_fonts)
        if (kv.second && kv.second != kv.first) ::DeleteObject(kv.second);
    g_emoji_fonts.clear();
    g_gdip_fonts.clear();

    g_text_size_cache.clear();
    if (g_ref_dc) {
        ::DeleteDC(g_ref_dc);
        g_ref_dc = nullptr;
    }
}

enum ACCENT_STATE {
    ACCENT_DISABLED = 0,
    ACCENT_ENABLE_GRADIENT = 1,
    ACCENT_ENABLE_TRANSPARENTGRADIENT = 2,
    ACCENT_ENABLE_BLURBEHIND = 3,
    ACCENT_ENABLE_ACRYLICBLURBEHIND = 4,
    ACCENT_ENABLE_HOSTBACKDROP = 5,
};
struct WINDOWCOMPOSITIONATTRIBDATA_ {
    DWORD Attrib;
    PVOID pvData;
    SIZE_T cbData;
};
enum WCA_ {
    WCA_ACCENT_POLICY = 19,
};

void enable_glass(HWND hwnd, BYTE alpha, bool dark) {
    typedef BOOL(WINAPI * PFN_SetWCA)(HWND, WINDOWCOMPOSITIONATTRIBDATA_*);
    HMODULE u32 = ::GetModuleHandleW(L"user32.dll");
    PFN_SetWCA p = u32 ? (PFN_SetWCA)::GetProcAddress(u32, "SetWindowCompositionAttribute")
                       : nullptr;
    if (!p) return;
    struct {
        ACCENT_STATE AccentState;
        DWORD AccentFlags;
        DWORD GradientColor;
        DWORD AnimationId;
    } policy{};
    policy.AccentState = ACCENT_ENABLE_ACRYLICBLURBEHIND;
    policy.AccentFlags = 2;

    DWORD abgr = ((DWORD)alpha << 24) | ((DWORD)(dark ? 0x1A : 0xFF) << 16) |
                 ((DWORD)(dark ? 0x1F : 0xFF) << 8) | (DWORD)(dark ? 0x1A : 0xFF);
    policy.GradientColor = abgr;
    WINDOWCOMPOSITIONATTRIBDATA_ d{};
    d.Attrib = WCA_ACCENT_POLICY;
    d.pvData = &policy;
    d.cbData = sizeof(policy);
    if (!p(hwnd, &d)) {
        policy.AccentState = ACCENT_ENABLE_BLURBEHIND;
        policy.GradientColor = abgr;
        p(hwnd, &d);
    }
}

void disable_glass(HWND hwnd, Gdiplus::Color color) {
    typedef BOOL(WINAPI * PFN_SetWCA)(HWND, WINDOWCOMPOSITIONATTRIBDATA_*);
    HMODULE u32 = ::GetModuleHandleW(L"user32.dll");
    PFN_SetWCA p = u32 ? (PFN_SetWCA)::GetProcAddress(u32, "SetWindowCompositionAttribute")
                       : nullptr;
    if (p) {
        struct {
            ACCENT_STATE AccentState;
            DWORD AccentFlags;
            DWORD GradientColor;
            DWORD AnimationId;
        } policy{};
        policy.AccentState = ACCENT_DISABLED;
        policy.GradientColor = ((DWORD)color.GetA() << 24) |
                               ((DWORD)color.GetR() << 16) | ((DWORD)color.GetG() << 8) |
                               (DWORD)color.GetB();
        WINDOWCOMPOSITIONATTRIBDATA_ d{};
        d.Attrib = WCA_ACCENT_POLICY;
        d.pvData = &policy;
        d.cbData = sizeof(policy);
        p(hwnd, &d);
    }

    BOOL off = FALSE;
    DWORD v = 1;
    ::DwmSetWindowAttribute(hwnd, 38 , &v, sizeof(v));
    (void)off;
}

void set_round_region(HWND hwnd, int radius) {
    RECT rc{};
    ::GetWindowRect(hwnd, &rc);
    int w = rc.right - rc.left, h = rc.bottom - rc.top;
    if (w <= 0 || h <= 0) return;
    HRGN rgn = ::CreateRoundRectRgn(0, 0, w + 1, h + 1, radius * 2, radius * 2);
    ::SetWindowRgn(hwnd, rgn, TRUE);
}

void try_win11_round(HWND hwnd, int radius) {

    int pref = 2;
    ::DwmSetWindowAttribute(hwnd, 33, &pref, sizeof(pref));
    (void)radius;
}

void round_corners_alpha(void* bits, int w, int h, int stride_px, int radius) {
    if (!bits || w <= 0 || h <= 0) return;
    if (radius <= 1) return;
    if (radius * 2 > w) radius = w / 2;
    if (radius * 2 > h) radius = h / 2;
    if (radius <= 1) return;
    if (stride_px <= 0) stride_px = w;

    BYTE* b = (BYTE*)bits;

    for (int y = 0; y < radius; ++y) {
        const double dy = (double)radius - ((double)y + 0.5);
        for (int x = 0; x < radius; ++x) {
            const double dx = (double)radius - ((double)x + 0.5);
            const double dist = std::sqrt(dx * dx + dy * dy);
            double cov = (double)radius + 0.5 - dist;
            if (cov >= 1.0) continue;
            if (cov < 0.0) cov = 0.0;
            const int xs[2] = {x, w - 1 - x};
            const int ys[2] = {y, h - 1 - y};
            for (int i = 0; i < 2; ++i) {
                for (int j = 0; j < 2; ++j) {
                    BYTE* p = b + ((size_t)ys[i] * (size_t)stride_px + (size_t)xs[j]) * 4;

                    p[0] = (BYTE)std::lround((double)p[0] * cov);
                    p[1] = (BYTE)std::lround((double)p[1] * cov);
                    p[2] = (BYTE)std::lround((double)p[2] * cov);
                    p[3] = (BYTE)std::lround((double)p[3] * cov);
                }
            }
        }
    }
}

void try_dark_titlebar(HWND hwnd) {
    BOOL dark = TRUE;

    if (FAILED(::DwmSetWindowAttribute(hwnd, 20, &dark, sizeof(dark))))
        ::DwmSetWindowAttribute(hwnd, 19, &dark, sizeof(dark));
}

Gdiplus::Size measure_text(HFONT font, const std::wstring& s) {
    if (s.empty()) return Gdiplus::Size(0, 0);

    const std::wstring t = i18n::tr(s);

    int cx = 0;
    int h = 0;
    size_t i = 0;
    while (i < t.size()) {
        bool em = is_emoji_cp(t[i]);
        size_t j = i + 1;
        while (j < t.size() && is_emoji_cp(t[j]) == em) ++j;
        HFONT uf = em ? emoji_font_of(font) : font;
        SIZE sz = text_extent_cached(t.substr(i, j - i), uf);
        cx += sz.cx;
        if (sz.cy > h) h = sz.cy;
        i = j;
    }
    return Gdiplus::Size(cx, h);
}

namespace gd {

namespace {
RECT g_hard_clip[kHardClipMax]{};
int g_hard_clip_n = 0;
}

void set_hard_clip(const RECT* rects, int n) {
    g_hard_clip_n = 0;
    if (!rects || n <= 0) return;
    if (n > kHardClipMax) n = kHardClipMax;
    for (int i = 0; i < n; ++i) {
        const RECT& r = rects[i];
        if (r.right > r.left && r.bottom > r.top) g_hard_clip[g_hard_clip_n++] = r;
    }
}

void clear_hard_clip() { g_hard_clip_n = 0; }

bool hard_clip_hit(const RECT& r) {
    if (g_hard_clip_n == 0) return true;
    for (int i = 0; i < g_hard_clip_n; ++i) {
        const RECT& c = g_hard_clip[i];
        if (r.right > c.left && r.left < c.right && r.bottom > c.top && r.top < c.bottom)
            return true;
    }
    return false;
}

void forget_icon_cache() { d2d::forget_icons(); }

UiGfx::UiGfx() = default;
UiGfx::~UiGfx() { destroy(); }

bool UiGfx::create_gdiplus() {
    if (!dc_) return false;
    gp_ = std::make_unique<Graphics>(dc_);
    if (!gp_ || gp_->GetLastStatus() != Ok) {
        gp_.reset();
        return false;
    }
    gp_->SetSmoothingMode(SmoothingModeAntiAlias);

    gp_->SetPixelOffsetMode(PixelOffsetModeNone);
    gp_->SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);

    gp_->SetInterpolationMode(InterpolationModeNearestNeighbor);
    gp_->SetCompositingMode(CompositingModeSourceOver);
    return true;
}

bool UiGfx::create(HDC hdc, int w, int h) {
    destroy();
    dc_ = hdc;
    w_ = w;
    h_ = h;
    if (d2d::available()) {
        d2d_ = true;
        return true;
    }
    d2d_ = false;
    return create_gdiplus();
}

void UiGfx::destroy() {
    if (begun_ && d2d_) d2d::frame_end();
    begun_ = false;
    gp_clips_.clear();
    gp_.reset();
    d2d_ = false;
    dc_ = nullptr;
    w_ = h_ = 0;
}

bool UiGfx::ok() const { return d2d_ || gp_ != nullptr; }

void UiGfx::begin_frame() {
    if (begun_) return;
    begun_ = true;
    if (d2d_) {
        if (!d2d::frame_begin(dc_, w_, h_)) {

            d2d_ = false;
            create_gdiplus();
        }
    }
}

bool UiGfx::end_frame() {
    if (!begun_) return true;
    begun_ = false;
    if (d2d_) return d2d::frame_end();
    return true;
}

void UiGfx::clear(const Color& c) {
    if (d2d_) {
        d2d::clear(c);
        return;
    }
    if (gp_) gp_->Clear(c);
}

void UiGfx::set_clip(const RECT& r) {
    if (d2d_) {
        d2d::set_clip(r);
        return;
    }
    if (gp_) gp_->SetClip(Rect(r.left, r.top, r.right - r.left, r.bottom - r.top));
}

void UiGfx::clear_clip() {
    if (d2d_) {
        d2d::clear_clip();
        return;
    }
    if (gp_) gp_->ResetClip();
}

void UiGfx::push_clip(const RECT& r) {
    if (d2d_) {
        d2d::push_clip(r);
        return;
    }
    if (!gp_) return;
    gp_clips_.push_back(gp_->Save());
    gp_->SetClip(Rect(r.left, r.top, r.right - r.left, r.bottom - r.top), CombineModeIntersect);
}

void UiGfx::pop_clip() {
    if (d2d_) {
        d2d::pop_clip();
        return;
    }
    if (!gp_ || gp_clips_.empty()) return;
    gp_->Restore(gp_clips_.back());
    gp_clips_.pop_back();
}

void UiGfx::fill_round_rect(const RECT& r, float radius, const Color& fill) {
    if (d2d_) {
        d2d::fill_round_rect(r, radius, fill);
        return;
    }
    if (!gp_) return;
    Graphics& g = *gp_;
    GraphicsPath path;
    float d = radius * 2;
    if (d <= 0) {
        SolidBrush b(fill);
        g.FillRectangle(&b, (INT)r.left, (INT)r.top, (INT)(r.right - r.left), (INT)(r.bottom - r.top));
        return;
    }
    if (d > (r.right - r.left)) d = (float)(r.right - r.left);
    if (d > (r.bottom - r.top)) d = (float)(r.bottom - r.top);
    path.AddArc((float)r.left, (float)r.top, d, d, 180, 90);
    path.AddArc((float)r.right - d - 1, (float)r.top, d, d, 270, 90);
    path.AddArc((float)r.right - d - 1, (float)r.bottom - d - 1, d, d, 0, 90);
    path.AddArc((float)r.left, (float)r.bottom - d - 1, d, d, 90, 90);
    path.CloseFigure();
    SolidBrush b(fill);
    g.FillPath(&b, &path);
}

void UiGfx::stroke_round_rect(const RECT& r, float radius, const Color& line_c, float width) {
    if (d2d_) {
        d2d::stroke_round_rect(r, radius, line_c, width);
        return;
    }
    if (!gp_) return;
    Graphics& g = *gp_;
    GraphicsPath path;
    float d = radius * 2;
    if (d > (r.right - r.left)) d = (float)(r.right - r.left);
    if (d > (r.bottom - r.top)) d = (float)(r.bottom - r.top);
    if (d <= 0) {
        Pen p(line_c, width);
        g.DrawRectangle(&p, (INT)r.left, (INT)r.top, (INT)(r.right - r.left - 1),
                        (INT)(r.bottom - r.top - 1));
        return;
    }
    path.AddArc((float)r.left, (float)r.top, d, d, 180, 90);
    path.AddArc((float)r.right - d - 1, (float)r.top, d, d, 270, 90);
    path.AddArc((float)r.right - d - 1, (float)r.bottom - d - 1, d, d, 0, 90);
    path.AddArc((float)r.left, (float)r.bottom - d - 1, d, d, 90, 90);
    path.CloseFigure();
    Pen p(line_c, width);
    g.DrawPath(&p, &path);
}

void UiGfx::fill_rect(const RECT& r, const Color& fill) {
    if (d2d_) {
        d2d::fill_rect(r, fill);
        return;
    }
    if (!gp_) return;
    SolidBrush b(fill);
    gp_->FillRectangle(&b, (INT)r.left, (INT)r.top, (INT)(r.right - r.left),
                       (INT)(r.bottom - r.top));
}

static void round_rect_path_c(GraphicsPath& path, const RECT& r, float tl, float tr, float br,
                              float bl) {
    const float L = (float)r.left, T = (float)r.top;
    const float R = (float)r.right - 1, B = (float)r.bottom - 1;
    const float maxd = (float)std::min(r.right - r.left, r.bottom - r.top);
    auto cd = [maxd](float radius) {
        float d = radius * 2;
        if (d < 0) d = 0;
        if (d > maxd) d = maxd;
        return d;
    };
    const float dl = cd(tl), dt = cd(tr), dr = cd(br), db = cd(bl);

    path.StartFigure();
    path.AddLine(PointF(L, T), PointF(R - dt, T));
    if (dt > 0) path.AddArc(R - dt, T, dt, dt, 270, 90);
    path.AddLine(PointF(R, T + dt), PointF(R, B - dr));
    if (dr > 0) path.AddArc(R - dr, B - dr, dr, dr, 0, 90);
    path.AddLine(PointF(R - dr, B), PointF(L + db, B));
    if (db > 0) path.AddArc(L, B - db, db, db, 90, 90);
    path.AddLine(PointF(L, B - db), PointF(L, T + dl));
    if (dl > 0) path.AddArc(L, T, dl, dl, 180, 90);
    path.CloseFigure();
}

void UiGfx::fill_round_rect_c(const RECT& r, float tl, float tr, float br, float bl,
                              const Color& fill) {
    if (d2d_) {
        d2d::fill_round_rect_c(r, tl, tr, br, bl, fill);
        return;
    }
    if (!gp_) return;
    if (tl <= 0 && tr <= 0 && br <= 0 && bl <= 0) {
        fill_rect(r, fill);
        return;
    }
    GraphicsPath path;
    round_rect_path_c(path, r, tl, tr, br, bl);
    SolidBrush b(fill);
    gp_->FillPath(&b, &path);
}

void UiGfx::stroke_round_rect_c(const RECT& r, float tl, float tr, float br, float bl,
                                const Color& line_c, float width) {
    if (d2d_) {
        d2d::stroke_round_rect_c(r, tl, tr, br, bl, line_c, width);
        return;
    }
    if (!gp_) return;
    if (tl <= 0 && tr <= 0 && br <= 0 && bl <= 0) {
        Pen p(line_c, width);
        gp_->DrawRectangle(&p, (INT)r.left, (INT)r.top, (INT)(r.right - r.left - 1),
                           (INT)(r.bottom - r.top - 1));
        return;
    }
    GraphicsPath path;
    round_rect_path_c(path, r, tl, tr, br, bl);
    Pen p(line_c, width);
    gp_->DrawPath(&p, &path);
}

void UiGfx::line(int x1, int y1, int x2, int y2, const Color& c, float w) {
    if (d2d_) {
        d2d::line(x1, y1, x2, y2, c, w);
        return;
    }
    if (!gp_) return;
    Pen p(c, w);
    gp_->DrawLine(&p, x1, y1, x2, y2);
}

void UiGfx::arc(float x, float y, float w, float h, float start, float sweep, const Color& c,
                float width) {
    if (d2d_) {
        d2d::arc(x, y, w, h, start, sweep, c, width);
        return;
    }
    if (!gp_) return;
    Pen pen(c, width);
    gp_->DrawArc(&pen, x, y, w, h, start, sweep);
}

void UiGfx::draw_text_run(const std::wstring& run, int x, int y, HFONT font, const Color& c) {
    if (d2d_) {
        d2d::draw_text(run, (float)x, (float)y, font, c, ui_font_generation());
        return;
    }
    if (!gp_) return;
    if (Gdiplus::Font* f = gdip_font_of(font)) {
        SolidBrush br(c);
        gp_->DrawString(run.c_str(), (INT)run.size(), f, PointF((REAL)x, (REAL)y),
                        text_string_format(), &br);
    }
}

void UiGfx::draw_glyph_bitmap(Bitmap* bm, float x, float y) {
    if (!bm) return;
    if (d2d_) {
        d2d::draw_glyph_bitmap(bm, x, y);
        return;
    }
    if (!gp_) return;
    gp_->DrawImage(bm, RectF(x, y, (REAL)bm->GetWidth(), (REAL)bm->GetHeight()));
}

void UiGfx::draw_icon_pixels(const std::wstring& cache_key, const BYTE* px, int w, int h,
                             const RECT& dest, bool hq) {
    if (d2d_) {
        d2d::draw_icon(cache_key, px, w, h, dest, hq);
        return;
    }
    if (!gp_ || !px || w <= 0 || h <= 0) return;

    Bitmap bm(w, h, w * 4, PixelFormat32bppARGB, (BYTE*)px);
    if (bm.GetLastStatus() != Ok) return;
    const int sz = dest.right - dest.left, sh = dest.bottom - dest.top;
    if (!hq) {

        gp_->DrawImage(&bm, (INT)dest.left, (INT)dest.top, sz, sh);
        return;
    }
    InterpolationMode old = gp_->GetInterpolationMode();
    gp_->SetInterpolationMode(InterpolationModeHighQualityBicubic);
    gp_->DrawImage(&bm, (INT)dest.left, (INT)dest.top, sz, sh);
    gp_->SetInterpolationMode(old);
}

std::unique_ptr<UiGfx> begin(HDC hdc, int w, int h) {
    auto g = std::make_unique<UiGfx>();
    if (!g->create(hdc, w, h)) return nullptr;
    return g;
}

void fill_round_rect(UiGfx& g, const RECT& r, float radius, const Color& fill) {
    if (r.right <= r.left || r.bottom <= r.top) return;
    if (!hard_clip_hit(r)) return;
    g.fill_round_rect(r, radius, fill);
}

void stroke_round_rect(UiGfx& g, const RECT& r, float radius, const Color& line_c, float width) {
    if (r.right <= r.left || r.bottom <= r.top) return;
    if (!hard_clip_hit(r)) return;
    g.stroke_round_rect(r, radius, line_c, width);
}

void fill_rect(UiGfx& g, const RECT& r, const Color& fill) {
    if (!hard_clip_hit(r)) return;
    g.fill_rect(r, fill);
}

void fill_round_rect_c(UiGfx& g, const RECT& r, float tl, float tr, float br, float bl,
                       const Color& fill) {
    if (r.right <= r.left || r.bottom <= r.top) return;
    if (!hard_clip_hit(r)) return;
    g.fill_round_rect_c(r, tl, tr, br, bl, fill);
}

void stroke_round_rect_c(UiGfx& g, const RECT& r, float tl, float tr, float br, float bl,
                         const Color& line_c, float width) {
    if (r.right <= r.left || r.bottom <= r.top) return;
    if (!hard_clip_hit(r)) return;
    g.stroke_round_rect_c(r, tl, tr, br, bl, line_c, width);
}

Size measure(UiGfx& g, const std::wstring& s, HFONT font) {
    (void)g;
    return measure_text(font, s);
}

void text(UiGfx& g, const std::wstring& s, const RECT& r, HFONT font, const Color& c, int align,
          bool vcenter) {
    if (s.empty()) return;

    if (!hard_clip_hit(r)) return;
    Size sz = measure(g, s, font);
    int x = r.left;
    if (align == 1) x = r.left + ((r.right - r.left) - sz.Width) / 2;
    else if (align == 2) x = r.right - sz.Width;
    int y = vcenter ? r.top + ((r.bottom - r.top) - sz.Height) / 2 : r.top;

    text_simple(g, s, x, y, font, c, sz.Height);
}

void text_simple(UiGfx& g, const std::wstring& s_in, int x, int y, HFONT font, const Color& c,
                 int line_h) {
    if (s_in.empty()) return;
    const std::wstring s = i18n::tr(s_in);
    int cx = x;
    size_t i = 0;
    while (i < s.size()) {
        bool em = is_emoji_cp(s[i]);
        size_t j = i + 1;
        while (j < s.size() && is_emoji_cp(s[j]) == em) ++j;
        std::wstring run = s.substr(i, j - i);
        HFONT uf = em ? emoji_font_of(font) : font;
        const int adv = run_width(run, uf);

        bool drew = false;
        if (em) {
            const int px = emoji_px_of(uf);
            if (Gdiplus::Bitmap* bm = emoji::colored_glyph(run, px)) {
                const REAL bx = (REAL)(cx + (adv - (int)bm->GetWidth()) / 2);
                const REAL by = (REAL)(y + ((line_h > 0 ? line_h : px) -
                                            (int)bm->GetHeight()) / 2);
                g.draw_glyph_bitmap(bm, (float)bx, (float)by);
                drew = true;
            }
        }
        if (!drew) g.draw_text_run(run, cx, y, uf, c);
        cx += adv;
        i = j;
    }
}

void line(UiGfx& g, int x1, int y1, int x2, int y2, const Color& c, float w) {
    RECT r{std::min(x1, x2), std::min(y1, y2), std::max(x1, x2) + 1, std::max(y1, y2) + 1};
    if (!hard_clip_hit(r)) return;
    g.line(x1, y1, x2, y2, c, w);
}

void arc(UiGfx& g, float x, float y, float w, float h, float start, float sweep, const Color& c,
         float width) {
    RECT r{(LONG)std::floor(x), (LONG)std::floor(y), (LONG)std::ceil(x + w),
           (LONG)std::ceil(y + h)};
    if (!hard_clip_hit(r)) return;
    g.arc(x, y, w, h, start, sweep, c, width);
}

static void draw_icon_fetch(UiGfx& g, const std::wstring& source, const RECT& r, int fetch_sz) {
    const int sz = r.right - r.left, sh = r.bottom - r.top;
    if (sz <= 0 || sh <= 0 || source.empty()) return;

    if (!hard_clip_hit(r)) return;

    int want = fetch_sz > 0 ? fetch_sz : sz;
    if (want < 1) want = 48;
    int w = 0, h = 0;
    const BYTE* px = icon_pixels(source, want, &w, &h);
    if (px && w > 0 && h > 0) {
        const bool hq = !(w == sz && h == sh);

        const std::wstring key = source + L"\x1f" + std::to_wstring(want);
        g.draw_icon_pixels(key, px, w, h, r, hq);
        return;
    }

    text(g, L"📄", r, font_icon((int)(sz * 0.5)), g_theme.text_dim, 1, true);
}

void draw_icon(UiGfx& g, const std::wstring& source, const RECT& r) {
    const int sz = r.right - r.left;
    if (sz <= 0 || source.empty()) return;
    draw_icon_fetch(g, source, r, sz < 1 ? 48 : sz);
}

void draw_icon_scaled(UiGfx& g, const std::wstring& source, const RECT& r, int fetch_sz) {
    if (source.empty()) return;
    draw_icon_fetch(g, source, r, fetch_sz);
}

}

namespace perf {

namespace {

double us_per_tick() {
    static double v = 0.0;
    if (v <= 0.0) {
        LARGE_INTEGER f{};
        if (::QueryPerformanceFrequency(&f) && f.QuadPart > 0)
            v = 1000000.0 / (double)f.QuadPart;
        else
            v = 1000.0;
    }
    return v;
}
}

bool enabled() {
    static int on = -1;
    if (on < 0) {
        wchar_t buf[8]{};
        on = (::GetEnvironmentVariableW(L"DOCKBOX_PERF", buf, 8) > 0) ? 1 : 0;
    }
    return on != 0;
}

unsigned long long now_us() {
    if (!enabled()) return 0;
    LARGE_INTEGER c{};
    if (!::QueryPerformanceCounter(&c)) return 0;
    return (unsigned long long)((double)c.QuadPart * us_per_tick());
}

void frame(Bucket& b, const wchar_t* tag, double ms, unsigned long long bytes) {
    if (!enabled() || !tag) return;
    const unsigned long long now = now_us();
    if (b.since_us == 0) b.since_us = now;
    ++b.frames;
    b.sum_ms += ms;
    b.bytes += bytes;
    if (ms > b.worst_ms) b.worst_ms = ms;
    if (now - b.since_us >= 2000000ULL) {
        wchar_t buf[256];

        swprintf(buf, 256, L"重绘统计[%ls]：%u 帧 / %.0fms，每帧 %.2fms（最慢 %.1fms），共提交 %.1fMB",
                 tag, b.frames, (double)(now - b.since_us) / 1000.0,
                 b.sum_ms / (b.frames ? (double)b.frames : 1.0), b.worst_ms,
                 (double)b.bytes / 1048576.0);
        log_line(std::wstring(buf));
        b = Bucket{};
        b.since_us = now;
    }
}

Scope::Scope(Bucket& b, const wchar_t* tag, unsigned long long bytes)
    : b_(&b), tag_(tag), bytes_(bytes) {
    t0_ = enabled() ? now_us() : 0;
}

Scope::~Scope() {
    if (t0_ == 0) return;
    frame(*b_, tag_, (double)(now_us() - t0_) / 1000.0, bytes_);
}

}

void draw_button(gd::UiGfx& g, const RECT& r, const std::wstring& label, int radius,
                 bool hover, bool pressed, bool primary, bool enabled) {
    Gdiplus::Color bg = primary ? g_theme.btn_primary : g_theme.btn_bg;
    if (primary && hover) bg = g_theme.btn_primary_hover;
    if (primary && pressed) bg = g_theme.btn_primary;
    if (!primary && hover) bg = g_theme.btn_hover;
    if (!primary && pressed) bg = g_theme.btn_press;
    if (!enabled) {
        bg = primary ? Gdiplus::Color(90, 61, 125, 255) : Gdiplus::Color(14, 255, 255, 255);
    }
    float rad = (float)(radius > 0 ? radius : 6);
    gd::fill_round_rect(g, r, rad, bg);

    if (!primary && enabled && g_theme.btn_border.GetA() > 0)
        gd::stroke_round_rect(g, r, rad,
                              hover ? Gdiplus::Color(64, 255, 255, 255) : g_theme.btn_border, 1.0f);
    Gdiplus::Color tc = enabled ? g_theme.text : g_theme.text_dim;
    if (primary && enabled) tc = Gdiplus::Color(255, 255, 255, 255);
    gd::text(g, label, r, font_ui(9), tc, 1, true);
}

static int toggle_w() { return dp(44); }
static int toggle_h() { return dp(22); }

int checkbox_width(HFONT font, const std::wstring& label) {
    HDC hdc = ::GetDC(nullptr);
    HGDIOBJ old = ::SelectObject(hdc, font);
    SIZE sz{};
    ::GetTextExtentPoint32W(hdc, label.c_str(), (int)label.size(), &sz);
    ::SelectObject(hdc, old);
    ::ReleaseDC(nullptr, hdc);
    return toggle_w() + dp(8) + sz.cx + dp(4);
}

RECT draw_checkbox(gd::UiGfx& g, int x, int y, const std::wstring& label, bool checked,
                   bool hover, int row_h) {
    const int tw = toggle_w(), th = toggle_h();
    int ty = y + (row_h - th) / 2;
    if (ty < y) ty = y;
    RECT tr{x, ty, x + tw, ty + th};

    Gdiplus::Color bg = checked
                            ? (hover ? g_theme.btn_primary_hover : g_theme.accent)
                            : (hover ? Gdiplus::Color(62, 255, 255, 255)
                                     : Gdiplus::Color(42, 255, 255, 255));
    gd::fill_round_rect(g, tr, (float)th * 0.5f, bg);

    const int kr = th / 2 - dp(2) + (hover ? dp(1) : 0);
    const int kcx = checked ? (tr.right - th / 2) : (tr.left + th / 2);
    const int kcy = ty + th / 2;
    RECT knob{kcx - kr, kcy - kr, kcx + kr, kcy + kr};
    gd::fill_round_rect(g, knob, (float)kr, Gdiplus::Color(250, 255, 255, 255));
    RECT lr{x + tw + dp(8), y, x + 4000, y + row_h};
    gd::text(g, label, lr, font_ui(9), g_theme.text, 0, true);
    RECT hit{x, y, x + checkbox_width(font_ui(9), label), y + row_h};
    return hit;
}

int slider_thumb_x(const RECT& track, int value, int vmin, int vmax) {
    int w = track.right - track.left;
    if (vmax <= vmin) return track.left;
    double t = (double)(value - vmin) / (double)(vmax - vmin);
    if (t < 0) t = 0;
    if (t > 1) t = 1;
    return track.left + (int)std::lround(t * w);
}

int slider_value_at(const RECT& track, int x, int vmin, int vmax) {
    int w = track.right - track.left;
    if (w <= 0) return vmin;
    double t = (double)(x - track.left) / (double)w;
    if (t < 0) t = 0;
    if (t > 1) t = 1;
    return vmin + (int)std::lround(t * (vmax - vmin));
}

void draw_slider(gd::UiGfx& g, const RECT& track, int value, int vmin, int vmax, bool hover,
                 bool dragging) {

    int cy = (track.top + track.bottom) / 2;
    RECT bar{track.left, cy - dp(2), track.right, cy + dp(3)};
    gd::fill_round_rect(g, bar, dp(3), Gdiplus::Color(38, 255, 255, 255));
    int tx = slider_thumb_x(track, value, vmin, vmax);
    RECT fillr{track.left, cy - dp(2), tx, cy + dp(3)};
    if (fillr.right > fillr.left) gd::fill_round_rect(g, fillr, dp(3), g_theme.accent);
    int rr = dp(dragging || hover ? 8 : 7);
    RECT thumb{tx - rr, cy - rr, tx + rr, cy + rr};
    gd::fill_round_rect(g, thumb, (float)rr, Gdiplus::Color(255, 250, 250, 252));

    if (dragging || hover)
        gd::stroke_round_rect(g, RECT{thumb.left - dp(2), thumb.top - dp(2),
                                      thumb.right + dp(2), thumb.bottom + dp(2)},
                              (float)(rr + dp(2)), Gdiplus::Color(110, 61, 125, 255), dp(1));
}

void draw_progress(gd::UiGfx& g, const RECT& r, float ratio) {
    gd::fill_round_rect(g, r, (float)dp(4), g_theme.input_bg);
    if (ratio < 0) ratio = 0;
    if (ratio > 1) ratio = 1;
    int w = (int)((r.right - r.left) * ratio);
    if (w > 0) {
        RECT f{r.left, r.top, r.left + w, r.bottom};
        gd::fill_round_rect(g, f, (float)dp(4), g_theme.accent);
    }
}
