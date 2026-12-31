#pragma once

#include <windows.h>

#include <map>
#include <string>
#include <utility>
#include <vector>

#include "core.h"
#include "model.h"
#include "rules.h"

constexpr UINT WM_DESKBOX_RESCAN = WM_APP + 51;
constexpr UINT WM_DESKBOX_ORGANIZE = WM_APP + 52;
constexpr UINT WM_DESKBOX_OPEN_SETTINGS = WM_APP + 53;
constexpr UINT WM_DESKBOX_AI_DONE = WM_APP + 54;
constexpr UINT WM_DESKBOX_AI_KICK = WM_APP + 55;

HWND desk_msg_window();

struct DeskConfig {
    int icon_size = 64;
    int opacity = 90;
    int max_cols = 4;
    int max_rows = 6;
    bool topmost = false;
    bool organize_mode = true;
    bool hotkey_enabled = true;
    bool auto_start = false;
    bool hover_expand = true;
    int auto_collapse_ms = 350;
    bool bar_autohide = false;
    bool sys_icons_in_bar = false;
    int open_mode = 0;
    int theme = 0;
    int sort_by = 0;
    std::wstring font_face = L"Microsoft YaHei UI";
    int font_scale = 110;
    std::wstring lang = L"zh-CN";

    bool ai_enabled = false;
    bool ai_auto = false;
    bool ai_skip_ssl = false;
    std::wstring ai_api_base;
    std::wstring ai_api_key;
    std::wstring ai_model;

    std::map<std::wstring, std::pair<int, int>> panel_pos;
    std::vector<std::wstring> collapsed;

    static DeskConfig load();
    void save() const;
};

std::wstring desk_config_file();
DeskConfig& desk_cfg();
void desk_cfg_load();
void desk_cfg_save();

void panels_init();

RulesEngine& panels_engine();

void panels_reload_categories();

void panels_rebuild(std::vector<DockItem> items);

void panels_destroy_all();

void panels_set_visible(bool vis);

void panels_repaint_desktop_under_bar();
bool panels_visible();

bool panels_attached();

void panels_apply_appearance();

void panels_reset_layout();

void panels_sync_zorder();

void panels_sync_desktop_layer();

std::vector<std::wstring> panels_all_paths();

int panels_count();

struct PanelUnknown {
    std::wstring path;
    std::wstring name;
    std::wstring target;
    std::wstring vendor;

    std::wstring icon_source;
    std::wstring cat_id;
    std::wstring cat_title;
};

struct PanelAiStats {
    int total = 0;
    int other = 0;
    int ai_classified = 0;
};

std::vector<PanelUnknown> panels_unknown_items(bool only_unasked);

PanelAiStats panels_ai_stats();

void desk_hotkey_apply();

void desk_autostart_apply(bool on);
