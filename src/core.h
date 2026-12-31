#pragma once

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif

#include <windows.h>

#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

std::string to_utf8(const std::wstring& w);
std::wstring from_utf8(const std::string& s);

std::wstring lower_w(const std::wstring& s);
std::wstring upper_w(const std::wstring& s);

std::wstring trim_w(const std::wstring& s);
std::wstring trim_chars(const std::wstring& s, const wchar_t* chars);
std::vector<std::wstring> split_w(const std::wstring& s, wchar_t sep);
std::wstring replace_all(std::wstring s, const std::wstring& from, const std::wstring& to);
bool starts_with(const std::wstring& s, const std::wstring& p);
bool ends_with(const std::wstring& s, const std::wstring& p);
bool starts_with_i(const std::wstring& s, const std::wstring& p);
bool ends_with_i(const std::wstring& s, const std::wstring& p);
bool contains(const std::wstring& s, const std::wstring& sub);
std::wstring join_w(const std::vector<std::wstring>& v, const std::wstring& sep);
std::wstring fmt_w(const wchar_t* fmt, ...);

std::wstring itow_(long long v);
std::wstring dtow_(double v);

std::wstring path_norm(const std::wstring& p);

std::wstring path_key(const std::wstring& p);
std::wstring path_base(const std::wstring& p);
std::wstring path_dir(const std::wstring& p);
std::wstring path_ext_lower(const std::wstring& p);
std::wstring path_join(const std::wstring& a, const std::wstring& b);
std::wstring path_join3(const std::wstring& a, const std::wstring& b, const std::wstring& c);
std::wstring path_stem(const std::wstring& p);
bool path_exists(const std::wstring& p);
bool path_is_dir(const std::wstring& p);
bool path_is_file(const std::wstring& p);

std::wstring exe_path();
std::wstring software_dir();

class Json {
public:
    enum Type { NUL, BOOL, NUM, STR, ARR, OBJ };

    Type type = NUL;
    bool b = false;
    double num = 0;
    bool num_is_int = true;
    std::string str;
    std::vector<Json> arr;
    std::vector<std::pair<std::string, Json>> obj;

    Json() = default;
    static Json make_bool(bool v);
    static Json make_int(long long v);
    static Json make_num(double v);
    static Json make_str(const std::wstring& v);
    static Json make_arr();
    static Json make_obj();

    bool is_null() const { return type == NUL; }
    bool is_obj() const { return type == OBJ; }
    bool is_arr() const { return type == ARR; }
    bool is_str() const { return type == STR; }

    bool as_bool(bool d = false) const;
    long long as_int(long long d = 0) const;
    double as_double(double d = 0) const;
    std::wstring as_wstr(const std::wstring& d = L"") const;

    size_t size() const;
    const Json* find(const std::string& key) const;
    const Json* find(const std::wstring& key) const;
    Json& set(const std::wstring& key, Json v);
    Json& set(const std::wstring& key, bool v);
    Json& set(const std::wstring& key, int v);
    Json& set(const std::wstring& key, const std::wstring& v);

    Json& set(const std::wstring& key, const wchar_t* v);
    Json& push(Json v);

    std::vector<std::wstring> as_wstr_list() const;
    Json& set_wstr_list(const std::wstring& key, const std::vector<std::wstring>& v);

    std::string dump(int indent = 2) const;
    static bool parse(const std::string& text, Json& out);
};

bool json_read_file(const std::wstring& path, Json& out);
bool json_write_file(const std::wstring& path, const Json& v, int indent = 2);

extern const wchar_t* kAppName;
extern const wchar_t* kAppDisplayName;

const wchar_t* app_version();

std::wstring app_build_stamp();

std::wstring app_version_line();

std::wstring data_root();
std::wstring appdata_dir_();
std::wstring icon_cache_dir();
std::wstring config_file();
std::wstring overrides_file();
std::wstring order_file();
std::wstring names_file();
std::wstring rules_file();
std::wstring unknown_file();

std::wstring ai_cache_file();
std::wstring excluded_file();

std::wstring locked_file();
std::wstring hidden_state_file();

std::wstring session_hidden_state_file();
std::wstring local_games_file();
bool is_portable();

struct AppConfig {

    bool auto_hide_desktop_icons = false;

    bool session_organize = true;
    bool start_on_boot = false;
    bool resident_mode = true;
    bool auto_minimize_on_start = false;
    bool hover_expand = false;
    int auto_collapse_sec = 1;
    bool dock_auto_hide = true;
    bool dock_topmost = false;

    bool fullscreen_guard = true;

    bool gpu_compose = true;

    int dock_monitor = 0;

    std::wstring ui_lang = L"zh-CN";
    std::wstring dock_mode = L"edge";
    int topbar_x = -1, topbar_y = -1, topbar_w = 0, topbar_h = 0;
    std::wstring topbar_category;
    int topbar_cols = 0;

    bool topbar_show_empty = true;

    bool topbar_auto_width = true;
    int corner_radius = 12;
    int dock_opacity = 80;
    std::wstring dock_edge = L"right";
    int box_icon_size = 64;

    bool squircle_icons = true;
    bool tooltip_hints = true;

    std::wstring ui_font_face = L"Microsoft YaHei UI";
    int ui_font_scale = 115;
    std::vector<std::wstring> category_hidden;
    std::map<std::wstring, bool> handle_collapsed;

    bool ai_classify = false;
    std::wstring ai_api_base;
    std::wstring ai_api_key;
    std::wstring ai_model = L"deepseek-v4-flash";
    bool ai_skip_ssl = false;
    int ai_min_score = 30;

    static AppConfig load();
    void save() const;
    Json to_json() const;
};

bool icon_squircle_enabled();
void icon_squircle_set(bool on);

void log_open(const std::wstring& path);
void log_close();
void log_line(const std::wstring& msg);
std::wstring log_path();
void logf(const wchar_t* fmt, ...);

bool reg_read_dword(HKEY root, const std::wstring& sub, const wchar_t* name, DWORD& out);
bool reg_write_dword(HKEY root, const std::wstring& sub, const wchar_t* name, DWORD v);
bool reg_delete_value(HKEY root, const std::wstring& sub, const wchar_t* name);
bool reg_read_str(HKEY root, const std::wstring& sub, const wchar_t* name, std::wstring& out);
bool reg_write_str(HKEY root, const std::wstring& sub, const wchar_t* name, const std::wstring& v);
bool reg_value_exists(HKEY root, const std::wstring& sub, const wchar_t* name);

std::wstring hash_hex(const std::wstring& s);

uint64_t now_ms();
