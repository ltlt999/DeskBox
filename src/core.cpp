#include "core.h"
#include "version.h"

#include <shlobj.h>
#include <shlwapi.h>

#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <cwchar>

std::string to_utf8(const std::wstring& w) {
    if (w.empty()) return std::string();
    int n = ::WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), nullptr, 0, nullptr, nullptr);
    if (n <= 0) return std::string();
    std::string out((size_t)n, '\0');
    ::WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), &out[0], n, nullptr, nullptr);
    return out;
}

std::wstring from_utf8(const std::string& s) {
    if (s.empty()) return std::wstring();
    int n = ::MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), nullptr, 0);
    if (n <= 0) return std::wstring();
    std::wstring out((size_t)n, L'\0');
    ::MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), &out[0], n);
    return out;
}

static std::wstring lc_map(const std::wstring& s, DWORD flag) {
    if (s.empty()) return std::wstring();

    int need = ::LCMapStringEx(LOCALE_NAME_INVARIANT, flag, s.c_str(), (int)s.size(),
                               nullptr, 0, nullptr, nullptr, 0);
    if (need <= 0) {
        std::wstring out = s;
        for (auto& c : out) c = (wchar_t)::towlower(c);
        return out;
    }
    std::wstring out((size_t)need, L'\0');
    int got = ::LCMapStringEx(LOCALE_NAME_INVARIANT, flag, s.c_str(), (int)s.size(),
                              &out[0], need, nullptr, nullptr, 0);
    if (got <= 0) return s;
    out.resize((size_t)got);
    return out;
}

std::wstring lower_w(const std::wstring& s) { return lc_map(s, LCMAP_LOWERCASE); }
std::wstring upper_w(const std::wstring& s) { return lc_map(s, LCMAP_UPPERCASE); }

static bool is_space_w(wchar_t c) {
    return c == L' ' || c == L'\t' || c == L'\n' || c == L'\r' || c == L'\f' || c == L'\v' ||
           c == 0x00A0 || c == 0x3000;
}

std::wstring trim_w(const std::wstring& s) {
    size_t a = 0, b = s.size();
    while (a < b && is_space_w(s[a])) ++a;
    while (b > a && is_space_w(s[b - 1])) --b;
    return s.substr(a, b - a);
}

std::wstring trim_chars(const std::wstring& s, const wchar_t* chars) {
    size_t a = 0, b = s.size();
    while (a < b && wcschr(chars, s[a])) ++a;
    while (b > a && wcschr(chars, s[b - 1])) --b;
    return s.substr(a, b - a);
}

std::vector<std::wstring> split_w(const std::wstring& s, wchar_t sep) {
    std::vector<std::wstring> out;
    std::wstring cur;
    for (wchar_t c : s) {
        if (c == sep) { out.push_back(cur); cur.clear(); }
        else cur.push_back(c);
    }
    out.push_back(cur);
    return out;
}

std::wstring replace_all(std::wstring s, const std::wstring& from, const std::wstring& to) {
    if (from.empty()) return s;
    size_t pos = 0;
    while ((pos = s.find(from, pos)) != std::wstring::npos) {
        s.replace(pos, from.size(), to);
        pos += to.size();
    }
    return s;
}

bool starts_with(const std::wstring& s, const std::wstring& p) {
    return s.size() >= p.size() && s.compare(0, p.size(), p) == 0;
}
bool ends_with(const std::wstring& s, const std::wstring& p) {
    return s.size() >= p.size() && s.compare(s.size() - p.size(), p.size(), p) == 0;
}
bool starts_with_i(const std::wstring& s, const std::wstring& p) {
    return starts_with(lower_w(s), lower_w(p));
}
bool ends_with_i(const std::wstring& s, const std::wstring& p) {
    return ends_with(lower_w(s), lower_w(p));
}
bool contains(const std::wstring& s, const std::wstring& sub) {
    if (sub.empty()) return false;
    return s.find(sub) != std::wstring::npos;
}

std::wstring join_w(const std::vector<std::wstring>& v, const std::wstring& sep) {
    std::wstring out;
    for (size_t i = 0; i < v.size(); ++i) {
        if (i) out += sep;
        out += v[i];
    }
    return out;
}

std::wstring fmt_w(const wchar_t* fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    wchar_t buf[4096];
    int n = _vsnwprintf_s(buf, _countof(buf), _TRUNCATE, fmt, ap);
    va_end(ap);
    if (n < 0) n = _countof(buf) - 1;
    return std::wstring(buf, (size_t)n);
}

std::wstring itow_(long long v) { return fmt_w(L"%lld", v); }

std::wstring dtow_(double v) {
    if (v == (double)(long long)v && v > -1e15 && v < 1e15)
        return fmt_w(L"%lld", (long long)v);
    wchar_t buf[64];
    swprintf(buf, 64, L"%.17g", v);
    return std::wstring(buf);
}

std::wstring path_norm(const std::wstring& in) {
    if (in.empty()) return L".";
    std::wstring path = in;
    for (auto& c : path) if (c == L'/') c = L'\\';

    int initial_slashes = 0;
    if (path.size() >= 1 && path[0] == L'\\') {
        initial_slashes = 1;
        if (path.size() >= 2 && path[1] == L'\\' && !(path.size() >= 3 && path[2] == L'\\'))
            initial_slashes = 2;
    }

    std::vector<std::wstring> comps = split_w(path, L'\\');
    std::vector<std::wstring> out;
    for (auto& comp : comps) {
        if (comp.empty() || comp == L".") continue;
        if (comp != L".." || (initial_slashes == 0 && out.empty()) ||
            (!out.empty() && out.back() == L"..")) {
            out.push_back(comp);
        } else if (!out.empty()) {
            out.pop_back();
        }
    }

    std::wstring res = join_w(out, L"\\");
    if (initial_slashes == 1) res = L"\\" + res;
    else if (initial_slashes == 2) res = L"\\\\" + res;
    if (res.empty()) res = L".";

    return res;
}

std::wstring path_key(const std::wstring& p) { return lower_w(path_norm(p)); }

std::wstring path_base(const std::wstring& p) {
    std::wstring s = p;
    while (!s.empty() && (s.back() == L'\\' || s.back() == L'/')) s.pop_back();
    size_t i = s.find_last_of(L"\\/");
    return (i == std::wstring::npos) ? s : s.substr(i + 1);
}

std::wstring path_dir(const std::wstring& p) {
    size_t i = p.find_last_of(L"\\/");
    if (i == std::wstring::npos) return L"";
    if (i == 0) return p.substr(0, 1);
    return p.substr(0, i);
}

static size_t splitext_pos(const std::wstring& name) {
    size_t dot = name.rfind(L'.');
    if (dot == std::wstring::npos || dot == 0) return std::wstring::npos;

    bool all_dots = true;
    for (wchar_t c : name) if (c != L'.') { all_dots = false; break; }
    if (all_dots) return std::wstring::npos;
    return dot;
}

std::wstring path_ext_lower(const std::wstring& p) {
    std::wstring name = path_base(p);
    size_t dot = splitext_pos(name);
    if (dot == std::wstring::npos) return L"";
    return lower_w(name.substr(dot));
}

std::wstring path_stem(const std::wstring& p) {
    std::wstring name = path_base(p);
    size_t dot = splitext_pos(name);
    return (dot == std::wstring::npos) ? name : name.substr(0, dot);
}

std::wstring path_join(const std::wstring& a, const std::wstring& b) {
    if (a.empty()) return b;
    if (b.empty()) return a;
    std::wstring r = a;
    if (r.back() != L'\\' && r.back() != L'/') r += L'\\';
    return r + b;
}

std::wstring path_join3(const std::wstring& a, const std::wstring& b, const std::wstring& c) {
    return path_join(path_join(a, b), c);
}

bool path_exists(const std::wstring& p) {
    return ::GetFileAttributesW(p.c_str()) != INVALID_FILE_ATTRIBUTES;
}
bool path_is_dir(const std::wstring& p) {
    DWORD a = ::GetFileAttributesW(p.c_str());
    return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY);
}
bool path_is_file(const std::wstring& p) {
    DWORD a = ::GetFileAttributesW(p.c_str());
    return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY);
}

std::wstring exe_path() {
    wchar_t buf[MAX_PATH * 2];
    DWORD n = ::GetModuleFileNameW(nullptr, buf, _countof(buf));
    if (n == 0) return L"";
    return path_norm(std::wstring(buf, n));
}

std::wstring software_dir() { return path_dir(exe_path()); }

Json Json::make_bool(bool v) { Json j; j.type = BOOL; j.b = v; return j; }
Json Json::make_int(long long v) { Json j; j.type = NUM; j.num = (double)v; j.num_is_int = true; return j; }
Json Json::make_num(double v) { Json j; j.type = NUM; j.num = v; j.num_is_int = false; return j; }
Json Json::make_str(const std::wstring& v) { Json j; j.type = STR; j.str = to_utf8(v); return j; }
Json Json::make_arr() { Json j; j.type = ARR; return j; }
Json Json::make_obj() { Json j; j.type = OBJ; return j; }

bool Json::as_bool(bool d) const {
    if (type == BOOL) return b;
    if (type == NUM) return num != 0;
    return d;
}
long long Json::as_int(long long d) const {
    if (type == NUM) return (long long)num;
    if (type == BOOL) return b ? 1 : 0;
    return d;
}
double Json::as_double(double d) const {
    if (type == NUM) return num;
    return d;
}
std::wstring Json::as_wstr(const std::wstring& d) const {
    if (type == STR) return from_utf8(str);
    return d;
}
size_t Json::size() const {
    if (type == ARR) return arr.size();
    if (type == OBJ) return obj.size();
    return 0;
}
const Json* Json::find(const std::string& key) const {
    if (type != OBJ) return nullptr;
    for (auto& kv : obj) if (kv.first == key) return &kv.second;
    return nullptr;
}
const Json* Json::find(const std::wstring& key) const { return find(to_utf8(key)); }

Json& Json::set(const std::wstring& key, Json v) {
    if (type != OBJ) { type = OBJ; obj.clear(); }
    std::string k = to_utf8(key);
    for (auto& kv : obj) if (kv.first == k) { kv.second = std::move(v); return kv.second; }
    obj.emplace_back(k, std::move(v));
    return obj.back().second;
}
Json& Json::set(const std::wstring& key, bool v) { return set(key, make_bool(v)); }
Json& Json::set(const std::wstring& key, int v) { return set(key, make_int(v)); }
Json& Json::set(const std::wstring& key, const std::wstring& v) { return set(key, make_str(v)); }

Json& Json::set(const std::wstring& key, const wchar_t* v) {
    return set(key, std::wstring(v ? v : L""));
}
Json& Json::push(Json v) {
    if (type != ARR) { type = ARR; arr.clear(); }
    arr.push_back(std::move(v));
    return *this;
}
std::vector<std::wstring> Json::as_wstr_list() const {
    std::vector<std::wstring> out;
    if (type != ARR) return out;
    for (auto& e : arr) if (e.type == STR) out.push_back(from_utf8(e.str));
    return out;
}
Json& Json::set_wstr_list(const std::wstring& key, const std::vector<std::wstring>& v) {
    Json a = make_arr();
    for (auto& s : v) a.push(make_str(s));
    return set(key, std::move(a));
}

static void dump_escaped(const std::string& s, std::string& out) {
    out += '"';
    for (unsigned char c : s) {
        switch (c) {
            case '"': out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            case '\b': out += "\\b"; break;
            case '\f': out += "\\f"; break;
            default:
                if (c < 0x20) {
                    char b[8];
                    snprintf(b, sizeof(b), "\\u%04x", c);
                    out += b;
                } else {
                    out += (char)c;
                }
        }
    }
    out += '"';
}

static void dump_num(const Json& j, std::string& out) {
    if (j.num_is_int && j.num > -9.0e15 && j.num < 9.0e15) {
        char b[32];
        snprintf(b, sizeof(b), "%lld", (long long)j.num);
        out += b;
    } else {
        char b[40];
        double v = j.num;
        if (v == (double)(long long)v && v > -9.0e15 && v < 9.0e15)
            snprintf(b, sizeof(b), "%lld", (long long)v);
        else
            snprintf(b, sizeof(b), "%.9g", v);
        out += b;
    }
}

static void dump_rec(const Json& j, int indent, int depth, std::string& out) {
    auto nl = [&](int d) {
        if (indent < 0) return;
        out += '\n';
        out.append((size_t)(indent * d), ' ');
    };
    switch (j.type) {
        case Json::NUL: out += "null"; break;
        case Json::BOOL: out += j.b ? "true" : "false"; break;
        case Json::NUM: dump_num(j, out); break;
        case Json::STR: dump_escaped(j.str, out); break;
        case Json::ARR:
            if (j.arr.empty()) { out += "[]"; break; }
            out += '[';
            for (size_t i = 0; i < j.arr.size(); ++i) {
                if (i) out += ',';
                nl(depth + 1);
                dump_rec(j.arr[i], indent, depth + 1, out);
            }
            nl(depth);
            out += ']';
            break;
        case Json::OBJ:
            if (j.obj.empty()) { out += "{}"; break; }
            out += '{';
            for (size_t i = 0; i < j.obj.size(); ++i) {
                if (i) out += ',';
                nl(depth + 1);
                dump_escaped(j.obj[i].first, out);
                out += ':';
                if (indent >= 0) out += ' ';
                dump_rec(j.obj[i].second, indent, depth + 1, out);
            }
            nl(depth);
            out += '}';
            break;
    }
}

std::string Json::dump(int indent) const {
    std::string out;
    out.reserve(256);
    dump_rec(*this, indent, 0, out);
    return out;
}

namespace {
struct P {
    const char* s;
    size_t i, n;
    bool ok = true;
    void ws() {
        while (i < n && (s[i] == ' ' || s[i] == '\t' || s[i] == '\n' || s[i] == '\r')) ++i;
    }
    bool lit(const char* w) {
        size_t l = strlen(w);
        if (i + l > n || memcmp(s + i, w, l) != 0) return false;
        i += l;
        return true;
    }
    void put_utf8(unsigned cp, std::string& out) {
        if (cp < 0x80) out += (char)cp;
        else if (cp < 0x800) {
            out += (char)(0xC0 | (cp >> 6));
            out += (char)(0x80 | (cp & 0x3F));
        } else if (cp < 0x10000) {
            out += (char)(0xE0 | (cp >> 12));
            out += (char)(0x80 | ((cp >> 6) & 0x3F));
            out += (char)(0x80 | (cp & 0x3F));
        } else {
            out += (char)(0xF0 | (cp >> 18));
            out += (char)(0x80 | ((cp >> 12) & 0x3F));
            out += (char)(0x80 | ((cp >> 6) & 0x3F));
            out += (char)(0x80 | (cp & 0x3F));
        }
    }
    unsigned hex4() {
        unsigned v = 0;
        for (int k = 0; k < 4 && i < n; ++k, ++i) {
            char c = s[i];
            v <<= 4;
            if (c >= '0' && c <= '9') v |= (unsigned)(c - '0');
            else if (c >= 'a' && c <= 'f') v |= (unsigned)(c - 'a' + 10);
            else if (c >= 'A' && c <= 'F') v |= (unsigned)(c - 'A' + 10);
            else { ok = false; return 0; }
        }
        return v;
    }
    std::string parse_str() {
        std::string out;
        ++i;
        while (i < n) {
            char c = s[i++];
            if (c == '"') return out;
            if (c == '\\') {
                if (i >= n) break;
                char e = s[i++];
                switch (e) {
                    case '"': out += '"'; break;
                    case '\\': out += '\\'; break;
                    case '/': out += '/'; break;
                    case 'n': out += '\n'; break;
                    case 'r': out += '\r'; break;
                    case 't': out += '\t'; break;
                    case 'b': out += '\b'; break;
                    case 'f': out += '\f'; break;
                    case 'u': {
                        unsigned cp = hex4();
                        if (cp >= 0xD800 && cp <= 0xDBFF && i + 1 < n && s[i] == '\\' && s[i + 1] == 'u') {
                            i += 2;
                            unsigned lo = hex4();
                            if (lo >= 0xDC00 && lo <= 0xDFFF)
                                cp = 0x10000 + ((cp - 0xD800) << 10) + (lo - 0xDC00);
                        }
                        put_utf8(cp, out);
                        break;
                    }
                    default: ok = false; return out;
                }
            } else {
                out += c;
            }
        }
        ok = false;
        return out;
    }
    Json parse_val() {
        ws();
        if (i >= n) { ok = false; return Json(); }
        char c = s[i];
        if (c == '{') {
            ++i;
            Json o = Json::make_obj();
            ws();
            if (i < n && s[i] == '}') { ++i; return o; }
            while (i < n && ok) {
                ws();
                if (i >= n || s[i] != '"') { ok = false; break; }
                std::string k = parse_str();
                ws();
                if (i >= n || s[i] != ':') { ok = false; break; }
                ++i;
                Json v = parse_val();
                o.obj.emplace_back(k, std::move(v));
                ws();
                if (i < n && s[i] == ',') { ++i; continue; }
                if (i < n && s[i] == '}') { ++i; break; }
                ok = false;
                break;
            }
            return o;
        }
        if (c == '[') {
            ++i;
            Json a = Json::make_arr();
            ws();
            if (i < n && s[i] == ']') { ++i; return a; }
            while (i < n && ok) {
                Json v = parse_val();
                a.arr.push_back(std::move(v));
                ws();
                if (i < n && s[i] == ',') { ++i; continue; }
                if (i < n && s[i] == ']') { ++i; break; }
                ok = false;
                break;
            }
            return a;
        }
        if (c == '"') {
            Json j = Json::make_str(L"");
            j.str = parse_str();
            return j;
        }
        if (lit("true")) return Json::make_bool(true);
        if (lit("false")) return Json::make_bool(false);
        if (lit("null")) return Json();

        size_t st = i;
        if (i < n && (s[i] == '-' || s[i] == '+')) ++i;
        bool is_int = true;
        while (i < n && ((s[i] >= '0' && s[i] <= '9') || s[i] == '.' || s[i] == 'e' || s[i] == 'E' ||
                         s[i] == '-' || s[i] == '+')) {
            if (s[i] == '.' || s[i] == 'e' || s[i] == 'E') is_int = false;
            ++i;
        }
        if (i == st) { ok = false; return Json(); }
        std::string tok(s + st, i - st);
        Json j;
        j.type = Json::NUM;
        j.num = strtod(tok.c_str(), nullptr);
        j.num_is_int = is_int;
        return j;
    }
};
}

bool Json::parse(const std::string& text, Json& out) {
    P p{text.c_str(), 0, text.size()};

    if (p.n >= 3 && (unsigned char)p.s[0] == 0xEF && (unsigned char)p.s[1] == 0xBB &&
        (unsigned char)p.s[2] == 0xBF)
        p.i = 3;
    Json v = p.parse_val();
    if (!p.ok) return false;
    out = std::move(v);
    return true;
}

bool json_read_file(const std::wstring& path, Json& out) {
    HANDLE h = ::CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE,
                             nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    LARGE_INTEGER sz{};
    if (!::GetFileSizeEx(h, &sz) || sz.QuadPart > 32 * 1024 * 1024) {
        ::CloseHandle(h);
        return false;
    }
    std::string buf((size_t)sz.QuadPart, '\0');
    DWORD got = 0;
    BOOL r = buf.empty() ? TRUE : ::ReadFile(h, &buf[0], (DWORD)buf.size(), &got, nullptr);
    ::CloseHandle(h);
    if (!r) return false;
    buf.resize(got);
    return Json::parse(buf, out);
}

bool json_write_file(const std::wstring& path, const Json& v, int indent) {
    std::string text = v.dump(indent);
    std::wstring dir = path_dir(path);
    if (!dir.empty()) ::CreateDirectoryW(dir.c_str(), nullptr);
    HANDLE h = ::CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS,
                             FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    DWORD wrote = 0;
    BOOL r = text.empty() ? TRUE : ::WriteFile(h, text.data(), (DWORD)text.size(), &wrote, nullptr);
    ::CloseHandle(h);
    return r && wrote == text.size();
}

const wchar_t* kAppName = L"DeskBox";
const wchar_t* kAppDisplayName = L"DeskBox 桌面整理面板";

const wchar_t* app_version() { return DOCKBOX_VERSION_W; }

std::wstring app_build_stamp() {
    wchar_t path[MAX_PATH] = {};
    if (!::GetModuleFileNameW(nullptr, path, MAX_PATH)) return L"";

    HANDLE f = ::CreateFileW(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr,
                             OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (f == INVALID_HANDLE_VALUE) return L"";

    std::wstring out;
    HANDLE map = ::CreateFileMappingW(f, nullptr, PAGE_READONLY, 0, 0, nullptr);
    if (map) {
        const auto* base = static_cast<const unsigned char*>(::MapViewOfFile(map, FILE_MAP_READ, 0, 0, 0));
        if (base) {
            DWORD pe = 0;
            std::memcpy(&pe, base + 0x3c, sizeof(pe));
            if (pe > 0 && pe < 0x1000 && std::memcmp(base + pe, "PE\0\0", 4) == 0) {
                DWORD ts = 0;
                std::memcpy(&ts, base + pe + 8, sizeof(ts));
                if (ts >= 1000000000u) {
                    ULONGLONG ticks = (ULONGLONG)ts * 10000000ULL + 116444736000000000ULL;
                    FILETIME utc{(DWORD)(ticks & 0xFFFFFFFFu), (DWORD)(ticks >> 32)};
                    FILETIME local{};
                    SYSTEMTIME st{};
                    if (::FileTimeToLocalFileTime(&utc, &local) &&
                        ::FileTimeToSystemTime(&local, &st)) {
                        wchar_t buf[32] = {};
                        swprintf(buf, 32, L"%04d-%02d-%02d %02d:%02d", st.wYear, st.wMonth,
                                 st.wDay, st.wHour, st.wMinute);
                        out = buf;
                    }
                }
            }
            ::UnmapViewOfFile(base);
        }
        ::CloseHandle(map);
    }
    ::CloseHandle(f);
    return out;
}

std::wstring app_version_line() {
    const std::wstring b = app_build_stamp();
    return b.empty() ? std::wstring(app_version()) : (std::wstring(app_version()) + L"（" + b + L"）");
}

static std::wstring g_data_root;
static bool g_data_root_decided = false;

static bool dir_writable(const std::wstring& p) {
    if (!::CreateDirectoryW(p.c_str(), nullptr)) {
        DWORD e = ::GetLastError();
        if (e != ERROR_ALREADY_EXISTS) return false;
    }
    std::wstring t = path_join(p, L".writetest");
    HANDLE h = ::CreateFileW(t.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS,
                             FILE_ATTRIBUTE_TEMPORARY, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    ::CloseHandle(h);
    ::DeleteFileW(t.c_str());
    return true;
}

static std::wstring legacy_dir() {
    wchar_t buf[MAX_PATH * 2];
    DWORD n = ::GetEnvironmentVariableW(L"APPDATA", buf, _countof(buf));
    if (n > 0 && n < _countof(buf)) return path_join(buf, kAppName);
    return path_join(L"C:\\Users\\Public", kAppName);
}

static void migrate_dir(const std::wstring& src, const std::wstring& dst) {
    if (path_key(src) == path_key(dst)) return;
    if (!path_is_dir(src)) return;
    ::CreateDirectoryW(dst.c_str(), nullptr);
    WIN32_FIND_DATAW fd{};
    HANDLE h = ::FindFirstFileW(path_join(src, L"*").c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE) return;
    do {
        if (wcscmp(fd.cFileName, L".") == 0 || wcscmp(fd.cFileName, L"..") == 0) continue;
        std::wstring s = path_join(src, fd.cFileName);
        std::wstring d = path_join(dst, fd.cFileName);
        if (path_exists(d)) continue;
        ::MoveFileExW(s.c_str(), d.c_str(), MOVEFILE_COPY_ALLOWED);
    } while (::FindNextFileW(h, &fd));
    ::FindClose(h);
}

std::wstring data_root() {
    if (g_data_root_decided) return g_data_root;

    std::wstring chosen;
    wchar_t env[MAX_PATH * 2];

    DWORD n = ::GetEnvironmentVariableW(L"DESKBOX_HOME", env, _countof(env));
    if (!(n > 0 && n < _countof(env) && trim_w(env).size() > 0)) {
        n = ::GetEnvironmentVariableW(L"DOCKBOX_HOME", env, _countof(env));
    }
    if (n > 0 && n < _countof(env) && trim_w(env).size() > 0) {
        chosen = path_norm(env);
    } else {
        std::wstring sw = software_dir();
        std::wstring portable = path_join(sw, L"data");
        bool marker = path_exists(path_join(sw, L"portable.txt"));
        bool have = path_is_dir(portable);
        if (marker || have) {
            if (dir_writable(portable)) chosen = portable;
        } else if (dir_writable(portable)) {
            chosen = portable;
        }
        if (chosen.empty()) chosen = legacy_dir();
        else migrate_dir(legacy_dir(), chosen);
    }
    if (!::CreateDirectoryW(chosen.c_str(), nullptr) && !path_is_dir(chosen)) {
        chosen = legacy_dir();
        ::CreateDirectoryW(chosen.c_str(), nullptr);
    }
    g_data_root = chosen;
    g_data_root_decided = true;
    return g_data_root;
}

std::wstring appdata_dir_() { return data_root(); }
std::wstring icon_cache_dir() {
    std::wstring d = path_join(path_join(data_root(), L"cache"), L"icons");
    ::CreateDirectoryW(path_join(data_root(), L"cache").c_str(), nullptr);
    ::CreateDirectoryW(d.c_str(), nullptr);
    return d;
}
std::wstring config_file() { return path_join(data_root(), L"config.json"); }
std::wstring overrides_file() { return path_join(data_root(), L"overrides.json"); }
std::wstring order_file() { return path_join(data_root(), L"order.json"); }
std::wstring names_file() { return path_join(data_root(), L"names.json"); }
std::wstring rules_file() { return path_join(data_root(), L"categorize.json"); }
std::wstring unknown_file() { return path_join(data_root(), L"unknown.json"); }
std::wstring ai_cache_file() { return path_join(data_root(), L"ai_classify.json"); }
std::wstring excluded_file() { return path_join(data_root(), L"excluded.json"); }
std::wstring locked_file() { return path_join(data_root(), L"locked.json"); }
std::wstring hidden_state_file() { return path_join(data_root(), L"desktop_hidden.json"); }
std::wstring session_hidden_state_file() {
    return path_join(data_root(), L"desktop_hidden_session.json");
}
std::wstring local_games_file() { return path_join(data_root(), L"local_games.json"); }

bool is_portable() { return path_key(data_root()) != path_key(legacy_dir()); }

AppConfig AppConfig::load() {
    AppConfig c;
    Json j;
    if (!json_read_file(config_file(), j) || !j.is_obj()) return c;
    auto gb = [&](const wchar_t* k, bool d) {
        const Json* v = j.find(k);
        return (v && v->type == Json::BOOL) ? v->b : d;
    };
    auto gi = [&](const wchar_t* k, int d) {
        const Json* v = j.find(k);
        return (v && v->type == Json::NUM) ? (int)v->num : d;
    };
    auto gw = [&](const wchar_t* k, const std::wstring& d) {
        const Json* v = j.find(k);
        return (v && v->type == Json::STR) ? v->as_wstr(d) : d;
    };
    c.auto_hide_desktop_icons = gb(L"auto_hide_desktop_icons", c.auto_hide_desktop_icons);
    c.session_organize = gb(L"session_organize", c.session_organize);
    c.start_on_boot = gb(L"start_on_boot", c.start_on_boot);
    c.resident_mode = gb(L"resident_mode", c.resident_mode);
    c.auto_minimize_on_start = gb(L"auto_minimize_on_start", c.auto_minimize_on_start);
    c.hover_expand = gb(L"hover_expand", c.hover_expand);
    c.auto_collapse_sec = gi(L"auto_collapse_sec", c.auto_collapse_sec);
    c.dock_auto_hide = gb(L"dock_auto_hide", c.dock_auto_hide);
    c.dock_topmost = gb(L"dock_topmost", c.dock_topmost);
    c.fullscreen_guard = gb(L"fullscreen_guard", c.fullscreen_guard);
    c.gpu_compose = gb(L"gpu_compose", c.gpu_compose);
    c.dock_monitor = gi(L"dock_monitor", c.dock_monitor);
    c.ui_lang = gw(L"ui_lang", c.ui_lang);
    if (c.ui_lang != L"en-US") c.ui_lang = L"zh-CN";
    c.dock_mode = gw(L"dock_mode", c.dock_mode);
    c.topbar_category = gw(L"topbar_category", L"");
    c.topbar_cols = gi(L"topbar_cols", 0);
    c.topbar_show_empty = gb(L"topbar_show_empty", c.topbar_show_empty);
    c.topbar_auto_width = gb(L"topbar_auto_width", c.topbar_auto_width);
    c.corner_radius = gi(L"corner_radius", c.corner_radius);
    c.dock_opacity = gi(L"dock_opacity", c.dock_opacity);
    c.dock_edge = gw(L"dock_edge", c.dock_edge);
    c.box_icon_size = gi(L"box_icon_size", c.box_icon_size);
    c.squircle_icons = gb(L"squircle_icons", c.squircle_icons);
    c.tooltip_hints = gb(L"tooltip_hints", c.tooltip_hints);
    c.ui_font_face = gw(L"ui_font_face", c.ui_font_face);
    c.ui_font_scale = gi(L"ui_font_scale", c.ui_font_scale);
    if (const Json* v = j.find(L"category_hidden")) c.category_hidden = v->as_wstr_list();
    if (const Json* v = j.find(L"handle_collapsed"); v && v->is_obj())
        for (auto& kv : v->obj) c.handle_collapsed[from_utf8(kv.first)] = kv.second.as_bool();
    if (const Json* v = j.find(L"topbar_geometry"); v && v->is_obj()) {
        const Json* x = v->find("x"); const Json* y = v->find("y");
        const Json* w = v->find("w"); const Json* h = v->find("h");
        if (x && x->type == Json::NUM) c.topbar_x = (int)x->num;
        if (y && y->type == Json::NUM) c.topbar_y = (int)y->num;
        if (w && w->type == Json::NUM) c.topbar_w = (int)w->num;
        if (h && h->type == Json::NUM) c.topbar_h = (int)h->num;
    }
    c.ai_classify = gb(L"ai_classify", c.ai_classify);
    c.ai_api_base = gw(L"ai_api_base", c.ai_api_base);
    c.ai_api_key = gw(L"ai_api_key", c.ai_api_key);
    c.ai_model = gw(L"ai_model", c.ai_model);
    c.ai_skip_ssl = gb(L"ai_skip_ssl", c.ai_skip_ssl);
    c.ai_min_score = gi(L"ai_min_score", c.ai_min_score);

    if (c.corner_radius < 0 || c.corner_radius > 40) c.corner_radius = 12;
    if (c.dock_opacity < 5 || c.dock_opacity > 100) c.dock_opacity = 80;
    if (c.topbar_cols < 0 || c.topbar_cols > 16) c.topbar_cols = 0;
    if (c.box_icon_size < 24 || c.box_icon_size > 256) c.box_icon_size = 64;
    if (c.auto_collapse_sec < 0 || c.auto_collapse_sec > 10) c.auto_collapse_sec = 1;
    if (c.dock_monitor < 0 || c.dock_monitor > 16) c.dock_monitor = 0;
    return c;
}

Json AppConfig::to_json() const {
    Json j = Json::make_obj();
    j.set(L"auto_hide_desktop_icons", auto_hide_desktop_icons);
    j.set(L"session_organize", session_organize);
    j.set(L"start_on_boot", start_on_boot);
    j.set(L"resident_mode", resident_mode);
    j.set(L"auto_minimize_on_start", auto_minimize_on_start);
    j.set(L"hover_expand", hover_expand);
    j.set(L"auto_collapse_sec", auto_collapse_sec);
    j.set(L"dock_auto_hide", dock_auto_hide);
    j.set(L"dock_topmost", dock_topmost);
    j.set(L"fullscreen_guard", fullscreen_guard);
    j.set(L"gpu_compose", gpu_compose);
    j.set(L"dock_monitor", dock_monitor);
    j.set(L"ui_lang", ui_lang);
    j.set(L"dock_mode", dock_mode);
    Json g = Json::make_obj();
    g.set(L"x", topbar_x); g.set(L"y", topbar_y);
    g.set(L"w", topbar_w); g.set(L"h", topbar_h);
    j.set(L"topbar_geometry", std::move(g));
    j.set(L"topbar_category", topbar_category);
    j.set(L"topbar_cols", topbar_cols);
    j.set(L"topbar_show_empty", topbar_show_empty);
    j.set(L"topbar_auto_width", topbar_auto_width);
    j.set(L"corner_radius", corner_radius);
    j.set(L"dock_opacity", dock_opacity);
    j.set(L"dock_edge", dock_edge);
    j.set(L"box_icon_size", box_icon_size);
    j.set(L"squircle_icons", squircle_icons);
    j.set(L"tooltip_hints", tooltip_hints);
    j.set(L"ui_font_face", ui_font_face);
    j.set(L"ui_font_scale", ui_font_scale);
    j.set_wstr_list(L"category_hidden", category_hidden);
    Json hc = Json::make_obj();
    for (auto& kv : handle_collapsed) hc.set(kv.first, kv.second);
    j.set(L"handle_collapsed", std::move(hc));
    j.set(L"ai_classify", ai_classify);
    j.set(L"ai_api_base", ai_api_base);
    j.set(L"ai_api_key", ai_api_key);
    j.set(L"ai_model", ai_model);
    j.set(L"ai_skip_ssl", ai_skip_ssl);
    j.set(L"ai_min_score", ai_min_score);
    return j;
}

void AppConfig::save() const { json_write_file(config_file(), to_json(), 2); }

static bool g_icon_squircle = true;
bool icon_squircle_enabled() { return g_icon_squircle; }
void icon_squircle_set(bool on) { g_icon_squircle = on; }

static CRITICAL_SECTION g_log_cs;
static bool g_log_cs_init = false;
static FILE* g_log_fp = nullptr;
static std::wstring g_log_file;

std::wstring log_path() { return path_join(data_root(), L"dockbox.log"); }

static bool g_log_bom_written = false;

void log_open(const std::wstring& path) {
    if (!g_log_cs_init) {
        ::InitializeCriticalSection(&g_log_cs);
        g_log_cs_init = true;
    }
    ::EnterCriticalSection(&g_log_cs);
    if (g_log_fp) { fclose(g_log_fp); g_log_fp = nullptr; }
    g_log_file = path;
    g_log_bom_written = false;
    if (!g_log_file.empty()) g_log_fp = _wfopen(g_log_file.c_str(), L"ab");
    ::LeaveCriticalSection(&g_log_cs);
}

void log_close() {
    if (!g_log_cs_init) return;
    ::EnterCriticalSection(&g_log_cs);
    if (g_log_fp) { fclose(g_log_fp); g_log_fp = nullptr; }
    ::LeaveCriticalSection(&g_log_cs);
}

void log_line(const std::wstring& msg) {
    if (!g_log_cs_init || !g_log_fp) return;
    ::EnterCriticalSection(&g_log_cs);
    if (g_log_fp) {
        SYSTEMTIME st{};
        ::GetLocalTime(&st);
        wchar_t head[64];
        swprintf(head, 64, L"[%04d-%02d-%02d %02d:%02d:%02d] ", st.wYear, st.wMonth,
                 st.wDay, st.wHour, st.wMinute, st.wSecond);

        std::string line = to_utf8(std::wstring(head) + msg) + "\n";
        if (!g_log_bom_written) {
            const unsigned char bom[3] = {0xEF, 0xBB, 0xBF};
            fwrite(bom, 1, 3, g_log_fp);
            g_log_bom_written = true;
        }
        fwrite(line.data(), 1, line.size(), g_log_fp);
        fflush(g_log_fp);
    }
    ::LeaveCriticalSection(&g_log_cs);
}

void logf(const wchar_t* fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    wchar_t buf[4096];
    int n = _vsnwprintf_s(buf, _countof(buf), _TRUNCATE, fmt, ap);
    va_end(ap);
    if (n < 0) n = _countof(buf) - 1;
    log_line(std::wstring(buf, (size_t)n));
}

bool reg_read_dword(HKEY root, const std::wstring& sub, const wchar_t* name, DWORD& out) {
    HKEY k = nullptr;
    if (::RegOpenKeyExW(root, sub.c_str(), 0, KEY_READ, &k) != ERROR_SUCCESS) return false;
    DWORD type = 0, sz = sizeof(DWORD), v = 0;
    LONG r = ::RegQueryValueExW(k, name, nullptr, &type, (LPBYTE)&v, &sz);
    ::RegCloseKey(k);
    if (r != ERROR_SUCCESS || type != REG_DWORD) return false;
    out = v;
    return true;
}

bool reg_write_dword(HKEY root, const std::wstring& sub, const wchar_t* name, DWORD v) {
    HKEY k = nullptr;
    if (::RegCreateKeyExW(root, sub.c_str(), 0, nullptr, 0, KEY_SET_VALUE, nullptr, &k, nullptr) !=
        ERROR_SUCCESS)
        return false;
    LONG r = ::RegSetValueExW(k, name, 0, REG_DWORD, (const BYTE*)&v, sizeof(v));
    ::RegCloseKey(k);
    return r == ERROR_SUCCESS;
}

bool reg_delete_value(HKEY root, const std::wstring& sub, const wchar_t* name) {
    HKEY k = nullptr;
    if (::RegOpenKeyExW(root, sub.c_str(), 0, KEY_SET_VALUE, &k) != ERROR_SUCCESS) return false;
    LONG r = ::RegDeleteValueW(k, name);
    ::RegCloseKey(k);
    return r == ERROR_SUCCESS;
}

bool reg_read_str(HKEY root, const std::wstring& sub, const wchar_t* name, std::wstring& out) {
    HKEY k = nullptr;
    if (::RegOpenKeyExW(root, sub.c_str(), 0, KEY_READ, &k) != ERROR_SUCCESS) return false;
    wchar_t buf[4096];
    DWORD type = 0, sz = sizeof(buf) - 2;
    LONG r = ::RegQueryValueExW(k, name, nullptr, &type, (LPBYTE)buf, &sz);
    ::RegCloseKey(k);
    if (r != ERROR_SUCCESS || (type != REG_SZ && type != REG_EXPAND_SZ)) return false;
    buf[sz / sizeof(wchar_t)] = 0;
    out = buf;
    return true;
}

bool reg_write_str(HKEY root, const std::wstring& sub, const wchar_t* name, const std::wstring& v) {
    HKEY k = nullptr;
    if (::RegCreateKeyExW(root, sub.c_str(), 0, nullptr, 0, KEY_SET_VALUE, nullptr, &k, nullptr) !=
        ERROR_SUCCESS)
        return false;
    LONG r = ::RegSetValueExW(k, name, 0, REG_SZ, (const BYTE*)v.c_str(),
                              (DWORD)((v.size() + 1) * sizeof(wchar_t)));
    ::RegCloseKey(k);
    return r == ERROR_SUCCESS;
}

bool reg_value_exists(HKEY root, const std::wstring& sub, const wchar_t* name) {
    HKEY k = nullptr;
    if (::RegOpenKeyExW(root, sub.c_str(), 0, KEY_READ, &k) != ERROR_SUCCESS) return false;
    LONG r = ::RegQueryValueExW(k, name, nullptr, nullptr, nullptr, nullptr);
    ::RegCloseKey(k);
    return r == ERROR_SUCCESS;
}

std::wstring hash_hex(const std::wstring& s) {

    uint64_t h = 1469598103934665603ULL;
    const unsigned char* p = (const unsigned char*)s.data();
    size_t n = s.size() * sizeof(wchar_t);
    for (size_t i = 0; i < n; ++i) {
        h ^= p[i];
        h *= 1099511628211ULL;
    }
    uint64_t h2 = h ^ (h >> 33);
    h2 *= 0xff51afd7ed558ccdULL;
    h2 ^= h2 >> 33;
    return fmt_w(L"%016llx%016llx", (unsigned long long)h, (unsigned long long)h2);
}

uint64_t now_ms() {
    LARGE_INTEGER f{}, c{};
    ::QueryPerformanceFrequency(&f);
    ::QueryPerformanceCounter(&c);
    if (f.QuadPart == 0) return (uint64_t)::GetTickCount64();
    return (uint64_t)((double)c.QuadPart * 1000.0 / (double)f.QuadPart);
}
