#include <windows.h>
#include <windowsx.h>
#include <commdlg.h>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <string>
#include <vector>

#include "ai.h"
#include "core.h"
#include "panels.h"
#include "settings.h"
#include "sys.h"
#include "ui.h"
#include "version.h"

namespace {

const wchar_t* kSetClass = L"DeskBoxSettingsWnd";
const wchar_t* kRunKey = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
const wchar_t* kRunValue = L"DeskBox";

HWND g_hwnd = nullptr;

int S(int v) { return (int)std::lround(v * g_scale * ui_font_scale() / 100.0); }

struct Skin {
    Gdiplus::Color bg, border, text, dim, accent, accent_hover, track, knob, knob_edge;
    Gdiplus::Color row_hover, seg_bg, seg_border, btn_bg, btn_hover, btn_border, sep, hint;
};

Skin skin() {
    if (desk_cfg().theme == 1) {
        Skin s;
        s.bg = Gdiplus::Color(255, 247, 249, 253);
        s.border = Gdiplus::Color(40, 20, 24, 34);
        s.text = Gdiplus::Color(255, 24, 28, 38);
        s.dim = Gdiplus::Color(255, 108, 116, 130);
        s.accent = Gdiplus::Color(255, 61, 125, 255);
        s.accent_hover = Gdiplus::Color(255, 76, 138, 255);
        s.track = Gdiplus::Color(34, 0, 0, 0);
        s.knob = Gdiplus::Color(255, 255, 255, 255);
        s.knob_edge = Gdiplus::Color(46, 0, 0, 0);
        s.row_hover = Gdiplus::Color(14, 0, 0, 0);
        s.seg_bg = Gdiplus::Color(22, 0, 0, 0);
        s.seg_border = Gdiplus::Color(30, 0, 0, 0);
        s.btn_bg = Gdiplus::Color(18, 0, 0, 0);
        s.btn_hover = Gdiplus::Color(34, 0, 0, 0);
        s.btn_border = Gdiplus::Color(38, 0, 0, 0);
        s.sep = Gdiplus::Color(22, 0, 0, 0);
        s.hint = Gdiplus::Color(255, 128, 136, 150);
        return s;
    }
    Skin s;
    s.bg = Gdiplus::Color(255, 24, 27, 36);
    s.border = Gdiplus::Color(40, 255, 255, 255);
    s.text = Gdiplus::Color(255, 245, 247, 252);
    s.dim = Gdiplus::Color(255, 154, 164, 178);
    s.accent = Gdiplus::Color(255, 61, 125, 255);
    s.accent_hover = Gdiplus::Color(255, 76, 138, 255);
    s.track = Gdiplus::Color(56, 255, 255, 255);
    s.knob = Gdiplus::Color(255, 250, 250, 252);
    s.knob_edge = Gdiplus::Color(40, 0, 0, 0);
    s.row_hover = Gdiplus::Color(16, 255, 255, 255);
    s.seg_bg = Gdiplus::Color(28, 255, 255, 255);
    s.seg_border = Gdiplus::Color(24, 255, 255, 255);
    s.btn_bg = Gdiplus::Color(24, 255, 255, 255);
    s.btn_hover = Gdiplus::Color(46, 255, 255, 255);
    s.btn_border = Gdiplus::Color(48, 255, 255, 255);
    s.sep = Gdiplus::Color(26, 255, 255, 255);
    s.hint = Gdiplus::Color(255, 128, 136, 150);
    return s;
}

enum {
    ID_NONE = 0,
    ID_TITLE = 100,
    ID_CLOSE = 1,
    ID_ORGANIZE = 2,
    ID_HOTKEY = 3,
    ID_AUTOSTART = 4,
    ID_HOVER_EXPAND = 5,
    ID_BAR_AUTOHIDE = 6,
    ID_SYS_ICONS_IN_BAR = 7,
    ID_ICON = 10,
    ID_OPACITY = 11,
    ID_COLS = 12,
    ID_ROWS = 13,
    ID_COLLAPSE_MS = 14,
    ID_OPEN_0 = 25,
    ID_OPEN_1 = 26,
    ID_THEME_0 = 20,
    ID_THEME_1 = 21,
    ID_SORT_0 = 22,
    ID_SORT_1 = 23,
    ID_SORT_2 = 24,
    ID_RESET = 30,
    ID_RESCAN = 31,
    ID_DONE = 32,

    ID_TAB_0 = 40,
    ID_TAB_1 = 41,
    ID_TAB_2 = 42,

    ID_AI_ENABLED = 50,
    ID_AI_AUTO = 51,
    ID_AI_SSL = 52,
    ID_AI_BASE = 60,
    ID_AI_KEY = 61,
    ID_AI_MODEL = 62,
    ID_AI_KEY_EYE = 63,
    ID_AI_TEST = 70,
    ID_AI_RUN = 71,
    ID_AI_FETCH = 72,

    ID_CAT_NAME = 80,
    ID_CAT_EMOJI = 81,
    ID_CAT_PICK = 82,
    ID_CAT_CLEAR_ICON = 83,
    ID_CAT_ADD = 84,

    ID_CAT_ACTION_BASE = 6000,
};

struct Tab {
    int id = 0;
    RECT rc{};
    std::wstring label;
};

struct InputRow {
    int id = 0;
    RECT label{};
    RECT box{};
    std::wstring name;
    std::wstring placeholder;
    bool password = false;
};

struct Seg {
    int id = 0;
    RECT rc{};
};

struct ToggleRow {
    int id = 0;
    RECT row{};
    std::wstring label;
};

struct SliderRow {
    int id = 0;
    RECT label{};
    RECT track{};
    RECT val{};
    int vmin = 0, vmax = 100;
    int step = 1;
    std::wstring name;
};

struct SegRow {
    RECT label{};
    std::vector<Seg> segs;
};

struct BtnRow {
    int id = 0;
    RECT rc{};
    std::wstring label;
    bool primary = false;
};

struct CatRow {
    int idx = -1;
    RECT rc{};
    RECT ico{};
    RECT name{};
    RECT btn_up{};
    RECT btn_down{};
    RECT btn_hide{};
    RECT btn_del{};
};

struct Layout {
    int w = 0, h = 0;
    RECT title_bar{};
    RECT close_btn{};
    RECT ver_badge{};
    RECT key_eye{};
    RECT hint{};
    RECT sep_bottom{};
    RECT ai_status{};
    RECT ai_list_label{};
    RECT ai_list{};
    RECT sec_interact{};

    RECT cat_hint{};
    RECT cat_list{};
    RECT cat_form_hint{};
    RECT cat_preview{};
    std::vector<CatRow> cat_rows;
    std::vector<Tab> tabs;
    std::vector<ToggleRow> toggles;
    std::vector<SliderRow> sliders;
    std::vector<SegRow> segrows;
    std::vector<InputRow> inputs;
    std::vector<BtnRow> btns;
};

Layout g_lay;
int g_hover = 0;
int g_drag = 0;
int g_press = 0;
bool g_dirty = false;
bool g_tracking = false;

int g_tab = 0;
int g_focus_id = 0;
bool g_ai_key_show = false;
size_t g_caret = 0;

size_t g_sel_anchor = 0;
bool g_sel_on = false;
size_t g_view = 0;
bool g_sel_drag = false;
std::wstring g_ai_test_report;
std::wstring g_last_snap;
const UINT_PTR kSetTimer = 1;
const UINT kSetTimerMs = 200;

std::vector<PanelUnknown> g_unk_list;
int g_unk_scroll = 0;
int g_unk_hover = -1;
const int kUnkRows = 4;

std::vector<unsigned char> g_unk_icon;

std::vector<std::wstring> g_models;
bool g_models_open = false;
int g_models_scroll = 0;
int g_models_hover = -1;
const int kModelRows = 6;

std::vector<Category> g_cat_list;
int g_cat_sel = -1;
int g_cat_scroll = 0;
int g_cat_confirm_del = -1;
std::wstring g_cat_orig_name;
std::wstring g_cat_orig_emoji;
const int kCatRows = 7;

inline int cat_action_id(int idx, int act) { return ID_CAT_ACTION_BASE + idx * 8 + act; }
inline int cat_action_idx(int id) { return (id - ID_CAT_ACTION_BASE) / 8; }
inline int cat_action_act(int id) { return (id - ID_CAT_ACTION_BASE) % 8; }

std::wstring cat_icon_dir() { return path_join(data_root(), L"cat_icons"); }

void clamp_cat_scroll() {
    const int n = (int)g_cat_list.size();
    const int maxs = n > kCatRows ? n - kCatRows : 0;
    if (g_cat_scroll > maxs) g_cat_scroll = maxs;
    if (g_cat_scroll < 0) g_cat_scroll = 0;
}

void cat_ensure_visible(int idx) {
    if (idx < 0) return;
    if (idx < g_cat_scroll) g_cat_scroll = idx;
    if (idx >= g_cat_scroll + kCatRows) g_cat_scroll = idx - kCatRows + 1;
    clamp_cat_scroll();
}

const InputRow* find_input(int id) {
    for (const auto& in : g_lay.inputs)
        if (in.id == id) return &in;
    return nullptr;
}

void clamp_unk_scroll() {
    const int maxs = (int)g_unk_list.size() > kUnkRows ? (int)g_unk_list.size() - kUnkRows : 0;
    if (g_unk_scroll > maxs) g_unk_scroll = maxs;
    if (g_unk_scroll < 0) g_unk_scroll = 0;
}

void clamp_models_scroll() {
    const int maxs = (int)g_models.size() > kModelRows ? (int)g_models.size() - kModelRows : 0;
    if (g_models_scroll > maxs) g_models_scroll = maxs;
    if (g_models_scroll < 0) g_models_scroll = 0;
}

RECT models_drop_rect() {
    const InputRow* m = find_input(ID_AI_MODEL);
    if (!m || g_models.empty()) return RECT{0, 0, 0, 0};
    const int n = (int)g_models.size() < kModelRows ? (int)g_models.size() : kModelRows;
    const int pad = S(3), rh = S(30);
    return RECT{m->box.left, m->box.bottom + S(2), g_lay.w - S(22),
                m->box.bottom + S(2) + 2 * pad + n * rh};
}

int models_drop_index(POINT pt) {
    if (!g_models_open || g_models.empty()) return -1;
    const RECT dr = models_drop_rect();
    if (!in_rect(dr, pt)) return -1;
    const int idx = (pt.y - dr.top - S(3)) / S(30) + g_models_scroll;
    if (idx < 0 || idx >= (int)g_models.size()) return -1;
    return idx;
}

int unknown_row_index(POINT pt) {
    if (g_tab != 1 || g_unk_list.empty() || !in_rect(g_lay.ai_list, pt)) return -1;
    const int y = pt.y - g_lay.ai_list.top - S(4);
    const int k = y / S(42);
    if (k < 0 || k >= kUnkRows) return -1;
    const int idx = g_unk_scroll + k;
    return (idx >= 0 && idx < (int)g_unk_list.size()) ? idx : -1;
}

std::wstring unknown_cats_summary() {
    std::vector<std::pair<std::wstring, int>> acc;
    for (const auto& u : g_unk_list) {
        const std::wstring t = !u.cat_title.empty() ? u.cat_title : (u.cat_id.empty() ? L"其他" : u.cat_id);
        bool hit = false;
        for (auto& p : acc)
            if (p.first == t) { ++p.second; hit = true; break; }
        if (!hit) acc.push_back(std::make_pair(t, 1));
    }
    std::wstring s;
    for (const auto& p : acc) {
        if (!s.empty()) s += L"、";
        s += p.first + L" " + itow_((long long)p.second);
    }
    return s.empty() ? L"无" : s;
}

void log_unknown_list() {
    logf(L"设置：未识别条目列表 %d 个（栏目：%ls）", (int)g_unk_list.size(), unknown_cats_summary().c_str());
}

int slider_value(int id) {
    const DeskConfig& c = desk_cfg();
    switch (id) {
        case ID_ICON: return c.icon_size;
        case ID_OPACITY: return c.opacity;
        case ID_COLS: return c.max_cols;
        case ID_ROWS: return c.max_rows;
        case ID_COLLAPSE_MS: return c.auto_collapse_ms;
        default: return 0;
    }
}

std::wstring slider_text(int id, int v) {
    switch (id) {
        case ID_ICON: return itow_(v) + L" px";
        case ID_OPACITY: return itow_(v) + L"%";
        case ID_COLS: return itow_(v) + L" 列";
        case ID_ROWS: return itow_(v) + L" 行";
        case ID_COLLAPSE_MS: return v <= 0 ? std::wstring(L"立即") : (itow_(v) + L" ms");
        default: return itow_(v);
    }
}

bool toggle_state(int id) {
    const DeskConfig& c = desk_cfg();
    switch (id) {
        case ID_ORGANIZE: return c.organize_mode;
        case ID_HOTKEY: return c.hotkey_enabled;
        case ID_AUTOSTART: return c.auto_start;
        case ID_HOVER_EXPAND: return c.hover_expand;
        case ID_BAR_AUTOHIDE: return c.bar_autohide;
        case ID_SYS_ICONS_IN_BAR: return c.sys_icons_in_bar;
        case ID_AI_ENABLED: return c.ai_enabled;
        case ID_AI_AUTO: return c.ai_auto;
        case ID_AI_SSL: return c.ai_skip_ssl;
        default: return false;
    }
}

std::wstring* input_ref(int id) {
    DeskConfig& c = desk_cfg();
    switch (id) {
        case ID_AI_BASE: return &c.ai_api_base;
        case ID_AI_KEY: return &c.ai_api_key;
        case ID_AI_MODEL: return &c.ai_model;
        case ID_CAT_NAME:
            if (g_tab == 2 && g_cat_sel >= 0 && g_cat_sel < (int)g_cat_list.size())
                return &g_cat_list[(size_t)g_cat_sel].label_zh;
            return nullptr;
        case ID_CAT_EMOJI:
            if (g_tab == 2 && g_cat_sel >= 0 && g_cat_sel < (int)g_cat_list.size())
                return &g_cat_list[(size_t)g_cat_sel].emoji;
            return nullptr;
        default: return nullptr;
    }
}

bool is_input_id(int id) {
    return id == ID_AI_BASE || id == ID_AI_KEY || id == ID_AI_MODEL || id == ID_CAT_NAME ||
           id == ID_CAT_EMOJI;
}

void log_input_commit(int id) {
    const DeskConfig& c = desk_cfg();
    switch (id) {
        case ID_AI_BASE:
            logf(L"设置：AI 接口地址 = %ls", c.ai_api_base.c_str());
            break;
        case ID_AI_KEY:
            logf(L"设置：AI 密钥 = %ls（%d 位，内容不写日志）",
                 c.ai_api_key.empty() ? L"未填写" : L"已填写", (int)c.ai_api_key.size());
            break;
        case ID_AI_MODEL:
            logf(L"设置：AI 模型 = %ls", c.ai_model.c_str());
            break;
        default:
            break;
    }
}

void cat_commit_input(int id) {
    if (g_tab != 2 || g_cat_sel < 0 || g_cat_sel >= (int)g_cat_list.size()) return;
    Category& c = g_cat_list[(size_t)g_cat_sel];
    if (id == ID_CAT_NAME) {
        std::wstring v = trim_w(c.label_zh);
        if (v.empty()) v = g_cat_orig_name;
        if (v.empty()) v = c.id;
        if (v == g_cat_orig_name) {
            c.label_zh = v;
            return;
        }
        c.label_zh = v;
        c.label_en.clear();
        save_categories(g_cat_list);
        panels_reload_categories();
        ::PostMessageW(desk_msg_window(), WM_DESKBOX_RESCAN, 0, 0);
        logf(L"设置：分类改名 %ls = %ls", c.id.c_str(), v.c_str());
    } else if (id == ID_CAT_EMOJI) {
        std::wstring v = trim_w(c.emoji);
        if (v.empty()) v = g_cat_orig_emoji.empty() ? std::wstring(L"📦") : g_cat_orig_emoji;
        if (v == g_cat_orig_emoji && c.icon_file.empty()) {
            c.emoji = v;
            return;
        }
        c.emoji = v;
        c.icon_file.clear();
        save_categories(g_cat_list);
        panels_reload_categories();
        ::PostMessageW(desk_msg_window(), WM_DESKBOX_RESCAN, 0, 0);
        logf(L"设置：分类图标 %ls = %ls", c.id.c_str(), v.c_str());
    }
}

void commit_focus() {
    if (!g_focus_id) return;
    const int id = g_focus_id;
    g_focus_id = 0;
    g_sel_on = false;
    g_sel_drag = false;
    g_view = 0;
    if (id == ID_CAT_NAME || id == ID_CAT_EMOJI) {
        cat_commit_input(id);
        return;
    }
    desk_cfg_save();
    log_input_commit(id);
}

void render();

void slider_apply(int id, int v) {
    DeskConfig& c = desk_cfg();
    bool changed = false;
    switch (id) {
        case ID_ICON: {
            if (v < 24) v = 24;
            if (v > 128) v = 128;
            v = 24 + ((v - 24 + 1) / 2) * 2;
            if (c.icon_size != v) { c.icon_size = v; changed = true; }
            break;
        }
        case ID_OPACITY:
            if (v < 5) v = 5;
            if (v > 100) v = 100;
            if (c.opacity != v) { c.opacity = v; changed = true; }
            break;
        case ID_COLS:
            if (v < 1) v = 1;
            if (v > 10) v = 10;
            if (c.max_cols != v) { c.max_cols = v; changed = true; }
            break;
        case ID_ROWS:
            if (v < 1) v = 1;
            if (v > 12) v = 12;
            if (c.max_rows != v) { c.max_rows = v; changed = true; }
            break;
        case ID_COLLAPSE_MS:
            if (v < 0) v = 0;
            if (v > 5000) v = 5000;
            if (c.auto_collapse_ms != v) { c.auto_collapse_ms = v; changed = true; }
            break;
        default:
            break;
    }
    if (!changed) return;
    g_dirty = true;
    panels_apply_appearance();
    render();
}

void build_layout() {
    const int PAD = S(22);

    const int W = S(640);
    const int title_h = S(48);
    DeskConfig& c = desk_cfg();

    g_lay = Layout{};
    g_lay.w = W;
    g_lay.title_bar = RECT{S(10), S(8), W - S(10), title_h - S(2)};

    const int close_sz = S(30);
    g_lay.close_btn = RECT{W - PAD + S(2) - close_sz, (title_h - close_sz) / 2,
                           W - PAD + S(2), (title_h - close_sz) / 2 + close_sz};

    {
        const std::wstring vt = std::wstring(L"v") + app_version();
        const int vh = S(24);
        const int vw = measure_text(font_ui(8), vt).Width + S(22);
        const int vr = g_lay.close_btn.left - S(8);
        g_lay.ver_badge = RECT{vr - vw, (title_h - vh) / 2, vr, (title_h - vh) / 2 + vh};
    }

    {
        const int th = S(28);
        const int ty = (title_h - th) / 2;
        const int tx = PAD + S(150);
        const wchar_t* names[3] = {L"常规", L"AI 归类", L"分类管理"};
        const int tws[3] = {S(88), S(88), S(92)};
        int x = tx;
        for (int i = 0; i < 3; ++i) {
            Tab t;
            t.id = ID_TAB_0 + i;
            t.label = names[i];
            t.rc = RECT{x, ty, x + tws[i], ty + th};
            x += tws[i];
            g_lay.tabs.push_back(t);
        }
    }

    if (g_tab == 1) {
        int y = title_h + S(6);
        const int sec_h = S(24);
        const int label_w = S(112);
        y += sec_h;
        struct TDef { int id; const wchar_t* label; };
        const TDef tdefs[] = {
            {ID_AI_ENABLED, L"启用 AI 归类（规则认不出的条目交给 AI 判断）"},
            {ID_AI_AUTO, L"自动识别新出现的未分类条目（扫描桌面后自动发起）"},
            {ID_AI_SSL, L"跳过 SSL 证书验证（自签名 / 过期证书的中继）"},
        };
        const int toggle_h = S(38);
        for (const auto& t : tdefs) {
            ToggleRow r;
            r.id = t.id;
            r.label = t.label;
            r.row = RECT{PAD - S(8), y, W - PAD + S(8), y + toggle_h};
            g_lay.toggles.push_back(r);
            y += toggle_h;
        }
        y += S(8);
        const int row_h = S(48);
        const int box_h = S(34);
        struct IDef { int id; const wchar_t* name; const wchar_t* ph; bool pwd; };
        const IDef idefs[] = {
            {ID_AI_BASE, L"接口地址", L"https://host/v1", false},
            {ID_AI_KEY, L"API 密钥", L"sk-...（只保存在本机）", true},
            {ID_AI_MODEL, L"模型", L"deepseek-v4-flash", false},
        };
        for (const auto& d : idefs) {
            InputRow r;
            r.id = d.id;
            r.name = d.name;
            r.placeholder = d.ph;
            r.password = d.pwd;
            const int by = y + (row_h - box_h) / 2;
            r.label = RECT{PAD + S(8), y, PAD + label_w, y + row_h};

            const int box_right = (d.id == ID_AI_MODEL) ? (W - PAD - S(88) - S(8)) : (W - PAD);
            r.box = RECT{PAD + label_w + S(10), by, box_right, by + box_h};
            g_lay.inputs.push_back(r);
            if (d.id == ID_AI_KEY) {

                g_lay.key_eye = RECT{r.box.right - S(58), r.box.top + S(5), r.box.right - S(5),
                                     r.box.bottom - S(5)};
            }
            if (d.id == ID_AI_MODEL) {
                BtnRow b;
                b.id = ID_AI_FETCH;
                b.label = L"获取模型";
                b.primary = false;
                b.rc = RECT{W - PAD - S(88), by, W - PAD, by + box_h};
                g_lay.btns.push_back(b);
            }
            y += row_h;
        }
        y += S(6);
        g_lay.ai_status = RECT{PAD + S(8), y, W - PAD - S(8), y + S(96)};
        y += S(100);

        g_unk_list = panels_unknown_items(false);
        g_unk_icon.assign(g_unk_list.size(), 0);
        clamp_unk_scroll();
        log_unknown_list();
        g_lay.ai_list_label = RECT{PAD + S(8), y, W - PAD - S(8), y + S(22)};
        y += S(22);
        g_lay.ai_list = RECT{PAD + S(8), y, W - PAD - S(8), y + S(180)};
        y += S(180) + S(10);
        g_lay.sep_bottom = RECT{PAD, y, W - PAD, y + 1};
        y += S(14);
        const int bh = S(36);
        const int by = y;
        auto add_btn = [&](int id, const std::wstring& label, int x, int w, bool primary) {
            BtnRow b;
            b.id = id;
            b.label = label;
            b.primary = primary;
            b.rc = RECT{x, by, x + w, by + bh};
            g_lay.btns.push_back(b);
        };
        add_btn(ID_AI_TEST, L"测试连接", PAD, S(108), false);
        add_btn(ID_AI_RUN, L"立即识别", PAD + S(118), S(108), false);
        add_btn(ID_DONE, L"完成", W - PAD - S(96), S(96), true);
        y += bh + S(20);
        g_lay.h = y;
        return;
    }

    if (g_tab == 2) {
        int y = title_h + S(6);
        const int sec_h = S(24);
        y += sec_h;
        g_lay.cat_hint = RECT{PAD + S(8), y, W - PAD - S(8), y + S(18)};
        y += S(22);

        const int list_pad = S(4);
        const int row_h = S(46);
        g_lay.cat_list = RECT{PAD + S(8), y, W - PAD - S(8), y + 2 * list_pad + kCatRows * row_h};
        y += (g_lay.cat_list.bottom - g_lay.cat_list.top) + S(10);

        const int form_row1 = S(40);
        const int form_row2 = S(44);
        const int box_h = S(30);
        const int x0 = PAD + S(8);
        const int x1 = W - PAD - S(8);
        if (g_cat_sel >= 0 && g_cat_sel < (int)g_cat_list.size()) {
            const int by1 = y + (form_row1 - box_h) / 2;
            InputRow r1;
            r1.id = ID_CAT_NAME;
            r1.name = L"名称";
            r1.placeholder = L"分类名称（显示在顶栏页签上）";
            r1.label = RECT{x0, y, x0 + S(48), y + form_row1};
            r1.box = RECT{x0 + S(54), by1, x1, by1 + box_h};
            g_lay.inputs.push_back(r1);

            const int y2 = y + form_row1;
            const int by2 = y2 + (form_row2 - box_h) / 2;
            InputRow r2;
            r2.id = ID_CAT_EMOJI;
            r2.name = L"Emoji";
            r2.placeholder = L"📦";
            r2.label = RECT{x0, y2, x0 + S(48), y2 + form_row2};
            r2.box = RECT{x0 + S(54), by2, x0 + S(54) + S(78), by2 + box_h};
            g_lay.inputs.push_back(r2);

            auto add_form_btn = [&](int id, const std::wstring& label, int bx, int bw) {
                BtnRow b;
                b.id = id;
                b.label = label;
                b.primary = false;
                b.rc = RECT{bx, by2, bx + bw, by2 + box_h};
                g_lay.btns.push_back(b);
            };
            add_form_btn(ID_CAT_PICK, L"选择图片…", r2.box.right + S(8), S(96));
            add_form_btn(ID_CAT_CLEAR_ICON, L"改用 Emoji", r2.box.right + S(8) + S(96) + S(6),
                         S(88));

            g_lay.cat_preview = RECT{x1 - S(40), y2 + (form_row2 - S(40)) / 2, x1,
                                     y2 + (form_row2 - S(40)) / 2 + S(40)};
        } else {
            g_lay.cat_form_hint = RECT{x0, y, x1, y + form_row1 + form_row2};
        }
        y += form_row1 + form_row2 + S(6);

        g_lay.sep_bottom = RECT{PAD, y, W - PAD, y + 1};
        y += S(14);
        const int bh = S(36);
        const int by = y;
        auto add_cat_btn = [&](int id, const std::wstring& label, int bx, int bw, bool primary) {
            BtnRow b;
            b.id = id;
            b.label = label;
            b.primary = primary;
            b.rc = RECT{bx, by, bx + bw, by + bh};
            g_lay.btns.push_back(b);
        };
        add_cat_btn(ID_CAT_ADD, L"新增分类", PAD, S(108), false);
        add_cat_btn(ID_DONE, L"完成", W - PAD - S(96), S(96), true);
        y += bh + S(20);
        g_lay.h = y;

        const int n = (int)g_cat_list.size();
        clamp_cat_scroll();
        const int scrolling = n > kCatRows;
        const int rx1 = g_lay.cat_list.right - list_pad - (scrolling ? S(8) : 0);
        for (int k = 0; k < kCatRows; ++k) {
            const int i = g_cat_scroll + k;
            if (i >= n) break;
            CatRow cr;
            cr.idx = i;
            const int ry = g_lay.cat_list.top + list_pad + k * row_h;
            cr.rc = RECT{g_lay.cat_list.left + list_pad, ry, rx1, ry + row_h - S(2)};
            const int isz = S(30);
            const int iy = cr.rc.top + ((cr.rc.bottom - cr.rc.top) - isz) / 2;
            cr.ico = RECT{cr.rc.left + S(8), iy, cr.rc.left + S(8) + isz, iy + isz};
            const int bhh = S(26);
            const int bt = cr.rc.top + ((cr.rc.bottom - cr.rc.top) - bhh) / 2;
            const int gap = S(4);
            int bx = cr.rc.right - S(6);
            cr.btn_del = RECT{bx - S(52), bt, bx, bt + bhh};
            bx -= S(52) + gap;
            cr.btn_hide = RECT{bx - S(46), bt, bx, bt + bhh};
            bx -= S(46) + gap;
            cr.btn_down = RECT{bx - S(28), bt, bx, bt + bhh};
            bx -= S(28) + gap;
            cr.btn_up = RECT{bx - S(28), bt, bx, bt + bhh};
            cr.name = RECT{cr.ico.right + S(8), cr.rc.top, cr.btn_up.left - S(6), cr.rc.bottom};
            g_lay.cat_rows.push_back(cr);
        }
        return;
    }

    int y = title_h + S(6);
    const int sec_h = S(24);
    const int label_w = S(112);
    const int track_h = S(22);

    auto section = [&](const std::wstring& ) { y += sec_h; };

    section(L"桌面整理");
    const int toggle_h = S(38);
    struct TDef { int id; const wchar_t* label; };
    const TDef tdefs[] = {
        {ID_ORGANIZE, L"启用整理模式（文件收进顶部整理栏，不移动、不删除）"},
        {ID_HOTKEY, L"全局热键 Ctrl+Alt+D 切换整理模式"},
        {ID_AUTOSTART, L"开机自动启动"},
        {ID_HOVER_EXPAND, L"悬停展开（鼠标指向页签即展开，移开自动收起）"},
        {ID_BAR_AUTOHIDE, L"贴边隐藏（导航栏收在屏幕顶部，鼠标移到顶端才滑出）"},
        {ID_SYS_ICONS_IN_BAR, L"系统图标收入顶栏（此电脑 / 回收站等收进顶栏，桌面不再显示）"},
    };
    for (const auto& t : tdefs) {
        ToggleRow r;
        r.id = t.id;
        r.label = t.label;
        r.row = RECT{PAD - S(8), y, W - PAD + S(8), y + toggle_h};
        g_lay.toggles.push_back(r);
        y += toggle_h;
    }
    y += S(12);

    section(L"外观与排列");
    const int sl_h = S(40);
    struct SDef { int id; const wchar_t* name; int vmin, vmax, step; };
    const SDef sdefs[] = {
        {ID_ICON, L"图标大小", 24, 128, 2},
        {ID_OPACITY, L"整理栏不透明度", 5, 100, 1},
        {ID_COLS, L"每行最多列数", 1, 10, 1},
        {ID_ROWS, L"最多显示行数", 1, 12, 1},
    };
    for (const auto& d : sdefs) {
        SliderRow r;
        r.id = d.id;
        r.name = d.name;
        r.vmin = d.vmin;
        r.vmax = d.vmax;
        r.step = d.step;
        r.label = RECT{PAD + S(8), y, PAD + label_w, y + sl_h};
        r.track = RECT{PAD + label_w + S(10), y + (sl_h - track_h) / 2, W - PAD - S(66),
                       y + (sl_h - track_h) / 2 + track_h};
        r.val = RECT{W - PAD - S(62), y, W - PAD, y + sl_h};
        g_lay.sliders.push_back(r);
        y += sl_h;
    }
    y += S(4);

    const int seg_h = S(34);
    const int seg_row_h = S(44);
    auto make_seg_row = [&](const std::wstring& name, const std::vector<std::pair<int, const wchar_t*>>& defs,
                            int seg_w) {
        SegRow sr;
        sr.label = RECT{PAD + S(8), y, PAD + label_w, y + seg_row_h};
        int x = PAD + label_w + S(10);
        const int sy = y + (seg_row_h - seg_h) / 2;
        RECT group{x, sy - S(4), x + (int)defs.size() * seg_w + S(0), sy + seg_h + S(4)};
        g_lay.segrows.push_back(sr);
        for (size_t i = 0; i < defs.size(); ++i) {
            Seg g;
            g.id = defs[i].first;
            g.rc = RECT{x + (int)i * seg_w + S(2), sy, x + (int)(i + 1) * seg_w - S(2), sy + seg_h};
            g_lay.segrows.back().segs.push_back(g);
        }
        (void)name;
        (void)group;
        y += seg_row_h;
    };
    make_seg_row(L"界面主题", {{ID_THEME_0, L"深夜"}, {ID_THEME_1, L"浅色"}}, S(92));
    make_seg_row(L"条目排序", {{ID_SORT_0, L"名称"}, {ID_SORT_1, L"修改时间"}, {ID_SORT_2, L"类型"}},
                 S(96));

    g_lay.sec_interact = RECT{PAD + S(8), y, W - PAD, y + sec_h};
    y += sec_h;
    make_seg_row(L"应用打开方式", {{ID_OPEN_0, L"双击打开"}, {ID_OPEN_1, L"单击打开"}}, S(96));
    {
        SliderRow r;
        r.id = ID_COLLAPSE_MS;
        r.name = L"移开后收起延迟";
        r.vmin = 0;
        r.vmax = 5000;
        r.step = 50;
        r.label = RECT{PAD + S(8), y, PAD + label_w, y + sl_h};
        r.track = RECT{PAD + label_w + S(10), y + (sl_h - track_h) / 2, W - PAD - S(66),
                       y + (sl_h - track_h) / 2 + track_h};
        r.val = RECT{W - PAD - S(62), y, W - PAD, y + sl_h};
        g_lay.sliders.push_back(r);
        y += sl_h;
    }

    y += S(6);
    g_lay.hint = RECT{PAD + S(8), y, W - PAD - S(8), y + S(42)};
    y += S(44);

    g_lay.sep_bottom = RECT{PAD, y, W - PAD, y + 1};
    y += S(14);
    const int bh = S(36);
    const int by = y;
    auto add_btn = [&](int id, const std::wstring& label, int x, int w, bool primary) {
        BtnRow b;
        b.id = id;
        b.label = label;
        b.primary = primary;
        b.rc = RECT{x, by, x + w, by + bh};
        g_lay.btns.push_back(b);
    };
    add_btn(ID_RESET, L"重置布局", PAD, S(128), false);
    add_btn(ID_RESCAN, L"重新扫描桌面", PAD + S(138), S(128), false);
    add_btn(ID_DONE, L"完成", W - PAD - S(96), S(96), true);
    y += bh + S(20);
    g_lay.h = y;
    (void)c;
}

int hit_at(POINT pt) {
    if (in_rect(g_lay.close_btn, pt)) return ID_CLOSE;
    for (const auto& tb : g_lay.tabs)
        if (in_rect(tb.rc, pt)) return tb.id;

    if (g_tab == 1 && g_lay.key_eye.right > g_lay.key_eye.left && in_rect(g_lay.key_eye, pt))
        return ID_AI_KEY_EYE;
    for (const auto& b : g_lay.btns)
        if (in_rect(b.rc, pt)) return b.id;
    for (const auto& t : g_lay.toggles)
        if (in_rect(t.row, pt)) return t.id;
    for (const auto& in : g_lay.inputs)
        if (in_rect(in.box, pt)) return in.id;
    for (const auto& sr : g_lay.segrows)
        for (const auto& sg : sr.segs)
            if (in_rect(sg.rc, pt)) return sg.id;
    for (const auto& s : g_lay.sliders) {
        RECT t = s.track;
        t.left -= S(10);
        t.right += S(10);
        t.top -= S(10);
        t.bottom += S(10);
        if (in_rect(t, pt)) return s.id;
    }

    if (g_tab == 2) {
        for (const auto& cr : g_lay.cat_rows) {
            if (in_rect(cr.btn_up, pt)) return cat_action_id(cr.idx, 1);
            if (in_rect(cr.btn_down, pt)) return cat_action_id(cr.idx, 2);
            if (in_rect(cr.btn_hide, pt)) return cat_action_id(cr.idx, 3);
            if (in_rect(cr.btn_del, pt)) return cat_action_id(cr.idx, 4);
            if (in_rect(cr.rc, pt)) return cat_action_id(cr.idx, 0);
        }
    }
    if (in_rect(g_lay.title_bar, pt)) return ID_TITLE;
    return ID_NONE;
}

void draw_toggle(gd::UiGfx& g, const ToggleRow& t, const Skin& sk) {
    const bool on = toggle_state(t.id);
    const bool hot = (g_hover == t.id);
    const int rh = t.row.bottom - t.row.top;
    if (hot) gd::fill_round_rect(g, t.row, (float)S(8), sk.row_hover);

    const int pw = S(44), ph = S(22);
    const int px = t.row.left + S(10);
    const int py = t.row.top + (rh - ph) / 2;
    RECT pr{px, py, px + pw, py + ph};
    Gdiplus::Color bg;
    if (on) {
        bg = hot ? sk.accent_hover : sk.accent;
    } else {
        bg = desk_cfg().theme == 1
                 ? (hot ? Gdiplus::Color(52, 0, 0, 0) : Gdiplus::Color(38, 0, 0, 0))
                 : (hot ? Gdiplus::Color(66, 255, 255, 255) : Gdiplus::Color(48, 255, 255, 255));
    }
    gd::fill_round_rect(g, pr, (float)ph * 0.5f, bg);
    const int kr = ph / 2 - S(2) + (hot ? S(1) : 0);
    const int kcx = on ? (pr.right - ph / 2) : (pr.left + ph / 2);
    const int kcy = py + ph / 2;
    RECT knob{kcx - kr, kcy - kr, kcx + kr, kcy + kr};
    gd::fill_round_rect(g, knob, (float)kr, Gdiplus::Color(252, 255, 255, 255));

    gd::text(g, t.label, RECT{px + pw + S(12), t.row.top, t.row.right - S(8), t.row.bottom},
             font_ui(9), sk.text, 0, true);
}

void draw_slider_row(gd::UiGfx& g, const SliderRow& s, const Skin& sk) {
    gd::text(g, s.name, s.label, font_ui(9), sk.text, 0, true);
    const int v = slider_value(s.id);
    const int cy = (s.track.top + s.track.bottom) / 2;
    const int barh = S(5);
    RECT bar{s.track.left, cy - barh / 2, s.track.right, cy - barh / 2 + barh};
    gd::fill_round_rect(g, bar, (float)barh * 0.5f, sk.track);
    const int tx = slider_thumb_x(s.track, v, s.vmin, s.vmax);
    RECT fill{bar.left, bar.top, tx, bar.bottom};
    if (fill.right > fill.left + 1) gd::fill_round_rect(g, fill, (float)barh * 0.5f, sk.accent);
    const bool active = (g_drag == s.id || g_hover == s.id);
    const int rr = S(active ? 8 : 7);
    RECT th{tx - rr, cy - rr, tx + rr, cy + rr};
    if (active) {
        gd::stroke_round_rect(g, RECT{th.left - S(3), th.top - S(3), th.right + S(3), th.bottom + S(3)},
                              (float)(rr + S(3)), Gdiplus::Color(110, 61, 125, 255), (float)S(2));
    }
    gd::fill_round_rect(g, th, (float)rr, sk.knob);
    gd::stroke_round_rect(g, th, (float)rr, sk.knob_edge, 1.0f);
    gd::text(g, slider_text(s.id, v), s.val, font_ui(9), sk.dim, 2, true);
}

void draw_seg_row(gd::UiGfx& g, const SegRow& sr, const Skin& sk) {
    const size_t n = sr.segs.size();
    if (n == 0) return;
    const int rh = sr.label.bottom - sr.label.top;

    RECT cont{sr.segs.front().rc.left - S(4), sr.label.top + (rh - (sr.segs.front().rc.bottom - sr.segs.front().rc.top)) / 2 - S(4),
              sr.segs.back().rc.right + S(4),
              sr.label.top + (rh + (sr.segs.front().rc.bottom - sr.segs.front().rc.top)) / 2 + S(4)};
    gd::fill_round_rect(g, cont, (float)S(10), sk.seg_bg);
    gd::stroke_round_rect(g, cont, (float)S(10), sk.seg_border, 1.0f);
    (void)n;

    const DeskConfig& c = desk_cfg();
    const int first = sr.segs[0].id;
    const bool is_theme = (first >= ID_THEME_0 && first <= ID_THEME_1);
    const bool is_sort = (first >= ID_SORT_0 && first <= ID_SORT_2);
    const bool is_open = (first >= ID_OPEN_0 && first <= ID_OPEN_1);
    int cur = 0;
    if (is_theme) cur = c.theme;
    else if (is_sort) cur = c.sort_by;
    else if (is_open) cur = c.open_mode;

    gd::text(g, is_theme ? L"界面主题" : (is_sort ? L"条目排序" : L"应用打开方式"), sr.label, font_ui(9),
             sk.text, 0, true);
    const wchar_t* names_t[] = {L"深夜", L"浅色"};
    const wchar_t* names_s[] = {L"名称", L"修改时间", L"类型"};
    const wchar_t* names_o[] = {L"双击打开", L"单击打开"};
    for (size_t i = 0; i < sr.segs.size(); ++i) {
        const Seg& sg = sr.segs[i];
        const bool sel = ((int)i == cur);
        const bool hot = (g_hover == sg.id);
        if (sel) {
            gd::fill_round_rect(g, sg.rc, (float)S(7), sk.accent);
        } else if (hot) {
            gd::fill_round_rect(g, sg.rc, (float)S(7), sk.row_hover);
        }
        const wchar_t* label = is_theme ? names_t[i] : (is_sort ? names_s[i] : names_o[i]);
        gd::text(g, label, sg.rc, font_ui(9, sel), sel ? Gdiplus::Color(255, 255, 255, 255) : sk.text, 1,
                 true);
    }
}

std::wstring fit_text(int pt, const std::wstring& s, int maxw) {
    if (maxw <= 0 || s.empty()) return s;
    if (measure_text(font_ui(pt), s).Width <= maxw) return s;
    std::wstring out = s;
    while (!out.empty() && measure_text(font_ui(pt), out + L"\u2026").Width > maxw) out.pop_back();
    return out + L"\u2026";
}

void draw_tabs(gd::UiGfx& g, const Skin& sk) {
    if (g_lay.tabs.empty()) return;
    const Tab& a = g_lay.tabs.front();
    const Tab& b = g_lay.tabs.back();
    RECT cont{a.rc.left - S(4), a.rc.top - S(4), b.rc.right + S(4), b.rc.bottom + S(4)};
    gd::fill_round_rect(g, cont, (float)S(10), sk.seg_bg);
    gd::stroke_round_rect(g, cont, (float)S(10), sk.seg_border, 1.0f);
    for (size_t i = 0; i < g_lay.tabs.size(); ++i) {
        const Tab& t = g_lay.tabs[i];
        const bool sel = ((int)i == g_tab);
        const bool hot = (g_hover == t.id);
        if (sel) gd::fill_round_rect(g, t.rc, (float)S(7), sk.accent);
        else if (hot) gd::fill_round_rect(g, t.rc, (float)S(7), sk.row_hover);
        gd::text(g, t.label, t.rc, font_ui(9, sel),
                 sel ? Gdiplus::Color(255, 255, 255, 255) : sk.text, 1, true);
    }
}

void draw_buttons(gd::UiGfx& g, const Skin& sk) {
    for (const auto& b : g_lay.btns) {
        const bool hot = (g_hover == b.id);
        const bool down = (g_press == b.id);
        Gdiplus::Color bg;
        if (b.primary) {
            bg = hot ? sk.accent_hover : sk.accent;
            if (down) bg = sk.accent;
        } else {
            bg = hot ? sk.btn_hover : sk.btn_bg;
        }
        gd::fill_round_rect(g, b.rc, (float)S(8), bg);
        if (!b.primary) gd::stroke_round_rect(g, b.rc, (float)S(8), sk.btn_border, 1.0f);
        gd::text(g, b.label, b.rc, font_ui(9, b.primary),
                 b.primary ? Gdiplus::Color(255, 255, 255, 255) : sk.text, 1, true);
    }
}

std::wstring input_shown(const InputRow& in, const std::wstring& val) {

    if (in.password && !(in.id == ID_AI_KEY && g_ai_key_show))
        return std::wstring(val.size(), L'\u25cf');
    return val;
}

int input_text_w(const std::wstring& s) {
    return s.empty() ? 0 : measure_text(font_ui(9), s).Width;
}

int input_padx() { return S(12); }

int input_maxw(const InputRow& in) {
    const int padx = input_padx();

    const int right = in.box.right - padx - (in.id == ID_AI_KEY ? S(50) : 0);
    const int w = right - (in.box.left + padx) - S(3);
    return w > 0 ? w : 0;
}

bool input_has_sel() {
    return g_focus_id != 0 && g_sel_on && g_sel_anchor != g_caret;
}

void input_sel_range(size_t n, size_t& a, size_t& b) {
    a = g_sel_anchor < g_caret ? g_sel_anchor : g_caret;
    b = g_sel_anchor < g_caret ? g_caret : g_sel_anchor;
    if (a > n) a = n;
    if (b > n) b = n;
}

void input_clear_sel() {
    g_sel_on = false;
    g_sel_anchor = g_caret;
}

void input_ensure_view(const InputRow& in, const std::wstring& shown) {
    const size_t n = shown.size();
    if (g_caret > n) g_caret = n;
    if (g_sel_anchor > n) g_sel_anchor = n;
    if (g_view > n) g_view = n;
    const int maxw = input_maxw(in);
    if (maxw <= 0) { g_view = 0; return; }
    size_t a = g_caret, b = g_caret;
    if (input_has_sel()) input_sel_range(n, a, b);
    if (g_view > a) g_view = a;
    while (g_view < b && input_text_w(shown.substr(g_view, b - g_view)) > maxw) ++g_view;
    if (input_text_w(shown) <= maxw) g_view = 0;
}

size_t input_hit_index(const InputRow& in, const std::wstring& shown, int x) {
    const int tx = in.box.left + input_padx();
    const size_t n = shown.size();
    const size_t vs = g_view <= n ? g_view : 0;
    if (x <= tx) return vs;
    for (size_t i = vs; i < n; ++i) {
        const int w0 = input_text_w(shown.substr(vs, i - vs));
        const int w1 = input_text_w(shown.substr(vs, i + 1 - vs));
        if (x < tx + (w0 + w1) / 2) return i;
    }
    return n;
}

void input_copy_sel() {
    if (!input_has_sel()) return;
    std::wstring* p = input_ref(g_focus_id);
    if (!p) return;
    size_t a = 0, b = 0;
    input_sel_range(p->size(), a, b);
    if (b <= a) return;
    const std::wstring sub = p->substr(a, b - a);
    if (!::OpenClipboard(g_hwnd)) return;
    ::EmptyClipboard();
    const size_t bytes = (sub.size() + 1) * sizeof(wchar_t);
    if (HGLOBAL h = ::GlobalAlloc(GMEM_MOVEABLE, bytes)) {
        if (void* dst = ::GlobalLock(h)) {
            memcpy(dst, sub.c_str(), bytes);
            ::GlobalUnlock(h);
            ::SetClipboardData(CF_UNICODETEXT, h);
        } else {
            ::GlobalFree(h);
        }
    }
    ::CloseClipboard();
}

bool input_delete_sel(std::wstring* p) {
    if (!p || !input_has_sel()) return false;
    size_t a = 0, b = 0;
    input_sel_range(p->size(), a, b);
    if (b <= a) { input_clear_sel(); return false; }
    p->erase(a, b - a);
    g_caret = a;
    input_clear_sel();
    return true;
}

void draw_input_row(gd::UiGfx& g, const InputRow& in, const Skin& sk) {
    const bool focused = (g_focus_id == in.id);
    const bool hot = (g_hover == in.id);
    const bool light = (desk_cfg().theme == 1);
    std::wstring val;
    if (const std::wstring* pv = input_ref(in.id)) val = *pv;

    gd::text(g, in.name, in.label, font_ui(9), sk.text, 0, true);

    const int r = S(10);
    if (focused) {
        RECT glow{in.box.left - S(2), in.box.top - S(2), in.box.right + S(2), in.box.bottom + S(2)};
        gd::stroke_round_rect(g, glow, (float)(r + S(2)), Gdiplus::Color(52, 61, 125, 255),
                              (float)S(3));
    }
    Gdiplus::Color bg = light ? Gdiplus::Color(255, 255, 255, 255)
                              : (hot || focused ? Gdiplus::Color(255, 38, 43, 58)
                                                : Gdiplus::Color(255, 32, 36, 49));
    Gdiplus::Color border =
        focused ? sk.accent
                : (hot ? (light ? Gdiplus::Color(120, 61, 125, 255)
                                : Gdiplus::Color(140, 61, 125, 255))
                       : (light ? Gdiplus::Color(40, 20, 24, 34)
                                : Gdiplus::Color(54, 255, 255, 255)));
    gd::fill_round_rect(g, in.box, (float)r, bg);
    gd::stroke_round_rect(g, in.box, (float)r, border, focused ? 1.6f : 1.0f);

    const std::wstring shown = input_shown(in, val);
    const int padx = input_padx();
    RECT tr{in.box.left + padx, in.box.top, in.box.right - padx, in.box.bottom};
    const int maxw = input_maxw(in);
    if (focused) input_ensure_view(in, shown);

    if (shown.empty()) {
        gd::text(g, fit_text(9, in.placeholder, maxw), RECT{tr.left, tr.top, tr.left + maxw, tr.bottom},
                 font_ui(9), sk.hint, 0, true);
    } else {
        const size_t vs = focused && g_view <= shown.size() ? g_view : 0;
        const std::wstring vis = shown.substr(vs);
        RECT clip{tr.left, in.box.top + S(3), tr.left + maxw + S(2), in.box.bottom - S(3)};
        g.push_clip(clip);
        if (focused && input_has_sel()) {
            size_t a = 0, b = 0;
            input_sel_range(shown.size(), a, b);
            const size_t sa = a > vs ? a : vs;
            if (b > sa) {
                const int x0 = tr.left + input_text_w(shown.substr(vs, sa - vs));
                const int x1 = tr.left + input_text_w(shown.substr(vs, b - vs));
                gd::fill_round_rect(g, RECT{x0, in.box.top + S(4), x1, in.box.bottom - S(4)}, (float)S(3),
                                    light ? Gdiplus::Color(90, 61, 125, 255)
                                          : Gdiplus::Color(110, 61, 125, 255));
            }
        }
        gd::text(g, vis, tr, font_ui(9), sk.text, 0, true);
        g.pop_clip();
    }
    if (focused) {
        const size_t vs = g_view <= shown.size() ? g_view : 0;
        const size_t c = g_caret <= shown.size() ? g_caret : shown.size();
        int cx = tr.left + (c > vs ? input_text_w(shown.substr(vs, c - vs)) : 0);
        const int limit = tr.left + maxw + S(1);
        if (cx > limit) cx = limit;
        if (cx < tr.left) cx = tr.left;
        gd::fill_rect(g, RECT{cx, in.box.top + S(7), cx + S(2), in.box.bottom - S(7)}, sk.accent);
    }
}

void draw_key_eye(gd::UiGfx& g, const Skin& sk) {
    const RECT r = g_lay.key_eye;
    if (r.right <= r.left) return;
    const bool light = (desk_cfg().theme == 1);
    const bool hot = (g_hover == ID_AI_KEY_EYE);
    Gdiplus::Color bg;
    if (g_ai_key_show) {
        bg = light ? Gdiplus::Color(26, 61, 125, 255) : Gdiplus::Color(52, 61, 125, 255);
    } else {
        bg = hot ? sk.btn_hover : sk.btn_bg;
    }
    const float rr = (float)S(7);
    gd::fill_round_rect(g, r, rr, bg);
    if (!g_ai_key_show) gd::stroke_round_rect(g, r, rr, sk.btn_border, 1.0f);
    gd::text(g, g_ai_key_show ? L"隐藏" : L"显示", r, font_ui(8, g_ai_key_show),
             g_ai_key_show ? sk.accent : (hot ? sk.text : sk.dim), 1, true);
}

void draw_ai_status(gd::UiGfx& g, const Skin& sk) {
    const RECT rc = g_lay.ai_status;
    const int pt = 8;
    const int lh = measure_text(font_ui(pt), L"国").Height + S(3);
    const int maxw = rc.right - rc.left;
    int y = rc.top;

    const PanelAiStats st = panels_ai_stats();
    const std::wstring l1 = L"桌面条目 " + itow_(st.total) + L" 个 · 未分类 " + itow_(st.other) +
                            L" 个 · AI 归类 " + itow_(st.ai_classified) + L" 个";
    gd::text(g, l1, RECT{rc.left, y, rc.right, y + lh}, font_ui(pt), sk.text, 0, true);
    y += lh;

    std::wstring msg = ai_last_msg();
    if (ai_classify_running()) {
        msg = L"正在识别 " + itow_(ai_classify_progress()) + L" / " + itow_(ai_classify_total()) +
              L" 个未分类条目\u2026";
    }
    if (msg.empty()) msg = L"尚未识别";
    gd::text(g, fit_text(pt, msg, maxw), RECT{rc.left, y, rc.right, y + lh}, font_ui(pt), sk.dim, 0,
             true);
    y += lh + S(2);

    if (ai_test_running()) {
        gd::text(g, L"正在测试连接\u2026", RECT{rc.left, y, rc.right, y + lh}, font_ui(pt), sk.dim, 0,
                 true);
    } else if (ai_models_running()) {
        gd::text(g, L"正在获取模型列表\u2026", RECT{rc.left, y, rc.right, y + lh}, font_ui(pt), sk.dim,
                 0, true);
    } else if (!g_ai_test_report.empty()) {
        size_t pos = 0;
        int n = 0;
        while (n < 3 && y + lh <= rc.bottom) {
            size_t e = g_ai_test_report.find(L'\n', pos);
            std::wstring ln = (e == std::wstring::npos) ? g_ai_test_report.substr(pos)
                                                        : g_ai_test_report.substr(pos, e - pos);
            if (!ln.empty() && ln.back() == L'\r') ln.pop_back();
            gd::text(g, fit_text(pt, ln, maxw), RECT{rc.left, y, rc.right, y + lh}, font_ui(pt),
                     sk.dim, 0, true);
            y += lh;
            ++n;
            if (e == std::wstring::npos) break;
            pos = e + 1;
        }
    } else if (y + lh <= rc.bottom) {
        gd::text(g,
                 fit_text(pt, L"密钥只保存在本机 deskbox.json，日志不会记录；AI 结果只作规则兜底，不写入手动指定。",
                          maxw),
                 RECT{rc.left, y, rc.right, y + lh}, font_ui(pt), sk.hint, 0, true);
    }
}

void draw_ai_list(gd::UiGfx& g, const Skin& sk) {
    const bool light = (desk_cfg().theme == 1);
    const int n = (int)g_unk_list.size();

    gd::text(g, L"未识别的图标（" + itow_(n) + L" 个）", g_lay.ai_list_label, font_ui(9, true), sk.text,
             0, true);
    gd::text(g, L"右键条目可分配到分类 · 滚轮翻看", g_lay.ai_list_label, font_ui(7),
             sk.dim, 2, true);

    const RECT rc = g_lay.ai_list;
    const int r = S(10);
    gd::fill_round_rect(g, rc, (float)r, light ? Gdiplus::Color(255, 255, 255, 255)
                                               : Gdiplus::Color(26, 8, 10, 16));
    gd::stroke_round_rect(g, rc, (float)r, sk.seg_border, 1.0f);

    if (n == 0) {
        gd::text(g, L"暂无未识别的条目 —— 桌面条目都已归类", rc, font_ui(8), sk.hint, 1, true);
        return;
    }

    const int rh = S(42);
    const int pad = S(4);
    const bool scrolling = n > kUnkRows;
    const int x0 = rc.left + S(8);
    const int x1 = rc.right - S(8) - (scrolling ? S(10) : 0);
    const int pt_name = 9, pt_sub = 7;
    const int lh_name = measure_text(font_ui(pt_name), L"国").Height;
    for (int k = 0; k < kUnkRows; ++k) {
        const int i = g_unk_scroll + k;
        if (i >= n) break;
        const PanelUnknown& u = g_unk_list[(size_t)i];
        RECT rr{x0, rc.top + pad + k * rh, x1, rc.top + pad + k * rh + rh - S(2)};
        const int rrh = rr.bottom - rr.top;
        if (i == g_unk_hover) gd::fill_round_rect(g, rr, (float)S(6), sk.row_hover);

        const std::wstring src = u.icon_source.empty() ? u.path : u.icon_source;
        const int ico = S(28);
        const int ix = rr.left + S(6);
        const int iy = rr.top + (rrh - ico) / 2;
        if ((size_t)i >= g_unk_icon.size()) g_unk_icon.resize(g_unk_list.size(), 0);
        if (g_unk_icon[(size_t)i] == 0) {
            int iw = 0, ih = 0;
            g_unk_icon[(size_t)i] = icon_pixels(src, ico, &iw, &ih) ? 1 : 2;
        }
        if (g_unk_icon[(size_t)i] == 1) {
            gd::draw_icon(g, src, RECT{ix, iy, ix + ico, iy + ico});
        } else {
            gd::text(g, L"📄", RECT{ix, iy, ix + ico, iy + ico}, font_icon(S(14)), sk.dim, 1, true);
        }

        const int chip_h = S(20);
        const int chip_top = rr.top + (rrh - chip_h) / 2;
        auto draw_chip = [&](const std::wstring& s, int right_x, Gdiplus::Color bg, Gdiplus::Color fg) {
            const int w = measure_text(font_ui(pt_sub), s).Width + S(14);
            RECT cr{right_x - w, chip_top, right_x, chip_top + chip_h};
            gd::fill_round_rect(g, cr, (float)(chip_h / 2), bg);
            gd::text(g, s, cr, font_ui(pt_sub), fg, 1, true);
            return w;
        };

        const bool asked = panels_engine().has_ai_entry(u.path);
        const int tagw = draw_chip(
            asked ? L"AI 未认出" : L"待识别", rr.right - S(4),
            asked ? (light ? Gdiplus::Color(255, 236, 238, 243) : Gdiplus::Color(255, 50, 54, 66))
                  : (light ? Gdiplus::Color(255, 226, 236, 255) : Gdiplus::Color(255, 38, 50, 78)),
            asked ? sk.dim : sk.accent);

        const std::wstring cat = !u.cat_title.empty() ? u.cat_title
                                                       : (u.cat_id.empty() ? L"其他" : u.cat_id);
        const int catw = draw_chip(cat, rr.right - S(4) - tagw - S(6),
                                   light ? Gdiplus::Color(255, 238, 241, 248)
                                         : Gdiplus::Color(255, 44, 48, 62),
                                   sk.text);

        const int tx = ix + ico + S(8);
        int textw = rr.right - S(4) - tagw - S(6) - catw - S(8) - tx;
        if (textw < S(40)) textw = S(40);
        gd::text(g, fit_text(pt_name, u.name, textw),
                 RECT{tx, rr.top + S(2), tx + textw, rr.top + S(2) + lh_name},
                 font_ui(pt_name, true), sk.text, 0, true);
        std::wstring sub = !u.target.empty() ? u.target : u.vendor;
        if (sub.empty()) sub = u.path;
        gd::text(g, fit_text(pt_sub, sub, textw),
                 RECT{tx, rr.top + S(4) + lh_name, tx + textw, rr.bottom},
                 font_ui(pt_sub), sk.dim, 0, true);
    }
    if (scrolling) {
        const int track_h = rc.bottom - rc.top - S(10);
        const int ty = rc.top + S(5);
        RECT tr{rc.right - S(8), ty, rc.right - S(5), ty + track_h};
        gd::fill_round_rect(g, tr, (float)S(2), sk.track);
        int th = track_h * kUnkRows / n;
        if (th < S(14)) th = S(14);
        const int maxs = n - kUnkRows;
        const int off = maxs > 0 ? (track_h - th) * g_unk_scroll / maxs : 0;
        RECT tb{tr.left, tr.top + off, tr.right, tr.top + off + th};
        gd::fill_round_rect(g, tb, (float)S(2), sk.accent);
    }
}

void draw_models_dropdown(gd::UiGfx& g, const Skin& sk) {
    if (g_tab != 1 || !g_models_open || g_models.empty()) return;
    const RECT dr = models_drop_rect();
    const bool light = (desk_cfg().theme == 1);
    const int n = (int)g_models.size();
    const int rh = S(30), pad = S(3);
    gd::fill_round_rect(g, dr, (float)S(8), light ? Gdiplus::Color(255, 255, 255, 255)
                                                  : Gdiplus::Color(255, 34, 38, 50));
    gd::stroke_round_rect(g, dr, (float)S(8), sk.btn_border, 1.0f);
    const std::wstring cur = trim_w(desk_cfg().ai_model);
    for (int k = 0; k < kModelRows; ++k) {
        const int i = g_models_scroll + k;
        if (i >= n) break;
        RECT rr{dr.left + pad, dr.top + pad + k * rh, dr.right - pad, dr.top + pad + k * rh + rh};
        const bool sel = (g_models[(size_t)i] == cur);
        if (i == g_models_hover) gd::fill_round_rect(g, rr, (float)S(6), sk.row_hover);
        else if (sel) gd::fill_round_rect(g, rr, (float)S(6),
                                          light ? Gdiplus::Color(24, 61, 125, 255)
                                                : Gdiplus::Color(38, 61, 125, 255));
        const int tw = rr.right - rr.left - S(24);
        gd::text(g, fit_text(9, g_models[(size_t)i], tw),
                 RECT{rr.left + S(8), rr.top, rr.right - S(24), rr.bottom}, font_ui(9, sel),
                 sel ? sk.accent : sk.text, 0, true);
        if (sel) gd::text(g, L"\u2713", rr, font_ui(9, true), sk.accent, 2, true);
    }
    if (n > kModelRows) {
        const int track_h = dr.bottom - dr.top - S(6);
        const int ty = dr.top + S(3);
        RECT tr{dr.right - S(6), ty, dr.right - S(3), ty + track_h};
        gd::fill_round_rect(g, tr, (float)S(1), sk.track);
        int th = track_h * kModelRows / n;
        if (th < S(12)) th = S(12);
        const int maxs = n - kModelRows;
        const int off = maxs > 0 ? (track_h - th) * g_models_scroll / maxs : 0;
        RECT tb{tr.left, tr.top + off, tr.right, tr.top + off + th};
        gd::fill_round_rect(g, tb, (float)S(1), sk.accent);
    }
}

void select_model(int idx) {
    if (idx < 0 || idx >= (int)g_models.size()) return;
    DeskConfig& c = desk_cfg();
    const std::wstring m = g_models[(size_t)idx];
    if (c.ai_model != m) {
        c.ai_model = m;
        desk_cfg_save();
    }
    logf(L"设置：AI 模型 = %ls", m.c_str());
    g_models_open = false;
    g_models_hover = -1;
    render();
}

bool cat_icon_image_ok(const Category& c) {
    return !c.icon_file.empty() && path_exists(cat_icon_path(c.icon_file));
}

bool cat_can_delete(const Category& c) { return c.id != L"other" && c.id != L"sysicon"; }

void draw_cat_list(gd::UiGfx& g, const Skin& sk) {
    const bool light = (desk_cfg().theme == 1);
    const int n = (int)g_cat_list.size();
    const RECT rc = g_lay.cat_list;
    gd::fill_round_rect(g, rc, (float)S(10),
                        light ? Gdiplus::Color(255, 255, 255, 255)
                              : Gdiplus::Color(26, 8, 10, 16));
    gd::stroke_round_rect(g, rc, (float)S(10), sk.seg_border, 1.0f);
    if (n == 0) {
        gd::text(g, L"暂无分类", rc, font_ui(8), sk.hint, 1, true);
        return;
    }
    auto small_btn = [&](const RECT& r, const std::wstring& label, bool hot, bool disabled,
                         bool danger) {
        if (danger)
            gd::fill_round_rect(g, r, (float)S(6), Gdiplus::Color(255, 198, 60, 60));
        else if (hot && !disabled)
            gd::fill_round_rect(g, r, (float)S(6), sk.btn_hover);
        const Gdiplus::Color fg = disabled ? sk.hint
                                           : (danger ? Gdiplus::Color(255, 255, 255, 255)
                                                     : sk.text);
        gd::text(g, label, r, font_ui(8), fg, 1, true);
    };
    for (const auto& cr : g_lay.cat_rows) {
        if (cr.idx < 0 || cr.idx >= n) continue;
        const Category& c = g_cat_list[(size_t)cr.idx];
        const bool sel = (cr.idx == g_cat_sel);
        if (sel)
            gd::fill_round_rect(g, cr.rc, (float)S(8),
                                light ? Gdiplus::Color(26, 61, 125, 255)
                                      : Gdiplus::Color(40, 61, 125, 255));
        else if (g_hover == cat_action_id(cr.idx, 0))
            gd::fill_round_rect(g, cr.rc, (float)S(8), sk.row_hover);

        if (cat_icon_image_ok(c)) {
            gd::draw_icon(g, cat_icon_path(c.icon_file), cr.ico);
        } else {
            gd::text(g, c.emoji, cr.ico, font_icon(S(18)), sk.text, 1, true);
        }

        std::wstring nm = c.label_zh.empty() ? c.id : c.label_zh;
        if (c.hidden) nm += L"（已隐藏）";
        gd::text(g, fit_text(9, nm, cr.name.right - cr.name.left), cr.name, font_ui(9, sel),
                 c.hidden ? sk.dim : sk.text, 0, true);

        const bool up_dis = (cr.idx == 0);
        const bool dn_dis = (cr.idx == n - 1);
        small_btn(cr.btn_up, L"↑", g_hover == cat_action_id(cr.idx, 1), up_dis, false);
        small_btn(cr.btn_down, L"↓", g_hover == cat_action_id(cr.idx, 2), dn_dis, false);
        small_btn(cr.btn_hide, c.hidden ? L"显示" : L"隐藏",
                  g_hover == cat_action_id(cr.idx, 3), false, false);
        const bool del_dis = !cat_can_delete(c);
        const bool confirming = (g_cat_confirm_del == cr.idx) && !del_dis;
        small_btn(cr.btn_del, confirming ? L"确认删" : L"删除",
                  g_hover == cat_action_id(cr.idx, 4), del_dis, confirming);
    }
    if (n > kCatRows) {
        const int track_h = rc.bottom - rc.top - S(10);
        const int ty = rc.top + S(5);
        RECT tr{rc.right - S(8), ty, rc.right - S(5), ty + track_h};
        gd::fill_round_rect(g, tr, (float)S(2), sk.track);
        int th = track_h * kCatRows / n;
        if (th < S(14)) th = S(14);
        const int maxs = n - kCatRows;
        const int off = maxs > 0 ? (track_h - th) * g_cat_scroll / maxs : 0;
        RECT tb{tr.left, tr.top + off, tr.right, tr.top + off + th};
        gd::fill_round_rect(g, tb, (float)S(2), sk.accent);
    }
}

void render() {
    if (!g_hwnd || g_lay.w <= 0 || g_lay.h <= 0) return;
    gd::Canvas cv;
    if (!cv.create(g_lay.w, g_lay.h)) return;
    gd::UiGfx& g = *cv.g;
    g.begin_frame();
    g.clear(Gdiplus::Color(0, 0, 0, 0));

    const Skin sk = skin();
    const int W = g_lay.w, H = g_lay.h;
    const int R = S(14);
    const int PAD = S(22);

    gd::fill_round_rect(g, RECT{0, 0, W, H}, (float)R, sk.bg);
    gd::stroke_round_rect(g, RECT{0, 0, W - 1, H - 1}, (float)R, sk.border, 1.0f);

    {
        const int title_h = S(48);
        const int title_r = g_lay.tabs.empty() ? W - PAD : g_lay.tabs.front().rc.left - S(10);
        gd::text(g, L"DeskBox 设置", RECT{PAD, 0, title_r, title_h}, font_ui(11, true), sk.text, 0, true);

        const float vr = (float)((g_lay.ver_badge.bottom - g_lay.ver_badge.top) / 2);
        gd::fill_round_rect(g, g_lay.ver_badge, vr, sk.seg_bg);
        gd::stroke_round_rect(g, g_lay.ver_badge, vr, sk.seg_border, 1.0f);
        gd::text(g, std::wstring(L"v") + app_version(), g_lay.ver_badge, font_ui(8), sk.dim, 1, true);

        const bool hot_close = (g_hover == ID_CLOSE);
        if (hot_close)
            gd::fill_round_rect(g, g_lay.close_btn, (float)S(9),
                                desk_cfg().theme == 1 ? Gdiplus::Color(26, 0, 0, 0)
                                                      : Gdiplus::Color(44, 255, 255, 255));
        gd::text(g, L"\u2715", g_lay.close_btn, font_ui(10, hot_close),
                 hot_close ? sk.text : sk.dim, 1, true);
    }
    draw_tabs(g, sk);
    gd::fill_rect(g, RECT{PAD, S(48), W - PAD, S(48) + 1}, sk.sep);

    if (g_tab == 1) {
        gd::text(g, L"AI 归类", RECT{PAD + S(8), S(48) + S(6), W - PAD, S(48) + S(6) + S(24)},
                 font_ui(8, true), sk.dim, 0, true);
        for (const auto& t : g_lay.toggles) draw_toggle(g, t, sk);
        for (const auto& in : g_lay.inputs) draw_input_row(g, in, sk);
        draw_key_eye(g, sk);
        draw_ai_status(g, sk);
        draw_ai_list(g, sk);
        gd::fill_rect(g, g_lay.sep_bottom, sk.sep);
        draw_buttons(g, sk);
        draw_models_dropdown(g, sk);
        g.end_frame();
        ::round_corners_alpha(cv.bits, W, H, W, R);
        if (!gd::present_canvas(g_hwnd, cv, W, H)) gd::present(g_hwnd, W, H, cv.bits);
        return;
    }

    if (g_tab == 2) {
        gd::text(g, L"分类管理", RECT{PAD + S(8), S(48) + S(6), W - PAD, S(48) + S(6) + S(24)},
                 font_ui(8, true), sk.dim, 0, true);
        gd::text(g, L"点一行选中即可改名 / 换图标 · ↑↓ 调页签顺序 · 隐藏 = 页签收起 · 删除后条目回到「其他」",
                 g_lay.cat_hint, font_ui(7), sk.hint, 0, true);
        draw_cat_list(g, sk);
        for (const auto& in : g_lay.inputs) draw_input_row(g, in, sk);
        if (g_lay.cat_form_hint.bottom > g_lay.cat_form_hint.top) {
            gd::text(g, L"点击上面一行分类，可编辑名称、Emoji 或选择图片图标；新增分类后可立即改名。",
                     g_lay.cat_form_hint, font_ui(8), sk.hint, 0, true);
        }

        if (g_cat_sel >= 0 && g_cat_sel < (int)g_cat_list.size() &&
            g_lay.cat_preview.right > g_lay.cat_preview.left) {
            const Category& c = g_cat_list[(size_t)g_cat_sel];
            const RECT pv = g_lay.cat_preview;
            gd::fill_round_rect(g, pv, (float)S(8), sk.btn_bg);
            gd::stroke_round_rect(g, pv, (float)S(8), sk.btn_border, 1.0f);
            const RECT in{pv.left + S(5), pv.top + S(5), pv.right - S(5), pv.bottom - S(5)};
            if (cat_icon_image_ok(c)) {
                gd::draw_icon(g, cat_icon_path(c.icon_file), in);
            } else {
                gd::text(g, c.emoji, in, font_icon(S(18)), sk.text, 1, true);
            }
        }
        gd::fill_rect(g, g_lay.sep_bottom, sk.sep);
        draw_buttons(g, sk);
        g.end_frame();
        ::round_corners_alpha(cv.bits, W, H, W, R);
        if (!gd::present_canvas(g_hwnd, cv, W, H)) gd::present(g_hwnd, W, H, cv.bits);
        return;
    }

    int sec_y = S(48) + S(6);
    const int sec_h = S(24);
    gd::text(g, L"桌面整理", RECT{PAD + S(8), sec_y, W - PAD, sec_y + sec_h}, font_ui(8, true), sk.dim, 0, true);
    sec_y += sec_h + (int)g_lay.toggles.size() * S(38) + S(12);
    gd::text(g, L"外观与排列", RECT{PAD + S(8), sec_y, W - PAD, sec_y + sec_h}, font_ui(8, true), sk.dim, 0,
             true);
    if (g_lay.sec_interact.bottom > g_lay.sec_interact.top) {
        gd::text(g, L"交互", g_lay.sec_interact, font_ui(8, true), sk.dim, 0, true);
    }

    for (const auto& t : g_lay.toggles) draw_toggle(g, t, sk);
    for (const auto& s : g_lay.sliders) draw_slider_row(g, s, sk);
    for (const auto& sr : g_lay.segrows) draw_seg_row(g, sr, sk);

    const int hl = measure_text(font_ui(8), L"国").Height + S(2);
    gd::text(g, L"整理模式隐藏桌面文件（不移动、不改名、不删除），与 Win+D 原生同步。",
             RECT{g_lay.hint.left, g_lay.hint.top, g_lay.hint.right, g_lay.hint.top + hl}, font_ui(8), sk.hint,
             0, true);
    gd::text(g, L"系统图标默认留在桌面原位；开启「系统图标收入顶栏」后收进顶栏分类。",
             RECT{g_lay.hint.left, g_lay.hint.top + hl + S(2), g_lay.hint.right,
                  g_lay.hint.top + 2 * hl + S(2)},
             font_ui(8), sk.hint, 0, true);

    gd::fill_rect(g, g_lay.sep_bottom, sk.sep);

    draw_buttons(g, sk);

    g.end_frame();
    ::round_corners_alpha(cv.bits, W, H, W, R);
    if (!gd::present_canvas(g_hwnd, cv, W, H)) gd::present(g_hwnd, W, H, cv.bits);
}

void act_toggle(int id) {
    DeskConfig& c = desk_cfg();
    switch (id) {
        case ID_ORGANIZE:
            c.organize_mode = !c.organize_mode;
            desk_cfg_save();
            ::PostMessageW(desk_msg_window(), WM_DESKBOX_ORGANIZE, c.organize_mode ? 1 : 0, 0);
            logf(L"设置：整理模式 = %d", c.organize_mode ? 1 : 0);
            break;
        case ID_HOTKEY:
            c.hotkey_enabled = !c.hotkey_enabled;
            desk_cfg_save();
            desk_hotkey_apply();
            logf(L"设置：热键 = %d", c.hotkey_enabled ? 1 : 0);
            break;
        case ID_AUTOSTART:
            c.auto_start = !c.auto_start;
            desk_autostart_apply(c.auto_start);
            if (reg_value_exists(HKEY_CURRENT_USER, kRunKey, kRunValue) != c.auto_start) {
                log_line(L"设置：自启动注册表写入未能生效，已回退开关");
                c.auto_start = !c.auto_start;
            }
            desk_cfg_save();
            logf(L"设置：开机自启动 = %d", c.auto_start ? 1 : 0);
            break;
        case ID_HOVER_EXPAND:
            c.hover_expand = !c.hover_expand;
            desk_cfg_save();
            logf(L"设置：悬停展开 = %d", c.hover_expand ? 1 : 0);
            break;
        case ID_BAR_AUTOHIDE:
            c.bar_autohide = !c.bar_autohide;
            desk_cfg_save();
            logf(L"设置：贴边隐藏 = %d", c.bar_autohide ? 1 : 0);
            panels_apply_appearance();
            break;
        case ID_SYS_ICONS_IN_BAR:
            c.sys_icons_in_bar = !c.sys_icons_in_bar;
            desk_cfg_save();
            logf(L"设置：系统图标收入顶栏 = %d", c.sys_icons_in_bar ? 1 : 0);
            if (c.organize_mode)
                ::PostMessageW(desk_msg_window(), WM_DESKBOX_ORGANIZE, c.organize_mode ? 1 : 0, 0);
            ::PostMessageW(desk_msg_window(), WM_DESKBOX_RESCAN, 0, 0);
            break;
        case ID_AI_ENABLED:
            c.ai_enabled = !c.ai_enabled;
            desk_cfg_save();
            logf(L"设置：AI 归类 = %d", c.ai_enabled ? 1 : 0);
            if (c.ai_enabled) ::PostMessageW(desk_msg_window(), WM_DESKBOX_RESCAN, 0, 0);
            break;
        case ID_AI_AUTO:
            c.ai_auto = !c.ai_auto;
            desk_cfg_save();
            logf(L"设置：AI 自动归类 = %d", c.ai_auto ? 1 : 0);
            if (c.ai_auto) ::PostMessageW(desk_msg_window(), WM_DESKBOX_RESCAN, 0, 0);
            break;
        case ID_AI_SSL:
            c.ai_skip_ssl = !c.ai_skip_ssl;
            desk_cfg_save();
            logf(L"设置：AI 跳过 SSL 证书验证 = %d", c.ai_skip_ssl ? 1 : 0);
            break;
        default:
            break;
    }
    render();
}

void act_seg(int id) {
    DeskConfig& c = desk_cfg();
    if (id >= ID_THEME_0 && id <= ID_THEME_1) {
        const int t = id - ID_THEME_0;
        if (c.theme == t) return;
        c.theme = t;
        desk_cfg_save();
        panels_apply_appearance();
        logf(L"设置：界面主题 = %ls", t == 1 ? L"浅色" : L"深夜");
        render();
    } else if (id >= ID_SORT_0 && id <= ID_SORT_2) {
        const int s = id - ID_SORT_0;
        if (c.sort_by == s) return;
        c.sort_by = s;
        desk_cfg_save();
        ::PostMessageW(desk_msg_window(), WM_DESKBOX_RESCAN, 0, 0);
        logf(L"设置：排序方式 = %d", s);
        render();
    } else if (id >= ID_OPEN_0 && id <= ID_OPEN_1) {
        const int m = id - ID_OPEN_0;
        if (c.open_mode == m) return;
        c.open_mode = m;
        desk_cfg_save();
        logf(L"设置：打开方式 = %ls", m == 1 ? L"单击打开" : L"双击打开");
        render();
    }
}

void cat_save_apply(const std::wstring& logmsg) {
    save_categories(g_cat_list);
    panels_reload_categories();
    ::PostMessageW(desk_msg_window(), WM_DESKBOX_RESCAN, 0, 0);
    if (!logmsg.empty()) log_line(logmsg);
}

std::wstring cat_new_id() {
    for (int k = 1;; ++k) {
        const std::wstring id = L"user_" + itow_(k);
        bool used = false;
        for (const auto& c : g_cat_list)
            if (c.id == id) {
                used = true;
                break;
            }
        if (!used) return id;
    }
}

std::wstring cat_new_label() {
    for (int k = 1;; ++k) {
        const std::wstring nm = (k == 1) ? std::wstring(L"新分类") : (L"新分类 " + itow_(k));
        bool used = false;
        for (const auto& c : g_cat_list)
            if (c.label_zh == nm) {
                used = true;
                break;
            }
        if (!used) return nm;
    }
}

void act_category(int idx, int act) {
    if (g_tab != 2 || idx < 0 || idx >= (int)g_cat_list.size()) return;
    if (act != 4) g_cat_confirm_del = -1;
    if (act == 0) {
        if (g_cat_sel == idx) return;
        g_cat_sel = idx;
        cat_ensure_visible(idx);
        build_layout();
        logf(L"设置：分类选中 %ls", g_cat_list[(size_t)idx].id.c_str());
        render();
        return;
    }
    if (act == 1) {
        if (idx == 0) return;
        std::swap(g_cat_list[(size_t)idx], g_cat_list[(size_t)(idx - 1)]);
        if (g_cat_sel == idx) g_cat_sel = idx - 1;
        else if (g_cat_sel == idx - 1) g_cat_sel = idx;
        cat_ensure_visible(idx - 1);
        build_layout();
        const std::wstring id = g_cat_list[(size_t)(idx - 1)].id;
        cat_save_apply(L"设置：分类上移 " + id + L"（第 " + itow_(idx) + L" 位）");
        render();
        return;
    }
    if (act == 2) {
        if (idx + 1 >= (int)g_cat_list.size()) return;
        std::swap(g_cat_list[(size_t)idx], g_cat_list[(size_t)(idx + 1)]);
        if (g_cat_sel == idx) g_cat_sel = idx + 1;
        else if (g_cat_sel == idx + 1) g_cat_sel = idx;
        cat_ensure_visible(idx + 1);
        build_layout();
        const std::wstring id = g_cat_list[(size_t)(idx + 1)].id;
        cat_save_apply(L"设置：分类下移 " + id + L"（第 " + itow_(idx + 2) + L" 位）");
        render();
        return;
    }
    if (act == 3) {
        Category& c = g_cat_list[(size_t)idx];
        c.hidden = !c.hidden;
        const std::wstring id = c.id;
        cat_save_apply(L"设置：分类隐藏 " + id + L" = " + (c.hidden ? L"1" : L"0"));
        render();
        return;
    }
    if (act == 4) {
        const std::wstring id = g_cat_list[(size_t)idx].id;
        if (!cat_can_delete(g_cat_list[(size_t)idx])) {
            logf(L"设置：分类 %ls 不可删除（保留分类）", id.c_str());
            render();
            return;
        }
        if (g_cat_confirm_del != idx) {
            g_cat_confirm_del = idx;
            logf(L"设置：分类删除待确认 %ls", id.c_str());
            render();
            return;
        }
        g_cat_confirm_del = -1;
        g_cat_list.erase(g_cat_list.begin() + (ptrdiff_t)idx);
        rules_reassign_deleted_category(id);
        if (g_cat_sel == idx) g_cat_sel = -1;
        else if (g_cat_sel > idx) --g_cat_sel;
        clamp_cat_scroll();
        build_layout();
        cat_save_apply(L"设置：分类删除 " + id + L"（条目回到「其他」）");
        render();
        return;
    }
}

void act_cat_add() {
    if (g_tab != 2) return;
    Category c;
    c.id = cat_new_id();
    c.label_zh = cat_new_label();
    c.emoji = L"🏷️";
    int pos = (int)g_cat_list.size();
    for (size_t i = 0; i < g_cat_list.size(); ++i)
        if (g_cat_list[i].id == L"other") {
            pos = (int)i;
            break;
        }
    g_cat_list.insert(g_cat_list.begin() + pos, std::move(c));
    g_cat_sel = pos;
    g_cat_confirm_del = -1;
    cat_ensure_visible(pos);
    logf(L"设置：分类新增 %ls = %ls", g_cat_list[(size_t)pos].id.c_str(),
         g_cat_list[(size_t)pos].label_zh.c_str());

    build_layout();
    g_focus_id = ID_CAT_NAME;
    g_caret = g_cat_list[(size_t)pos].label_zh.size();
    g_sel_anchor = g_caret;
    g_sel_on = false;
    g_view = 0;
    g_sel_drag = false;
    g_cat_orig_name = g_cat_list[(size_t)pos].label_zh;
    g_cat_orig_emoji = g_cat_list[(size_t)pos].emoji;
    ::SetFocus(g_hwnd);
    cat_save_apply(L"");
    render();
}

void cat_pick_image() {
    if (g_tab != 2 || g_cat_sel < 0 || g_cat_sel >= (int)g_cat_list.size()) return;
    wchar_t file[MAX_PATH] = {};
    OPENFILENAMEW ofn{};
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = g_hwnd;
    ofn.lpstrFilter =
        L"图片图标 (*.ico;*.png;*.jpg;*.jpeg;*.bmp;*.webp)\0*.ico;*.png;*.jpg;*.jpeg;*.bmp;*.webp\0"
        L"所有文件 (*.*)\0*.*\0";
    ofn.lpstrFile = file;
    ofn.nMaxFile = MAX_PATH;
    ofn.lpstrTitle = L"选择分类图标";
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_HIDEREADONLY | OFN_NOCHANGEDIR;
    if (!::GetOpenFileNameW(&ofn)) return;
    const std::wstring src = file;
    const std::wstring dir = cat_icon_dir();
    ::CreateDirectoryW(dir.c_str(), nullptr);
    std::wstring ext = path_ext_lower(src);
    if (ext.empty()) ext = L".png";
    const std::wstring id = g_cat_list[(size_t)g_cat_sel].id;

    const std::wstring fname = id + L"_" + std::to_wstring((unsigned long long)::GetTickCount64()) + ext;
    const std::wstring dst = path_join(dir, fname);
    if (!::CopyFileW(src.c_str(), dst.c_str(), FALSE)) {
        logf(L"设置：分类图标复制失败 %ls → %ls", src.c_str(), dst.c_str());
        render();
        return;
    }
    Category& c = g_cat_list[(size_t)g_cat_sel];
    c.icon_file = path_join(L"cat_icons", fname);
    g_cat_orig_emoji = c.emoji;
    build_layout();
    cat_save_apply(L"设置：分类图标 " + c.id + L" = 图片 " + path_base(dst));
    render();
}

void cat_clear_icon() {
    if (g_tab != 2 || g_cat_sel < 0 || g_cat_sel >= (int)g_cat_list.size()) return;
    Category& c = g_cat_list[(size_t)g_cat_sel];
    if (c.icon_file.empty()) return;
    c.icon_file.clear();
    build_layout();
    cat_save_apply(L"设置：分类图标 " + c.id + L" = emoji");
    render();
}

void act_button(int id) {
    switch (id) {
        case ID_RESET:
            panels_reset_layout();
            log_line(L"设置：已重置盒子位置");
            break;
        case ID_RESCAN:
            ::PostMessageW(desk_msg_window(), WM_DESKBOX_RESCAN, 0, 0);
            log_line(L"设置：请求重新扫描桌面");
            break;
        case ID_AI_TEST: {
            commit_focus();
            const DeskConfig& c = desk_cfg();
            const std::wstring base = trim_w(c.ai_api_base), key = trim_w(c.ai_api_key),
                                  model = trim_w(c.ai_model);
            if (base.empty() || key.empty() || model.empty()) {
                g_ai_test_report = L"❌ 请先填写接口地址、密钥和模型";
                log_line(L"AI 连接测试：未开始（接口地址 / 密钥 / 模型未填全）");
                break;
            }
            if (ai_test_running()) break;
            ai_test_start(base, key, model, c.ai_skip_ssl);
            g_ai_test_report.clear();
            logf(L"AI 连接测试：开始（接口 %ls，模型 %ls）", base.c_str(), model.c_str());
            break;
        }
        case ID_AI_RUN:
            commit_focus();
            ::PostMessageW(desk_msg_window(), WM_DESKBOX_AI_KICK, 0, 0);
            log_line(L"设置：请求立即识别未分类条目");
            break;
        case ID_AI_FETCH: {

            commit_focus();
            const DeskConfig& c = desk_cfg();
            const std::wstring base = trim_w(c.ai_api_base), key = trim_w(c.ai_api_key);
            if (base.empty() || key.empty()) {
                g_ai_test_report = L"❌ 请先填写接口地址和密钥，再获取模型";
                g_models_open = false;
                log_line(L"AI 获取模型：未开始（接口地址 / 密钥未填全）");
                break;
            }
            if (ai_models_running()) break;
            g_models.clear();
            g_models_open = false;
            g_models_scroll = 0;
            g_models_hover = -1;
            ai_models_start(base, key, c.ai_skip_ssl);
            logf(L"AI 获取模型：开始（接口 %ls）", base.c_str());
            break;
        }
        case ID_CAT_ADD:
            if (g_tab == 2) act_cat_add();
            break;
        case ID_CAT_PICK:
            if (g_tab == 2) {
                if (g_focus_id) commit_focus();
                cat_pick_image();
            }
            break;
        case ID_CAT_CLEAR_ICON:
            if (g_tab == 2) {
                if (g_focus_id) commit_focus();
                cat_clear_icon();
            }
            break;
        case ID_DONE:
            commit_focus();
            ::DestroyWindow(g_hwnd);
            return;
        default:
            break;
    }
    render();
}

void switch_tab(int t) {
    if (t == g_tab) return;
    commit_focus();
    g_tab = t;
    if (t != 1) g_ai_key_show = false;
    g_hover = ID_NONE;
    g_drag = 0;
    g_press = 0;
    g_models_open = false;
    g_models_hover = -1;
    g_unk_hover = -1;
    g_unk_scroll = 0;
    if (t == 2) {

        g_cat_list = panels_engine().categories();
        g_cat_sel = -1;
        g_cat_scroll = 0;
        g_cat_confirm_del = -1;
        g_cat_orig_name.clear();
        g_cat_orig_emoji.clear();
    }
    build_layout();
    if (g_hwnd && ::IsWindow(g_hwnd)) {
        ::SetWindowPos(g_hwnd, nullptr, 0, 0, g_lay.w, g_lay.h,
                       SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
    }
    g_last_snap.clear();
    const wchar_t* page = t == 1 ? L"AI 归类" : (t == 2 ? L"分类管理" : L"常规");
    logf(L"设置窗口：切换到「%ls」页", page);
    render();
}

void paste_clipboard() {
    if (!g_focus_id) return;
    std::wstring* p = input_ref(g_focus_id);
    if (!p) return;
    std::wstring txt;
    if (::OpenClipboard(g_hwnd)) {
        if (HANDLE h = ::GetClipboardData(CF_UNICODETEXT)) {
            if (const wchar_t* s = (const wchar_t*)::GlobalLock(h)) {
                txt = s;
                ::GlobalUnlock(h);
            }
        }
        ::CloseClipboard();
    }

    std::wstring clean;
    for (wchar_t ch : txt) {
        if (ch >= 32 && ch != 127) clean.push_back(ch);
    }
    if (clean.empty()) return;
    input_delete_sel(p);
    if (g_caret > p->size()) g_caret = p->size();
    if (p->size() >= 2048) return;
    if (p->size() + clean.size() > 2048) clean.resize(2048 - p->size());
    p->insert(g_caret, clean);
    g_caret += clean.size();
    input_clear_sel();
    desk_cfg_save();
}

void assign_unknown_category(size_t idx, const std::wstring& cat_id) {
    if (idx >= g_unk_list.size()) return;
    const PanelUnknown u = g_unk_list[idx];
    if (cat_id.empty()) {
        panels_engine().clear_override(u.path);
        logf(L"设置：未识别条目恢复自动分类：%ls", u.name.c_str());
    } else {
        panels_engine().set_override(u.path, cat_id);
        logf(L"设置：未识别条目手动分组：%ls → %ls", u.name.c_str(), cat_id.c_str());
    }
    ::PostMessageW(desk_msg_window(), WM_DESKBOX_RESCAN, 0, 0);

    render();
}

void unknown_item_menu(size_t idx) {
    if (idx >= g_unk_list.size()) return;
    const PanelUnknown u = g_unk_list[idx];
    const std::vector<Category>& cats = panels_engine().categories();
    HMENU m = ::CreatePopupMenu();
    ::AppendMenuW(m, MF_STRING | MF_GRAYED, 0, u.name.c_str());
    ::AppendMenuW(m, MF_SEPARATOR, 0, nullptr);
    HMENU sub = ::CreatePopupMenu();
    for (size_t i = 0; i < cats.size(); ++i) {
        if (cats[i].hidden) continue;
        UINT fl = MF_STRING;
        if (cats[i].id == u.cat_id) fl |= MF_CHECKED;
        ::AppendMenuW(sub, fl, 300 + (UINT_PTR)i, cats[i].title().c_str());
    }
    ::AppendMenuW(m, MF_POPUP, (UINT_PTR)sub, L"分配到分类");
    if (panels_engine().has_override(u.path))
        ::AppendMenuW(m, MF_STRING, 299, L"恢复自动分类");
    POINT scr{};
    ::GetCursorPos(&scr);
    ::SetForegroundWindow(g_hwnd);
    const int cmd = (int)::TrackPopupMenu(m, TPM_RETURNCMD | TPM_RIGHTBUTTON | TPM_NONOTIFY, scr.x, scr.y,
                                          0, g_hwnd, nullptr);
    ::DestroyMenu(m);
    ::PostMessageW(g_hwnd, WM_NULL, 0, 0);
    if (cmd == 0) return;
    if (cmd == 299) {
        assign_unknown_category(idx, L"");
    } else if (cmd >= 300) {
        const size_t ci = (size_t)(cmd - 300);
        if (ci < cats.size()) assign_unknown_category(idx, cats[ci].id);
    }
}

void update_hover(POINT pt) {
    const int h = hit_at(pt);
    const int nh = (h == ID_TITLE) ? ID_NONE : h;

    const int mh = models_drop_index(pt);
    const int uh = unknown_row_index(pt);
    if (nh != g_hover || mh != g_models_hover || uh != g_unk_hover) {
        g_hover = nh;
        g_models_hover = mh;
        g_unk_hover = uh;
        render();
    }
}

LRESULT CALLBACK settings_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
        case WM_NCHITTEST: {
            POINT pt{GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
            ::ScreenToClient(hwnd, &pt);
            bool on_tab = false;
            for (const auto& tb : g_lay.tabs) {
                if (in_rect(tb.rc, pt)) {
                    on_tab = true;
                    break;
                }
            }
            if (in_rect(g_lay.title_bar, pt) && !in_rect(g_lay.close_btn, pt) && !on_tab)
                return HTCAPTION;
            return HTCLIENT;
        }
        case WM_ERASEBKGND:
            return 1;
        case WM_PAINT: {
            PAINTSTRUCT ps{};
            ::BeginPaint(hwnd, &ps);
            ::EndPaint(hwnd, &ps);
            return 0;
        }
        case WM_MOUSEMOVE: {
            POINT pt{GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
            if (!g_tracking) {
                TRACKMOUSEEVENT tme{};
                tme.cbSize = sizeof(tme);
                tme.dwFlags = TME_LEAVE;
                tme.hwndTrack = hwnd;
                ::TrackMouseEvent(&tme);
                g_tracking = true;
            }
            if (g_sel_drag && g_focus_id) {
                const InputRow* in = find_input(g_focus_id);
                std::wstring* p = input_ref(g_focus_id);
                if (in && p) {
                    const std::wstring shown = input_shown(*in, *p);
                    input_ensure_view(*in, shown);
                    g_caret = input_hit_index(*in, shown, pt.x);
                    g_sel_on = (g_caret != g_sel_anchor);
                    render();
                }
                return 0;
            }
            if (g_drag) {
                for (const auto& s : g_lay.sliders) {
                    if (s.id != g_drag) continue;
                    int v = slider_value_at(s.track, pt.x, s.vmin, s.vmax);
                    if (s.step > 1) v = s.vmin + ((v - s.vmin + s.step / 2) / s.step) * s.step;
                    slider_apply(s.id, v);
                    break;
                }
            } else {
                update_hover(pt);
            }
            return 0;
        }
        case WM_MOUSELEAVE:
            g_tracking = false;
            if (g_hover != ID_NONE && !g_drag) {
                g_hover = ID_NONE;
                render();
            }
            return 0;
        case WM_MOUSEWHEEL: {

            if (g_tab == 1) {
                POINT pt{GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
                ::ScreenToClient(hwnd, &pt);
                int step = -((int)GET_WHEEL_DELTA_WPARAM(wp) / 120);
                if (step == 0) step = (GET_WHEEL_DELTA_WPARAM(wp) > 0) ? 1 : -1;
                if (g_models_open && in_rect(models_drop_rect(), pt)) {
                    const int old = g_models_scroll;
                    g_models_scroll += step * 2;
                    clamp_models_scroll();
                    if (g_models_scroll != old) render();
                    return 0;
                }
                if (in_rect(g_lay.ai_list, pt)) {
                    const int old = g_unk_scroll;
                    g_unk_scroll += step * 2;
                    clamp_unk_scroll();
                    if (g_unk_scroll != old) render();
                    return 0;
                }
            }
            if (g_tab == 2) {

                POINT pt{GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
                ::ScreenToClient(hwnd, &pt);
                if (in_rect(g_lay.cat_list, pt)) {
                    int step = -((int)GET_WHEEL_DELTA_WPARAM(wp) / 120);
                    if (step == 0) step = (GET_WHEEL_DELTA_WPARAM(wp) > 0) ? 1 : -1;
                    const int old = g_cat_scroll;
                    g_cat_scroll += step * 2;
                    clamp_cat_scroll();
                    if (g_cat_scroll != old) {
                        build_layout();
                        render();
                    }
                    return 0;
                }
            }
            break;
        }
        case WM_LBUTTONDOWN: {
            POINT pt{GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};

            if (g_tab == 1 && g_lay.key_eye.right > g_lay.key_eye.left &&
                in_rect(g_lay.key_eye, pt)) {
                g_ai_key_show = !g_ai_key_show;
                if (g_models_open) {
                    g_models_open = false;
                    g_models_hover = -1;
                }
                logf(L"设置：AI 密钥显示方式 = %ls", g_ai_key_show ? L"明文" : L"隐藏");
                render();
                return 0;
            }
            if (g_tab == 1 && g_models_open) {
                const int mi = models_drop_index(pt);
                if (mi >= 0) {
                    if (g_focus_id) commit_focus();
                    select_model(mi);
                    return 0;
                }
                g_models_open = false;
                g_models_hover = -1;
                render();
            }
            const int id = hit_at(pt);
            if (g_focus_id && id != g_focus_id) commit_focus();
            if (id == ID_CLOSE) {
                ::PostMessageW(hwnd, WM_CLOSE, 0, 0);
                return 0;
            }
            for (const auto& tb : g_lay.tabs) {
                if (tb.id == id) {
                    switch_tab(tb.id - ID_TAB_0);
                    return 0;
                }
            }
            if (id >= ID_CAT_ACTION_BASE) {
                act_category(cat_action_idx(id), cat_action_act(id));
                return 0;
            }
            if (is_input_id(id)) {
                if (g_focus_id != id) {
                    if (id == ID_CAT_NAME || id == ID_CAT_EMOJI) {
                        if (g_cat_sel >= 0 && g_cat_sel < (int)g_cat_list.size()) {
                            g_cat_orig_name = g_cat_list[(size_t)g_cat_sel].label_zh;
                            g_cat_orig_emoji = g_cat_list[(size_t)g_cat_sel].emoji;
                        }
                    }
                    g_focus_id = id;
                    g_sel_on = false;
                    g_view = 0;
                    ::SetFocus(hwnd);
                }

                if (const InputRow* in = find_input(id)) {
                    std::wstring* p = input_ref(id);
                    const std::wstring shown = p ? input_shown(*in, *p) : std::wstring();
                    const size_t hit = input_hit_index(*in, shown, pt.x);
                    const bool shift = (::GetKeyState(VK_SHIFT) & 0x8000) != 0;
                    if (shift) {
                        if (!g_sel_on) { g_sel_anchor = g_caret; g_sel_on = true; }
                        g_caret = hit;
                    } else {
                        g_caret = hit;
                        g_sel_anchor = hit;
                        g_sel_on = false;
                    }
                    g_sel_drag = true;
                    ::SetCapture(hwnd);
                }
                render();
                return 0;
            }
            for (const auto& t : g_lay.toggles) {
                if (t.id == id) {
                    act_toggle(id);
                    return 0;
                }
            }
            for (const auto& sr : g_lay.segrows) {
                for (const auto& sg : sr.segs) {
                    if (sg.id == id) {
                        act_seg(id);
                        return 0;
                    }
                }
            }
            for (const auto& s : g_lay.sliders) {
                if (s.id == id) {
                    g_drag = id;
                    ::SetCapture(hwnd);
                    int v = slider_value_at(s.track, pt.x, s.vmin, s.vmax);
                    if (s.step > 1) v = s.vmin + ((v - s.vmin + s.step / 2) / s.step) * s.step;
                    slider_apply(s.id, v);
                    return 0;
                }
            }
            for (const auto& b : g_lay.btns) {
                if (b.id == id) {
                    g_press = id;
                    ::SetCapture(hwnd);
                    render();
                    return 0;
                }
            }
            return 0;
        }
        case WM_LBUTTONUP: {
            POINT pt{GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
            const bool had_capture = (g_drag || g_press || g_sel_drag);
            if (g_sel_drag) {
                g_sel_drag = false;
                if (g_sel_on && g_sel_anchor == g_caret) g_sel_on = false;
            }
            if (g_drag) {
                const int dragged = g_drag;
                g_drag = 0;
                if (g_dirty) {
                    desk_cfg_save();
                    g_dirty = false;
                    if (dragged == ID_COLLAPSE_MS) {
                        logf(L"设置：鼠标移开后收起延迟 = %d ms", desk_cfg().auto_collapse_ms);
                    }
                }
            }
            const int press = g_press;
            g_press = 0;
            if (had_capture) ::ReleaseCapture();
            if (press) {
                if (hit_at(pt) == press) {
                    act_button(press);
                    return 0;
                }
            }
            update_hover(pt);
            render();
            return 0;
        }
        case WM_CAPTURECHANGED:
            if (g_sel_drag) {
                g_sel_drag = false;
                if (g_sel_on && g_sel_anchor == g_caret) g_sel_on = false;
            }
            if (g_drag || g_press) {
                if (g_drag && g_dirty) {
                    desk_cfg_save();
                    g_dirty = false;
                }
                g_drag = 0;
                g_press = 0;
                render();
            }
            return 0;
        case WM_RBUTTONUP: {

            POINT pt{GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
            const int idx = unknown_row_index(pt);
            if (idx >= 0) {
                g_unk_hover = idx;
                unknown_item_menu((size_t)idx);
                return 0;
            }
            return 0;
        }
        case WM_ACTIVATE:
            if (LOWORD(wp) == WA_INACTIVE) {
                g_hover = ID_NONE;
                g_tracking = false;
                render();
            }
            return 0;
        case WM_KEYDOWN: {
            if (g_focus_id) {
                std::wstring* p = input_ref(g_focus_id);
                const bool ctrl = (::GetKeyState(VK_CONTROL) & 0x8000) != 0;
                const bool shift = (::GetKeyState(VK_SHIFT) & 0x8000) != 0;
                auto move_caret = [&](size_t to, bool extend) {
                    if (!p) return;
                    if (to > p->size()) to = p->size();
                    if (extend) {
                        if (!g_sel_on) {
                            g_sel_anchor = g_caret;
                            g_sel_on = true;
                        }
                    } else {
                        g_sel_on = false;
                    }
                    g_caret = to;
                    if (!g_sel_on) g_sel_anchor = g_caret;
                };
                if (p && (wp == VK_LEFT || wp == VK_RIGHT)) {
                    if (input_has_sel() && !shift) {

                        size_t a = 0, b = 0;
                        input_sel_range(p->size(), a, b);
                        move_caret(wp == VK_LEFT ? a : b, false);
                    } else {
                        size_t to = g_caret;
                        if (wp == VK_LEFT) {
                            if (to > 0) --to;
                        } else {
                            if (to < p->size()) ++to;
                        }
                        move_caret(to, shift);
                    }
                    render();
                    return 0;
                }
                if (p && (wp == VK_HOME || wp == VK_END)) {
                    move_caret(wp == VK_HOME ? 0 : p->size(), shift);
                    render();
                    return 0;
                }
                if (p && wp == VK_DELETE) {
                    if (input_delete_sel(p)) {
                        desk_cfg_save();
                    } else if (g_caret < p->size()) {
                        p->erase(g_caret, 1);
                        input_clear_sel();
                        desk_cfg_save();
                    }
                    render();
                    return 0;
                }
                if (p && ctrl && wp == 'A') {

                    g_sel_anchor = 0;
                    g_caret = p->size();
                    g_sel_on = (p->size() > 0);
                    render();
                    return 0;
                }
                if (p && ctrl && wp == 'C') {
                    input_copy_sel();
                    return 0;
                }
                if (p && ctrl && wp == 'X') {
                    if (input_has_sel()) {
                        input_copy_sel();
                        if (input_delete_sel(p)) {
                            desk_cfg_save();
                            render();
                        }
                    }
                    return 0;
                }
                if (p && ctrl && wp == 'V') {
                    paste_clipboard();
                    render();
                    return 0;
                }
            }
            if (wp == VK_ESCAPE) {
                if (g_focus_id) {
                    commit_focus();
                    render();
                    return 0;
                }
                ::PostMessageW(hwnd, WM_CLOSE, 0, 0);
                return 0;
            }
            break;
        }
        case WM_CHAR: {
            if (!g_focus_id) break;
            if (g_models_open) {
                g_models_open = false;
                g_models_hover = -1;
            }
            std::wstring* p = input_ref(g_focus_id);
            if (!p) break;
            const wchar_t ch = (wchar_t)wp;
            if (ch == 8) {
                if (input_delete_sel(p)) {
                    desk_cfg_save();
                } else {
                    if (g_caret > p->size()) g_caret = p->size();
                    if (g_caret > 0) {
                        p->erase(g_caret - 1, 1);
                        --g_caret;
                        desk_cfg_save();
                    }
                    input_clear_sel();
                }
                render();
                return 0;
            }
            if (ch < 32 || ch == 127) return 0;
            if (input_has_sel()) input_delete_sel(p);
            if (p->size() >= 2048) {
                desk_cfg_save();
                render();
                return 0;
            }
            if (g_caret > p->size()) g_caret = p->size();
            p->insert(g_caret, 1, ch);
            ++g_caret;
            input_clear_sel();
            desk_cfg_save();
            render();
            return 0;
        }
        case WM_KILLFOCUS:
            if (g_focus_id) {
                commit_focus();
                render();
            }
            return 0;
        case WM_TIMER:
            if (wp == kSetTimer) {
                std::wstring rep;
                bool ok = false;
                if (ai_test_take(rep, ok)) {
                    g_ai_test_report = rep;
                    std::wstring flat = rep;
                    for (auto& ch : flat)
                        if (ch == L'\n' || ch == L'\r') ch = L' ';
                    logf(L"AI 连接测试：%ls", flat.c_str());
                }

                std::vector<std::wstring> models;
                std::wstring merr;
                if (ai_models_take(models, merr)) {
                    if (!merr.empty()) {
                        g_models.clear();
                        g_models_open = false;
                        g_ai_test_report = L"❌ 获取模型失败：" + merr;
                        logf(L"AI 获取模型：失败（%ls）", merr.c_str());
                    } else {
                        g_models = models;
                        g_models_open = true;
                        g_models_scroll = 0;
                        g_models_hover = -1;
                        std::wstring head = models.size() > 8
                                                ? join_w(std::vector<std::wstring>(models.begin(),
                                                                                   models.begin() + 8),
                                                         L"、") + L"…"
                                                : join_w(models, L"、");
                        logf(L"AI 获取模型：成功（%d 个：%ls）", (int)models.size(), head.c_str());
                        if (trim_w(desk_cfg().ai_model).empty() && !models.empty()) {
                            desk_cfg().ai_model = models[0];
                            desk_cfg_save();
                            logf(L"设置：AI 模型 = %ls", models[0].c_str());
                        }
                    }
                    if (g_tab == 1) render();
                }
                const PanelAiStats st = panels_ai_stats();
                const std::wstring snap =
                    itow_((long long)(ai_classify_running() ? 1 : 0)) + L"|" +
                    itow_((long long)ai_classify_progress()) + L"/" +
                    itow_((long long)ai_classify_total()) + L"|" + ai_last_msg() + L"|" +
                    itow_((long long)st.total) + L"," + itow_((long long)st.other) + L"," +
                    itow_((long long)st.ai_classified) + L"|" +
                    itow_((long long)(ai_test_running() ? 1 : 0)) + L"|" +
                    itow_((long long)(ai_models_running() ? 1 : 0)) + L"|" + g_ai_test_report + L"|" +
                    itow_((long long)g_focus_id) + L"|" + itow_((long long)g_unk_list.size());
                if (snap != g_last_snap) {
                    g_last_snap = snap;
                    if (g_tab == 1) {

                        std::vector<PanelUnknown> nl = panels_unknown_items(false);
                        bool changed = nl.size() != g_unk_list.size();
                        if (!changed) {

                            for (size_t i = 0; i < nl.size(); ++i) {
                                if (nl[i].path != g_unk_list[i].path || nl[i].name != g_unk_list[i].name ||
                                    nl[i].cat_id != g_unk_list[i].cat_id ||
                                    nl[i].cat_title != g_unk_list[i].cat_title ||
                                    nl[i].icon_source != g_unk_list[i].icon_source ||
                                    panels_engine().has_ai_entry(nl[i].path) !=
                                        panels_engine().has_ai_entry(g_unk_list[i].path)) {
                                    changed = true;
                                    break;
                                }
                            }
                        }
                        if (changed) {
                            g_unk_list = std::move(nl);
                            g_unk_icon.assign(g_unk_list.size(), 0);
                            clamp_unk_scroll();
                            log_unknown_list();
                        }
                        render();
                    }
                }
            }
            return 0;
        case WM_CLOSE:
            commit_focus();
            ::DestroyWindow(hwnd);
            return 0;
        case WM_NCDESTROY:
            if (::GetCapture() == hwnd) ::ReleaseCapture();
            ::KillTimer(hwnd, kSetTimer);
            commit_focus();
            g_hwnd = nullptr;
            g_drag = 0;
            g_press = 0;
            g_hover = 0;
            g_focus_id = 0;
            g_ai_key_show = false;
            g_last_snap.clear();
            log_line(L"设置窗口：已关闭");
            return 0;
        default:
            break;
    }
    return ::DefWindowProcW(hwnd, msg, wp, lp);
}

}

void settings_open_tab(int tab) {
    settings_open();
    if (tab >= 1 && tab <= 2 && g_hwnd && ::IsWindow(g_hwnd)) switch_tab(tab);
}

void settings_open() {
    if (g_hwnd && ::IsWindow(g_hwnd)) {
        build_layout();
        ::SetWindowPos(g_hwnd, nullptr, 0, 0, g_lay.w, g_lay.h, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
        render();
        ::ShowWindow(g_hwnd, SW_SHOWNORMAL);
        ::SetForegroundWindow(g_hwnd);
        ::SetTimer(g_hwnd, kSetTimer, kSetTimerMs, nullptr);
        ::SetWindowPos(g_hwnd, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE);
        ::SetWindowPos(g_hwnd, HWND_NOTOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE);
        return;
    }
    static bool reg = false;
    if (!reg) {
        WNDCLASSEXW wc{};
        wc.cbSize = sizeof(wc);
        wc.lpfnWndProc = settings_proc;
        wc.hInstance = ::GetModuleHandleW(nullptr);
        wc.hCursor = ::LoadCursorW(nullptr, IDC_ARROW);
        wc.lpszClassName = kSetClass;
        ::RegisterClassExW(&wc);
        reg = true;
    }
    g_tab = 0;
    g_focus_id = 0;
    g_ai_key_show = false;
    g_caret = 0;
    g_sel_anchor = 0;
    g_sel_on = false;
    g_view = 0;
    g_sel_drag = false;
    g_ai_test_report.clear();
    g_last_snap.clear();
    g_models.clear();
    g_models_open = false;
    g_models_scroll = 0;
    g_models_hover = -1;
    g_unk_list.clear();
    g_unk_icon.clear();
    g_unk_scroll = 0;
    g_unk_hover = -1;

    g_cat_list.clear();
    g_cat_sel = -1;
    g_cat_scroll = 0;
    g_cat_confirm_del = -1;
    g_cat_orig_name.clear();
    g_cat_orig_emoji.clear();
    build_layout();
    RECT wa{};
    ::SystemParametersInfoW(SPI_GETWORKAREA, 0, &wa, 0);
    const int x = wa.left + ((wa.right - wa.left) - g_lay.w) / 2;
    const int y = wa.top + ((wa.bottom - wa.top) - g_lay.h) / 2;
    g_hwnd = ::CreateWindowExW(WS_EX_LAYERED | WS_EX_TOOLWINDOW, kSetClass, L"DeskBox 设置", WS_POPUP, x, y,
                               g_lay.w, g_lay.h, nullptr, nullptr, ::GetModuleHandleW(nullptr), nullptr);
    if (!g_hwnd) {
        log_line(L"设置窗口：创建失败");
        return;
    }
    g_hover = 0;
    g_drag = 0;
    g_press = 0;
    g_dirty = false;
    render();
    ::ShowWindow(g_hwnd, SW_SHOW);
    ::SetForegroundWindow(g_hwnd);
    ::SetTimer(g_hwnd, kSetTimer, kSetTimerMs, nullptr);

    ::SetWindowPos(g_hwnd, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_SHOWWINDOW);
    ::SetWindowPos(g_hwnd, HWND_NOTOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE);
    logf(L"设置窗口：已打开（%dx%d）", g_lay.w, g_lay.h);
}

void settings_close() {
    if (g_hwnd && ::IsWindow(g_hwnd)) ::DestroyWindow(g_hwnd);
}

bool settings_is_open() { return g_hwnd && ::IsWindow(g_hwnd); }
