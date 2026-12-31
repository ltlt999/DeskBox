#pragma once

#include <string>
#include <vector>

#include "core.h"
#include "model.h"

std::vector<std::wstring> desktop_dirs();
std::vector<std::wstring> scan_desktop(bool include_public = true);
HWND find_defview_host();
bool desktop_icons_visible();
bool set_desktop_icons(bool show, int retries = 3);
void refresh_desktop_folder();

std::wstring shortcut_base_name(const std::wstring& exe_path);
struct ShortcutInfo {
    std::wstring target;
    std::wstring args;
    std::wstring icon_location;
    int icon_index = 0;
    std::wstring name;
    std::wstring aumid;
};
ShortcutInfo parse_shortcut(const std::wstring& path);

struct UrlInfo {
    std::wstring url;
    std::wstring icon_location;
    int icon_index = 0;
    std::wstring name;
};
UrlInfo parse_url(const std::wstring& path);

struct VersionInfo {
    std::wstring product, desc, company;
};
VersionInfo exe_version_info(const std::wstring& exe_path);

std::wstring icon_pack_dir();
void icon_pack_ensure_dir();

DockItem build_item(const std::wstring& path);

void gdiplus_ensure();

void gdiplus_release();

HBITMAP icon_bitmap(const std::wstring& source, int size);

const BYTE* icon_pixels(const std::wstring& source, int size, int* w, int* h);

HICON icon_hicon(const std::wstring& source, int size);
void icon_cache_clear();

bool icon_master_probe(const std::wstring& path, std::vector<BYTE>& px, int& w, int& h);

void icon_candidates_probe(const std::wstring& path);

bool icon_window_probe(const std::wstring& exe_or_lnk, std::vector<BYTE>& px, int& w, int& h);

struct HideResult {
    int added = 0, total = 0, skipped = 0, failed = 0;

    int adopted = 0;
    bool explorer_adjusted = false, blocked = false;
};
struct RestoreResult {
    int restored = 0, missing = 0, failed = 0;

    int remaining = 0;
    bool explorer_restored = false;
};
struct HideStatus {
    bool active = false;
    int count = 0;
    int explorer_shows_hidden = -1;
    bool blocked = false;
};

std::vector<std::wstring> desktop_files();
std::vector<std::pair<std::wstring, unsigned>> hidden_entries();
int hidden_file_count();
bool desktop_files_hidden();
bool explorer_shows_hidden();
bool set_explorer_shows_hidden(bool show);
HideResult hide_desktop_files(bool adjust_explorer);
RestoreResult restore_desktop_files();

HideStatus hide_status();

void hide_status_invalidate();

HideResult hide_session_files(const std::vector<std::wstring>& paths, bool adjust_explorer);
RestoreResult restore_session_files();
HideStatus session_hide_status();
void session_hide_status_invalidate();

bool unhide_desktop_file(const std::wstring& path);

void forget_hidden_record(const std::wstring& path);

struct SysIcon {
    const wchar_t* key;
    const wchar_t* label;
    const wchar_t* clsid;
};
const std::vector<SysIcon>& system_icons();

std::vector<std::wstring> desktop_view_texts();
bool sys_icon_enabled(const SysIcon& ic);
bool set_sys_icon(const SysIcon& ic, bool on);
bool show_all_system_icons();
void refresh_shell();
bool open_desktop_icon_settings(HWND owner);

bool autorun_enabled();
bool set_autorun(bool enabled);

Json gamelib_scan();

Json gamelib_load_cached(bool force_refresh);

bool shell_open(const std::wstring& path);

bool shell_reveal(const std::wstring& path);

bool shell_reveal_real(const std::wstring& path);

std::wstring shortcut_target(const std::wstring& path);

bool shell_delete_to_recycle_bin(const std::wstring& path);
std::wstring get_folder_path(int csidl);
