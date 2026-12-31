#pragma once

#include "gdiplus_inc.h"

#include <memory>
#include <string>
#include <vector>

#include "core.h"

extern int g_dpi;
extern float g_scale;

void dpi_init(HWND hwnd_hint);

void dpi_set(int dpi);

int dpi_of_window(HWND hwnd);
int dp(int v);
int undp(int v);

struct Theme {
    Gdiplus::Color win_bg{255, 22, 25, 33};

    Gdiplus::Color card_bg{216, 32, 36, 47};
    Gdiplus::Color card_border{20, 255, 255, 255};
    Gdiplus::Color card_title{255, 255, 255, 255};
    Gdiplus::Color text{255, 245, 247, 252};
    Gdiplus::Color text_dim{255, 154, 164, 178};
    Gdiplus::Color text_warn{255, 248, 152, 122};
    Gdiplus::Color accent{255, 61, 125, 255};

    Gdiplus::Color btn_bg{20, 255, 255, 255};
    Gdiplus::Color btn_hover{42, 255, 255, 255};
    Gdiplus::Color btn_press{64, 255, 255, 255};
    Gdiplus::Color btn_border{46, 255, 255, 255};
    Gdiplus::Color btn_primary{255, 61, 125, 255};
    Gdiplus::Color btn_primary_hover{255, 76, 138, 255};
    Gdiplus::Color btn_danger{255, 150, 56, 56};
    Gdiplus::Color input_bg{255, 26, 30, 40};
    Gdiplus::Color input_border{55, 255, 255, 255};
    Gdiplus::Color sel_bg{255, 61, 125, 255};
    Gdiplus::Color separator{30, 255, 255, 255};
    Gdiplus::Color dock_tint{190, 26, 31, 42};
};
extern Theme g_theme;
extern bool g_dark_theme;

HFONT font_ui(int pt, bool bold = false);
HFONT font_icon(int px);
void fonts_dispose();

void ui_font_set(const std::wstring& face, int scale_pct);
int ui_font_scale();

uint64_t ui_font_generation();

std::vector<std::wstring> installed_ui_fonts();

Gdiplus::Size measure_text(HFONT font, const std::wstring& s);

void enable_glass(HWND hwnd, BYTE alpha_0_255, bool dark);

void disable_glass(HWND hwnd, Gdiplus::Color color);

void set_round_region(HWND hwnd, int radius);

void try_win11_round(HWND hwnd, int radius);

void try_dark_titlebar(HWND hwnd);

void round_corners_alpha(void* bits, int w, int h, int stride_px, int radius);

namespace gd {
using namespace Gdiplus;

class UiGfx {
public:
    UiGfx();
    ~UiGfx();
    UiGfx(const UiGfx&) = delete;
    UiGfx& operator=(const UiGfx&) = delete;

    bool create(HDC hdc, int w, int h);
    void destroy();

    bool ok() const;
    bool is_d2d() const { return d2d_; }

    void begin_frame();

    bool end_frame();

    void clear(const Color& c);

    void set_clip(const RECT& r);
    void clear_clip();
    void push_clip(const RECT& r);
    void pop_clip();

    void fill_round_rect(const RECT& r, float radius, const Color& fill);
    void stroke_round_rect(const RECT& r, float radius, const Color& line, float width);
    void fill_round_rect_c(const RECT& r, float tl, float tr, float br, float bl, const Color& fill);
    void stroke_round_rect_c(const RECT& r, float tl, float tr, float br, float bl,
                             const Color& line, float width);
    void fill_rect(const RECT& r, const Color& fill);
    void line(int x1, int y1, int x2, int y2, const Color& c, float w);
    void arc(float x, float y, float w, float h, float start, float sweep, const Color& c,
             float width);

    void draw_text_run(const std::wstring& run, int x, int y, HFONT font, const Color& c);

    void draw_glyph_bitmap(Bitmap* bm, float x, float y);

    void draw_icon_pixels(const std::wstring& cache_key, const BYTE* px, int w, int h,
                          const RECT& dest, bool hq);

    HDC hdc() const { return dc_; }
    int width() const { return w_; }
    int height() const { return h_; }

    Graphics* gp() const { return gp_.get(); }

private:
    bool create_gdiplus();
    HDC dc_ = nullptr;
    int w_ = 0, h_ = 0;
    bool d2d_ = false;
    bool begun_ = false;
    std::unique_ptr<Graphics> gp_;
    std::vector<GraphicsState> gp_clips_;
};

std::unique_ptr<UiGfx> begin(HDC hdc, int w, int h);

void fill_round_rect(UiGfx& g, const RECT& r, float radius, const Color& fill);
void stroke_round_rect(UiGfx& g, const RECT& r, float radius, const Color& line, float width = 1.0f);

void fill_round_rect_c(UiGfx& g, const RECT& r, float tl, float tr, float br, float bl,
                       const Color& fill);

void stroke_round_rect_c(UiGfx& g, const RECT& r, float tl, float tr, float br, float bl,
                         const Color& line, float width = 1.0f);
void fill_rect(UiGfx& g, const RECT& r, const Color& fill);
void text(UiGfx& g, const std::wstring& s, const RECT& r, HFONT font, const Color& c,
          int align = 0, bool vcenter = true);
void text_simple(UiGfx& g, const std::wstring& s, int x, int y, HFONT font, const Color& c,
                 int line_h = 0);
Size measure(UiGfx& g, const std::wstring& s, HFONT font);
void line(UiGfx& g, int x1, int y1, int x2, int y2, const Color& c, float w = 1.0f);

void arc(UiGfx& g, float x, float y, float w, float h, float start, float sweep, const Color& c,
         float width = 1.0f);

void draw_icon(UiGfx& g, const std::wstring& source, const RECT& r);

void draw_icon_scaled(UiGfx& g, const std::wstring& source, const RECT& r, int fetch_sz);

constexpr int kHardClipMax = 4;
void set_hard_clip(const RECT* rects, int n);
void clear_hard_clip();

bool hard_clip_hit(const RECT& r);

void forget_icon_cache();

}

const wchar_t* ui_font_face();

namespace gd {

class Canvas {
public:
    int w = 0, h = 0;
    HDC dc = nullptr;
    HBITMAP bmp = nullptr;
    HGDIOBJ old_bmp = nullptr;
    void* bits = nullptr;
    std::unique_ptr<UiGfx> g;

    bool create(int width, int height);
    void destroy();
    ~Canvas() { destroy(); }
};

void present(HWND hwnd, int w, int h, void* bits, BYTE global_alpha = 255);

bool present_canvas(HWND hwnd, Canvas& cv, int tw, int th, BYTE global_alpha = 255,
                    const RECT* dirty = nullptr);

void capture_blur(BYTE* dst, int w, int h, int sx, int sy, int alpha, int dark, float mix = -1.0f);

}

namespace perf {

struct Bucket {
    unsigned frames = 0;
    double sum_ms = 0.0;
    double worst_ms = 0.0;
    unsigned long long bytes = 0;
    unsigned long long since_us = 0;
};

bool enabled();

unsigned long long now_us();

void frame(Bucket& b, const wchar_t* tag, double ms, unsigned long long bytes);

class Scope {
public:
    Scope(Bucket& b, const wchar_t* tag, unsigned long long bytes);
    ~Scope();

private:
    Bucket* b_;
    const wchar_t* tag_;
    unsigned long long bytes_;
    unsigned long long t0_;
};

}

inline bool in_rect(const RECT& r, POINT p) {
    return p.x >= r.left && p.x < r.right && p.y >= r.top && p.y < r.bottom;
}

void draw_button(gd::UiGfx& g, const RECT& r, const std::wstring& label, int radius,
                 bool hover, bool pressed, bool primary, bool enabled = true);

RECT draw_checkbox(gd::UiGfx& g, int x, int y, const std::wstring& label, bool checked,
                   bool hover, int row_h);
int checkbox_width(HFONT font, const std::wstring& label);

void draw_slider(gd::UiGfx& g, const RECT& track, int value, int vmin, int vmax,
                 bool hover, bool dragging);

int slider_value_at(const RECT& track, int x, int vmin, int vmax);
int slider_thumb_x(const RECT& track, int value, int vmin, int vmax);

void draw_progress(gd::UiGfx& g, const RECT& r, float ratio);

bool prompt_text_input(HWND owner, const wchar_t* title, const wchar_t* label,
                       std::wstring& value);

bool prompt_confirm(HWND owner, const wchar_t* title, const std::wstring& body,
                    bool destructive = false, const wchar_t* ok_label = L"确定");
