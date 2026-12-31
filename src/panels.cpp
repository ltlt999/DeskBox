#include "panels.h"

#include <windows.h>
#include <windowsx.h>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <map>
#include <memory>

#include "desktophost.h"
#include "gpu.h"
#include "i18n.h"
#include "sys.h"
#include "ui.h"
#include "version.h"

namespace {

const wchar_t* kBarClass = L"DeskBoxTopbar";
const LONG_PTR kWinMagic = 0x44534B31;

HINSTANCE g_inst = nullptr;
std::vector<Category> g_cats;
std::unique_ptr<RulesEngine> g_engine;
DeskConfig g_cfg;
bool g_visible = true;
bool g_inited = false;
bool g_attached = false;
bool g_logged_attach = false;

struct Group {
    std::wstring cid;
    std::wstring title;
    std::wstring plain;

    std::wstring icon_file;
    bool has_icon = false;
    std::vector<DockItem> items;
};

struct HitItem {
    RECT rc;
    int idx = -1;
};

struct BarState {
    int w = 0, h = 0;
    std::vector<int> tab_w;
    std::vector<int> tab_x;
    int scroll_x = 0;
    int view_left = 0, view_w = 0, total_w = 0;
    bool overflow = false;
    RECT arrow_l{0, 0, 0, 0};
    RECT arrow_r{0, 0, 0, 0};
    int hover = -2;

    int cluster_left = 0;
    int sep_x = 0;
    RECT cnt_rc{0, 0, 0, 0};
    RECT btn_refresh{0, 0, 0, 0};
    RECT btn_settings{0, 0, 0, 0};
    int hover_btn = 0;
};

struct PanelState {
    int w = 0, h = 0;
    int cols = 1, rows_total = 1, visible_rows = 1, row0 = 0;
    int hover = -1, selected = -1;
    bool has_scroll = false;
    RECT content_rc{0, 0, 0, 0};
    RECT scroll_track{0, 0, 0, 0};
    std::vector<HitItem> hits;
};

std::vector<Group> g_groups;
std::vector<PanelUnknown> g_unknown;
PanelAiStats g_ai_stats;
int g_active = -1;
bool g_open = false;
HWND g_bar_hwnd = nullptr;
BarState g_bar;
PanelState g_panel;

float g_vis_h = 0.f;
uint64_t g_anim_last_ms = 0;
bool g_anim_running = false;

int g_hover_cand = -2;
bool g_hover_waiting = false;
int g_hover_suppress = -1;
uint64_t g_hover_opened_ms = 0;
bool g_menu_open = false;

bool g_ah_active = false;
bool g_ah_hidden = false;
bool g_ah_anim = false;
float g_ah_y = 0.f;
float g_ah_target = 0.f;
uint64_t g_ah_last_ms = 0;
uint64_t g_ah_leave_ms = 0;

int S(int v) { return (int)std::lround(v * g_scale * ui_font_scale() / 100.0); }

int bar_h() { return S(46); }
int bar_padx() { return S(10); }
int tab_h() { return S(32); }
int tab_padx() { return S(11); }
int tab_gap() { return S(3); }
int tab_icon_sz() { return S(20); }
int tab_icon_gap() { return S(4); }
int arrow_w() { return S(28); }
int tab_top() { return (bar_h() - tab_h()) / 2; }

int icon_sz() {
    int v = g_cfg.icon_size;
    if (v < 24) v = 24;
    if (v > 128) v = 128;
    return S(v);
}
int label_pt() {
    int pt = (int)std::lround(8.0 * g_cfg.icon_size / 64.0);
    if (pt < 6) pt = 6;
    if (pt > 12) pt = 12;
    return pt;
}
int pad() { return S(10); }
int panel_padv() { return S(8); }
int card_padx() { return S(28); }
int card_w() { return icon_sz() + card_padx(); }
int card_gap() { return S(4); }
int label_lh() { return measure_text(font_ui(label_pt()), L"国").Height + S(1); }
int card_h() { return S(8) + icon_sz() + S(5) + 2 * label_lh() + S(8); }
int corner_r() { return S(14); }
int tb_gap() { return S(6); }
int tb_btn() { return S(24); }
int bar_btn_w(const wchar_t* label) { return measure_text(font_ui(8), label).Width + S(18); }
int bar_card_radius() {
    const int base = S(9);
    const int icon = icon_sz();
    int r = (int)std::lround((double)base * (double)icon / (double)S(64));
    const int lo = S(5), hi = S(14);
    if (r < lo) r = lo;
    if (r > hi) r = hi;
    return r;
}

struct MagEntry {
    int idx = -1;
    float cur = 0.f;
    float vel = 0.f;
    float target = 0.f;
};

struct MagState {
    std::vector<MagEntry> entries;
    int key = -2;
    size_t count = 0;
    HWND timer_hwnd = nullptr;
    uint64_t last_ms = 0;

    void reset() {
        entries.clear();
        key = -2;
        count = 0;
    }
    void zero_targets() {
        for (auto& e : entries) e.target = 0.f;
    }
    MagEntry& slot(int idx) {
        for (auto& e : entries)
            if (e.idx == idx) return e;
        entries.push_back(MagEntry{idx, 0.f, 0.f, 0.f});
        return entries.back();
    }
    bool animating() const {
        for (const auto& e : entries)
            if (std::fabs(e.cur - e.target) > 0.0015f || std::fabs(e.vel) > 0.02f) return true;
        return false;
    }
};

MagState g_panel_mag;
constexpr UINT_PTR kMagTimerId = 2;
constexpr UINT_PTR kAnimTimerId = 3;
constexpr UINT_PTR kHoverTimerId = 4;
constexpr UINT_PTR kCollapseTimerId = 5;
constexpr UINT_PTR kAhTimerId = 6;
constexpr UINT_PTR kAhPollTimerId = 7;
constexpr DWORD kAhPollMs = 50;
constexpr DWORD kHoverDwellMs = 60;
constexpr DWORD kClickGraceMs = 300;
constexpr float kMagMax = 0.25f;

int mag_radius() { return S(150); }

float mag_add_for_dist(float d) {
    const float R = (float)mag_radius();
    if (R <= 0.f || d >= R) return 0.f;
    const float t = 1.f - d / R;
    return kMagMax * (t * t * (3.f - 2.f * t));
}

void mag_set_timer(HWND hwnd, bool on) {
    if (!hwnd) return;
    if (on) {
        if (g_panel_mag.timer_hwnd == hwnd) return;
        g_panel_mag.timer_hwnd = hwnd;
        g_panel_mag.last_ms = ::GetTickCount64();
        ::SetTimer(hwnd, kMagTimerId, 16, nullptr);
    } else {
        if (g_panel_mag.timer_hwnd == hwnd) ::KillTimer(hwnd, kMagTimerId);
        g_panel_mag.timer_hwnd = nullptr;
    }
}

void mag_step(float dt) {
    if (dt < 0.001f) dt = 0.016f;
    if (dt > 0.05f) dt = 0.05f;
    for (auto& e : g_panel_mag.entries) {

        const float k = 420.f, c = 26.f;
        const int sub = 4;
        const float h = dt / (float)sub;
        for (int s = 0; s < sub; ++s) {
            const float a = -k * (e.cur - e.target) - c * e.vel;
            e.vel += a * h;
            e.cur += e.vel * h;
        }
        if (e.cur < 0.f) {
            e.cur = 0.f;
            e.vel = 0.f;
        }
        if (e.cur > kMagMax + 0.06f) {
            e.cur = kMagMax + 0.06f;
            e.vel = 0.f;
        }
        if (std::fabs(e.cur - e.target) < 0.0015f && std::fabs(e.vel) < 0.02f) {
            e.cur = e.target;
            e.vel = 0.f;
        }
    }
}

bool light_theme() { return g_cfg.theme == 1; }

int opacity_pct() {
    int p = g_cfg.opacity;
    if (p < 5) p = 5;
    if (p > 100) p = 100;
    return p;
}

BYTE backdrop_alpha_for(int pct, int max_alpha) {
    int a = (int)std::lround(pct / 100.0 * max_alpha);
    if (a < 12) a = 12;
    if (a > 255) a = 255;
    return (BYTE)a;
}

BYTE deepen_alpha_for(int pct) {
    if (pct >= 80) {
        int a = 200 + pct * 55 / 100;
        return (BYTE)(a > 255 ? 255 : a);
    }
    int a = 24 + (pct - 5) * 220 / 75;
    if (a < 0) a = 0;
    return (BYTE)a;
}

Gdiplus::Color cl_deepen() {
    const BYTE a = deepen_alpha_for(opacity_pct());
    return light_theme() ? Gdiplus::Color(a, 247, 249, 253) : Gdiplus::Color(a, 18, 22, 30);
}
Gdiplus::Color cl_border() {
    return light_theme() ? Gdiplus::Color(70, 20, 24, 34) : Gdiplus::Color(70, 118, 142, 186);
}
Gdiplus::Color cl_highlight() {
    return light_theme() ? Gdiplus::Color(110, 255, 255, 255) : Gdiplus::Color(34, 255, 255, 255);
}
Gdiplus::Color cl_sep() {
    return light_theme() ? Gdiplus::Color(52, 20, 24, 34) : Gdiplus::Color(52, 132, 156, 200);
}
Gdiplus::Color cl_tab_bg() {
    return light_theme() ? Gdiplus::Color(12, 0, 0, 0) : Gdiplus::Color(16, 255, 255, 255);
}
Gdiplus::Color cl_tab_hover() {
    return light_theme() ? Gdiplus::Color(26, 0, 0, 0) : Gdiplus::Color(34, 255, 255, 255);
}
Gdiplus::Color cl_tab_active() {
    return light_theme() ? Gdiplus::Color(28, 61, 125, 255) : Gdiplus::Color(42, 255, 255, 255);
}
Gdiplus::Color cl_text() {
    return light_theme() ? Gdiplus::Color(255, 28, 32, 44) : Gdiplus::Color(255, 245, 247, 252);
}
Gdiplus::Color cl_text_dim() {
    return light_theme() ? Gdiplus::Color(255, 108, 116, 130) : Gdiplus::Color(255, 154, 164, 178);
}
Gdiplus::Color cl_text_hi() {
    return light_theme() ? Gdiplus::Color(255, 14, 16, 24) : Gdiplus::Color(255, 255, 255, 255);
}
Gdiplus::Color cl_tab_active_fg() {
    return light_theme() ? Gdiplus::Color(255, 45, 100, 232) : Gdiplus::Color(255, 255, 255, 255);
}
Gdiplus::Color cl_arrow_off() {
    return light_theme() ? Gdiplus::Color(255, 168, 174, 186) : Gdiplus::Color(255, 120, 130, 150);
}
Gdiplus::Color cl_card_hover() {
    return light_theme() ? Gdiplus::Color(18, 0, 0, 0) : Gdiplus::Color(26, 255, 255, 255);
}
Gdiplus::Color cl_card_sel_fill() {
    return light_theme() ? Gdiplus::Color(30, 61, 125, 255) : Gdiplus::Color(44, 61, 125, 255);
}
Gdiplus::Color cl_card_sel_edge() {
    return light_theme() ? Gdiplus::Color(150, 61, 125, 255) : Gdiplus::Color(140, 96, 150, 255);
}
Gdiplus::Color cl_track() {
    return light_theme() ? Gdiplus::Color(24, 0, 0, 0) : Gdiplus::Color(26, 255, 255, 255);
}
Gdiplus::Color cl_thumb() {
    return Gdiplus::Color(210, g_theme.accent.GetR(), g_theme.accent.GetG(), g_theme.accent.GetB());
}

size_t cp_len(const std::wstring& s, size_t i) {
    if (i + 1 < s.size() && s[i] >= 0xD800 && s[i] <= 0xDBFF && s[i + 1] >= 0xDC00 &&
        s[i + 1] <= 0xDFFF)
        return 2;
    return 1;
}

std::wstring ellipsize_meas(HFONT f, const std::wstring& s, int max_w) {
    if (measure_text(f, s).Width <= max_w) return s;
    std::wstring t = s;
    while (!t.empty()) {
        size_t cut = 1;
        if (t.size() >= 2 && t[t.size() - 1] >= 0xDC00 && t[t.size() - 1] <= 0xDFFF &&
            t[t.size() - 2] >= 0xD800 && t[t.size() - 2] <= 0xDBFF)
            cut = 2;
        t.resize(t.size() - cut);
        if (measure_text(f, t + L"\u2026").Width <= max_w) break;
    }
    return t + L"\u2026";
}

std::vector<std::wstring> wrap_lines(HFONT f, const std::wstring& s_in, int max_w,
                                     int max_lines) {
    std::vector<std::wstring> out;
    std::wstring s = s_in;
    for (auto& ch : s)
        if (ch == L'\n' || ch == L'\r' || ch == L'\t') ch = L' ';
    if (max_lines < 1) max_lines = 1;
    if (s.empty()) {
        out.push_back(L"");
        return out;
    }
    size_t i = 0;
    while (i < s.size() && (int)out.size() < max_lines) {
        size_t start = i;
        size_t pos = i;
        while (pos < s.size()) {
            size_t len = cp_len(s, pos);
            if (pos > start && measure_text(f, s.substr(start, pos + len - start)).Width > max_w)
                break;
            pos += len;
        }
        if (pos == start) pos += cp_len(s, start);
        if (pos > start && pos < s.size()) {
            const wchar_t next = s[pos];
            const wchar_t prev = s[pos - 1];
            const bool ascii_next = next < 0x80 && next != L' ';
            const bool ascii_prev = prev < 0x80 && prev != L' ';
            if (ascii_next && ascii_prev) {
                const size_t sp = s.rfind(L' ', pos - 1);
                if (sp != std::wstring::npos && sp > start && (sp - start) * 2 >= (pos - start))
                    pos = sp;
            }
        }
        std::wstring line = s.substr(start, pos - start);
        while (!line.empty() && line.back() == L' ') line.pop_back();
        const bool more = pos < s.size();
        if (more && (int)out.size() + 1 >= max_lines) line = ellipsize_meas(f, line, max_w);
        out.push_back(line);
        i = pos;
        while (i < s.size() && s[i] == L' ') ++i;
    }
    if (out.empty()) out.push_back(L"");
    return out;
}

bool in_rc(const RECT& r, POINT pt) {
    return pt.x >= r.left && pt.x < r.right && pt.y >= r.top && pt.y < r.bottom;
}

std::wstring plain_of(const Category& c) {
    const std::wstring full = c.title();
    if (!c.emoji.empty() && full.size() > c.emoji.size() &&
        full.compare(0, c.emoji.size(), c.emoji) == 0) {
        std::wstring s = full.substr(c.emoji.size());
        while (!s.empty() && s.front() == L' ') s.erase(s.begin());
        return s;
    }
    return full;
}

}

std::wstring desk_config_file() { return path_join(data_root(), L"deskbox.json"); }

DeskConfig DeskConfig::load() {
    DeskConfig c;
    Json j;
    if (!json_read_file(desk_config_file(), j) || !j.is_obj()) return c;
    auto gi = [&](const wchar_t* k, int d, int lo, int hi) {
        const Json* v = j.find(k);
        int r = (v && v->type == Json::NUM) ? (int)v->num : d;
        if (r < lo) r = lo;
        if (r > hi) r = hi;
        return r;
    };
    auto gb = [&](const wchar_t* k, bool d) {
        const Json* v = j.find(k);
        return (v && v->type == Json::BOOL) ? v->b : d;
    };
    auto gw = [&](const wchar_t* k, const std::wstring& d) {
        const Json* v = j.find(k);
        return (v && v->type == Json::STR) ? v->as_wstr(d) : d;
    };
    c.icon_size = gi(L"icon_size", c.icon_size, 24, 128);
    c.opacity = gi(L"opacity", c.opacity, 5, 100);
    c.max_cols = gi(L"max_cols", c.max_cols, 1, 10);
    c.max_rows = gi(L"max_rows", c.max_rows, 1, 12);
    c.topmost = gb(L"topmost", c.topmost);
    c.organize_mode = gb(L"organize_mode", c.organize_mode);
    c.hotkey_enabled = gb(L"hotkey_enabled", c.hotkey_enabled);
    c.auto_start = gb(L"auto_start", c.auto_start);
    c.hover_expand = gb(L"hover_expand", c.hover_expand);
    c.auto_collapse_ms = gi(L"auto_collapse_ms", c.auto_collapse_ms, 0, 5000);
    c.bar_autohide = gb(L"bar_autohide", c.bar_autohide);
    c.sys_icons_in_bar = gb(L"sys_icons_in_bar", c.sys_icons_in_bar);
    c.open_mode = gi(L"open_mode", c.open_mode, 0, 1);
    c.theme = gi(L"theme", c.theme, 0, 1);
    c.sort_by = gi(L"sort_by", c.sort_by, 0, 2);
    c.font_face = gw(L"font_face", c.font_face);
    c.font_scale = gi(L"font_scale", c.font_scale, 80, 200);
    c.lang = gw(L"lang", c.lang);

    c.ai_enabled = gb(L"ai_enabled", c.ai_enabled);
    c.ai_auto = gb(L"ai_auto", c.ai_auto);
    c.ai_skip_ssl = gb(L"ai_skip_ssl", c.ai_skip_ssl);
    c.ai_api_base = gw(L"ai_api_base", c.ai_api_base);
    c.ai_api_key = gw(L"ai_api_key", c.ai_api_key);
    c.ai_model = gw(L"ai_model", c.ai_model);

    const Json* pp = j.find(L"panel_pos");
    if (pp && pp->is_obj()) {
        for (auto& kv : pp->obj) {
            if (!kv.second.is_arr() || kv.second.arr.size() < 2) continue;
            c.panel_pos[from_utf8(kv.first)] = {(int)kv.second.arr[0].as_int(0),
                                                (int)kv.second.arr[1].as_int(0)};
        }
    }
    if (const Json* col = j.find(L"collapsed")) {
        for (auto& s : col->as_wstr_list()) c.collapsed.push_back(s);
    }
    return c;
}

void DeskConfig::save() const {
    Json j = Json::make_obj();
    j.set(L"icon_size", icon_size);
    j.set(L"opacity", opacity);
    j.set(L"max_cols", max_cols);
    j.set(L"max_rows", max_rows);
    j.set(L"topmost", topmost);
    j.set(L"organize_mode", organize_mode);
    j.set(L"hotkey_enabled", hotkey_enabled);
    j.set(L"auto_start", auto_start);
    j.set(L"hover_expand", hover_expand);
    j.set(L"auto_collapse_ms", auto_collapse_ms);
    j.set(L"bar_autohide", bar_autohide);
    j.set(L"sys_icons_in_bar", sys_icons_in_bar);
    j.set(L"open_mode", open_mode);
    j.set(L"theme", theme);
    j.set(L"sort_by", sort_by);
    j.set(L"font_face", font_face);
    j.set(L"font_scale", font_scale);
    j.set(L"lang", lang);

    j.set(L"ai_enabled", ai_enabled);
    j.set(L"ai_auto", ai_auto);
    j.set(L"ai_skip_ssl", ai_skip_ssl);
    j.set(L"ai_api_base", ai_api_base);
    j.set(L"ai_api_key", ai_api_key);
    j.set(L"ai_model", ai_model);
    Json pp = Json::make_obj();
    for (auto& kv : panel_pos) {
        Json a = Json::make_arr();
        a.push(Json::make_int(kv.second.first));
        a.push(Json::make_int(kv.second.second));
        pp.set(kv.first, a);
    }
    j.set(L"panel_pos", pp);
    j.set_wstr_list(L"collapsed", collapsed);
    json_write_file(desk_config_file(), j, 2);
}

DeskConfig& desk_cfg() { return g_cfg; }
void desk_cfg_load() { g_cfg = DeskConfig::load(); }
void desk_cfg_save() { g_cfg.save(); }

namespace {

std::wstring tab_label(const Group& g) { return g.title; }

int bar_count_w() {
    long long total = 0;
    for (auto& gr : g_groups) total += (long long)gr.items.size();
    return measure_text(font_ui(8), L"共 " + itow_(total) + L" 项").Width;
}

int bar_cluster_w() {
    return bar_padx() + bar_btn_w(L"设置") + tb_gap() + bar_btn_w(L"刷新") + S(14) +
           bar_count_w() + S(12) + S(6);
}

void layout_bar() {
    const int n = (int)g_groups.size();
    g_bar.h = bar_h();
    g_bar.tab_w.assign(n, 0);
    g_bar.tab_x.assign(n, 0);
    g_bar.arrow_l = RECT{0, 0, 0, 0};
    g_bar.arrow_r = RECT{0, 0, 0, 0};
    g_bar.cluster_left = 0;
    g_bar.sep_x = 0;
    g_bar.cnt_rc = RECT{0, 0, 0, 0};
    g_bar.btn_refresh = RECT{0, 0, 0, 0};
    g_bar.btn_settings = RECT{0, 0, 0, 0};
    if (n == 0) {
        g_bar.overflow = false;
        g_bar.w = S(240);
        g_bar.view_left = bar_padx();
        g_bar.view_w = g_bar.w - 2 * bar_padx();
        g_bar.total_w = 0;
        g_bar.scroll_x = 0;
        return;
    }
    HFONT lf = font_ui(9);
    int sum = 0;
    for (int i = 0; i < n; ++i) {

        const Group& gr = g_groups[i];
        const int lw = gr.has_icon
                           ? (tab_icon_sz() + tab_icon_gap() +
                              measure_text(lf, gr.plain).Width)
                           : measure_text(lf, tab_label(gr)).Width;
        int tw = lw + 2 * tab_padx();
        if (tw < S(58)) tw = S(58);
        g_bar.tab_w[i] = tw;
        sum += tw + (i ? tab_gap() : 0);
    }
    g_bar.total_w = sum;

    RECT wa{};
    if (!::SystemParametersInfoW(SPI_GETWORKAREA, 0, &wa, 0) || wa.right <= wa.left) {
        wa = {0, 0, ::GetSystemMetrics(SM_CXSCREEN), ::GetSystemMetrics(SM_CYSCREEN)};
    }
    int max_bar = (wa.right - wa.left) - S(48);
    if (max_bar < S(320)) max_bar = S(320);

    const int cluster = bar_cluster_w();
    const int fit_w = bar_padx() + sum + S(20) + cluster;
    if (fit_w <= max_bar) {
        g_bar.overflow = false;
        g_bar.w = fit_w;
        g_bar.view_left = bar_padx();
        g_bar.view_w = sum;
        g_bar.scroll_x = 0;
    } else {
        g_bar.overflow = true;
        g_bar.w = max_bar;
        const int tab_l = bar_padx();
        const int tab_r = max_bar - cluster - S(6);
        const int aw = arrow_w();
        const int ag = S(3);
        if (tab_r - tab_l - 2 * (aw + ag) >= S(60)) {
            g_bar.view_left = tab_l + aw + ag;
            g_bar.view_w = std::max(S(60), tab_r - aw - ag - g_bar.view_left);
            const int top = tab_top();
            g_bar.arrow_l = RECT{tab_l, top, tab_l + aw, top + tab_h()};
            g_bar.arrow_r = RECT{tab_r - aw, top, tab_r, top + tab_h()};
        } else {

            g_bar.view_left = tab_l;
            g_bar.view_w = std::max(S(60), tab_r - tab_l);
        }
        const int max_scroll = std::max(0, sum - g_bar.view_w);
        if (g_bar.scroll_x > max_scroll) g_bar.scroll_x = max_scroll;
        if (g_bar.scroll_x < 0) g_bar.scroll_x = 0;
    }
    {
        int x = g_bar.view_left - g_bar.scroll_x;
        for (int i = 0; i < n; ++i) {
            g_bar.tab_x[i] = x;
            x += g_bar.tab_w[i] + tab_gap();
        }
    }

    const int bs = tb_btn();
    const int by = (bar_h() - bs) / 2;
    const int set_w = bar_btn_w(L"设置");
    const int scan_w = bar_btn_w(L"刷新");
    const int set_x = g_bar.w - bar_padx() - set_w;
    const int scan_x = set_x - tb_gap() - scan_w;
    const int cnt_r = scan_x - S(14);
    const int cnt_l = cnt_r - bar_count_w();
    g_bar.sep_x = cnt_l - S(12);
    g_bar.cluster_left = g_bar.sep_x - S(6);
    g_bar.cnt_rc = RECT{cnt_l - S(4), 0, cnt_r, bar_h()};
    g_bar.btn_refresh = RECT{scan_x, by, scan_x + scan_w, by + bs};
    g_bar.btn_settings = RECT{set_x, by, set_x + set_w, by + bs};

    static std::wstring last_geo;
    std::wstring geo = L"顶栏页签位：";
    for (int i = 0; i < n; ++i) {
        if (i) geo += L" ";
        geo += itow_(i) + L":" + itow_(g_bar.tab_x[i]) + L".." +
               itow_(g_bar.tab_x[i] + g_bar.tab_w[i]);
    }
    if (geo != last_geo) {
        last_geo = geo;
        log_line(geo);
    }

    static std::wstring last_btns;
    std::wstring btns = L"顶栏按钮：刷新 " + itow_(g_bar.btn_refresh.left) + L".." +
                        itow_(g_bar.btn_refresh.right) + L"," + itow_(g_bar.btn_refresh.top) +
                        L".." + itow_(g_bar.btn_refresh.bottom) + L" 设置 " +
                        itow_(g_bar.btn_settings.left) + L".." + itow_(g_bar.btn_settings.right) +
                        L"," + itow_(g_bar.btn_settings.top) + L".." +
                        itow_(g_bar.btn_settings.bottom);
    if (btns != last_btns) {
        last_btns = btns;
        log_line(btns);
    }
}

void ensure_tab_visible(int idx) {
    if (!g_bar.overflow || idx < 0 || idx >= (int)g_groups.size()) return;
    const int max_scroll = std::max(0, g_bar.total_w - g_bar.view_w);
    int x0 = 0;
    for (int i = 0; i < idx; ++i) x0 += g_bar.tab_w[i] + tab_gap();
    const int x1 = x0 + g_bar.tab_w[idx];
    int ns = g_bar.scroll_x;
    if (x0 < ns) ns = x0;
    else if (x1 > ns + g_bar.view_w) ns = x1 - g_bar.view_w;
    if (ns < 0) ns = 0;
    if (ns > max_scroll) ns = max_scroll;
    if (ns != g_bar.scroll_x) {
        g_bar.scroll_x = ns;
        layout_bar();
    }
}

int tab_at(POINT pt) {
    if (pt.y < tab_top() || pt.y >= tab_top() + tab_h()) return -2;
    if (g_bar.overflow && (pt.x < g_bar.view_left || pt.x >= g_bar.view_left + g_bar.view_w))
        return -2;
    for (int i = 0; i < (int)g_groups.size(); ++i) {
        if (pt.x >= g_bar.tab_x[i] && pt.x < g_bar.tab_x[i] + g_bar.tab_w[i]) return i;
    }
    return -2;
}

int bar_btn_at(POINT pt) {
    if (g_groups.empty()) return 0;
    if (in_rc(g_bar.btn_refresh, pt)) return 1;
    if (in_rc(g_bar.btn_settings, pt)) return 2;
    return 0;
}

int bar_hover_at(POINT pt) {
    if (g_bar.overflow) {
        if (in_rc(g_bar.arrow_l, pt)) return -1;
        if (in_rc(g_bar.arrow_r, pt)) return -3;
    }
    if (bar_btn_at(pt) != 0) return -2;
    return tab_at(pt);
}

void row_geom(int n_in_row, int avail, int& pitch, int& x0) {
    const int cw = card_w();
    const int gmin = card_gap();
    int gap = gmin;
    if (n_in_row > 1) {
        gap = (avail - n_in_row * cw) / (n_in_row - 1);
        if (gap < gmin) gap = gmin;
        if (gap > S(48)) gap = S(48);
    }
    pitch = cw + gap;
    const int total = n_in_row * cw + (n_in_row - 1) * gap;
    x0 = pad() + (avail - total) / 2;
    if (x0 < pad()) x0 = pad();
}

void clear_panel_geom() {
    g_panel.w = 0;
    g_panel.h = 0;
    g_panel.cols = 1;
    g_panel.rows_total = 1;
    g_panel.visible_rows = 1;
    g_panel.has_scroll = false;
    g_panel.hits.clear();
    g_panel.scroll_track = RECT{0, 0, 0, 0};
    g_panel.content_rc = RECT{0, 0, 0, 0};
}

std::wstring g_last_pgeo;

void layout_panel_for_active() {
    if (g_active < 0 || g_active >= (int)g_groups.size()) {
        clear_panel_geom();
        return;
    }
    const Group& gr = g_groups[g_active];
    const int n = (int)gr.items.size();
    const int W = std::max(g_bar.w, S(120));
    const int avail = W - 2 * pad();
    const int cw = card_w(), gmin = card_gap();

    int fit = (avail + gmin) / (cw + gmin);
    if (fit < 1) fit = 1;
    const int max_cols = std::min(std::max(1, g_cfg.max_cols), fit);
    const int max_rows = std::max(1, g_cfg.max_rows);
    g_panel.cols = std::max(1, std::min(n, max_cols));
    g_panel.rows_total = std::max(1, (n + g_panel.cols - 1) / g_panel.cols);
    g_panel.visible_rows = std::min(g_panel.rows_total, max_rows);
    const int max_row0 = std::max(0, g_panel.rows_total - g_panel.visible_rows);
    if (g_panel.row0 > max_row0) g_panel.row0 = max_row0;
    if (g_panel.row0 < 0) g_panel.row0 = 0;
    g_panel.has_scroll = g_panel.rows_total > g_panel.visible_rows;

    g_panel.w = W;
    g_panel.h = panel_padv() * 2 + g_panel.visible_rows * card_h();
    g_panel.content_rc = RECT{0, bar_h(), W, bar_h() + g_panel.h};
    g_panel.hits.clear();
    const int top0 = bar_h() + panel_padv();
    for (int r = g_panel.row0; r < g_panel.row0 + g_panel.visible_rows && r < g_panel.rows_total;
         ++r) {
        const int left_in_row = n - r * g_panel.cols;
        const int n_in_row = std::min(g_panel.cols, left_in_row);
        int pitch = 0, x0 = 0;
        row_geom(n_in_row, avail, pitch, x0);
        for (int c = 0; c < n_in_row; ++c) {
            const int idx = r * g_panel.cols + c;
            RECT rc{x0 + c * pitch, top0 + (r - g_panel.row0) * card_h(), 0, 0};
            rc.right = rc.left + cw;
            rc.bottom = rc.top + card_h();
            g_panel.hits.push_back({rc, idx});
        }
    }
    if (g_panel.has_scroll) {
        const int bwid = S(5);
        const int bx = W - pad() + (pad() - bwid) / 2;
        g_panel.scroll_track =
            RECT{bx, bar_h() + panel_padv(), bx + bwid, bar_h() + g_panel.h - panel_padv()};
    } else {
        g_panel.scroll_track = RECT{0, 0, 0, 0};
    }

    std::wstring pg = L"面板几何：宽 " + itow_(g_panel.w) + L" 高 " + itow_(g_panel.h) +
                      L"（顶栏高 " + itow_(bar_h()) + L"，" + itow_(g_panel.cols) + L" 列 " +
                      itow_(g_panel.visible_rows) + L" 行）";
    if (pg != g_last_pgeo) {
        g_last_pgeo = pg;
        log_line(pg);
    }
}

int panel_item_at(POINT pt) {
    if (pt.y < bar_h()) return -1;
    for (auto& h : g_panel.hits)
        if (in_rc(h.rc, pt)) return h.idx;
    return -1;
}

int cur_win_h() {
    const int bmin = bar_h();
    int h = (int)std::lround(g_vis_h);
    if (h < bmin) h = bmin;
    const int pmax =
        (g_active >= 0 && g_active < (int)g_groups.size()) ? g_panel.h : 0;
    const int hmax = bmin + pmax;
    if (h > hmax) h = hmax;
    return h;
}

int target_win_h() {
    const int bh = bar_h();
    if (g_open && g_active >= 0 && g_active < (int)g_groups.size()) return bh + g_panel.h;
    return bh;
}

void anim_stop() {
    if (!g_anim_running) return;
    g_anim_running = false;
    if (g_bar_hwnd && ::IsWindow(g_bar_hwnd)) ::KillTimer(g_bar_hwnd, kAnimTimerId);
}

void anim_kick() {
    if (!g_bar_hwnd || !::IsWindow(g_bar_hwnd)) return;
    if (g_vis_h < (float)bar_h()) g_vis_h = (float)bar_h();
    if (g_anim_running) return;
    g_anim_running = true;
    g_anim_last_ms = ::GetTickCount64();
    ::SetTimer(g_bar_hwnd, kAnimTimerId, 16, nullptr);
}

void hover_wait_cancel() {
    g_hover_cand = -2;
    if (g_hover_waiting) {
        g_hover_waiting = false;
        if (g_bar_hwnd && ::IsWindow(g_bar_hwnd)) ::KillTimer(g_bar_hwnd, kHoverTimerId);
    }
}

int auto_collapse_ms() {
    int ms = g_cfg.auto_collapse_ms;
    if (ms < 0) ms = 0;
    if (ms > 5000) ms = 5000;
    return ms;
}

bool cursor_inside_window() {
    if (!g_bar_hwnd || !::IsWindow(g_bar_hwnd)) return false;
    POINT cur{};
    if (!::GetCursorPos(&cur)) return false;
    RECT rc{};
    if (!::GetWindowRect(g_bar_hwnd, &rc)) return false;
    return ::PtInRect(&rc, cur) != FALSE;
}

void on_collapse_settled() {
    g_panel.hover = -1;
    g_panel.selected = -1;
    g_panel.row0 = 0;
    clear_panel_geom();
    g_last_pgeo.clear();
    mag_set_timer(g_bar_hwnd, false);
    g_panel_mag.reset();
}

void paint_all();
void apply_window_positions();

void anim_step() {
    const uint64_t now = ::GetTickCount64();
    float dt = (float)(now - g_anim_last_ms) / 1000.f;
    g_anim_last_ms = now;
    if (dt < 0.004f) dt = 0.004f;
    if (dt > 0.05f) dt = 0.05f;
    if (g_vis_h < (float)bar_h()) g_vis_h = (float)bar_h();
    const float target = (float)target_win_h();

    const float k = 1.f - std::exp(-dt / 0.045f);
    g_vis_h += (target - g_vis_h) * k;
    if (std::fabs(target - g_vis_h) <= 0.5f) g_vis_h = target;
    apply_window_positions();
    paint_all();
    if (g_vis_h == target) {
        anim_stop();
        if (!g_open) on_collapse_settled();
    }
}

bool g_ah_polling = false;

void get_work_area(RECT& wa) {
    if (!::SystemParametersInfoW(SPI_GETWORKAREA, 0, &wa, 0) || wa.right <= wa.left ||
        wa.bottom <= wa.top) {
        wa = {0, 0, ::GetSystemMetrics(SM_CXSCREEN), ::GetSystemMetrics(SM_CYSCREEN)};
    }
}
int bar_shown_y() {
    RECT wa{};
    get_work_area(wa);
    return wa.top;
}
int bar_hidden_y() { return bar_shown_y() - bar_h(); }

void ah_kick_to(float target_y, bool hidden) {
    g_ah_hidden = hidden;
    g_ah_target = target_y;
    g_ah_last_ms = ::GetTickCount64();
    if (!g_ah_anim) {
        g_ah_anim = true;
        if (g_bar_hwnd && ::IsWindow(g_bar_hwnd)) ::SetTimer(g_bar_hwnd, kAhTimerId, 16, nullptr);
    }
}

void ah_step() {
    if (!g_ah_active) {
        g_ah_anim = false;
        if (g_bar_hwnd && ::IsWindow(g_bar_hwnd)) ::KillTimer(g_bar_hwnd, kAhTimerId);
        return;
    }
    const uint64_t now = ::GetTickCount64();
    float dt = (float)(now - g_ah_last_ms) / 1000.f;
    g_ah_last_ms = now;
    if (dt < 0.004f) dt = 0.004f;
    if (dt > 0.05f) dt = 0.05f;

    const float k = 1.f - std::exp(-dt / 0.035f);
    g_ah_y += (g_ah_target - g_ah_y) * k;
    if (std::fabs(g_ah_target - g_ah_y) <= 0.5f) {
        g_ah_y = g_ah_target;
        g_ah_anim = false;
        if (g_bar_hwnd && ::IsWindow(g_bar_hwnd)) ::KillTimer(g_bar_hwnd, kAhTimerId);
    }
    apply_window_positions();
}

void ah_show() {
    if (!g_ah_active || !g_ah_hidden) return;
    g_ah_leave_ms = 0;
    ah_kick_to((float)bar_shown_y(), false);
    log_line(L"贴边隐藏：鼠标到屏幕顶端 → 顶栏滑出");
}

void ah_hide() {
    if (!g_ah_active || g_ah_hidden) return;
    g_ah_leave_ms = 0;
    if (g_open) {
        g_open = false;
        log_line(L"顶栏：收起面板");
    }
    if (g_vis_h > (float)bar_h()) {
        g_vis_h = (float)bar_h();
        anim_stop();
    }
    ah_kick_to((float)bar_hidden_y(), true);
    log_line(L"贴边隐藏：鼠标移开 → 顶栏滑回顶部隐藏");
}

void ah_sync() {
    if (!g_bar_hwnd || !::IsWindow(g_bar_hwnd)) return;
    if (g_cfg.bar_autohide) {
        if (!g_ah_active) {
            g_ah_active = true;
            g_ah_hidden = true;
            g_ah_anim = false;
            g_ah_leave_ms = 0;
            g_ah_y = (float)bar_hidden_y();
            g_ah_target = g_ah_y;
            g_open = false;
            g_vis_h = (float)bar_h();
            anim_stop();
            log_line(L"贴边隐藏：开启（顶栏收在屏幕顶部边缘，鼠标移到顶端滑出）");
        }
        if (g_visible) {
            if (!g_ah_anim) g_ah_y = g_ah_target;
            if (!g_ah_polling) {
                g_ah_polling = true;
                ::SetTimer(g_bar_hwnd, kAhPollTimerId, kAhPollMs, nullptr);
            }
        } else if (g_ah_polling) {
            g_ah_polling = false;
            ::KillTimer(g_bar_hwnd, kAhPollTimerId);
        }
    } else if (g_ah_active) {
        g_ah_active = false;
        g_ah_hidden = false;
        g_ah_anim = false;
        g_ah_leave_ms = 0;
        if (g_ah_polling) {
            g_ah_polling = false;
            ::KillTimer(g_bar_hwnd, kAhPollTimerId);
        }
        ::KillTimer(g_bar_hwnd, kAhTimerId);
        log_line(L"贴边隐藏：关闭（顶栏回到默认位置）");
    }
}

void ah_poll() {
    if (!g_ah_active || !g_visible || !g_bar_hwnd || !::IsWindow(g_bar_hwnd)) return;
    RECT wa{};
    get_work_area(wa);
    POINT cur{};
    if (!::GetCursorPos(&cur)) return;

    const bool in_reveal = cur.y < wa.top + S(2) && cur.x >= wa.left && cur.x < wa.right;
    if (g_ah_hidden) {
        if (in_reveal) ah_show();
        return;
    }
    if (cursor_inside_window() || in_reveal || g_menu_open) {
        g_ah_leave_ms = 0;
        return;
    }
    const uint64_t now = ::GetTickCount64();
    if (g_ah_leave_ms == 0) g_ah_leave_ms = now;
    uint64_t wait_ms = (uint64_t)auto_collapse_ms();
    if (wait_ms < 120) wait_ms = 120;
    if (now - g_ah_leave_ms < wait_ms) return;
    g_ah_leave_ms = 0;
    if (g_open) {
        const std::wstring title =
            (g_active >= 0 && g_active < (int)g_groups.size()) ? g_groups[g_active].plain : L"";
        g_open = false;
        logf(L"顶栏：鼠标移开 → 收起面板（%ls）", title.c_str());
    }
    ah_hide();
}

void schedule_collapse() {
    if (!g_bar_hwnd || !::IsWindow(g_bar_hwnd)) return;
    if (!g_cfg.hover_expand || !g_open || g_menu_open) return;
    ::KillTimer(g_bar_hwnd, kCollapseTimerId);
    const int ms = auto_collapse_ms();
    if (ms <= 0) {
        if (g_open && !g_menu_open) {
            const std::wstring title =
                (g_active >= 0 && g_active < (int)g_groups.size()) ? g_groups[g_active].plain : L"";
            g_open = false;
            logf(L"顶栏：鼠标移开 → 收起面板（%ls）", title.c_str());
            anim_kick();
            paint_all();
        }
        return;
    }
    ::SetTimer(g_bar_hwnd, kCollapseTimerId, (UINT)ms, nullptr);
}

void hover_on_move(POINT pt) {
    if (!g_cfg.hover_expand) {
        hover_wait_cancel();
        return;
    }
    if (g_bar_hwnd && ::IsWindow(g_bar_hwnd)) ::KillTimer(g_bar_hwnd, kCollapseTimerId);
    if (pt.y >= bar_h()) {
        hover_wait_cancel();
        return;
    }
    const int hv = g_bar.hover;
    if (hv < 0 || hv >= (int)g_groups.size()) {
        g_hover_suppress = -1;
        hover_wait_cancel();
        return;
    }
    if (hv == g_hover_suppress) {
        hover_wait_cancel();
        return;
    }
    g_hover_suppress = -1;
    if (g_open && g_active == hv) {
        hover_wait_cancel();
        return;
    }
    if (g_hover_cand == hv && g_hover_waiting) return;
    g_hover_cand = hv;
    g_hover_waiting = true;
    ::SetTimer(g_bar_hwnd, kHoverTimerId, (UINT)kHoverDwellMs, nullptr);
}

void open_or_focus(int idx, bool from_hover) {
    if (idx < 0 || idx >= (int)g_groups.size()) return;
    if (from_hover && g_open && g_active == idx) return;
    const std::wstring plain = g_groups[idx].plain;
    const int cnt = (int)g_groups[idx].items.size();
    if (!(g_open && g_active == idx)) {
        g_active = idx;
        g_open = true;
        g_panel.hover = -1;
        g_panel.selected = -1;
        g_panel.row0 = 0;
        ensure_tab_visible(idx);
        layout_bar();
        layout_panel_for_active();
    } else {
        g_open = true;
        layout_bar();
        layout_panel_for_active();
    }
    anim_kick();
    apply_window_positions();
    paint_all();
    if (from_hover) {
        g_hover_opened_ms = ::GetTickCount64();
        logf(L"顶栏：悬停页签 %ls → 展开面板（%d 项）", plain.c_str(), cnt);
    } else {
        g_hover_opened_ms = 0;
        logf(L"顶栏：打开页签 %ls（%d 项）", plain.c_str(), cnt);
    }
}

void close_panel() {
    if (!g_open) return;
    g_open = false;
    log_line(L"顶栏：收起面板");
    anim_kick();
    paint_all();
}

void on_tab_click(int idx) {
    if (idx < 0 || idx >= (int)g_groups.size()) return;
    hover_wait_cancel();
    const bool same = (g_open && g_active == idx);
    if (same) {

        const bool just_hovered =
            g_cfg.hover_expand && g_hover_opened_ms != 0 &&
            (::GetTickCount64() - g_hover_opened_ms) < (uint64_t)kClickGraceMs;
        if (just_hovered) return;
        g_open = false;
        g_hover_suppress = idx;
        const std::wstring title = g_groups[idx].plain;
        logf(L"顶栏：收起面板（%ls）", title.c_str());
        anim_kick();
        paint_all();
        return;
    }
    g_hover_suppress = -1;
    open_or_focus(idx, false);
}

void scroll_tabs_by(int delta_px) {
    if (!g_bar.overflow) return;
    const int max_scroll = std::max(0, g_bar.total_w - g_bar.view_w);
    int ns = g_bar.scroll_x + delta_px;
    if (ns < 0) ns = 0;
    if (ns > max_scroll) ns = max_scroll;
    if (ns == g_bar.scroll_x) return;
    g_bar.scroll_x = ns;
    layout_bar();
    paint_all();
}

gd::Canvas* g_cv_bar = nullptr;

gd::Canvas* canvas_for(gd::Canvas*& slot, int w, int h) {

    if (!slot) slot = new gd::Canvas();
    if (slot->w < w || slot->h < h) {
        const int nw = slot->w > w ? slot->w : w;
        const int nh = slot->h > h ? slot->h : h;
        if (!slot->create(nw, nh)) return nullptr;
    }
    return slot;
}

void draw_backdrop(HWND hwnd, gd::Canvas& cv, int radius, BYTE alpha, bool dark) {
    RECT rc{};
    ::GetWindowRect(hwnd, &rc);
    HWND fg = ::GetForegroundWindow();
    RECT fg_rc{};
    if (!fg || !::GetWindowRect(fg, &fg_rc)) fg = nullptr;
    const DWORD ttl = alpha >= 170 ? 30000u : (alpha >= 120 ? 15000u : 5000u);
    struct BackdropKey {
        HWND hwnd = nullptr;
        int w = -1, h = -1, x = -9999, y = -9999, radius = -1;
        int alpha = -1, dark = -1;
        HWND fg = nullptr;
        LONG fgl = 0, fgt = 0, fgr = 0, fgb = 0;
        bool operator==(const BackdropKey& o) const {
            return hwnd == o.hwnd && w == o.w && h == o.h && x == o.x && y == o.y &&
                   radius == o.radius && alpha == o.alpha && dark == o.dark && fg == o.fg &&
                   fgl == o.fgl && fgt == o.fgt && fgr == o.fgr && fgb == o.fgb;
        }
    };
    struct BackdropCache {
        BackdropKey key;
        std::vector<BYTE> buf;
        DWORD stamp = 0;
    };
    static BackdropCache* cache = new BackdropCache();
    const size_t bytes = (size_t)cv.w * cv.h * 4;
    BackdropKey now_key{hwnd, cv.w, cv.h, rc.left, rc.top, radius, (int)alpha, dark ? 1 : 0,
                        fg, fg_rc.left, fg_rc.top, fg_rc.right, fg_rc.bottom};
    const DWORD now = ::GetTickCount();
    if (cache->key == now_key && cache->buf.size() == bytes &&
        (DWORD)(now - cache->stamp) < ttl) {
        memcpy(cv.bits, cache->buf.data(), bytes);
        return;
    }
    gd::capture_blur((BYTE*)cv.bits, cv.w, cv.h, rc.left, rc.top, alpha, dark ? 1 : 0);

    if (radius > 0) {
        HRGN full = ::CreateRectRgn(0, 0, cv.w, cv.h);
        HRGN round = ::CreateRoundRectRgn(0, 0, cv.w + 1, cv.h + 1, radius * 2, radius * 2);
        ::CombineRgn(full, full, round, RGN_DIFF);
        ::SelectClipRgn(cv.dc, full);
        HBRUSH br = ::CreateSolidBrush(RGB(0, 0, 0));
        ::FillRgn(cv.dc, full, br);
        ::DeleteObject(br);
        ::SelectClipRgn(cv.dc, nullptr);
        ::DeleteObject(full);
        ::DeleteObject(round);
    }
    cache->key = now_key;
    cache->buf.assign((const BYTE*)cv.bits, (const BYTE*)cv.bits + bytes);
    cache->stamp = now;
}

void paint_all() {
    if (!g_bar_hwnd || !::IsWindow(g_bar_hwnd) || g_bar.w <= 0) return;
    const int w = g_bar.w;
    const int bh = bar_h();
    const int cur_h = cur_win_h();
    gd::Canvas* cvp = canvas_for(g_cv_bar, w, cur_h);
    if (!cvp) {
        log_line(L"顶栏绘制：画布创建失败");
        return;
    }
    gd::Canvas& cv = *cvp;
    const int rad = std::min(corner_r(), std::min(w, cur_h) / 2);
    const bool dark = !light_theme();
    const BYTE alpha = backdrop_alpha_for(opacity_pct(), 238);
    draw_backdrop(g_bar_hwnd, cv, rad, alpha, dark);
    cv.g->begin_frame();
    gd::UiGfx& g = *cv.g;
    const RECT full{0, 0, w, cur_h};

    gd::fill_round_rect(g, RECT{full.left, full.top, full.right + 1, full.bottom + 1}, (float)rad,
                        cl_deepen());
    gd::stroke_round_rect(g, full, (float)rad, cl_border(), 1.0f);
    if (rad > 3) gd::line(g, rad, 1, w - rad, 1, cl_highlight(), 1.0f);

    if (g_groups.empty()) {
        gd::text(g, L"暂无可整理的桌面项目", RECT{bar_padx(), 0, w - bar_padx(), bh}, font_ui(9),
                 cl_text_dim(), 1, true);
    } else {
        const int top = tab_top();
        const int th = tab_h();
        const int tp = tab_padx();
        const int v_l = g_bar.overflow ? g_bar.view_left : 0;
        const int v_r = g_bar.overflow ? g_bar.view_left + g_bar.view_w : w;

        if (g_bar.overflow) {
            const RECT clip_rc{v_l, top, v_r, top + th};
            gd::set_hard_clip(&clip_rc, 1);
            g.push_clip(clip_rc);
        }
        HFONT lf = font_ui(9);
        for (int i = 0; i < (int)g_groups.size(); ++i) {
            const int x = g_bar.tab_x[i];
            const int tw = g_bar.tab_w[i];
            if (x + tw <= v_l || x >= v_r) continue;
            const RECT rc{x, top, x + tw, top + th};
            const bool active = g_open && g_active == i;
            const bool hot = (g_bar.hover == i) && !active;
            const float rr = (float)S(7);
            if (active)
                gd::fill_round_rect(g, rc, rr, cl_tab_active());
            else if (hot)
                gd::fill_round_rect(g, rc, rr, cl_tab_hover());
            else
                gd::fill_round_rect(g, rc, rr, cl_tab_bg());
            const Gdiplus::Color fg =
                active ? cl_tab_active_fg() : (hot ? cl_text_hi() : cl_text());
            const Group& gr = g_groups[i];
            if (gr.has_icon) {

                const int isz = tab_icon_sz();
                const int ix = x + tp;
                const int iy = top + (th - isz) / 2;
                gd::draw_icon(g, gr.icon_file, RECT{ix, iy, ix + isz, iy + isz});
                gd::text(g, gr.plain, RECT{ix + isz + tab_icon_gap(), top, x + tw - tp, top + th}, lf,
                         fg, 0, true);
            } else {
                gd::text(g, tab_label(gr), RECT{x + tp, top, x + tw - tp, top + th}, lf, fg, 0,
                         true);
            }
        }
        if (g_bar.overflow) {
            g.pop_clip();
            gd::clear_hard_clip();
        }

        if (g_bar.arrow_l.right > g_bar.arrow_l.left) {
            const int max_scroll = std::max(0, g_bar.total_w - g_bar.view_w);
            const bool l_on = g_bar.scroll_x > 0;
            const bool r_on = g_bar.scroll_x < max_scroll;
            auto chevron = [&](const RECT& r, bool left, bool on, bool hot) {
                if (on && hot) gd::fill_round_rect(g, r, (float)S(6), cl_tab_hover());
                const int cx = (r.left + r.right) / 2, cy = (r.top + r.bottom) / 2;
                const int dx = S(2), dy = S(5);
                const int tipx = left ? cx - dx : cx + dx;
                const int backx = left ? cx + dx : cx - dx;
                const Gdiplus::Color col = on ? cl_text() : cl_arrow_off();
                gd::line(g, backx, cy - dy, tipx, cy, col, 2.0f);
                gd::line(g, tipx, cy, backx, cy + dy, col, 2.0f);
            };
            chevron(g_bar.arrow_l, true, l_on, g_bar.hover == -1);
            chevron(g_bar.arrow_r, false, r_on, g_bar.hover == -3);
        }

        if (g_bar.cluster_left > bar_padx()) {
            gd::line(g, g_bar.sep_x, top + S(3), g_bar.sep_x, top + th - S(3), cl_sep(), 1.0f);
            long long total = 0;
            for (auto& gr : g_groups) total += (long long)gr.items.size();
            gd::text(g, L"共 " + itow_(total) + L" 项", g_bar.cnt_rc, font_ui(8), cl_text_dim(), 2,
                     true);
            HFONT bf = font_ui(8);
            auto btn = [&](const RECT& r, const wchar_t* lab, bool hot) {
                gd::fill_round_rect(g, r, (float)S(6), hot ? cl_tab_hover() : cl_tab_bg());
                gd::text(g, lab, r, bf, hot ? cl_text_hi() : cl_text(), 1, true);
            };
            btn(g_bar.btn_refresh, L"刷新", g_bar.hover_btn == 1);
            btn(g_bar.btn_settings, L"设置", g_bar.hover_btn == 2);
        }
    }

    const bool panel_part =
        cur_h > bh && g_active >= 0 && g_active < (int)g_groups.size() && g_panel.h > 0;
    if (panel_part) {
        const Group& gr = g_groups[g_active];

        gd::line(g, bar_padx() + S(2), bh - 1, w - bar_padx() - S(2), bh - 1, cl_sep(), 1.0f);

        const RECT clip_rc{0, bh, w, cur_h};
        gd::set_hard_clip(&clip_rc, 1);
        g.push_clip(clip_rc);

        const int icon = icon_sz();
        HFONT lf = font_ui(label_pt());
        const int lh = label_lh();
        const int cw = card_w();
        const int cr = bar_card_radius();

        if (g_panel_mag.key != g_active || g_panel_mag.count != gr.items.size()) {
            g_panel_mag.reset();
            g_panel_mag.key = g_active;
            g_panel_mag.count = gr.items.size();
        }
        g_panel_mag.zero_targets();
        RECT hov_rc{0, 0, 0, 0};
        if (g_panel.hover >= 0) {
            for (auto& ht : g_panel.hits)
                if (ht.idx == g_panel.hover) {
                    hov_rc = ht.rc;
                    break;
                }
        }
        const int hov_cx = (hov_rc.left + hov_rc.right) / 2;
        const int hov_cy = (hov_rc.top + hov_rc.bottom) / 2;

        for (auto& ht : g_panel.hits) {
            if (ht.idx < 0 || ht.idx >= (int)gr.items.size()) continue;
            if (ht.rc.top >= cur_h) continue;
            const bool hot = (ht.idx == g_panel.hover);
            const bool sel = (ht.idx == g_panel.selected);

            if (sel) {
                gd::fill_round_rect(g, ht.rc, (float)cr, cl_card_sel_fill());
                gd::stroke_round_rect(g, ht.rc, (float)cr, cl_card_sel_edge(), 1.0f);
            } else if (hot) {
                gd::fill_round_rect(g, ht.rc, (float)cr, cl_card_hover());
            }
            const DockItem& it = gr.items[ht.idx];
            const std::wstring src = it.icon_source.empty() ? it.path : it.icon_source;
            const int ix = ht.rc.left + (cw - icon) / 2;
            const int iy = ht.rc.top + S(8);
            RECT irc{ix, iy, ix + icon, iy + icon};

            float add = 0.f;
            if (g_panel.hover >= 0) {
                const float dx = (float)((ht.rc.left + ht.rc.right) / 2 - hov_cx);
                const float dy = (float)((ht.rc.top + ht.rc.bottom) / 2 - hov_cy);
                add = mag_add_for_dist(std::sqrt(dx * dx + dy * dy));
            }
            MagEntry& me = g_panel_mag.slot(ht.idx);
            me.target = add;
            const float cur = me.cur;
            if (cur > 0.002f) {
                int sc = (int)std::lround((float)icon * (1.f + cur));
                if (sc < icon) sc = icon;
                const int sx = ht.rc.left + (cw - sc) / 2;
                const int sy = irc.bottom - sc;
                gd::draw_icon_scaled(g, src, RECT{sx, sy, sx + sc, sy + sc}, icon);
            } else {
                gd::draw_icon(g, src, irc);
            }

            const std::wstring disp = it.display_name.empty() ? it.name : it.display_name;
            auto lines = wrap_lines(lf, disp, cw - S(10), 2);
            const int ty = iy + icon + S(5);
            for (size_t k = 0; k < lines.size() && k < 2; ++k) {
                RECT lr{ht.rc.left + S(5), ty + (int)k * lh, ht.rc.right - S(5),
                        ty + (int)(k + 1) * lh};
                gd::text(g, lines[k], lr, lf, cl_text(), 1, false);
            }
        }

        if (g_panel.has_scroll && g_panel.scroll_track.bottom > g_panel.scroll_track.top) {
            const RECT& t = g_panel.scroll_track;
            const float tr = (float)((t.right - t.left) / 2);
            gd::fill_round_rect(g, t, tr, cl_track());
            const int th = t.bottom - t.top;
            int thumb_h = th * g_panel.visible_rows / std::max(1, g_panel.rows_total);
            if (thumb_h < S(28)) thumb_h = S(28);
            if (thumb_h > th) thumb_h = th;
            const int denom = std::max(1, g_panel.rows_total - g_panel.visible_rows);
            const int ty = t.top + (th - thumb_h) * g_panel.row0 / denom;
            gd::fill_round_rect(g, RECT{t.left, ty, t.right, ty + thumb_h}, tr, cl_thumb());
        }
        g.pop_clip();
        gd::clear_hard_clip();
    } else if (!g_panel_mag.entries.empty() || g_panel_mag.timer_hwnd) {
        mag_set_timer(g_bar_hwnd, false);
        g_panel_mag.reset();
    }

    g.end_frame();
    ::round_corners_alpha(cv.bits, w, cur_h, cv.w, rad);
    if (!gd::present_canvas(g_bar_hwnd, cv, w, cur_h)) gd::present(g_bar_hwnd, w, cur_h, cv.bits);

    mag_set_timer(g_bar_hwnd, panel_part && g_panel_mag.animating());
}

void place_window(HWND h, int x, int y, int w, int hgt) {
    if (!h || !::IsWindow(h)) return;
    POINT pt{x, y};
    if (g_attached) {
        const DeskHost& host = dh_host();
        if (host.defview && ::IsWindow(host.defview))
            ::MapWindowPoints(nullptr, host.defview, &pt, 1);
    }
    ::SetWindowPos(h, nullptr, pt.x, pt.y, w, hgt,
                   SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOOWNERZORDER);
}

void apply_window_positions() {
    ah_sync();
    RECT wa{};
    get_work_area(wa);
    const int bx = wa.left + (wa.right - wa.left - g_bar.w) / 2;
    const int by = g_ah_active ? (int)std::lround(g_ah_y) : (wa.top + S(10));
    if (g_bar_hwnd && ::IsWindow(g_bar_hwnd))
        place_window(g_bar_hwnd, bx, by, g_bar.w, cur_win_h());
}

void stop_all_timers() {
    anim_stop();
    hover_wait_cancel();
    if (g_bar_hwnd && ::IsWindow(g_bar_hwnd)) {
        ::KillTimer(g_bar_hwnd, kCollapseTimerId);
        ::KillTimer(g_bar_hwnd, kAnimTimerId);
        ::KillTimer(g_bar_hwnd, kAhTimerId);
        ::KillTimer(g_bar_hwnd, kAhPollTimerId);
    }
    g_ah_anim = false;
    g_ah_polling = false;
    mag_set_timer(g_bar_hwnd, false);
    g_panel_mag.reset();
}

void sync_visibility() {
    if (!g_bar_hwnd || !::IsWindow(g_bar_hwnd)) return;
    if (g_visible) {
        if (g_vis_h < (float)bar_h()) g_vis_h = (float)bar_h();
        apply_window_positions();
        paint_all();
        ::ShowWindow(g_bar_hwnd, SW_SHOWNA);
        if (g_attached) dh_attach(g_bar_hwnd);
    } else {
        stop_all_timers();
        ::ShowWindow(g_bar_hwnd, SW_HIDE);
    }
    if (g_visible && !g_attached) panels_sync_zorder();
}

void refresh_after_change() {
    ah_sync();
    layout_bar();
    if (g_active >= 0 && g_active < (int)g_groups.size()) {
        ensure_tab_visible(g_active);
        if (g_open || g_vis_h > (float)bar_h() + 0.5f)
            layout_panel_for_active();
        else
            clear_panel_geom();
    } else {
        clear_panel_geom();
        g_open = false;
    }
    if (g_vis_h < (float)bar_h()) g_vis_h = (float)bar_h();
    const float tgt = (float)target_win_h();
    if (g_vis_h > tgt) g_vis_h = tgt;
    apply_window_positions();
    paint_all();
    if (std::fabs(g_vis_h - tgt) > 0.5f) anim_kick();
}

bool is_desktop_window(HWND h) {
    if (!h) return false;
    wchar_t cn[64] = {};
    if (!::GetClassNameW(h, cn, 63)) return false;
    const std::wstring c(cn);
    return c == L"Progman" || c == L"WorkerW" || c == L"SHELLDLL_DefView";
}

bool is_our_window(HWND h) {
    if (h == desk_msg_window()) return true;
    wchar_t cn[64] = {};
    if (!::GetClassNameW(h, cn, 63)) return false;
    const std::wstring c(cn);
    return c == kBarClass || c == L"DeskBoxMsgWnd" || c == L"DeskBoxSettingsWnd";
}

bool zorder_anchor_ok(HWND h) {
    if (!h || !::IsWindow(h) || !::IsWindowVisible(h)) return false;
    if (is_our_window(h)) return false;
    if (is_desktop_window(h)) return false;
    if (::IsIconic(h)) return false;
    if (::GetWindowLongW(h, GWL_EXSTYLE) & WS_EX_TOPMOST) return false;
    wchar_t cn[64] = {};
    ::GetClassNameW(h, cn, 63);
    const std::wstring c(cn);
    if (c == L"Shell_TrayWnd" || c == L"Shell_SecondaryTrayWnd") return false;
    return true;
}

HWND zorder_lowest_anchor() {
    int desk_idx = -1, idx = 0;
    for (HWND h = ::GetTopWindow(nullptr); h && idx < 4000;
         h = ::GetWindow(h, GW_HWNDNEXT), ++idx) {
        if (is_desktop_window(h)) {
            desk_idx = idx;
            break;
        }
    }
    HWND found = nullptr;
    idx = 0;
    for (HWND h = ::GetTopWindow(nullptr); h && idx < 4000;
         h = ::GetWindow(h, GW_HWNDNEXT), ++idx) {
        if (desk_idx >= 0 && idx >= desk_idx) break;
        if (zorder_anchor_ok(h)) found = h;
    }
    return found;
}

bool desktop_covers(HWND win) {
    if (!win || !::IsWindow(win)) return false;
    RECT b{};
    ::GetWindowRect(win, &b);
    HWND h = win;
    int guard = 0;
    while ((h = ::GetWindow(h, GW_HWNDPREV)) != nullptr && guard++ < 500) {
        if (!::IsWindowVisible(h)) continue;
        RECT a{};
        ::GetWindowRect(h, &a);
        const bool ov =
            !(a.right <= b.left || a.left >= b.right || a.bottom <= b.top || a.top >= b.bottom);
        if (!ov) continue;
        return is_desktop_window(h);
    }
    return false;
}

bool any_user_window_shown() {
    struct Ctx {
        DWORD me;
        bool found;
    } c{::GetCurrentProcessId(), false};
    ::EnumWindows(
        [](HWND h, LPARAM lp) -> BOOL {
            auto* c = reinterpret_cast<Ctx*>(lp);
            if (!::IsWindowVisible(h) || ::IsIconic(h)) return TRUE;
            if (is_desktop_window(h)) return TRUE;
            RECT r{};
            ::GetWindowRect(h, &r);
            if (r.right - r.left < 300 || r.bottom - r.top < 200) return TRUE;
            DWORD pid = 0;
            ::GetWindowThreadProcessId(h, &pid);
            if (pid == c->me) return TRUE;
            if (::GetWindowLongW(h, GWL_EXSTYLE) & WS_EX_TOOLWINDOW) return TRUE;
            wchar_t cn[64] = {};
            ::GetClassNameW(h, cn, 63);
            const std::wstring s(cn);
            if (s == L"Shell_TrayWnd" || s == L"Shell_SecondaryTrayWnd" ||
                s == L"NotifyIconOverflowWindow")
                return TRUE;
            c->found = true;
            return FALSE;
        },
        reinterpret_cast<LPARAM>(&c));
    return c.found;
}

bool g_dl_temp_top = false;
bool g_dl_was_covered = false;

void set_panels_topmost(bool on) {
    if (!g_bar_hwnd || !::IsWindow(g_bar_hwnd)) return;
    const HWND after = on ? HWND_TOPMOST : HWND_NOTOPMOST;
    ::SetWindowPos(g_bar_hwnd, after, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
}

enum {
    CMD_OPEN = 1,
    CMD_REVEAL = 2,
    CMD_RESET_CAT = 3,
    CMD_RESCAN = 10,
    CMD_ORGANIZE_OFF = 13,
    CMD_SETTINGS = 14,
    CMD_CLOSE_PANEL = 15,
    CMD_VERSION = 90,
};

std::wstring g_item_path;

void popup_menu_at_cursor(HWND owner, HMENU m) {
    POINT scr{};
    ::GetCursorPos(&scr);
    ::SetForegroundWindow(owner);

    g_menu_open = true;
    hover_wait_cancel();
    if (g_bar_hwnd && ::IsWindow(g_bar_hwnd)) ::KillTimer(g_bar_hwnd, kCollapseTimerId);
    const int cmd = (int)::TrackPopupMenu(m, TPM_RETURNCMD | TPM_RIGHTBUTTON | TPM_NONOTIFY, scr.x,
                                          scr.y, 0, owner, nullptr);
    ::DestroyMenu(m);
    ::PostMessageW(owner, WM_NULL, 0, 0);
    g_menu_open = false;
    if (cmd == 0) {

        if (g_cfg.hover_expand && g_open && !cursor_inside_window()) schedule_collapse();
        return;
    }

    if (cmd >= 100) {
        const size_t ci = (size_t)(cmd - 100);
        if (ci < g_cats.size() && !g_item_path.empty()) {
            panels_engine().set_override(g_item_path, g_cats[ci].id);
            logf(L"手动分组：%ls → %ls", path_base(g_item_path).c_str(), g_cats[ci].id.c_str());
            ::PostMessageW(owner, WM_DESKBOX_RESCAN, 0, 0);
        }
        return;
    }
    switch (cmd) {
        case CMD_OPEN:
            if (!g_item_path.empty()) shell_open(g_item_path);
            break;
        case CMD_REVEAL:
            if (!g_item_path.empty()) shell_reveal_real(g_item_path);
            break;
        case CMD_RESET_CAT:
            if (!g_item_path.empty()) {
                panels_engine().clear_override(g_item_path);
                ::PostMessageW(owner, WM_DESKBOX_RESCAN, 0, 0);
            }
            break;
        case CMD_RESCAN:
            ::PostMessageW(owner, WM_DESKBOX_RESCAN, 0, 0);
            break;
        case CMD_ORGANIZE_OFF:
            ::PostMessageW(owner, WM_DESKBOX_ORGANIZE, 0, 0);
            break;
        case CMD_SETTINGS:
            ::PostMessageW(owner, WM_DESKBOX_OPEN_SETTINGS, 0, 0);
            break;
        case CMD_CLOSE_PANEL:
            close_panel();
            break;
        default:
            break;
    }
    if (g_cfg.hover_expand && g_open && !cursor_inside_window()) schedule_collapse();
}

void item_menu(int idx) {
    if (g_active < 0 || g_active >= (int)g_groups.size()) return;
    const Group& gr = g_groups[g_active];
    if (idx < 0 || idx >= (int)gr.items.size()) return;
    const DockItem& it = gr.items[idx];
    g_item_path = it.path;
    const std::wstring title = it.display_name.empty() ? it.name : it.display_name;

    const bool virtual_item = it.kind == ItemKind::SysIcon;

    HMENU m = ::CreatePopupMenu();
    i18n::menu_add(m, MF_STRING | MF_GRAYED, CMD_VERSION, title.c_str());
    i18n::menu_add(m, MF_SEPARATOR, 0, nullptr);
    i18n::menu_add(m, MF_STRING, CMD_OPEN, L"打开");
    if (!virtual_item) {
        i18n::menu_add(m, MF_STRING, CMD_REVEAL, L"打开文件位置");
        i18n::menu_add(m, MF_SEPARATOR, 0, nullptr);

        HMENU sub = ::CreatePopupMenu();
        for (size_t i = 0; i < g_cats.size(); ++i) {
            const std::wstring lab = g_cats[i].title();
            UINT fl = MF_STRING;
            if (g_cats[i].id == it.category) fl |= MF_CHECKED;
            ::AppendMenuW(sub, fl, 100 + (UINT_PTR)i, lab.c_str());
        }
        i18n::menu_add(m, MF_POPUP, (UINT_PTR)sub, L"移动到分组");
        if (panels_engine().has_override(it.path))
            i18n::menu_add(m, MF_STRING, CMD_RESET_CAT, L"恢复自动分类");
    }
    i18n::menu_add(m, MF_SEPARATOR, 0, nullptr);
    i18n::menu_add(m, MF_STRING, CMD_RESCAN, L"重新扫描桌面");
    i18n::menu_add(m, MF_STRING, CMD_SETTINGS, L"设置…");
    popup_menu_at_cursor(desk_msg_window(), m);
    g_item_path.clear();
}

void bar_menu() {
    HMENU m = ::CreatePopupMenu();
    std::wstring ver = std::wstring(kAppDisplayName) + L" v" + app_version();
    const std::wstring built = app_build_stamp();
    if (!built.empty()) ver += L" \u00b7 构建 " + built;
    i18n::menu_add(m, MF_STRING | MF_GRAYED, CMD_VERSION, ver.c_str());
    i18n::menu_add(m, MF_SEPARATOR, 0, nullptr);
    if (g_open) i18n::menu_add(m, MF_STRING, CMD_CLOSE_PANEL, L"收起面板");
    i18n::menu_add(m, MF_STRING, CMD_RESCAN, L"重新扫描桌面");
    i18n::menu_add(m, MF_STRING, CMD_ORGANIZE_OFF, L"切换到系统桌面（显示桌面图标）");
    i18n::menu_add(m, MF_STRING, CMD_SETTINGS, L"设置…");
    popup_menu_at_cursor(desk_msg_window(), m);
}

void track_leave(HWND hwnd) {
    TRACKMOUSEEVENT tme{};
    tme.cbSize = sizeof(tme);
    tme.dwFlags = TME_LEAVE;
    tme.hwndTrack = hwnd;
    ::TrackMouseEvent(&tme);
}

LRESULT CALLBACK bar_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
        case WM_MOUSEACTIVATE:
            return MA_NOACTIVATE;
        case WM_ERASEBKGND:
            return 1;
        case WM_PAINT: {
            PAINTSTRUCT ps{};
            ::BeginPaint(hwnd, &ps);
            ::EndPaint(hwnd, &ps);
            return 0;
        }
        case WM_MOUSEMOVE: {
            const POINT pt{GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
            bool dirty = false;
            if (pt.y < bar_h()) {
                const int hv = bar_hover_at(pt);
                const int hb = bar_btn_at(pt);
                if (hv != g_bar.hover || hb != g_bar.hover_btn) {
                    g_bar.hover = hv;
                    g_bar.hover_btn = hb;
                    dirty = true;
                }
                if (g_panel.hover != -1) {
                    g_panel.hover = -1;
                    dirty = true;
                }
            } else {
                const int hit = panel_item_at(pt);
                if (g_bar.hover != -2 || g_bar.hover_btn != 0) {
                    g_bar.hover = -2;
                    g_bar.hover_btn = 0;
                    dirty = true;
                }
                if (hit != g_panel.hover) {
                    g_panel.hover = hit;
                    dirty = true;
                }
            }
            if (dirty) paint_all();
            hover_on_move(pt);
            track_leave(hwnd);
            return 0;
        }
        case WM_MOUSELEAVE: {

            if (cursor_inside_window()) return 0;
            hover_wait_cancel();
            g_hover_suppress = -1;
            bool dirty = false;
            if (g_bar.hover != -2 || g_bar.hover_btn != 0) {
                g_bar.hover = -2;
                g_bar.hover_btn = 0;
                dirty = true;
            }
            if (g_panel.hover != -1) {
                g_panel.hover = -1;
                dirty = true;
            }
            if (dirty) paint_all();
            schedule_collapse();
            return 0;
        }
        case WM_LBUTTONDOWN: {
            const POINT pt{GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
            if (pt.y < bar_h()) {
                const int hb = bar_btn_at(pt);
                if (hb == 1) {
                    ::PostMessageW(desk_msg_window(), WM_DESKBOX_RESCAN, 0, 0);
                    log_line(L"顶栏：点击「刷新」→ 重新扫描桌面");
                    return 0;
                }
                if (hb == 2) {
                    ::PostMessageW(desk_msg_window(), WM_DESKBOX_OPEN_SETTINGS, 0, 0);
                    return 0;
                }
                if (g_bar.overflow && in_rc(g_bar.arrow_l, pt)) {
                    scroll_tabs_by(-S(120));
                    return 0;
                }
                if (g_bar.overflow && in_rc(g_bar.arrow_r, pt)) {
                    scroll_tabs_by(S(120));
                    return 0;
                }
                const int idx = tab_at(pt);
                if (idx >= 0) on_tab_click(idx);
                return 0;
            }
            const int hit = panel_item_at(pt);

            if (g_cfg.open_mode == 1 && hit >= 0 && g_active >= 0 &&
                g_active < (int)g_groups.size() &&
                hit < (int)g_groups[g_active].items.size()) {
                if (hit != g_panel.selected) {
                    g_panel.selected = hit;
                    paint_all();
                }
                const DockItem& it = g_groups[g_active].items[hit];
                logf(L"打开条目：%ls", it.path.c_str());
                shell_open(it.path);
                return 0;
            }
            if (hit != g_panel.selected) {
                g_panel.selected = hit;
                paint_all();
            }
            return 0;
        }
        case WM_LBUTTONDBLCLK: {
            const POINT pt{GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
            if (pt.y < bar_h()) return 0;
            if (g_cfg.open_mode == 1) return 0;
            const int hit = panel_item_at(pt);
            if (hit >= 0 && g_active >= 0 && g_active < (int)g_groups.size() &&
                hit < (int)g_groups[g_active].items.size()) {
                const DockItem& it = g_groups[g_active].items[hit];
                logf(L"打开条目：%ls", it.path.c_str());
                shell_open(it.path);
            }
            return 0;
        }
        case WM_MOUSEWHEEL: {
            POINT pt{GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
            ::ScreenToClient(hwnd, &pt);
            const int delta = GET_WHEEL_DELTA_WPARAM(wp);
            int step = delta / WHEEL_DELTA;
            if (step == 0) step = delta > 0 ? 1 : -1;
            if (pt.y >= bar_h() && g_open && g_panel.has_scroll) {
                const int max_row0 = std::max(0, g_panel.rows_total - g_panel.visible_rows);
                int nr = g_panel.row0 - step;
                if (nr < 0) nr = 0;
                if (nr > max_row0) nr = max_row0;
                if (nr != g_panel.row0) {
                    g_panel.row0 = nr;
                    g_panel.hover = -1;
                    layout_panel_for_active();
                    paint_all();
                }
                return 0;
            }
            if (!g_bar.overflow) return 0;
            scroll_tabs_by(-step * S(90));
            return 0;
        }
        case WM_RBUTTONUP: {
            const POINT pt{GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
            if (pt.y >= bar_h()) {
                const int hit = panel_item_at(pt);
                if (hit >= 0) {
                    item_menu(hit);
                    return 0;
                }
            }
            bar_menu();
            return 0;
        }
        case WM_TIMER:
            if (wp == kMagTimerId) {
                const uint64_t now = ::GetTickCount64();
                const float dt = (float)(now - g_panel_mag.last_ms) / 1000.f;
                g_panel_mag.last_ms = now;
                mag_step(dt);
                paint_all();
                return 0;
            }
            if (wp == kAnimTimerId) {
                anim_step();
                return 0;
            }
            if (wp == kHoverTimerId) {
                ::KillTimer(hwnd, kHoverTimerId);
                g_hover_waiting = false;
                const int cand = g_hover_cand;
                g_hover_cand = -2;
                if (g_cfg.hover_expand && cand >= 0 && cand < (int)g_groups.size() &&
                    cand != g_hover_suppress && !(g_open && g_active == cand) &&
                    cursor_inside_window()) {
                    open_or_focus(cand, true);
                }
                return 0;
            }
            if (wp == kCollapseTimerId) {
                ::KillTimer(hwnd, kCollapseTimerId);
                if (!g_cfg.hover_expand || !g_open || g_menu_open) return 0;
                if (cursor_inside_window()) return 0;
                const std::wstring title =
                    (g_active >= 0 && g_active < (int)g_groups.size()) ? g_groups[g_active].plain
                                                                       : L"";
                g_open = false;
                logf(L"顶栏：鼠标移开 → 收起面板（%ls）", title.c_str());
                anim_kick();
                paint_all();
                return 0;
            }
            if (wp == kAhTimerId) {
                ah_step();
                return 0;
            }
            if (wp == kAhPollTimerId) {
                ah_poll();
                return 0;
            }
            break;
        default:
            break;
    }
    return ::DefWindowProcW(hwnd, msg, wp, lp);
}

bool our_window(HWND h) {
    return h && ::IsWindow(h) && ::GetWindowLongPtrW(h, GWLP_USERDATA) == kWinMagic;
}

void ensure_windows() {
    if (!our_window(g_bar_hwnd)) {

        g_bar_hwnd = ::CreateWindowExW(
            gpu::window_ex_style() | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, kBarClass, L"",
            WS_POPUP, 0, 0, 10, 10, nullptr, nullptr, g_inst, nullptr);
        if (g_bar_hwnd) {
            ::SetWindowLongPtrW(g_bar_hwnd, GWLP_USERDATA, kWinMagic);
            gpu::attach(g_bar_hwnd);
        } else {
            log_line(L"顶栏窗口创建失败");
        }
    }
}

}

void panels_init() {
    if (g_inited) return;
    g_inst = ::GetModuleHandleW(nullptr);
    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.style = CS_DBLCLKS;
    wc.lpfnWndProc = bar_proc;
    wc.hInstance = g_inst;
    wc.hCursor = ::LoadCursorW(nullptr, IDC_ARROW);
    wc.lpszClassName = kBarClass;
    ::RegisterClassExW(&wc);

    g_cats = load_categories();
    g_engine = std::make_unique<RulesEngine>(g_cats);
    log_line(dh_describe());
    g_inited = true;
}

void panels_reload_categories() {
    panels_init();
    g_cats = load_categories();
    g_engine = std::make_unique<RulesEngine>(g_cats);
    logf(L"分类重载：%d 个（%ls）", (int)g_cats.size(),
         [&]() {
             std::wstring s;
             for (size_t i = 0; i < g_cats.size(); ++i) {
                 if (i) s += L"、";
                 s += g_cats[i].id;
                 if (g_cats[i].hidden) s += L"(隐藏)";
             }
             return s;
         }()
             .c_str());
}

RulesEngine& panels_engine() {
    panels_init();
    return *g_engine;
}

void panels_rebuild(std::vector<DockItem> items) {
    panels_init();

    std::map<std::wstring, std::vector<DockItem>> by_cid;

    g_unknown.clear();
    g_ai_stats = PanelAiStats{};
    g_ai_stats.total = (int)items.size();
    for (auto& it : items) {
        std::wstring cid = it.category.empty() ? L"other" : it.category;
        if (!g_engine->has_category(cid)) {
            cid = L"other";
            it.category = cid;
        }
        if (cid == L"other") {
            ++g_ai_stats.other;
            PanelUnknown u;
            u.path = it.path;
            u.name = it.display_name.empty() ? it.name : it.display_name;
            u.target = it.target;
            u.vendor = !it.company.empty() ? it.company : it.product;
            u.icon_source = it.icon_source;
            u.cat_id = cid;
            if (const Category* cc = g_engine->category(cid)) u.cat_title = cc->title();
            if (u.cat_title.empty()) u.cat_title = cid;
            g_unknown.push_back(std::move(u));
        }
        if (it.match_reason == L"AI 归类") ++g_ai_stats.ai_classified;
        by_cid[cid].push_back(it);
    }
    auto sort_items = [](std::vector<DockItem>& v) {
        if (g_cfg.sort_by == 1) {
            auto mt = [](const DockItem& it) -> unsigned long long {
                WIN32_FILE_ATTRIBUTE_DATA d{};
                if (!::GetFileAttributesExW(it.path.c_str(), GetFileExInfoStandard, &d)) return 0;
                return ((unsigned long long)d.ftLastWriteTime.dwHighDateTime << 32) |
                       d.ftLastWriteTime.dwLowDateTime;
            };
            std::stable_sort(v.begin(), v.end(), [&](const DockItem& a, const DockItem& b) {
                const unsigned long long ma = mt(a), mb = mt(b);
                if (ma != mb) return ma > mb;
                return lower_w(a.name) < lower_w(b.name);
            });
        } else if (g_cfg.sort_by == 2) {
            std::stable_sort(v.begin(), v.end(), [](const DockItem& a, const DockItem& b) {
                const std::wstring ea = a.ext(), eb = b.ext();
                if (ea != eb) return ea < eb;
                return lower_w(a.name) < lower_w(b.name);
            });
        } else {
            std::stable_sort(v.begin(), v.end(), [](const DockItem& a, const DockItem& b) {
                return lower_w(a.name) < lower_w(b.name);
            });
        }
    };

    std::vector<Group> groups;
    for (auto& c : g_cats) {

        if (c.hidden) continue;
        auto f = by_cid.find(c.id);
        if (f == by_cid.end() || f->second.empty()) continue;

        const bool virtual_items = f->second[0].kind == ItemKind::SysIcon;
        if (!virtual_items) sort_items(f->second);
        Group gr;
        gr.cid = c.id;
        gr.title = c.title();
        gr.plain = plain_of(c);
        gr.icon_file = cat_icon_path(c.icon_file);
        gr.has_icon = !gr.icon_file.empty() && path_exists(gr.icon_file);
        gr.items = std::move(f->second);
        groups.push_back(std::move(gr));
    }

    const std::wstring old_cid =
        (g_active >= 0 && g_active < (int)g_groups.size()) ? g_groups[g_active].cid : L"";
    g_groups = std::move(groups);
    g_active = -1;
    for (int i = 0; i < (int)g_groups.size(); ++i) {
        if (g_groups[i].cid == old_cid) {
            g_active = i;
            break;
        }
    }
    if (g_active < 0) g_open = false;
    if (g_bar.hover >= (int)g_groups.size()) g_bar.hover = -2;
    g_bar.hover_btn = 0;
    g_panel.hover = -1;
    g_panel.selected = -1;
    if (g_active < 0) g_panel.row0 = 0;
    hover_wait_cancel();
    g_hover_suppress = -1;

    ensure_windows();
    g_attached = dh_available();
    bool did_attach = false;
    if (g_attached && g_bar_hwnd && !dh_is_attached(g_bar_hwnd) && dh_attach(g_bar_hwnd))
        did_attach = true;
    if (did_attach && !g_logged_attach) {
        g_logged_attach = true;
        log_line(L"整理栏已挂载桌面层（Win+D / 显示桌面原生同步）");
    }

    if (g_vis_h < (float)bar_h()) g_vis_h = (float)bar_h();
    refresh_after_change();
    sync_visibility();
    if (g_attached && g_visible && g_bar_hwnd && ::IsWindow(g_bar_hwnd)) dh_attach(g_bar_hwnd);
    if (!g_attached) panels_sync_zorder();
}

void panels_destroy_all() {
    stop_all_timers();
    if (g_bar_hwnd && ::IsWindow(g_bar_hwnd)) {
        ::SetWindowLongPtrW(g_bar_hwnd, GWLP_USERDATA, 0);
        gpu::detach(g_bar_hwnd);
        ::DestroyWindow(g_bar_hwnd);
    }
    g_bar_hwnd = nullptr;
    g_groups.clear();
    g_unknown.clear();
    g_ai_stats = PanelAiStats{};
    g_active = -1;
    g_open = false;
    g_attached = false;
    g_logged_attach = false;
    g_vis_h = 0.f;
    g_anim_running = false;
    g_hover_cand = -2;
    g_hover_waiting = false;
    g_hover_suppress = -1;
    g_hover_opened_ms = 0;
    g_menu_open = false;
    g_ah_active = false;
    g_ah_hidden = false;
    g_ah_anim = false;
    g_ah_polling = false;
    g_ah_y = 0.f;
    g_ah_target = 0.f;
    g_ah_leave_ms = 0;
    g_bar = BarState{};
    g_panel = PanelState{};
    g_last_pgeo.clear();
}

void panels_set_visible(bool vis) {
    g_visible = vis;
    if (!vis) {

        g_open = false;
        stop_all_timers();
        g_vis_h = (float)bar_h();
        g_panel.hover = -1;
        g_panel.selected = -1;
        g_panel.row0 = 0;
        clear_panel_geom();
        g_last_pgeo.clear();
        g_hover_cand = -2;
        g_hover_suppress = -1;
        g_hover_opened_ms = 0;
    }
    sync_visibility();
}

bool panels_visible() { return g_visible; }
bool panels_attached() { return g_attached; }

void panels_repaint_desktop_under_bar() {
    if (!g_attached) return;
    if (!g_bar_hwnd || !::IsWindow(g_bar_hwnd)) return;
    const DeskHost& host = dh_host();
    HWND dv = host.defview;
    if (!dv || !::IsWindow(dv)) return;
    RECT wr{};
    if (!::GetWindowRect(g_bar_hwnd, &wr)) return;
    if (wr.right <= wr.left || wr.bottom <= wr.top) return;
    const bool was_vis = ::IsWindowVisible(g_bar_hwnd) != FALSE;

    if (was_vis) ::ShowWindow(g_bar_hwnd, SW_HIDE);
    RECT r = wr;
    ::MapWindowPoints(nullptr, dv, reinterpret_cast<POINT*>(&r), 2);
    ::RedrawWindow(dv, &r, nullptr,
                   RDW_INVALIDATE | RDW_ERASE | RDW_UPDATENOW | RDW_ALLCHILDREN);
    if (HWND par = ::GetParent(dv)) {
        RECT r2 = wr;
        ::MapWindowPoints(nullptr, par, reinterpret_cast<POINT*>(&r2), 2);
        ::RedrawWindow(par, &r2, nullptr, RDW_INVALIDATE | RDW_ERASE | RDW_UPDATENOW);
    }
    if (was_vis) {
        ::ShowWindow(g_bar_hwnd, SW_SHOWNA);
        paint_all();
    }
}

void panels_apply_appearance() {
    hover_wait_cancel();
    refresh_after_change();
}

void panels_reset_layout() {
    g_cfg.panel_pos.clear();
    g_cfg.collapsed.clear();
    desk_cfg_save();
    hover_wait_cancel();
    if (g_bar_hwnd && ::IsWindow(g_bar_hwnd)) {
        ::KillTimer(g_bar_hwnd, kCollapseTimerId);
        ::KillTimer(g_bar_hwnd, kAnimTimerId);
    }
    g_anim_running = false;
    g_open = false;
    g_vis_h = (float)bar_h();
    g_bar.scroll_x = 0;
    g_bar.hover = -2;
    g_bar.hover_btn = 0;
    g_panel.hover = -1;
    g_panel.selected = -1;
    g_panel.row0 = 0;
    g_hover_cand = -2;
    g_hover_suppress = -1;
    g_hover_opened_ms = 0;
    layout_bar();
    clear_panel_geom();
    g_last_pgeo.clear();
    apply_window_positions();
    paint_all();
    log_line(L"已重置整理栏布局（收起面板）");
}

void panels_sync_zorder() {
    if (g_attached) return;
    if (!g_bar_hwnd || !::IsWindow(g_bar_hwnd)) return;
    if (g_cfg.topmost) {
        ::SetWindowPos(g_bar_hwnd, HWND_TOPMOST, 0, 0, 0, 0,
                       SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
        return;
    }
    ::SetWindowPos(g_bar_hwnd, HWND_NOTOPMOST, 0, 0, 0, 0,
                   SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    HWND anchor = zorder_lowest_anchor();
    ::SetWindowPos(g_bar_hwnd, anchor ? anchor : HWND_TOP, 0, 0, 0, 0,
                   SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
}

void panels_sync_desktop_layer() {
    if (g_attached) return;
    if (!g_bar_hwnd || !::IsWindow(g_bar_hwnd)) return;
    if (g_cfg.topmost) {
        g_dl_temp_top = false;
        return;
    }
    const bool desktop_mode = is_desktop_window(::GetForegroundWindow()) || !any_user_window_shown();
    if (!desktop_mode) {
        g_dl_was_covered = false;
        if (g_dl_temp_top) {
            set_panels_topmost(false);
            g_dl_temp_top = false;
            panels_sync_zorder();
            log_line(L"显示桌面守护：回到普通使用 → 整理栏恢复为非置顶");
        }
        return;
    }
    HWND probe = g_bar_hwnd;
    if (!probe) return;
    if (!g_dl_temp_top) {
        if (desktop_covers(probe) || !any_user_window_shown()) {
            set_panels_topmost(true);
            g_dl_temp_top = true;
            g_dl_was_covered = true;
            log_line(L"显示桌面守护：进入「看桌面」→ 整理栏临时置顶");
        }
        return;
    }
    const bool covered = desktop_covers(probe);
    if (covered) set_panels_topmost(true);
    g_dl_was_covered = covered;
}

std::vector<std::wstring> panels_all_paths() {
    std::vector<std::wstring> out;
    for (auto& gr : g_groups)
        for (auto& it : gr.items) out.push_back(it.path);
    return out;
}

int panels_count() { return (int)g_groups.size(); }

std::vector<PanelUnknown> panels_unknown_items(bool only_unasked) {
    panels_init();
    std::vector<PanelUnknown> out;
    out.reserve(g_unknown.size());
    for (auto& u : g_unknown) {

        if (only_unasked && g_engine->has_ai_entry(u.path)) continue;
        out.push_back(u);
    }
    return out;
}

PanelAiStats panels_ai_stats() { return g_ai_stats; }
