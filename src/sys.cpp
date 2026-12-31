#include "sys.h"

#include <objidl.h>
#include <gdiplus.h>
#include <shlobj.h>
#include <shobjidl.h>
#include <knownfolders.h>
#include <shlwapi.h>
#include <shellapi.h>
#include <commctrl.h>
#include <commoncontrols.h>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <map>
#include <set>
#include <unordered_map>

#include "locator.h"
#include "ui.h"
#include "rules.h"

#pragma comment(lib, "gdiplus.lib")

static ULONG_PTR g_gdip_token = 0;
static bool g_gdip_ready = false;

void gdiplus_ensure() {
    if (g_gdip_ready) return;
    Gdiplus::GdiplusStartupInput input;
    if (Gdiplus::GdiplusStartup(&g_gdip_token, &input, nullptr) == Gdiplus::Ok)
        g_gdip_ready = true;
    else
        g_gdip_ready = true;
}

void gdiplus_release() {
    if (!g_gdip_ready) return;
    Gdiplus::GdiplusShutdown(g_gdip_token);
    g_gdip_ready = false;
    g_gdip_token = 0;
}

std::wstring get_folder_path(int csidl) {
    wchar_t buf[MAX_PATH * 2];
    if (SUCCEEDED(::SHGetFolderPathW(nullptr, csidl, nullptr, SHGFP_TYPE_CURRENT, buf)))
        return path_norm(buf);
    return L"";
}

std::vector<std::wstring> desktop_dirs() {

    {
        wchar_t env[MAX_PATH * 2];
        DWORD n = ::GetEnvironmentVariableW(L"DOCKBOX_DESKTOP_DIR", env, _countof(env));
        if (n > 0 && n < _countof(env)) {
            std::wstring d = path_norm(env);
            if (!d.empty()) return {d};
        }
    }
    std::vector<std::wstring> dirs;
    std::wstring a = get_folder_path(CSIDL_DESKTOPDIRECTORY);
    std::wstring b = get_folder_path(CSIDL_COMMON_DESKTOPDIRECTORY);
    if (!a.empty()) dirs.push_back(a);
    if (!b.empty()) dirs.push_back(b);
    std::vector<std::wstring> out;
    std::set<std::wstring> seen;
    for (auto& d : dirs) {
        std::wstring k = path_key(d);
        if (!seen.count(k)) {
            seen.insert(k);
            out.push_back(d);
        }
    }
    return out;
}

std::vector<std::wstring> scan_desktop(bool include_public) {
    std::vector<std::wstring> items;
    for (auto& folder : desktop_dirs()) {
        if (!include_public && lower_w(folder).find(L"public") != std::wstring::npos) continue;
        WIN32_FIND_DATAW fd{};
        HANDLE h = ::FindFirstFileW(path_join(folder, L"*").c_str(), &fd);
        if (h == INVALID_HANDLE_VALUE) continue;
        do {
            std::wstring name = fd.cFileName;
            if (name == L"." || name == L"..") continue;
            std::wstring full = path_join(folder, name);
            std::wstring low = lower_w(name);
            if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
                items.push_back(full);
            } else if (ends_with(low, L".lnk") || ends_with(low, L".url")) {
                items.push_back(full);
            } else if (!starts_with(low, L"desktop.ini") && !starts_with(low, L"thumb")) {
                items.push_back(full);
            }
        } while (::FindNextFileW(h, &fd));
        ::FindClose(h);
    }
    std::vector<std::wstring> out;
    std::set<std::wstring> seen;
    for (auto& p : items) {
        std::wstring k = path_key(p);
        if (!seen.count(k)) {
            seen.insert(k);
            out.push_back(p);
        }
    }
    std::sort(out.begin(), out.end(), [](const std::wstring& a, const std::wstring& b) {
        std::wstring la = lower_w(a), lb = lower_w(b);
        return la < lb;
    });
    return out;
}

static HWND find_child_by_class(HWND parent, const wchar_t* cls) {
    struct Ctx {
        const wchar_t* cls;
        HWND found;
    } ctx{cls, nullptr};
    ::EnumChildWindows(
        parent,
        [](HWND h, LPARAM lp) -> BOOL {
            Ctx* c = (Ctx*)lp;
            wchar_t buf[256];
            if (::GetClassNameW(h, buf, 256) && _wcsicmp(buf, c->cls) == 0) {
                c->found = h;
                return FALSE;
            }
            return TRUE;
        },
        (LPARAM)&ctx);
    return ctx.found;
}

static HWND find_defview(HWND host) {
    HWND f = nullptr;
    ::EnumChildWindows(
        host,
        [](HWND h, LPARAM lp) -> BOOL {
            HWND* p = (HWND*)lp;
            wchar_t buf[256];
            if (::GetClassNameW(h, buf, 256) && _wcsicmp(buf, L"SHELLDLL_DefView") == 0) {
                *p = h;
                return FALSE;
            }
            return TRUE;
        },
        (LPARAM)&f);
    return f;
}

HWND find_defview_host() {
    HWND progman = ::FindWindowW(L"Progman", nullptr);
    if (progman && ::IsWindow(progman)) {
        HWND dv = find_defview(progman);
        if (dv) return dv;
    }
    HWND found = nullptr;
    struct Ctx { HWND found; } ctx{nullptr};
    ::EnumWindows(
        [](HWND h, LPARAM lp) -> BOOL {
            Ctx* c = (Ctx*)lp;
            wchar_t buf[256];
            if (::GetClassNameW(h, buf, 256) && _wcsicmp(buf, L"WorkerW") == 0) {
                HWND dv = find_defview(h);
                if (dv) { c->found = dv; return FALSE; }
            }
            return TRUE;
        },
        (LPARAM)&ctx);
    found = ctx.found;
    return found;
}

static HWND desktop_listview() {
    HWND dv = find_defview_host();
    if (!dv) return nullptr;
    return find_child_by_class(dv, L"SysListView32");
}

bool desktop_icons_visible() {
    HWND lv = desktop_listview();
    if (!lv) return true;
    return ::IsWindowVisible(lv) != FALSE;
}

bool set_desktop_icons(bool show, int retries) {
    for (int i = 0; i < retries; ++i) {
        if (desktop_icons_visible() == show) return true;
        HWND dv = find_defview_host();
        if (!dv) return false;
        ::SendMessageW(dv, WM_COMMAND, 0x7402, 0);
        ::Sleep(200);
    }
    return desktop_icons_visible() == show;
}

void refresh_desktop_folder() {
    for (auto& d : desktop_dirs()) {
        ::SHChangeNotify(SHCNE_UPDATEDIR, SHCNF_PATHW | SHCNF_FLUSH, d.c_str(), nullptr);
    }
}

ShortcutInfo parse_shortcut(const std::wstring& path) {
    ShortcutInfo out;
    out.name = path_stem(path);
    IShellLinkW* link = nullptr;
    if (FAILED(::CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER,
                                  IID_IShellLinkW, (void**)&link)) || !link)
        return out;
    IPersistFile* pf = nullptr;
    if (SUCCEEDED(link->QueryInterface(IID_IPersistFile, (void**)&pf)) && pf) {
        if (SUCCEEDED(pf->Load(path.c_str(), STGM_READ))) {
            wchar_t buf[MAX_PATH * 2];
            WIN32_FIND_DATAW fd{};
            if (SUCCEEDED(link->GetPath(buf, MAX_PATH * 2, &fd, SLGP_UNCPRIORITY)))
                out.target = trim_w(buf);
            if (out.target.empty() && SUCCEEDED(link->GetPath(buf, MAX_PATH * 2, &fd, 0)))
                out.target = trim_w(buf);
            if (SUCCEEDED(link->GetArguments(buf, MAX_PATH * 2))) out.args = trim_w(buf);

            {
                std::wstring a = out.args;
                const std::wstring key = L"AppsFolder\\";
                const size_t p = a.find(key);
                if (p != std::wstring::npos) out.aumid = trim_w(a.substr(p + key.size()));
            }

            if (out.aumid.empty()) {
                PIDLIST_ABSOLUTE pidl = nullptr;
                if (SUCCEEDED(link->GetIDList(&pidl)) && pidl) {
                    PWSTR nm = nullptr;
                    if (SUCCEEDED(::SHGetNameFromIDList(pidl, SIGDN_PARENTRELATIVEPARSING, &nm)) && nm) {
                        std::wstring s = nm;
                        if (s.find(L'!') != std::wstring::npos && s.find(L'\\') == std::wstring::npos &&
                            s.find(L':') == std::wstring::npos)
                            out.aumid = s;
                        ::CoTaskMemFree(nm);
                    }
                    ::CoTaskMemFree(pidl);
                }
            }
            int idx = 0;
            wchar_t ib[MAX_PATH * 2] = {0};
            if (SUCCEEDED(link->GetIconLocation(ib, MAX_PATH * 2, &idx))) {
                std::wstring loc = trim_w(ib);
                if (!loc.empty()) {
                    out.icon_location = loc;
                    out.icon_index = idx;
                }
            }
        }
        pf->Release();
    }
    link->Release();
    return out;
}

UrlInfo parse_url(const std::wstring& path) {
    UrlInfo out;
    out.name = path_stem(path);
    HANDLE h = ::CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr,
                             OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return out;
    LARGE_INTEGER sz{};
    if (!::GetFileSizeEx(h, &sz) || sz.QuadPart <= 0 || sz.QuadPart > 1 << 20) {
        ::CloseHandle(h);
        return out;
    }
    std::string raw((size_t)sz.QuadPart, '\0');
    DWORD got = 0;
    BOOL ok = ::ReadFile(h, &raw[0], (DWORD)raw.size(), &got, nullptr);
    ::CloseHandle(h);
    if (!ok) return out;
    raw.resize(got);

    std::wstring text;
    bool utf16 = false;
    if (raw.size() >= 2 && (unsigned char)raw[0] == 0xFF && (unsigned char)raw[1] == 0xFE)
        utf16 = true;
    else if (raw.size() >= 2 && (unsigned char)raw[1] == 0x00)
        utf16 = true;
    if (utf16) {
        text.assign((const wchar_t*)(raw.data() + ((raw.size() >= 2 && (unsigned char)raw[0] == 0xFF) ? 2 : 0)),
                    (got - ((raw.size() >= 2 && (unsigned char)raw[0] == 0xFF) ? 2 : 0)) / 2);
    } else {
        text = from_utf8(raw);
    }
    if (!text.empty() && text[0] == 0xFEFF) text.erase(0, 1);

    bool in_section = false;
    for (auto& lineRaw : split_w(text, L'\n')) {
        std::wstring line = trim_w(lineRaw);
        if (line.empty() || line[0] == L';' || line[0] == L'#') continue;
        if (line[0] == L'[') {
            in_section = lower_w(line).find(L"[internetshortcut]") != std::wstring::npos;
            continue;
        }
        if (!in_section) continue;
        size_t eq = line.find(L'=');
        if (eq == std::wstring::npos) continue;
        std::wstring k = trim_w(line.substr(0, eq));
        std::wstring v = trim_w(line.substr(eq + 1));
        std::wstring kl = lower_w(k);
        if (kl == L"url") out.url = v;
        else if (kl == L"iconfile") out.icon_location = v;
        else if (kl == L"iconindex") out.icon_index = _wtoi(v.c_str());
    }
    return out;
}

namespace {

std::wstring hex4(unsigned v) {
    static const wchar_t* d = L"0123456789abcdef";
    std::wstring s(4, L'0');
    for (int i = 3; i >= 0; --i) {
        s[(size_t)i] = d[v & 0xF];
        v >>= 4;
    }
    return s;
}
}

VersionInfo exe_version_info(const std::wstring& exe_path) {
    VersionInfo out;
    if (exe_path.empty()) return out;
    DWORD dummy = 0;
    DWORD sz = ::GetFileVersionInfoSizeW(exe_path.c_str(), &dummy);
    if (sz == 0 || sz > 16 * 1024 * 1024) return out;
    std::vector<BYTE> buf(sz);
    if (!::GetFileVersionInfoW(exe_path.c_str(), 0, sz, buf.data())) return out;

    struct LANGANDCODEPAGE {
        WORD language;
        WORD codepage;
    } *trans = nullptr;
    UINT tlen = 0;
    if (!::VerQueryValueW(buf.data(), L"\\VarFileInfo\\Translation", (LPVOID*)&trans, &tlen))
        return out;
    UINT count = tlen / sizeof(LANGANDCODEPAGE);
    if (count == 0 || !trans) return out;

    auto fetch = [&](const wchar_t* field, std::wstring& dst) {
        for (UINT i = 0; i < count; ++i) {
            std::wstring sub = L"\\StringFileInfo\\" + hex4(trans[i].language) +
                               hex4(trans[i].codepage) + L"\\" + field;
            wchar_t* val = nullptr;
            UINT vlen = 0;
            if (::VerQueryValueW(buf.data(), sub.c_str(), (LPVOID*)&val, &vlen) && val && vlen > 0) {

                size_t n = 0;
                while (n < vlen && val[n] != L'\0') ++n;
                std::wstring s = trim_w(std::wstring(val, n));
                if (!s.empty()) {
                    dst = s;
                    return;
                }
            }
        }
    };
    fetch(L"ProductName", out.product);
    fetch(L"FileDescription", out.desc);
    fetch(L"CompanyName", out.company);
    return out;
}

std::wstring icon_pack_dir() { return path_join(data_root(), L"icons"); }

void icon_pack_ensure_dir() {
    std::wstring d = icon_pack_dir();
    if (!path_is_dir(d)) ::CreateDirectoryW(d.c_str(), nullptr);
}

namespace {
std::wstring pack_sanitize(std::wstring s) {
    for (auto& ch : s) {
        if (ch == L'<' || ch == L'>' || ch == L':' || ch == L'"' || ch == L'/' || ch == L'\\' ||
            ch == L'|' || ch == L'?' || ch == L'*')
            ch = L'_';
    }
    while (!s.empty() && (s.back() == L' ' || s.back() == L'.')) s.pop_back();
    return s;
}

std::wstring icon_pack_lookup(const DockItem& it) {
    const std::wstring dir = icon_pack_dir();
    if (!path_is_dir(dir)) return L"";
    static const wchar_t* kExts[] = {L".png", L".ico", L".jpg", L".jpeg", L".webp", L".bmp"};
    std::wstring names[8];
    int n = 0;
    auto add = [&](const std::wstring& raw) {
        std::wstring s = pack_sanitize(trim_w(raw));
        if (s.empty()) return;
        for (int i = 0; i < n; ++i)
            if (lower_w(names[i]) == lower_w(s)) return;
        if (n < 8) names[n++] = s;
    };
    add(it.display_name);
    add(it.name);

    auto add_stem = [&](const std::wstring& p) {
        if (p.empty()) return;
        std::wstring b = path_base(trim_w(p));
        if (ends_with_i(b, L".exe")) b.resize(b.size() - 4);
        add(b);
    };
    add_stem(it.match_exe);
    add_stem(it.real_exe);
    add_stem(it.target);
    for (int i = 0; i < n; ++i)
        for (auto* ext : kExts) {
            std::wstring p = path_join(dir, names[i] + ext);
            if (path_is_file(p)) return p;
        }
    return L"";
}
}

namespace {

std::wstring uwp_display_name(const std::wstring& aumid);
}

DockItem build_item(const std::wstring& path) {
    DockItem item;
    item.path = path;
    item.name = path_stem(path);
    std::wstring low = lower_w(path);
    if (ends_with(low, L".lnk")) item.kind = ItemKind::Shortcut;
    else if (ends_with(low, L".url")) item.kind = ItemKind::Url;
    else if (path_is_dir(path)) item.kind = ItemKind::Folder;
    else item.kind = ItemKind::File;

    if (item.kind == ItemKind::Shortcut) {
        ShortcutInfo r = parse_shortcut(path);
        item.target = r.target;
        item.display_name = r.name;
        item.aumid = r.aumid;
        if (!item.aumid.empty()) {

            item.target.clear();
            item.icon_source = L"uwp:" + item.aumid;

            if (item.display_name.empty()) item.display_name = uwp_display_name(item.aumid);
        } else {

            loc::Resolution res = loc::resolve_shortcut(path, r);
            item.target = res.target;
            item.args = res.args;
            item.match_exe = res.match_exe;
            item.real_exe = res.real_exe;
            item.healed = res.healed;

            if (!res.icon_file.empty()) {
                item.icon_source = res.icon_file;

                if (res.icon_index > 0)
                    item.icon_source += L"," + std::to_wstring(res.icon_index);
            } else {
                item.icon_source = r.icon_location.empty() ? r.target : r.icon_location;
            }
            if (res.healed && res.target != r.target)
                log_line(L"位置自愈：" + item.name + L"（" + res.via + L"）→ " + res.target);
        }
        std::wstring hint = item.name + L" " + path_base(r.target) + L" " +
                            path_base(r.icon_location) + L" " + item.aumid;
        if (!item.display_name.empty() && item.display_name != item.name)
            hint += L" " + item.display_name;
        if (!item.match_exe.empty()) hint += L" " + item.match_exe;
        if (!item.real_exe.empty()) hint += L" " + path_base(item.real_exe);
        item.keywords = lower_w(hint);
    } else if (item.kind == ItemKind::Url) {
        UrlInfo r = parse_url(path);
        item.target = r.url;
        item.icon_source = r.icon_location;
        item.keywords = lower_w(item.name + L" " + path_base(r.icon_location));
    } else {
        item.icon_source = path;
        item.keywords = lower_w(item.name);
    }

    bool exe_like = (item.kind == ItemKind::File && ends_with(low, L".exe"));
    if (exe_like && item.target.empty()) item.target = path;

    if (!item.target.empty() &&
        (item.kind == ItemKind::Shortcut || item.kind == ItemKind::File)) {

        if (!item.match_exe.empty()) {
            std::wstring m = item.match_exe;
            if (ends_with(m, L".exe")) m.resize(m.size() - 4);
            item.target_base = m;
        } else {
            item.target_base = shortcut_base_name(item.target);
        }
        if (item.target_base.empty() && !item.icon_source.empty())
            item.target_base = shortcut_base_name(item.icon_source);
        item.path_hint = lower_w(item.target);
        if (!item.real_exe.empty()) item.path_hint += L" " + lower_w(item.real_exe);
    } else {
        item.target_base.clear();
        item.path_hint = lower_w(item.path);
    }

    const std::wstring ver_src =
        (item.real_exe.empty() || item.kind != ItemKind::Shortcut) ? item.target : item.real_exe;
    if (!ver_src.empty() && ends_with(lower_w(ver_src), L".exe") &&
        (item.kind == ItemKind::Shortcut || item.kind == ItemKind::File)) {
        VersionInfo vi = exe_version_info(ver_src);
        item.product = vi.product;
        item.desc = vi.desc;
        item.company = vi.company;
    }

    {
        std::wstring custom = icon_pack_lookup(item);
        if (!custom.empty()) item.icon_source = custom;
    }
    return item;
}

namespace {

std::wstring uwp_display_name(const std::wstring& aumid);

struct IconImage {
    int w = 0, h = 0;
    std::vector<BYTE> px;
    HBITMAP hbm = nullptr;
};

std::unordered_map<std::wstring, IconImage>& icon_cache() {
    static std::unordered_map<std::wstring, IconImage> c;
    return c;
}
CRITICAL_SECTION& icon_cs() {
    static CRITICAL_SECTION cs;
    static bool init = false;
    if (!init) {
        ::InitializeCriticalSection(&cs);
        init = true;
    }
    return cs;
}

HBITMAP bitmap_from_pixels(int w, int h, const BYTE* bgra) {
    BITMAPINFO bi{};
    bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bi.bmiHeader.biWidth = w;
    bi.bmiHeader.biHeight = -h;
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    bi.bmiHeader.biCompression = BI_RGB;
    void* bits = nullptr;
    HBITMAP hbm = ::CreateDIBSection(nullptr, &bi, DIB_RGB_COLORS, &bits, nullptr, 0);
    if (!hbm) return nullptr;
    if (bits && bgra) memcpy(bits, bgra, (size_t)w * h * 4);
    return hbm;
}

bool resize_bgra_hq(const BYTE* src, int sw, int sh, std::vector<BYTE>& out, int dw, int dh) {
    if (!src || sw <= 0 || sh <= 0 || dw <= 0 || dh <= 0) return false;
    if (sw == dw && sh == dh) {
        out.assign(src, src + (size_t)sw * sh * 4);
        return true;
    }
    if (!g_gdip_ready) return false;
    Gdiplus::Bitmap sbmp(sw, sh, sw * 4, PixelFormat32bppARGB, (BYTE*)src);
    if (sbmp.GetLastStatus() != Gdiplus::Ok) return false;
    Gdiplus::Bitmap dbmp(dw, dh, PixelFormat32bppARGB);
    if (dbmp.GetLastStatus() != Gdiplus::Ok) return false;
    {
        Gdiplus::Graphics g(&dbmp);
        g.SetCompositingMode(Gdiplus::CompositingModeSourceCopy);
        g.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBicubic);
        g.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHighQuality);
        g.DrawImage(&sbmp, Gdiplus::Rect(0, 0, dw, dh), 0, 0, sw, sh, Gdiplus::UnitPixel);
    }
    Gdiplus::Rect rc(0, 0, dw, dh);
    Gdiplus::BitmapData bd{};
    if (dbmp.LockBits(&rc, Gdiplus::ImageLockModeRead, PixelFormat32bppARGB, &bd) != Gdiplus::Ok)
        return false;
    out.assign((size_t)dw * dh * 4, 0);
    for (int y = 0; y < dh; ++y)
        memcpy(&out[(size_t)y * dw * 4], (const BYTE*)bd.Scan0 + (size_t)y * bd.Stride,
               (size_t)dw * 4);
    dbmp.UnlockBits(&bd);
    return true;
}

bool hicon_to_pixels(HICON hico, int want, std::vector<BYTE>& px, int& w, int& h) {
    if (!hico) return false;
    ICONINFO ii{};
    if (!::GetIconInfo(hico, &ii)) return false;
    HBITMAP hbmColor = ii.hbmColor;
    HBITMAP hbmMask = ii.hbmMask;
    bool ok = false;
    if (hbmColor) {
        BITMAP bm{};
        if (::GetObjectW(hbmColor, sizeof(bm), &bm) && bm.bmWidth > 0 && bm.bmHeight > 0 &&
            bm.bmWidth <= 1024 && bm.bmHeight <= 1024) {
            int iw = bm.bmWidth, ih = bm.bmHeight;
            std::vector<BYTE> buf((size_t)iw * ih * 4, 0);
            BITMAPINFO bi{};
            bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
            bi.bmiHeader.biWidth = iw;
            bi.bmiHeader.biHeight = -ih;
            bi.bmiHeader.biPlanes = 1;
            bi.bmiHeader.biBitCount = 32;
            bi.bmiHeader.biCompression = BI_RGB;
            HDC hdc = ::GetDC(nullptr);
            int got = ::GetDIBits(hdc, hbmColor, 0, ih, buf.data(), &bi, DIB_RGB_COLORS);
            ::ReleaseDC(nullptr, hdc);
            if (got == ih) {

                bool has_alpha = false;
                for (size_t i = 3; i < buf.size(); i += 4)
                    if (buf[i] != 0) { has_alpha = true; break; }
                if (!has_alpha) {
                    for (size_t i = 0; i + 3 < buf.size(); i += 4) {
                        bool opaque = (buf[i] || buf[i + 1] || buf[i + 2]);
                        buf[i + 3] = opaque ? 255 : 0;
                        if (!opaque) { buf[i] = buf[i + 1] = buf[i + 2] = 0; }
                    }
                }
                px.swap(buf);
                w = iw;
                h = ih;
                ok = true;
            }
        }
    }
    if (hbmColor) ::DeleteObject(hbmColor);
    if (hbmMask) ::DeleteObject(hbmMask);

    if (ok && want > 0 && (w != want || h != want)) {
        std::vector<BYTE> dst;
        if (resize_bgra_hq(px.data(), w, h, dst, want, want)) {
            px.swap(dst);
            w = want;
            h = want;
        }
    }
    return ok;
}

#ifndef SHIL_JUMBO
#define SHIL_JUMBO 0x4
#endif

static const GUID kIID_IImageList =
    {0x46eb5926, 0x582e, 0x4017, {0x9f, 0xdf, 0xe8, 0x99, 0x8d, 0xaa, 0x09, 0x50}};

HICON shell_hicon_ex(const std::wstring& src, bool use_attributes, bool* reliable) {
    if (reliable) *reliable = true;

    SHFILEINFOW sfi{};
    UINT idxflags = SHGFI_SYSICONINDEX;
    if (use_attributes) idxflags |= SHGFI_USEFILEATTRIBUTES;

    ::SHGetFileInfoW(src.c_str(), 0, &sfi, sizeof(sfi), idxflags);
    const bool idx_ok = (sfi.iIcon > 0);
    if (!idx_ok) {
        if (reliable) *reliable = false;
        logf(L"图标索引：%ls 的 SHGetFileInfo 没给出有效索引（iIcon=0）→ 不用 shell 那张图",
             src.c_str());
    }
    if (idx_ok) {
        IImageList* il = nullptr;
        if (SUCCEEDED(::SHGetImageList(SHIL_JUMBO, kIID_IImageList, (void**)&il)) && il) {
            HICON hi = nullptr;
            if (SUCCEEDED(il->GetIcon(sfi.iIcon, ILD_TRANSPARENT, &hi)) && hi) {
                il->Release();
                return hi;
            }
            il->Release();
        }
    }

    if (!idx_ok) return nullptr;
    SHFILEINFOW s2{};
    UINT f2 = SHGFI_ICON | SHGFI_LARGEICON;
    if (use_attributes) f2 |= SHGFI_USEFILEATTRIBUTES;
    if (::SHGetFileInfoW(src.c_str(), 0, &s2, sizeof(s2), f2) && s2.hIcon)
        return s2.hIcon;
    return nullptr;
}

HICON shell_hicon(const std::wstring& src, bool use_attributes) {
    return shell_hicon_ex(src, use_attributes, nullptr);
}

typedef UINT(WINAPI* PFN_PrivateExtractIcons)(LPCWSTR, int, int, int, HICON*, UINT*, UINT, UINT);
static PFN_PrivateExtractIcons pei_pfn() {
    static PFN_PrivateExtractIcons pfn = nullptr;
    static bool tried = false;
    if (!tried) {
        HMODULE u32 = ::GetModuleHandleW(L"user32.dll");
        if (u32) pfn = (PFN_PrivateExtractIcons)::GetProcAddress(u32, "PrivateExtractIconsW");
        tried = true;
    }
    return pfn;
}

void png_encode(const std::wstring& path, int w, int h, const BYTE* bgra) {
    if (!g_gdip_ready || w <= 0 || h <= 0) return;
    Gdiplus::Bitmap bmp(w, h, w * 4, PixelFormat32bppARGB, (BYTE*)bgra);
    if (bmp.GetLastStatus() != Gdiplus::Ok) return;
    CLSID clsid{};
    UINT num = 0, size = 0;
    if (Gdiplus::GetImageEncodersSize(&num, &size) != Gdiplus::Ok || size == 0) return;
    std::vector<BYTE> buf(size);
    Gdiplus::ImageCodecInfo* info = (Gdiplus::ImageCodecInfo*)buf.data();
    if (Gdiplus::GetImageEncoders(num, size, info) != Gdiplus::Ok) return;
    bool found = false;
    for (UINT i = 0; i < num; ++i) {
        if (wcscmp(info[i].MimeType, L"image/png") == 0) { clsid = info[i].Clsid; found = true; break; }
    }
    if (!found) return;
    ::CreateDirectoryW(path_dir(path).c_str(), nullptr);
    bmp.Save(path.c_str(), &clsid, nullptr);
}

bool png_decode(const std::wstring& path, std::vector<BYTE>& px, int& w, int& h) {
    if (!g_gdip_ready) return false;
    Gdiplus::Bitmap src(path.c_str(), FALSE);
    if (src.GetLastStatus() != Gdiplus::Ok) return false;
    w = (int)src.GetWidth();
    h = (int)src.GetHeight();
    if (w <= 0 || h <= 0 || w > 1024 || h > 1024) return false;
    Gdiplus::Rect r(0, 0, w, h);
    Gdiplus::BitmapData bd{};
    if (src.LockBits(&r, Gdiplus::ImageLockModeRead, PixelFormat32bppARGB, &bd) != Gdiplus::Ok)
        return false;
    px.assign((size_t)w * h * 4, 0);
    for (int y = 0; y < h; ++y)
        memcpy(&px[(size_t)y * w * 4], (BYTE*)bd.Scan0 + (size_t)y * bd.Stride, (size_t)w * 4);
    src.UnlockBits(&bd);
    return true;
}

bool load_image_file_pixels(const std::wstring& src, std::vector<BYTE>& px, int& w, int& h) {
    return png_decode(src, px, w, h);
}

const wchar_t* kDirectExts[] = {L".ico", L".png", L".jpg", L".jpeg", L".bmp",
                                L".gif", L".webp", L".svg"};
bool is_direct_img(const std::wstring& ext) {
    for (auto* e : kDirectExts)
        if (ext == e) return true;
    return false;
}

const int kIconMasterPx = 512;
const int kIconMasterHardMax = 1024;

const wchar_t* kIconCachePrefix = L"v8_";

static std::wstring strip_icon_suffix(std::wstring loc, int& idx) {
    loc = trim_w(loc);
    if (loc.size() >= 2 && loc.front() == L'"') {
        size_t q = loc.find(L'"', 1);
        if (q != std::wstring::npos) {
            std::wstring inner = loc.substr(1, q - 1);
            std::wstring tail = trim_w(loc.substr(q + 1));
            if (tail.size() >= 2 && tail[0] == L',') {
                int v = 0;
                bool digits = true;
                for (size_t i = 1; i < tail.size(); ++i) {
                    if (tail[i] < L'0' || tail[i] > L'9') { digits = false; break; }
                    v = v * 10 + (tail[i] - L'0');
                }
                if (digits) idx = v;
            }
            return inner;
        }
    }
    size_t c = loc.rfind(L',');
    if (c != std::wstring::npos && c + 1 < loc.size()) {
        int v = 0;
        bool digits = true;
        for (size_t i = c + 1; i < loc.size(); ++i) {
            if (loc[i] < L'0' || loc[i] > L'9') { digits = false; break; }
            v = v * 10 + (loc[i] - L'0');
        }
        if (digits) { idx = v; return trim_w(loc.substr(0, c)); }
    }
    return loc;
}

static std::wstring expand_env(const std::wstring& s) {
    if (s.find(L'%') == std::wstring::npos) return s;
    wchar_t buf[1024];
    DWORD n = ::ExpandEnvironmentStringsW(s.c_str(), buf, 1024);
    if (n == 0 || n > 1024) return s;
    return std::wstring(buf);
}

struct IconSourceSpec {
    std::wstring file;
    int index = 0;
    bool ok = false;
};

static IconSourceSpec icon_source_of(const std::wstring& path) {
    IconSourceSpec s;
    std::wstring ext = path_ext_lower(path);
    std::wstring loc;
    int idx = 0;
    bool have = false;
    if (ext == L".lnk") {
        ShortcutInfo si = parse_shortcut(path);
        if (!si.icon_location.empty()) {
            loc = si.icon_location;
            idx = si.icon_index;
            have = true;
        } else if (!si.target.empty()) {
            loc = si.target;
            idx = 0;
            have = true;
        }
    } else if (ext == L".url") {
        UrlInfo ui = parse_url(path);
        if (!ui.icon_location.empty()) {
            loc = ui.icon_location;
            idx = ui.icon_index;
            have = true;
        }
    } else {
        loc = path;
        idx = 0;
        have = true;
    }
    if (!have) return s;
    loc = strip_icon_suffix(loc, idx);
    loc = expand_env(loc);
    if (loc.empty() || idx < 0) return s;
    s.file = loc;
    s.index = idx;
    s.ok = true;
    return s;
}

static bool frame_data_to_pixels(const BYTE* d, size_t n, std::vector<BYTE>& px, int& w, int& h) {
    if (!d || n < 16) return false;
    bool png = (d[0] == 0x89 && d[1] == 'P' && d[2] == 'N' && d[3] == 'G');
    if (png) {
        HGLOBAL mem = ::GlobalAlloc(GMEM_MOVEABLE, n);
        if (!mem) return false;
        void* dst = ::GlobalLock(mem);
        if (!dst) { ::GlobalFree(mem); return false; }
        memcpy(dst, d, n);
        ::GlobalUnlock(mem);
        IStream* st = nullptr;
        if (FAILED(::CreateStreamOnHGlobal(mem, TRUE, &st)) || !st) {
            ::GlobalFree(mem);
            return false;
        }
        bool ok = false;
        {
            Gdiplus::Bitmap bmp(st, FALSE);
            if (bmp.GetLastStatus() == Gdiplus::Ok) {
                int bw = (int)bmp.GetWidth(), bh = (int)bmp.GetHeight();
                if (bw > 0 && bh > 0) {
                    Gdiplus::Rect r(0, 0, bw, bh);
                    Gdiplus::BitmapData bd{};
                    if (bmp.LockBits(&r, Gdiplus::ImageLockModeRead, PixelFormat32bppARGB, &bd) ==
                        Gdiplus::Ok) {
                        px.assign((size_t)bw * bh * 4, 0);
                        for (int y = 0; y < bh; ++y)
                            memcpy(&px[(size_t)y * bw * 4],
                                   (BYTE*)bd.Scan0 + (size_t)y * bd.Stride, (size_t)bw * 4);
                        bmp.UnlockBits(&bd);
                        w = bw;
                        h = bh;
                        ok = true;
                    }
                }
            }
        }
        st->Release();
        return ok;
    }

    HICON hi = ::CreateIconFromResourceEx((PBYTE)d, (DWORD)n, TRUE, 0x00030000, 0, 0, LR_DEFAULTCOLOR);
    if (!hi) return false;
    bool ok = hicon_to_pixels(hi, 0, px, w, h);
    ::DestroyIcon(hi);
    return ok;
}

static int icon_frame_side(const BYTE* d, size_t n, int declared) {
    if (d && n >= 24) {
        if (d[0] == 0x89 && d[1] == 'P' && d[2] == 'N' && d[3] == 'G' && memcmp(d + 12, "IHDR", 4) == 0) {
            int pw = (d[16] << 24) | (d[17] << 16) | (d[18] << 8) | d[19];
            int ph = (d[20] << 24) | (d[21] << 16) | (d[22] << 8) | d[23];
            return pw > ph ? pw : ph;
        }
        if (n >= 16) {
            int bw = *(const int*)(d + 4);
            int bh = *(const int*)(d + 8);
            if (bh < 0) bh = -bh;
            bh /= 2;
            return bw > bh ? bw : bh;
        }
    }
    return declared > 0 ? declared : 256;
}

struct PeIconGroup {
    int id;
    std::wstring name;
};

static BOOL CALLBACK enum_icon_group_cb(HMODULE, LPCWSTR, LPWSTR name, LONG_PTR param) {
    auto* v = (std::vector<PeIconGroup>*)param;
    PeIconGroup g;
    ULONG_PTR raw = (ULONG_PTR)name;
    if (raw >> 16) {
        g.id = 0x7FFFFFFF;
        g.name = name;
    } else {
        g.id = (int)(WORD)raw;
    }
    v->push_back(g);
    return TRUE;
}

static LPCWSTR group_ref_name(const PeIconGroup& g) {
    return (g.id == 0x7FFFFFFF) ? g.name.c_str() : MAKEINTRESOURCEW(g.id);
}

struct GroupFrame {
    const BYTE* data = nullptr;
    size_t size = 0;
    int side = 0;
};

static std::vector<GroupFrame> group_frames(HMODULE mod, const PeIconGroup& g) {
    std::vector<GroupFrame> out;
    HRSRC grp = ::FindResourceW(mod, group_ref_name(g), RT_GROUP_ICON);
    if (!grp) return out;
    DWORD gsz = ::SizeofResource(mod, grp);
    HGLOBAL gh = ::LoadResource(mod, grp);
    const BYTE* gd = gh ? (const BYTE*)::LockResource(gh) : nullptr;
    if (!gd || gsz < 6) return out;
    WORD cnt = *(const WORD*)(gd + 4);
    if (cnt == 0 || 6 + (size_t)cnt * 14 > gsz) return out;
    for (WORD i = 0; i < cnt; ++i) {
        const BYTE* e = gd + 6 + (size_t)i * 14;
        WORD nid = *(const WORD*)(e + 12);
        int side = e[0] ? e[0] : 256;
        HRSRC ir = ::FindResourceW(mod, MAKEINTRESOURCEW(nid), RT_ICON);
        if (!ir) continue;
        DWORD isz = ::SizeofResource(mod, ir);
        HGLOBAL ih = ::LoadResource(mod, ir);
        const BYTE* id = ih ? (const BYTE*)::LockResource(ih) : nullptr;
        if (!id || !isz) continue;
        GroupFrame f;
        f.data = id;
        f.size = isz;
        f.side = icon_frame_side(id, isz, side);
        out.push_back(f);
    }
    return out;
}

const double kSameIconDiff = 24.0;

static double icon_diff_64(const std::vector<BYTE>& a, int aw, int ah, const std::vector<BYTE>& b,
                           int bw, int bh) {
    if (aw <= 0 || ah <= 0 || bw <= 0 || bh <= 0) return 1e9;
    std::vector<BYTE> x, y;
    if (!resize_bgra_hq(a.data(), aw, ah, x, 64, 64)) return 1e9;
    if (!resize_bgra_hq(b.data(), bw, bh, y, 64, 64)) return 1e9;
    double sum = 0;
    int cnt = 0;
    for (int i = 0; i < 64 * 64; ++i) {
        int aa = x[i * 4 + 3], ab = y[i * 4 + 3];
        sum += std::fabs((double)aa - ab);
        ++cnt;
        if (aa > 16 && ab > 16)
            for (int c = 0; c < 3; ++c) {
                sum += std::fabs((double)x[i * 4 + c] - y[i * 4 + c]);
                ++cnt;
            }
    }
    return cnt ? sum / cnt : 1e9;
}

static bool ico_best_frame(const std::wstring& file, const std::vector<BYTE>* ref_px, int ref_w,
                           int ref_h, std::vector<BYTE>& px, int& w, int& h, int* chosen) {
    HANDLE fh = ::CreateFileW(file.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr,
                              OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (fh == INVALID_HANDLE_VALUE) return false;
    LARGE_INTEGER li{};
    if (!::GetFileSizeEx(fh, &li) || li.QuadPart < 6 || li.QuadPart > 64 * 1024 * 1024) {
        ::CloseHandle(fh);
        return false;
    }
    std::vector<BYTE> buf((size_t)li.QuadPart);
    DWORD got = 0;
    BOOL rok = ::ReadFile(fh, buf.data(), (DWORD)buf.size(), &got, nullptr);
    ::CloseHandle(fh);
    if (!rok || got < 6) return false;
    if (*(const WORD*)(buf.data() + 2) != 1) return false;
    WORD cnt = *(const WORD*)(buf.data() + 4);
    if (cnt == 0 || 6 + (size_t)cnt * 16 > buf.size()) return false;

    struct Cand {
        size_t off, bytes;
        int side;
    };
    std::vector<Cand> cands;
    for (WORD i = 0; i < cnt; ++i) {
        const BYTE* e = buf.data() + 6 + (size_t)i * 16;
        DWORD bytes = *(const DWORD*)(e + 8);
        DWORD off = *(const DWORD*)(e + 12);
        if ((size_t)off + bytes > buf.size() || bytes < 16) continue;
        int side = e[0] ? e[0] : 256;
        cands.push_back({off, bytes, icon_frame_side(buf.data() + off, bytes, side)});
    }
    std::sort(cands.begin(), cands.end(),
              [](const Cand& a, const Cand& b) { return a.side > b.side; });
    for (size_t i = 0; i < cands.size(); ++i) {
        std::vector<BYTE> tpx;
        int tw = 0, th = 0;
        if (!frame_data_to_pixels(buf.data() + cands[i].off, cands[i].bytes, tpx, tw, th)) continue;
        if (ref_px && !ref_px->empty() &&
            icon_diff_64(tpx, tw, th, *ref_px, ref_w, ref_h) > kSameIconDiff)
            continue;
        px.swap(tpx);
        w = tw;
        h = th;
        if (chosen) *chosen = (int)i;
        return true;
    }
    return false;
}

static bool resource_icon_master(const std::wstring& src, const std::vector<BYTE>* ref_px, int ref_w,
                                 int ref_h, std::vector<BYTE>& px, int& w, int& h, int* chosen) {
    if (!path_exists(src)) return false;
    IconSourceSpec spec = icon_source_of(src);
    if (!spec.ok || !path_exists(spec.file)) return false;
    std::wstring fext = path_ext_lower(spec.file);
    if (fext == L".ico") return ico_best_frame(spec.file, ref_px, ref_w, ref_h, px, w, h, chosen);
    if (!(fext == L".exe" || fext == L".dll" || fext == L".ocx" || fext == L".cpl" ||
          fext == L".scr" || fext == L".mun"))
        return false;

    HMODULE mod = ::LoadLibraryExW(spec.file.c_str(), nullptr,
                                   LOAD_LIBRARY_AS_DATAFILE | LOAD_LIBRARY_AS_IMAGE_RESOURCE);
    if (!mod) return false;
    std::vector<PeIconGroup> groups;
    ::EnumResourceNamesW(mod, RT_GROUP_ICON, enum_icon_group_cb, (LONG_PTR)&groups);
    std::sort(groups.begin(), groups.end(),
              [](const PeIconGroup& a, const PeIconGroup& b) { return a.id < b.id; });

    struct Cand {
        int gi;
        GroupFrame f;
    };
    std::vector<Cand> cands;
    for (int i = 0; i < (int)groups.size(); ++i)
        for (auto& f : group_frames(mod, groups[i])) cands.push_back({i, f});
    std::sort(cands.begin(), cands.end(),
              [](const Cand& a, const Cand& b) { return a.f.side > b.f.side; });

    int ref_side = (ref_w > ref_h ? ref_w : ref_h);
    bool found = false;
    for (auto& c : cands) {

        if (ref_px && !ref_px->empty() && c.f.side <= ref_side) break;
        std::vector<BYTE> tpx;
        int tw = 0, th = 0;
        if (!frame_data_to_pixels(c.f.data, c.f.size, tpx, tw, th)) continue;
        if (ref_px && !ref_px->empty() &&
            icon_diff_64(tpx, tw, th, *ref_px, ref_w, ref_h) > kSameIconDiff)
            continue;
        px.swap(tpx);
        w = tw;
        h = th;
        if (chosen) *chosen = c.gi;
        found = true;
        break;
    }
    ::FreeLibrary(mod);
    return found;
}

static HICON sized_hicon_source(const std::wstring& src, int size) {
    IconSourceSpec spec = icon_source_of(src);
    if (!spec.ok || !path_exists(spec.file)) return nullptr;
    PFN_PrivateExtractIcons pfn = pei_pfn();
    if (!pfn) return nullptr;
    HICON out = nullptr;
    UINT n = pfn(spec.file.c_str(), spec.index, size, size, &out, nullptr, 1, 0);
    if (n == 0 || !out) return nullptr;
    return out;
}

void prune_old_icon_cache() {
    static bool done = false;
    if (done) return;
    done = true;
    std::wstring dir = icon_cache_dir();
    if (!path_exists(dir)) return;
    WIN32_FIND_DATAW fd{};
    HANDLE h = ::FindFirstFileW((dir + L"\\*.png").c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE) return;
    std::vector<std::wstring> victims;
    do {
        std::wstring name = fd.cFileName;
        if (name.rfind(kIconCachePrefix, wcslen(kIconCachePrefix)) == 0) continue;
        victims.push_back(path_join(dir, name));
    } while (::FindNextFileW(h, &fd));
    ::FindClose(h);
    int n = 0;
    for (auto& v : victims)
        if (::DeleteFileW(v.c_str())) ++n;
    if (n > 0)
        logf(L"图标缓存：清掉 %d 个非当前版本（%ls）的缓存 —— 会按新算法重取",
             n, kIconCachePrefix);
}

static bool icon_content_box(const BYTE* px, int w, int h, int* x0, int* y0, int* x1, int* y1) {
    if (!px || w <= 0 || h <= 0) return false;
    int lx = w, ly = h, rx = -1, ry = -1;
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x)
            if (px[((size_t)y * w + x) * 4 + 3] > 16) {
                if (x < lx) lx = x;
                if (x > rx) rx = x;
                if (y < ly) ly = y;
                if (y > ry) ry = y;
            }
    if (rx < 0) return false;
    *x0 = lx;
    *y0 = ly;
    *x1 = rx;
    *y1 = ry;
    return true;
}

static bool icon_is_broken_composite(const BYTE* px, int w, int h) {
    int x0 = 0, y0 = 0, x1 = 0, y1 = 0;
    if (!icon_content_box(px, w, h, &x0, &y0, &x1, &y1)) return false;
    const int cw = x1 - x0 + 1, ch = y1 - y0 + 1;
    const int canv = w > h ? w : h;
    const int cont = cw > ch ? cw : ch;
    if (cont * 100 >= canv * 60) return false;
    const double offx = std::fabs((double)x0 + cw / 2.0 - w / 2.0) / w;
    const double offy = std::fabs((double)y0 + ch / 2.0 - h / 2.0) / h;
    return offx > 0.06 || offy > 0.06;
}

static bool icon_crop_to_content(std::vector<BYTE>& px, int& w, int& h) {
    int x0 = 0, y0 = 0, x1 = 0, y1 = 0;
    if (!icon_content_box(px.data(), w, h, &x0, &y0, &x1, &y1)) return false;
    const int cw = x1 - x0 + 1, ch = y1 - y0 + 1;
    if (cw == w && ch == h) return false;
    std::vector<BYTE> dst((size_t)cw * ch * 4, 0);
    for (int y = 0; y < ch; ++y)
        memcpy(&dst[(size_t)y * cw * 4], &px[((size_t)(y0 + y) * w + x0) * 4], (size_t)cw * 4);
    px.swap(dst);
    w = cw;
    h = ch;
    return true;
}

static bool hbitmap_to_pixels_bgra(HBITMAP hbm, std::vector<BYTE>& px, int& w, int& h) {
    BITMAP bm{};
    if (!hbm || ::GetObjectW(hbm, sizeof(bm), &bm) != sizeof(bm)) return false;
    w = bm.bmWidth;
    h = bm.bmHeight;
    if (w <= 0 || h <= 0) return false;
    BITMAPINFO bi{};
    bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bi.bmiHeader.biWidth = w;
    bi.bmiHeader.biHeight = -h;
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    bi.bmiHeader.biCompression = BI_RGB;
    px.assign((size_t)w * h * 4, 0);
    HDC dc = ::GetDC(nullptr);
    const int lines = ::GetDIBits(dc, hbm, 0, (UINT)h, px.data(), &bi, DIB_RGB_COLORS);
    ::ReleaseDC(nullptr, dc);
    if (lines == 0) return false;
    bool any_alpha = false;
    for (size_t i = 3; i < px.size(); i += 4)
        if (px[i] != 0) { any_alpha = true; break; }
    if (!any_alpha)
        for (size_t i = 3; i < px.size(); i += 4) px[i] = 255;
    return true;
}

static std::wstring uwp_alt_aumid(const std::wstring& aumid) {
    const size_t bang = aumid.find(L'!');
    if (bang == std::wstring::npos || bang == 0) return L"";
    const std::wstring alt = aumid.substr(0, bang) + L"!App";
    if (_wcsicmp(alt.c_str(), aumid.c_str()) == 0) return L"";
    return alt;
}

std::wstring uwp_display_name(const std::wstring& aumid) {
    if (aumid.empty()) return L"";
    auto query_name = [](const std::wstring& id) -> std::wstring {
        IShellItem* si = nullptr;
        if (FAILED(::SHCreateItemInKnownFolder(FOLDERID_AppsFolder, 0, id.c_str(), IID_IShellItem,
                                               (void**)&si)) ||
            !si)
            return L"";
        PWSTR name = nullptr;
        std::wstring out;
        if (SUCCEEDED(si->GetDisplayName(SIGDN_NORMALDISPLAY, &name)) && name) {
            out = name;
            ::CoTaskMemFree(name);
        }
        si->Release();
        return out;
    };
    std::wstring n = query_name(aumid);
    if (n.empty()) {
        const std::wstring alt = uwp_alt_aumid(aumid);
        if (!alt.empty()) n = query_name(alt);
    }
    return n;
}

static bool uwp_icon_master(const std::wstring& aumid, std::vector<BYTE>& px, int& w, int& h) {
    if (aumid.empty()) return false;
    auto query_bmp = [](const std::wstring& id, std::vector<BYTE>& out_px, int& out_w,
                        int& out_h) -> bool {
        const std::wstring parsing = L"shell:AppsFolder\\" + id;
        IShellItemImageFactory* fac = nullptr;
        ::SHCreateItemFromParsingName(parsing.c_str(), nullptr, IID_IShellItemImageFactory,
                                      (void**)&fac);
        if (!fac)
            ::SHCreateItemInKnownFolder(FOLDERID_AppsFolder, 0, id.c_str(),
                                        IID_IShellItemImageFactory, (void**)&fac);
        if (fac) {
            SIZE sz{256, 256};
            HBITMAP hbm = nullptr;
            const HRESULT hr = fac->GetImage(sz, SIIGBF_ICONONLY | SIIGBF_BIGGERSIZEOK, &hbm);
            fac->Release();
            if (SUCCEEDED(hr) && hbm) {
                const bool ok = hbitmap_to_pixels_bgra(hbm, out_px, out_w, out_h);
                ::DeleteObject(hbm);
                if (ok) return true;
            }
        }
        SHFILEINFOW sfi{};
        if (::SHGetFileInfoW(parsing.c_str(), 0, &sfi, sizeof(sfi), SHGFI_ICON | SHGFI_LARGEICON) &&
            sfi.hIcon) {
            const bool ok = hicon_to_pixels(sfi.hIcon, 0, out_px, out_w, out_h);
            ::DestroyIcon(sfi.hIcon);
            return ok;
        }
        return false;
    };
    if (query_bmp(aumid, px, w, h)) return true;
    const std::wstring alt = uwp_alt_aumid(aumid);
    if (!alt.empty()) return query_bmp(alt, px, w, h);
    return false;
}

static std::wstring nearby_app_ico(const std::wstring& src) {
    std::vector<std::wstring> dirs;
    auto add_dir = [&](const std::wstring& p) {
        if (p.empty()) return;
        const std::wstring d = path_dir(trim_w(p));
        if (d.empty()) return;
        for (auto& x : dirs)
            if (lower_w(x) == lower_w(d)) return;
        dirs.push_back(d);
    };
    if (path_ext_lower(src) == L".lnk") {
        const ShortcutInfo si = parse_shortcut(src);
        add_dir(si.target);
        add_dir(si.icon_location);
    } else {
        add_dir(src);
    }
    const IconSourceSpec spec = icon_source_of(src);
    if (spec.ok) add_dir(spec.file);
    for (auto& d : dirs) {
        const std::wstring p = path_join(d, L"app.ico");
        if (path_is_file(p)) return p;
    }
    return L"";
}

static bool window_icon_master(const std::wstring& src, std::vector<BYTE>& px, int& w, int& h) {
    std::vector<std::wstring> wants;
    auto add_want = [&](const std::wstring& p) {
        std::wstring b = lower_w(path_base(trim_w(p)));
        if (b.empty() || !ends_with(b, L".exe")) return;
        for (auto& x : wants)
            if (x == b) return;
        wants.push_back(b);
    };
    add_want(src);
    if (path_ext_lower(src) == L".lnk") add_want(parse_shortcut(src).target);
    const IconSourceSpec spec = icon_source_of(src);
    if (spec.ok) add_want(spec.file);
    if (wants.empty()) return false;

    struct Ctx {
        const std::vector<std::wstring>* wants;
        std::vector<BYTE>* px;
        int* w;
        int* h;
        bool ok = false;
    } ctx{&wants, &px, &w, &h};
    ::EnumWindows(
        [](HWND hwnd, LPARAM lp) -> BOOL {
            auto* c = reinterpret_cast<Ctx*>(lp);
            if (!::IsWindowVisible(hwnd)) return TRUE;
            DWORD pid = 0;
            ::GetWindowThreadProcessId(hwnd, &pid);
            if (!pid) return TRUE;
            std::wstring exe;
            HANDLE hp = ::OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
            if (hp) {
                wchar_t buf[MAX_PATH * 2];
                DWORD n = (DWORD)(sizeof(buf) / sizeof(buf[0]));
                if (::QueryFullProcessImageNameW(hp, 0, buf, &n) && n > 0)
                    exe = lower_w(path_base(std::wstring(buf, n)));
                ::CloseHandle(hp);
            }
            if (exe.empty()) return TRUE;
            bool hit = false;
            for (auto& want : *c->wants)
                if (want == exe) {
                    hit = true;
                    break;
                }
            if (!hit) return TRUE;
            HICON hi = nullptr;
            DWORD_PTR res = 0;
            if (::SendMessageTimeoutW(hwnd, WM_GETICON, ICON_BIG, 0, SMTO_ABORTIFHUNG | SMTO_BLOCK,
                                      50, &res) &&
                res)
                hi = reinterpret_cast<HICON>(res);
            if (!hi) hi = reinterpret_cast<HICON>(::GetClassLongPtrW(hwnd, GCLP_HICON));
            if (!hi) {
                res = 0;
                if (::SendMessageTimeoutW(hwnd, WM_GETICON, ICON_SMALL2, 0,
                                          SMTO_ABORTIFHUNG | SMTO_BLOCK, 50, &res) &&
                    res)
                    hi = reinterpret_cast<HICON>(res);
            }
            if (!hi) return TRUE;
            if (hicon_to_pixels(hi, 0, *c->px, *c->w, *c->h)) {
                c->ok = true;
                return FALSE;
            }
            return TRUE;
        },
        reinterpret_cast<LPARAM>(&ctx));
    return ctx.ok;
}

static bool try_last_resort_icons(const std::wstring& src, std::vector<BYTE>& px, int& w, int& h,
                                  bool got) {
    bool improved = false;
    const std::wstring ico = nearby_app_ico(src);
    if (!ico.empty()) {
        std::vector<BYTE> tpx;
        int tw = 0, th = 0, gi = -1;
        if (ico_best_frame(ico, nullptr, 0, 0, tpx, tw, th, &gi)) {
            const int cur = got ? (w > h ? w : h) : 0;
            if (!got || (tw > th ? tw : th) > cur) {
                logf(L"图标母图：%ls 取不到 / 太小 → 用程序目录里的 app.ico（%ls，%dx%d）",
                     src.c_str(), ico.c_str(), tw, th);
                px.swap(tpx);
                w = tw;
                h = th;
                got = true;
                improved = true;
            }
        }
    }
    const int cur2 = got ? (w > h ? w : h) : 0;
    if (!got || cur2 < 96) {
        std::vector<BYTE> tpx;
        int tw = 0, th = 0;
        if (window_icon_master(src, tpx, tw, th)) {
            const int cur = got ? (w > h ? w : h) : 0;
            if (!got || (tw > th ? tw : th) > cur) {
                logf(L"图标母图：%ls 取不到 / 太小 → 用运行中窗口的图标（%dx%d）", src.c_str(), tw,
                     th);
                px.swap(tpx);
                w = tw;
                h = th;
                got = true;
                improved = true;
            }
        }
    }
    return improved;
}

bool fetch_icon_master(const std::wstring& src, std::vector<BYTE>& px, int& w, int& h) {
    gdiplus_ensure();
    prune_old_icon_cache();

    std::wstring cached =
        path_join(icon_cache_dir(), std::wstring(kIconCachePrefix) + hash_hex(L"v8|" + src) + L".png");
    if (path_exists(cached) && png_decode(cached, px, w, h)) return true;

    if (src.rfind(L"::", 0) == 0) {
        PIDLIST_ABSOLUTE pidl = nullptr;
        if (FAILED(::SHParseDisplayName(src.c_str(), nullptr, &pidl, 0, nullptr)) || !pidl)
            return false;
        HICON hi = nullptr;
        SHFILEINFOW sfi{};
        ::SHGetFileInfoW((LPCWSTR)pidl, 0, &sfi, sizeof(sfi), SHGFI_PIDL | SHGFI_SYSICONINDEX);
        if (sfi.iIcon > 0) {
            IImageList* il = nullptr;
            if (SUCCEEDED(::SHGetImageList(SHIL_JUMBO, kIID_IImageList, (void**)&il)) && il) {
                il->GetIcon(sfi.iIcon, ILD_TRANSPARENT, &hi);
                il->Release();
            }
        }
        if (!hi) {
            SHFILEINFOW s2{};
            if (::SHGetFileInfoW((LPCWSTR)pidl, 0, &s2, sizeof(s2),
                                 SHGFI_PIDL | SHGFI_ICON | SHGFI_LARGEICON) &&
                s2.hIcon)
                hi = s2.hIcon;
        }
        ::CoTaskMemFree(pidl);
        if (!hi) return false;
        std::vector<BYTE> tpx;
        int tw = 0, th = 0;
        const bool ok = hicon_to_pixels(hi, 0, tpx, tw, th);
        ::DestroyIcon(hi);
        if (!ok || tw <= 0 || th <= 0) return false;
        if (icon_is_broken_composite(tpx.data(), tw, th)) icon_crop_to_content(tpx, tw, th);
        px.swap(tpx);
        w = tw;
        h = th;
        png_encode(cached, w, h, px.data());
        return true;
    }

    if (src.rfind(L"uwp:", 0) == 0) {
        std::vector<BYTE> upx;
        int uw = 0, uh = 0;
        if (!uwp_icon_master(src.substr(4), upx, uw, uh)) return false;
        int longest = uw > uh ? uw : uh;
        if (longest > kIconMasterHardMax) {
            int nw = uw >= uh ? kIconMasterHardMax : (int)std::lround((double)uw * kIconMasterHardMax / uh);
            int nh = uh >= uw ? kIconMasterHardMax : (int)std::lround((double)uh * kIconMasterHardMax / uw);
            std::vector<BYTE> dst;
            if (nw >= 1 && nh >= 1 && resize_bgra_hq(upx.data(), uw, uh, dst, nw, nh)) {
                upx.swap(dst);
                uw = nw;
                uh = nh;
            }
        }
        if (icon_is_broken_composite(upx.data(), uw, uh)) icon_crop_to_content(upx, uw, uh);
        px.swap(upx);
        w = uw;
        h = uh;
        png_encode(cached, w, h, px.data());
        return true;
    }

    std::wstring ext = path_ext_lower(src);
    bool exists = path_exists(src);
    bool got = false;

    bool ico_direct = false;
    {
        IconSourceSpec spec = icon_source_of(src);
        if (spec.ok && path_ext_lower(spec.file) == L".ico" && path_exists(spec.file)) {
            std::vector<BYTE> tpx;
            int tw = 0, th = 0, gi = -1;
            if (ico_best_frame(spec.file, nullptr, 0, 0, tpx, tw, th, &gi)) {
                px.swap(tpx);
                w = tw;
                h = th;
                got = true;
                ico_direct = true;
                logf(L"图标母图：%ls 的来源是 .ico（%ls）→ 直取其最大帧 %dx%d（第 %d 大），不走 shell",
                     src.c_str(), spec.file.c_str(), w, h, gi);
            } else {
                logf(L"图标母图：%ls 的来源 .ico（%ls）里没有可解码的帧 → 回退到 shell",
                     src.c_str(), spec.file.c_str());
            }
        }
    }

    if (ext != L".ico" && is_direct_img(ext) && exists && load_image_file_pixels(src, px, w, h))
        got = true;

    bool appico_used = false;
    if (!ico_direct && !is_direct_img(ext)) {
        const std::wstring ico = nearby_app_ico(src);
        if (!ico.empty()) {
            std::vector<BYTE> tpx;
            int tw = 0, th = 0, gi = -1;
            if (ico_best_frame(ico, nullptr, 0, 0, tpx, tw, th, &gi)) {
                logf(L"图标母图：%ls 用程序目录里的 app.ico（%ls，%dx%d）", src.c_str(), ico.c_str(),
                     tw, th);
                px.swap(tpx);
                w = tw;
                h = th;
                got = true;
                appico_used = true;
            }
        }
    }

    std::vector<BYTE> base_px;
    int base_w = 0, base_h = 0;
    bool got_shell = false;
    bool shell_reliable = true;
    bool ref_usable = false;
    if (!appico_used && !ico_direct && (exists || !is_direct_img(ext))) {
        HICON hi = shell_hicon_ex(src, !exists, &shell_reliable);
        if (hi) {
            got_shell = hicon_to_pixels(hi, 0, base_px, base_w, base_h);
            ::DestroyIcon(hi);
        }

        bool shell_broken = got_shell && icon_is_broken_composite(base_px.data(), base_w, base_h);
        if (shell_broken) {
            const int ow = base_w, oh = base_h;
            if (icon_crop_to_content(base_px, base_w, base_h))
                logf(L"图标母图：%ls 的 shell 结果是坏合成（%dx%d 画布里内容只占一小块）→ 裁到 %dx%d",
                     src.c_str(), ow, oh, base_w, base_h);
        }

        ref_usable = got_shell && shell_reliable;
        bool weak = !got_shell || shell_broken || (base_w > 0 && base_w < 128) ||
                    (base_h > 0 && base_h < 128);
        if (weak) {
            if (HICON big = sized_hicon_source(src, 256)) {
                std::vector<BYTE> tpx;
                int tw = 0, th = 0;
                if (hicon_to_pixels(big, 0, tpx, tw, th) && !icon_is_broken_composite(tpx.data(), tw, th) &&
                    (tw > base_w || th > base_h) &&

                    (!ref_usable || icon_diff_64(tpx, tw, th, base_px, base_w, base_h) <= kSameIconDiff)) {
                    base_px.swap(tpx);
                    base_w = tw;
                    base_h = th;
                    got_shell = true;
                }
                ::DestroyIcon(big);
            }
        }

    }
    if (got_shell && !got) {
        px = base_px;
        w = base_w;
        h = base_h;
        got = true;
    }

    if (!appico_used && exists && !ico_direct) {
        int base_side = got_shell ? (base_w > base_h ? base_w : base_h) : 0;
        std::vector<BYTE> rpx;
        int rw = 0, rh = 0, gi = -1;
        const std::vector<BYTE>* ref = ref_usable ? &base_px : nullptr;
        if (resource_icon_master(src, ref, base_w, base_h, rpx, rw, rh, &gi)) {
            int rside = rw > rh ? rw : rh;
            if (rside >= 16 && (!got || rside > base_side || !ref_usable)) {
                if (got && rside > base_side)
                    logf(L"图标母图：%ls → %dpx 原图（shell 只能给 %dpx，取自图标组 #%d）",
                         src.c_str(), rside, base_side, gi);
                else if (got && !ref_usable)
                    logf(L"图标母图：%ls → 用文件里 %dpx 的原图换掉 shell 那张不可信的 %dpx 图",
                         src.c_str(), rside, base_side);
                px.swap(rpx);
                w = rw;
                h = rh;
                got = true;
            }
        }
    }

    if (!got) {
        if (!try_last_resort_icons(src, px, w, h, false)) return false;
    }

    {
        const int longest0 = w > h ? w : h;
        if (longest0 < 96) {
            std::vector<BYTE> rpx;
            int rw = 0, rh = 0, gi = -1;
            if (resource_icon_master(src, nullptr, 0, 0, rpx, rw, rh, &gi)) {
                const int rside = rw > rh ? rw : rh;
                if (rside > longest0) {
                    logf(L"图标母图：%ls 的成品只有 %dpx（疑似通用图标）→ 绕过闸门取源文件最大帧 %dpx",
                         src.c_str(), longest0, rside);
                    px.swap(rpx);
                    w = rw;
                    h = rh;
                }
            }
        }
    }

    if ((w > h ? w : h) < 96) (void)try_last_resort_icons(src, px, w, h, true);

    int longest = w > h ? w : h;
    if (longest > kIconMasterHardMax) {
        int nw = w >= h ? kIconMasterHardMax
                        : (int)std::lround((double)w * kIconMasterHardMax / h);
        int nh = h >= w ? kIconMasterHardMax
                        : (int)std::lround((double)h * kIconMasterHardMax / w);
        if (nw < 1) nw = 1;
        if (nh < 1) nh = 1;
        std::vector<BYTE> dst;
        if (resize_bgra_hq(px.data(), w, h, dst, nw, nh)) {
            px.swap(dst);
            w = nw;
            h = nh;
        }
    }

    if (icon_is_broken_composite(px.data(), w, h)) {
        const int ow = w, oh = h;
        if (icon_crop_to_content(px, w, h))
            logf(L"图标母图：%ls 拿到的是坏合成（%dx%d 画布里内容只占一小块）→ 裁到 %dx%d",
                 src.c_str(), ow, oh, w, h);
    }

    png_encode(cached, w, h, px.data());
    return true;
}

static void squircle_mask_pixels(BYTE* px, int w, int h) {
    if (!px || w <= 0 || h <= 0) return;
    const float kExp = 4.6f;
    const float hx = w * 0.5f, hy = h * 0.5f;
    auto inside = [&](float nx, float ny) {
        return std::pow(std::fabs(nx), kExp) + std::pow(std::fabs(ny), kExp) <= 1.0f;
    };
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            BYTE* p = px + ((size_t)y * w + x) * 4;
            if (p[3] == 0) continue;
            const float nx0 = (x - hx) / hx, nx1 = (x + 1 - hx) / hx;
            const float ny0 = (y - hy) / hy, ny1 = (y + 1 - hy) / hy;
            if (!inside(nx0, ny0) && !inside(nx0, ny1) && !inside(nx1, ny0) && !inside(nx1, ny1)) {
                p[3] = 0;
                continue;
            }
            if (inside(nx0, ny0) && inside(nx0, ny1) && inside(nx1, ny0) && inside(nx1, ny1))
                continue;
            int cov = 0;
            for (int sy = 0; sy < 4; ++sy)
                for (int sx = 0; sx < 4; ++sx) {
                    const float nx = (x + (sx + 0.5f) * 0.25f - hx) / hx;
                    const float ny = (y + (sy + 0.5f) * 0.25f - hy) / hy;
                    if (inside(nx, ny)) ++cov;
                }
            if (cov == 0)
                p[3] = 0;
            else if (cov < 16)
                p[3] = (BYTE)((p[3] * cov + 8) / 16);
        }
    }
}

const IconImage* icon_ensure(const std::wstring& source, int size) {
    if (source.empty()) return nullptr;
    std::wstring src = trim_chars(trim_w(source), L"\"");
    if (src.empty()) return nullptr;
    if (size <= 0) size = 64;
    if (size > kIconMasterPx) size = kIconMasterPx;

    std::wstring key = src + L"|" + itow_(size) + (icon_squircle_enabled() ? L"|sq" : L"");

    ::EnterCriticalSection(&icon_cs());
    auto it = icon_cache().find(key);
    if (it != icon_cache().end()) {
        ::LeaveCriticalSection(&icon_cs());
        return &it->second;
    }
    ::LeaveCriticalSection(&icon_cs());

    std::vector<BYTE> px;
    int w = 0, h = 0;
    if (!fetch_icon_master(src, px, w, h)) return nullptr;
    if (w != size || h != size) {
        std::vector<BYTE> dst;
        if (resize_bgra_hq(px.data(), w, h, dst, size, size)) {
            px.swap(dst);
            w = h = size;
        }
    }
    if (icon_squircle_enabled()) squircle_mask_pixels(px.data(), w, h);

    IconImage img;
    img.w = w;
    img.h = h;
    img.px = std::move(px);
    img.hbm = bitmap_from_pixels(w, h, img.px.data());

    ::EnterCriticalSection(&icon_cs());
    auto res = icon_cache().emplace(key, std::move(img));
    const IconImage& ref = res.first->second;
    ::LeaveCriticalSection(&icon_cs());
    return &ref;
}
}

bool icon_master_probe(const std::wstring& path, std::vector<BYTE>& px, int& w, int& h) {
    std::wstring src = trim_chars(trim_w(path), L"\"");
    if (src.empty()) return false;
    return fetch_icon_master(src, px, w, h);
}

bool icon_window_probe(const std::wstring& exe_or_lnk, std::vector<BYTE>& px, int& w, int& h) {
    std::wstring src = trim_chars(trim_w(exe_or_lnk), L"\"");
    if (src.empty()) return false;
    return window_icon_master(src, px, w, h);
}

void icon_candidates_probe(const std::wstring& path) {
    std::wstring src = trim_chars(trim_w(path), L"\"");
    gdiplus_ensure();
    std::vector<BYTE> bp;
    int bw = 0, bh = 0;
    bool okb = false;
    {
        bool ex = path_exists(src);
        HICON hi = shell_hicon(src, !ex);
        if (hi) {
            okb = hicon_to_pixels(hi, 0, bp, bw, bh);
            ::DestroyIcon(hi);
        }
    }
    printf("  shell 基准: %ls %dx%d\n", okb ? L"OK" : L"无", bw, bh);
    IconSourceSpec spec = icon_source_of(src);
    if (!spec.ok) {
        printf("  图标来源解析失败\n");
        return;
    }
    printf("  来源文件: %ls\n", spec.file.c_str());
    std::wstring fext = path_ext_lower(spec.file);
    if (!(fext == L".exe" || fext == L".dll" || fext == L".ocx" || fext == L".cpl" ||
          fext == L".scr" || fext == L".mun" || fext == L".ico")) {
        printf("  该类型不走资源解析\n");
        return;
    }
    HMODULE mod = ::LoadLibraryExW(spec.file.c_str(), nullptr,
                                   LOAD_LIBRARY_AS_DATAFILE | LOAD_LIBRARY_AS_IMAGE_RESOURCE);
    if (!mod) {
        printf("  打不开\n");
        return;
    }
    std::vector<PeIconGroup> groups;
    ::EnumResourceNamesW(mod, RT_GROUP_ICON, enum_icon_group_cb, (LONG_PTR)&groups);
    std::sort(groups.begin(), groups.end(),
              [](const PeIconGroup& a, const PeIconGroup& b) { return a.id < b.id; });
    for (int i = 0; i < (int)groups.size(); ++i) {
        auto fs = group_frames(mod, groups[i]);
        for (size_t k = 0; k < fs.size(); ++k) {
            std::vector<BYTE> tpx;
            int tw = 0, th = 0;
            bool dec = frame_data_to_pixels(fs[k].data, fs[k].size, tpx, tw, th);
            double d = (dec && okb) ? icon_diff_64(tpx, tw, th, bp, bw, bh) : -1;
            printf("    组#%-2d 帧#%-2d side=%-4d 解码=%-4ls diff=%-7.1f %ls\n", i, (int)k, fs[k].side,
                   dec ? L"ok" : L"败", d,
                   (d >= 0 && d <= kSameIconDiff) ? L"← 与 shell 同一张" : L"");
        }
    }
    ::FreeLibrary(mod);
}

HBITMAP icon_bitmap(const std::wstring& source, int size) {
    const IconImage* img = icon_ensure(source, size);
    return img ? img->hbm : nullptr;
}

const BYTE* icon_pixels(const std::wstring& source, int size, int* w, int* h) {
    const IconImage* img = icon_ensure(source, size);
    if (!img) return nullptr;
    if (w) *w = img->w;
    if (h) *h = img->h;
    return img->px.data();
}

HICON icon_hicon(const std::wstring& source, int size) {
    const IconImage* img = icon_ensure(source, size);
    if (!img || !img->hbm) return nullptr;
    ICONINFO ii{};
    ii.fIcon = TRUE;
    ii.hbmColor = img->hbm;
    ii.hbmMask = ::CreateBitmap(img->w, img->h, 1, 1, nullptr);
    HICON ic = ::CreateIconIndirect(&ii);
    if (ii.hbmMask) ::DeleteObject(ii.hbmMask);
    return ic;
}

void icon_cache_clear() {
    ::EnterCriticalSection(&icon_cs());
    for (auto& kv : icon_cache())
        if (kv.second.hbm) ::DeleteObject(kv.second.hbm);
    icon_cache().clear();
    ::LeaveCriticalSection(&icon_cs());

    gd::forget_icon_cache();
}

static const wchar_t* kAdvKey =
    L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\Advanced";

std::vector<std::wstring> desktop_files() { return scan_desktop(); }

static std::vector<std::pair<std::wstring, unsigned>> hidden_entries_of(const std::wstring& state_file) {
    std::vector<std::pair<std::wstring, unsigned>> out;
    Json st;
    if (!json_read_file(state_file, st) || !st.is_obj()) return out;
    const Json* hid = st.find(L"hidden");
    if (!hid || !hid->is_arr()) return out;
    for (auto& e : hid->arr) {
        if (!e.is_obj()) continue;
        const Json* p = e.find(L"path");
        if (!p || !p->is_str()) continue;
        std::wstring path = p->as_wstr();
        if (path.empty() || !path_exists(path)) continue;
        unsigned orig = 0;
        if (const Json* o = e.find(L"orig"); o && o->type == Json::NUM) orig = (unsigned)o->as_int();
        out.push_back({path, orig});
    }
    return out;
}

std::vector<std::pair<std::wstring, unsigned>> hidden_entries() {
    return hidden_entries_of(hidden_state_file());
}
int hidden_file_count() { return (int)hidden_entries().size(); }
bool desktop_files_hidden() { return hidden_file_count() > 0; }

bool explorer_shows_hidden() {
    DWORD v = 0;
    if (reg_read_dword(HKEY_CURRENT_USER, kAdvKey, L"Hidden", v)) return v == 1;

    HKEY k = nullptr;
    if (::RegOpenKeyExW(HKEY_CURRENT_USER, kAdvKey, 0, KEY_READ, &k) == ERROR_SUCCESS) {
        ::RegCloseKey(k);
        return false;
    }
    return false;
}

bool set_explorer_shows_hidden(bool show) {
    return reg_write_dword(HKEY_CURRENT_USER, kAdvKey, L"Hidden", show ? 1u : 2u);
}

static Json empty_hide_state() {
    Json st = Json::make_obj();
    st.set(L"version", 1);
    st.set(L"hidden", Json::make_arr());
    st.set(L"explorer_orig", Json());
    st.set(L"explorer_changed", false);
    return st;
}

struct HideStatusCache {
    HideStatus s;
    DWORD at = 0;
    bool valid = false;
};

static HideStatusCache g_hide_status_cache;
static HideStatusCache g_session_status_cache;
static const DWORD kHideStatusTtlMs = 250;

void hide_status_invalidate() { g_hide_status_cache.valid = false; }
void session_hide_status_invalidate() { g_session_status_cache.valid = false; }

static void save_hide_state_to(const std::wstring& state_file, const Json& st) {
    json_write_file(state_file, st, 2);

    hide_status_invalidate();
    session_hide_status_invalidate();
}

void refresh_shell() {
    HWND dv = find_defview_host();
    if (dv) ::SendMessageW(dv, WM_COMMAND, 0x7103, 0);
    ::SHChangeNotify(SHCNE_ASSOCCHANGED, SHCNF_IDLIST, nullptr, nullptr);
}

static void notify_attr_changed(const std::vector<std::wstring>& paths) {
    for (auto& p : paths)
        ::SHChangeNotify(SHCNE_ATTRIBUTES, SHCNF_PATHW | SHCNF_FLUSH, p.c_str(), nullptr);
    refresh_shell();
}

static HideResult hide_files_impl(const std::vector<std::wstring>& paths,
                                  const std::wstring& state_file, bool adjust_explorer,
                                  bool adopt_orphans) {
    HideResult res;
    Json st = empty_hide_state();
    json_read_file(state_file, st);
    if (!st.is_obj()) st = empty_hide_state();

    std::set<std::wstring> known;
    std::vector<std::pair<std::wstring, unsigned>> entries;
    if (const Json* hid = st.find(L"hidden"); hid && hid->is_arr()) {
        for (auto& e : hid->arr) {
            if (!e.is_obj()) continue;
            const Json* p = e.find(L"path");
            if (!p || !p->is_str()) continue;
            std::wstring path = p->as_wstr();
            if (path.empty() || !path_exists(path)) continue;
            unsigned orig = 0;
            if (const Json* o = e.find(L"orig"); o && o->type == Json::NUM) orig = (unsigned)o->as_int();
            known.insert(path_key(path));
            entries.push_back({path, orig});
        }
    }

    std::vector<std::wstring> touched;
    int readded = 0;
    for (auto& p : paths) {
        const std::wstring k = path_key(p);
        const bool in_state = known.count(k) > 0;

        DWORD a = ::GetFileAttributesW(p.c_str());
        if (a == INVALID_FILE_ATTRIBUTES) { ++res.failed; continue; }
        if (a & FILE_ATTRIBUTE_HIDDEN) { ++res.skipped; continue; }

        if (!::SetFileAttributesW(p.c_str(), a | FILE_ATTRIBUTE_HIDDEN)) { ++res.failed; continue; }
        known.insert(k);
        if (in_state) {

            for (auto& e : entries)
                if (path_key(e.first) == k) { e.second = (unsigned)a; break; }
            ++readded;
        } else {
            entries.push_back({p, (unsigned)a});
        }
        touched.push_back(p);
        ++res.added;
    }

    if (adopt_orphans && entries.empty() && !paths.empty() && res.added == 0 && res.failed == 0 &&
        res.skipped == (int)paths.size()) {
        const std::wstring other_file =
            (state_file == hidden_state_file()) ? session_hidden_state_file() : hidden_state_file();
        if (hidden_entries_of(other_file).empty()) {
            for (auto& p : paths) {
                DWORD a = ::GetFileAttributesW(p.c_str());
                if (a == INVALID_FILE_ATTRIBUTES || !(a & FILE_ATTRIBUTE_HIDDEN)) continue;
                entries.push_back({p, (unsigned)(a & ~FILE_ATTRIBUTE_HIDDEN)});
                ++res.adopted;
            }
            if (res.adopted > 0)
                log_line(L"隐藏接管：桌面 " + itow_((long long)res.adopted) +
                         L" 个条目本来就带隐藏标记而清单是空的（上次收纳的清单已丢失），"
                         L"已接管，还原时一并恢复");
        }
    }

    if (readded > 0)
        log_line(L"隐藏自愈：本次 " + itow_((long long)readded) +
                 L" 个条目已收在清单里、但文件上的隐藏标记不见了（多半是软件更新重建了快捷方式），"
                 L"已重新打上");

    Json hid = Json::make_arr();
    for (auto& e : entries) {
        Json o = Json::make_obj();
        o.set(L"path", e.first);
        o.set(L"orig", (int)e.second);
        hid.push(std::move(o));
    }
    st.set(L"version", 1);
    st.set(L"hidden", std::move(hid));
    res.total = (int)entries.size();

    bool shows = explorer_shows_hidden();
    if (adjust_explorer && shows && !entries.empty()) {
        bool changed = false;
        if (const Json* c = st.find(L"explorer_changed")) changed = c->as_bool();
        if (!changed) {
            DWORD raw = 2;
            if (!reg_read_dword(HKEY_CURRENT_USER, kAdvKey, L"Hidden", raw)) raw = 2;
            st.set(L"explorer_orig", (int)raw);
        }
        if (set_explorer_shows_hidden(false)) {
            st.set(L"explorer_changed", true);
            res.explorer_adjusted = true;
        }
    }
    save_hide_state_to(state_file, st);
    notify_attr_changed(touched);

    bool changedNow = false;
    if (const Json* c = st.find(L"explorer_changed")) changedNow = c->as_bool();
    res.blocked = (!entries.empty()) && !res.explorer_adjusted && shows && !changedNow;
    return res;
}

HideResult hide_desktop_files(bool adjust_explorer) {
    return hide_files_impl(desktop_files(), hidden_state_file(), adjust_explorer, true);
}

HideResult hide_session_files(const std::vector<std::wstring>& paths, bool adjust_explorer) {
    return hide_files_impl(paths, session_hidden_state_file(), adjust_explorer, true);
}

static RestoreResult restore_files_impl(const std::wstring& state_file) {
    RestoreResult res;
    Json st = empty_hide_state();
    json_read_file(state_file, st);
    if (!st.is_obj()) st = empty_hide_state();

    std::vector<std::wstring> touched;
    Json keep = Json::make_arr();
    auto stash = [&keep](const std::wstring& path, unsigned orig) {
        Json o = Json::make_obj();
        o.set(L"path", path);
        o.set(L"orig", (int)orig);
        keep.push(std::move(o));
    };

    if (const Json* hid = st.find(L"hidden"); hid && hid->is_arr()) {
        for (auto& e : hid->arr) {
            if (!e.is_obj()) continue;
            const Json* p = e.find(L"path");
            if (!p || !p->is_str()) continue;
            std::wstring path = p->as_wstr();
            if (path.empty()) continue;
            unsigned orig = 0;
            if (const Json* o = e.find(L"orig"); o && o->type == Json::NUM) orig = (unsigned)o->as_int();

            if (!path_exists(path)) {
                ++res.missing;
                stash(path, orig);
                continue;
            }
            DWORD a = ::GetFileAttributesW(path.c_str());
            if (a == INVALID_FILE_ATTRIBUTES) {
                ++res.failed;
                stash(path, orig);
                continue;
            }
            if (!(a & FILE_ATTRIBUTE_HIDDEN)) continue;
            if (::SetFileAttributesW(path.c_str(), a & ~FILE_ATTRIBUTE_HIDDEN)) {
                ++res.restored;
                touched.push_back(path);
            } else {
                ++res.failed;
                stash(path, orig);
            }
        }
    }
    bool changed = false;
    if (const Json* c = st.find(L"explorer_changed")) changed = c->as_bool();

    if (changed) {
        const std::wstring other = (state_file == hidden_state_file()) ? session_hidden_state_file()
                                                                      : hidden_state_file();
        bool other_owns = false;
        Json oth = empty_hide_state();
        if (json_read_file(other, oth) && oth.is_obj())
            if (const Json* oc = oth.find(L"explorer_changed")) other_owns = oc->as_bool();
        if (!other_owns) {
            int orig = 2;
            if (const Json* o = st.find(L"explorer_orig"); o && o->type == Json::NUM)
                orig = (int)o->as_int();
            if (set_explorer_shows_hidden(orig == 1)) res.explorer_restored = true;
        }
    }
    res.remaining = (int)keep.size();
    Json out = empty_hide_state();
    out.set(L"hidden", std::move(keep));
    save_hide_state_to(state_file, out);
    notify_attr_changed(touched);
    return res;
}

RestoreResult restore_desktop_files() { return restore_files_impl(hidden_state_file()); }

RestoreResult restore_session_files() { return restore_files_impl(session_hidden_state_file()); }

static bool drop_hidden_record(const std::wstring& state_file, const std::wstring& path) {
    Json st = empty_hide_state();
    if (!json_read_file(state_file, st) || !st.is_obj()) return false;
    const Json* hid = st.find(L"hidden");
    if (!hid || !hid->is_arr() || hid->arr.empty()) return false;

    const std::wstring k = path_key(path);
    Json keep = Json::make_arr();
    bool dropped = false;
    for (auto& e : hid->arr) {
        if (!e.is_obj()) continue;
        const Json* p = e.find(L"path");
        const std::wstring ep = (p && p->is_str()) ? p->as_wstr() : L"";
        if (!ep.empty() && path_key(ep) == k) {
            dropped = true;
            continue;
        }
        keep.push(e);
    }
    if (!dropped) return false;
    st.set(L"hidden", std::move(keep));
    save_hide_state_to(state_file, st);
    return true;
}

bool unhide_desktop_file(const std::wstring& path) {
    if (path.empty()) return false;
    const std::wstring k = path_key(path);

    bool recorded = false;
    for (const std::wstring& f : {hidden_state_file(), session_hidden_state_file()})
        for (const auto& e : hidden_entries_of(f))
            if (path_key(e.first) == k) { recorded = true; break; }

    bool touched = false;
    if (recorded) {
        const DWORD a = ::GetFileAttributesW(path.c_str());

        if (a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_HIDDEN)) {
            if (::SetFileAttributesW(path.c_str(), a & ~FILE_ATTRIBUTE_HIDDEN)) {
                touched = true;
                notify_attr_changed({path});
            }
        }
    }

    bool dropped = drop_hidden_record(hidden_state_file(), path);
    dropped = drop_hidden_record(session_hidden_state_file(), path) || dropped;

    if (recorded || dropped)
        log_line(std::wstring(L"放回桌面：") +
                 (touched ? L"已取消隐藏位" : L"文件本已可见/不存在") +
                 (dropped ? L"，并从隐藏清单摘除记录" : L"，隐藏清单里本无记录") + L" · " + path);
    return touched;
}

void forget_hidden_record(const std::wstring& path) {
    if (path.empty()) return;
    bool dropped = drop_hidden_record(hidden_state_file(), path);
    dropped = drop_hidden_record(session_hidden_state_file(), path) || dropped;
    if (dropped) log_line(L"删除条目：已从隐藏清单摘除记录 · " + path);
}

static HideStatus compute_hide_status(const std::wstring& state_file) {
    HideStatus s;
    s.count = (int)hidden_entries_of(state_file).size();
    s.active = s.count > 0;
    s.explorer_shows_hidden = explorer_shows_hidden() ? 1 : 0;
    Json st = empty_hide_state();
    json_read_file(state_file, st);
    bool changed = false;
    if (st.is_obj()) {
        if (const Json* c = st.find(L"explorer_changed")) changed = c->as_bool();
    }
    s.blocked = s.count > 0 && s.explorer_shows_hidden == 1 && !changed;
    return s;
}

HideStatus hide_status() {

    const DWORD now = ::GetTickCount();
    if (g_hide_status_cache.valid && (DWORD)(now - g_hide_status_cache.at) < kHideStatusTtlMs)
        return g_hide_status_cache.s;
    HideStatus s = compute_hide_status(hidden_state_file());
    g_hide_status_cache.s = s;
    g_hide_status_cache.at = now;
    g_hide_status_cache.valid = true;
    return s;
}

HideStatus session_hide_status() {
    const DWORD now = ::GetTickCount();
    if (g_session_status_cache.valid && (DWORD)(now - g_session_status_cache.at) < kHideStatusTtlMs)
        return g_session_status_cache.s;
    HideStatus s = compute_hide_status(session_hidden_state_file());
    g_session_status_cache.s = s;
    g_session_status_cache.at = now;
    g_session_status_cache.valid = true;
    return s;
}

static const std::vector<SysIcon> kSysIcons = {
    {L"this_pc", L"此电脑", L"{20D04FE0-3AEA-1069-A2D8-08002B30309D}"},
    {L"recycle_bin", L"回收站", L"{645FF040-5081-101B-9F08-00AA002F954E}"},
    {L"user_files", L"用户文件夹", L"{59031A47-3F72-44A7-89C5-5595FE6B30EE}"},
    {L"network", L"网络", L"{F02C1A0D-BE21-4350-88B0-7367FC96EF3C}"},
    {L"control_panel", L"控制面板", L"{5399E694-6CE5-4D6C-8FCE-1D8870FDCBA0}"},
};
const std::vector<SysIcon>& system_icons() { return kSysIcons; }

static const wchar_t* kHideBase =
    L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\HideDesktopIcons";

static bool reg_hidden_flag(const std::wstring& clsid, DWORD& val) {
    const wchar_t* subs[] = {L"NewStartPanel", L"ClassicStartMenu"};
    for (auto* sub : subs) {
        std::wstring path = std::wstring(kHideBase) + L"\\" + sub;
        HKEY k = nullptr;
        if (::RegOpenKeyExW(HKEY_CURRENT_USER, path.c_str(), 0, KEY_READ, &k) != ERROR_SUCCESS)
            continue;
        DWORD type = 0, sz = sizeof(DWORD), v = 0;
        LONG r = ::RegQueryValueExW(k, clsid.c_str(), nullptr, &type, (LPBYTE)&v, &sz);
        ::RegCloseKey(k);
        if (r == ERROR_SUCCESS && type == REG_DWORD) {
            val = v;
            return true;
        }
    }
    return false;
}

static bool key_exists(const std::wstring& sub) {
    HKEY k = nullptr;
    std::wstring path = std::wstring(kHideBase) + L"\\" + sub;
    if (::RegOpenKeyExW(HKEY_CURRENT_USER, path.c_str(), 0, KEY_READ, &k) == ERROR_SUCCESS) {
        ::RegCloseKey(k);
        return true;
    }
    return false;
}

static bool reg_set_hidden(const std::wstring& clsid, DWORD hidden) {
    std::vector<std::wstring> targets{L"NewStartPanel"};
    if (key_exists(L"ClassicStartMenu")) targets.push_back(L"ClassicStartMenu");
    bool ok = false;
    for (auto& sub : targets) {
        std::wstring path = std::wstring(kHideBase) + L"\\" + sub;
        if (reg_write_dword(HKEY_CURRENT_USER, path, clsid.c_str(), hidden)) ok = true;
    }
    return ok;
}

static std::vector<std::wstring> desktop_view_texts_raw() {
    std::vector<std::wstring> out;
    HWND lv = desktop_listview();
    if (!lv) return out;
    DWORD pid = 0;
    ::GetWindowThreadProcessId(lv, &pid);
    if (!pid) return out;

    const DWORD PROCESS_VM = PROCESS_VM_OPERATION | PROCESS_VM_READ | PROCESS_VM_WRITE;
    HANDLE h = ::OpenProcess(PROCESS_VM, FALSE, pid);
    if (!h) return out;

    struct LVITEMW_ {
        UINT mask;
        int iItem;
        int iSubItem;
        UINT state;
        UINT stateMask;
        void* pszText;
        int cchTextMax;
        int iImage;
        LPARAM lParam;
        int iIndent;
        int iGroupId;
        UINT cColumns;
        void* puColumns;
        void* piColFmt;
        int iGroup;
    };
    int n = (int)::SendMessageW(lv, LVM_GETITEMCOUNT, 0, 0);
    if (n <= 0) {
        ::CloseHandle(h);
        return out;
    }
    void* remote = ::VirtualAllocEx(h, nullptr, 8192, MEM_COMMIT | MEM_RESERVE,
                                    PAGE_READWRITE);
    if (!remote) {
        ::CloseHandle(h);
        return out;
    }
    BYTE* txt_remote = (BYTE*)remote + 4096;
    for (int i = 0; i < n; ++i) {
        LVITEMW_ item{};
        item.mask = LVIF_TEXT;
        item.iItem = i;
        item.iSubItem = 0;
        item.pszText = txt_remote;
        item.cchTextMax = 512;
        SIZE_T written = 0;
        ::WriteProcessMemory(h, remote, &item, sizeof(item), &written);
        ::SendMessageW(lv, LVM_GETITEMTEXTW, (WPARAM)i, (LPARAM)remote);
        wchar_t buf[512] = {0};
        SIZE_T rd = 0;
        if (::ReadProcessMemory(h, txt_remote, buf, sizeof(buf) - 2, &rd))
            out.push_back(std::wstring(buf));
        else
            out.push_back(L"");
    }
    ::VirtualFreeEx(h, remote, 0, MEM_RELEASE);
    ::CloseHandle(h);
    return out;
}

static std::vector<std::wstring> g_view_texts_cache;
static unsigned long long g_view_texts_at = 0;
static bool g_view_texts_valid = false;
static const unsigned long long kViewTextsTtlMs = 100;

void desktop_view_texts_invalidate() { g_view_texts_valid = false; }

std::vector<std::wstring> desktop_view_texts() {
    const unsigned long long now = ::GetTickCount64();
    if (g_view_texts_valid && now - g_view_texts_at < kViewTextsTtlMs)
        return g_view_texts_cache;
    g_view_texts_cache = desktop_view_texts_raw();
    g_view_texts_at = now;
    g_view_texts_valid = true;
    return g_view_texts_cache;
}

bool equal_ic(const std::wstring& a, const std::wstring& b) {
    return lower_w(trim_w(a)) == lower_w(trim_w(b));
}

static std::map<std::wstring, std::wstring> enum_display_names_raw() {
    std::map<std::wstring, std::wstring> out;
    IShellFolder* desk = nullptr;
    if (FAILED(::SHGetDesktopFolder(&desk)) || !desk) return out;
    IEnumIDList* en = nullptr;
    if (FAILED(desk->EnumObjects(nullptr, SHCONTF_FOLDERS | SHCONTF_NONFOLDERS, &en)) || !en) {
        desk->Release();
        return out;
    }
    std::wstring profile = path_key(get_folder_path(CSIDL_PROFILE));
    LPITEMIDLIST pidl = nullptr;
    ULONG got = 0;
    while (en->Next(1, &pidl, &got) == S_OK && got == 1) {
        std::wstring parse, normal;
        STRRET a{};
        if (SUCCEEDED(desk->GetDisplayNameOf(pidl, SHGDN_FORPARSING, &a))) {
            wchar_t buf[1024] = {0};
            if (SUCCEEDED(::StrRetToBufW(&a, pidl, buf, 1024))) parse = buf;
        }
        STRRET b{};
        if (SUCCEEDED(desk->GetDisplayNameOf(pidl, SHGDN_NORMAL, &b))) {
            wchar_t buf[1024] = {0};
            if (SUCCEEDED(::StrRetToBufW(&b, pidl, buf, 1024))) normal = buf;
        }
        std::wstring pl = lower_w(trim_w(parse));
        if (starts_with(pl, L"::")) {
            std::wstring cl = trim_w(pl.substr(2));
            bool want = false;
            for (auto& ic : kSysIcons)
                if (equal_ic(cl, ic.clsid)) { want = true; break; }
            if (want && !out.count(cl)) out[cl] = normal;
        } else if (!profile.empty() && !parse.empty() && path_key(parse) == profile) {
            if (!out.count(L"__profile__")) out[L"__profile__"] = normal;
        }
        ::CoTaskMemFree(pidl);
    }
    en->Release();
    desk->Release();
    return out;
}

static const std::map<std::wstring, std::wstring>& enum_display_names() {
    static std::map<std::wstring, std::wstring> cache;
    static unsigned long long at = 0;
    static bool valid = false;
    const unsigned long long now = ::GetTickCount64();
    if (!valid || now - at >= kViewTextsTtlMs) {
        cache = enum_display_names_raw();
        at = now;
        valid = true;
    }
    return cache;
}

static int sys_icon_view_state(const SysIcon& ic) {
    std::vector<std::wstring> texts = desktop_view_texts();
    if (texts.size() < 2) return -1;
    const auto& names = enum_display_names();
    std::wstring cand;
    if (wcscmp(ic.key, L"user_files") == 0) {
        auto it = names.find(L"__profile__");
        cand = (it != names.end()) ? it->second : path_base(get_folder_path(CSIDL_PROFILE));
    } else {
        for (auto& kv : names)
            if (equal_ic(kv.first, ic.clsid)) { cand = kv.second; break; }
    }
    cand = lower_w(trim_w(cand));
    if (cand.empty()) return -1;
    for (auto& t : texts)
        if (lower_w(trim_w(t)) == cand) return 1;
    return 0;
}

bool sys_icon_enabled(const SysIcon& ic) {
    int v = sys_icon_view_state(ic);
    if (v >= 0) return v == 1;
    DWORD hv = 0;
    if (reg_hidden_flag(ic.clsid, hv)) return hv == 0;
    return true;
}

static int wait_visible(const SysIcon& ic, bool want, int timeout_ms) {
    ::Sleep(120);
    uint64_t end = ::GetTickCount64() + (uint64_t)timeout_ms;
    bool ever_credible = false;
    for (;;) {
        int v = sys_icon_view_state(ic);
        if (v >= 0) {
            ever_credible = true;
            if ((v == 1) == want) return 1;
        }
        if (::GetTickCount64() >= end) return ever_credible ? 0 : -1;
        ::Sleep(150);
    }
}

bool set_sys_icon(const SysIcon& ic, bool show) {
    if (!reg_set_hidden(ic.clsid, show ? 0u : 1u)) return false;
    refresh_shell();
    int got = wait_visible(ic, show, 2000);

    return got == -1 ? true : (got == 1);
}

bool show_all_system_icons() {
    int n = 0;
    for (auto& ic : kSysIcons)
        if (reg_set_hidden(ic.clsid, 0)) ++n;
    if (n) {
        refresh_shell();
        ::Sleep(400);
    }
    return n > 0;
}

bool open_desktop_icon_settings(HWND owner) {
    HINSTANCE r = ::ShellExecuteW(owner, L"open", L"control.exe", L"/name Microsoft.Personalization /page pageDesktopIcons",
                                  nullptr, SW_SHOWNORMAL);
    if ((INT_PTR)r > 32) return true;
    r = ::ShellExecuteW(owner, L"open", L"rundll32.exe", L"shell32.dll,Control_RunDLL desk.cpl,,0",
                        nullptr, SW_SHOWNORMAL);
    return (INT_PTR)r > 32;
}

static const wchar_t* kRunKey = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";

bool autorun_enabled() {
    return reg_value_exists(HKEY_CURRENT_USER, kRunKey, L"DockBox");
}

bool set_autorun(bool enabled) {
    if (enabled) {
        std::wstring cmd = L"\"" + exe_path() + L"\" --autostart";
        return reg_write_str(HKEY_CURRENT_USER, kRunKey, L"DockBox", cmd);
    }
    return reg_delete_value(HKEY_CURRENT_USER, kRunKey, L"DockBox");
}

namespace {
void add_names_from_dir(const std::wstring& dir, std::set<std::wstring>& names,
                        std::vector<std::wstring>& dirs, int max_items, bool one_more_level) {
    WIN32_FIND_DATAW fd{};
    HANDLE h = ::FindFirstFileW(path_join(dir, L"*").c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE) return;
    int cnt = 0;
    do {
        if (++cnt > max_items) break;
        std::wstring name = fd.cFileName;
        if (name == L"." || name == L"..") continue;
        if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) continue;
        std::wstring full = path_join(dir, name);
        if (one_more_level) {
            std::wstring content = path_join(full, L"Content");
            std::wstring target = path_is_dir(content) ? content : full;
            dirs.push_back(target);
        } else {
            dirs.push_back(full);
        }
        names.insert(name);
    } while (::FindNextFileW(h, &fd));
    ::FindClose(h);
}

std::wstring reg_str_both(HKEY root, const wchar_t* sub, const wchar_t* name) {
    std::wstring v;
    if (reg_read_str(root, sub, name, v) && !v.empty()) return v;
    return L"";
}

std::wstring steam_root() {
    for (int i = 0; i < 2; ++i) {
        HKEY root = (i == 0) ? HKEY_LOCAL_MACHINE : HKEY_CURRENT_USER;
        const wchar_t* key = (i == 0) ? L"SOFTWARE\\WOW6432Node\\Valve\\Steam"
                                      : L"SOFTWARE\\Valve\\Steam";
        std::wstring v = reg_str_both(root, key, L"InstallPath");
        if (v.empty()) v = reg_str_both(root, key, L"SteamPath");
        if (!v.empty() && path_exists(v)) return path_norm(v);
    }
    const wchar_t* cands[] = {L"C:\\Program Files (x86)\\Steam", L"C:\\Program Files\\Steam",
                              L"D:\\Steam", L"D:\\SteamLibrary\\Steam", L"E:\\Steam"};
    for (auto* c : cands)
        if (path_exists(c)) return std::wstring(c);
    return L"";
}

std::string read_text_file(const std::wstring& p, size_t max_bytes = 4 << 20) {
    HANDLE h = ::CreateFileW(p.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE,
                             nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return std::string();
    LARGE_INTEGER sz{};
    if (!::GetFileSizeEx(h, &sz) || sz.QuadPart <= 0 || (size_t)sz.QuadPart > max_bytes) {
        ::CloseHandle(h);
        return std::string();
    }
    std::string buf((size_t)sz.QuadPart, '\0');
    DWORD got = 0;
    BOOL ok = ::ReadFile(h, &buf[0], (DWORD)buf.size(), &got, nullptr);
    ::CloseHandle(h);
    if (!ok) return std::string();
    buf.resize(got);
    return buf;
}

void find_quoted_pairs(const std::string& text, const std::string& key,
                       std::vector<std::string>& out) {
    std::string pat = "\"" + key + "\"";
    size_t pos = 0;
    while ((pos = text.find(pat, pos)) != std::string::npos) {
        size_t i = pos + pat.size();
        while (i < text.size() && (text[i] == ' ' || text[i] == '\t' || text[i] == '\r' ||
                                   text[i] == '\n'))
            ++i;
        if (i < text.size() && text[i] == '"') {
            size_t j = text.find('"', i + 1);
            if (j != std::string::npos) {
                out.push_back(text.substr(i + 1, j - i - 1));
                pos = j + 1;
                continue;
            }
        }
        pos += pat.size();
    }
}
}

Json gamelib_scan() {
    std::set<std::wstring> names;
    std::vector<std::wstring> dirs;

    std::wstring root = steam_root();
    if (!root.empty()) {
        std::vector<std::wstring> libs{root};
        std::string vdf = read_text_file(path_join(path_join(root, L"steamapps"), L"libraryfolders.vdf"));
        if (!vdf.empty()) {
            std::vector<std::string> paths;
            find_quoted_pairs(vdf, "path", paths);
            for (auto& ps : paths) {
                std::wstring p = replace_all(from_utf8(ps), L"\\\\", L"\\");
                if (path_is_dir(path_join(p, L"steamapps"))) libs.push_back(p);
            }
        }
        for (wchar_t d : std::wstring(L"DEFGHIJ")) {
            for (auto& cand :
                 {std::wstring(d + std::wstring(L":\\SteamLibrary")), std::wstring(d + std::wstring(L":\\Steam"))}) {
                if (path_is_dir(path_join(cand, L"steamapps"))) {
                    bool dup = false;
                    for (auto& l : libs)
                        if (path_key(l) == path_key(cand)) dup = true;
                    if (!dup) libs.push_back(cand);
                }
            }
        }
        std::set<std::wstring> seen_sa;
        for (auto& lib : libs) {
            std::wstring sa = path_join(lib, L"steamapps");
            if (!path_is_dir(sa) || seen_sa.count(path_key(sa))) continue;
            seen_sa.insert(path_key(sa));
            std::wstring common = path_join(sa, L"common");
            if (path_is_dir(common)) add_names_from_dir(common, names, dirs, 400, false);
            WIN32_FIND_DATAW fd{};
            HANDLE h = ::FindFirstFileW(path_join(sa, L"appmanifest_*.acf").c_str(), &fd);
            if (h != INVALID_HANDLE_VALUE) {
                do {
                    if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
                    std::string txt = read_text_file(path_join(sa, fd.cFileName));
                    if (txt.empty()) continue;
                    std::vector<std::string> ns, insts;
                    find_quoted_pairs(txt, "name", ns);
                    find_quoted_pairs(txt, "installdir", insts);
                    for (auto& n : ns)
                        if (!n.empty()) names.insert(from_utf8(n));
                    for (auto& inst : insts) {
                        if (inst.empty()) continue;
                        std::wstring full = path_join(common, from_utf8(inst));
                        if (path_is_dir(full)) dirs.push_back(full);
                        if (!ns.empty()) names.insert(from_utf8(inst));
                    }
                } while (::FindNextFileW(h, &fd));
                ::FindClose(h);
            }
        }
    }

    {
        std::wstring base = L"C:\\ProgramData";
        wchar_t buf[MAX_PATH];
        if (::GetEnvironmentVariableW(L"PROGRAMDATA", buf, MAX_PATH)) base = buf;
        std::wstring mdir = path_join(path_join3(base, L"Epic", L"EpicGamesLauncher"),
                                      path_join(L"Data", L"Manifests"));
        WIN32_FIND_DATAW fd{};
        HANDLE h = ::FindFirstFileW(path_join(mdir, L"*.item").c_str(), &fd);
        if (h != INVALID_HANDLE_VALUE) {
            int cnt = 0;
            do {
                if (++cnt > 600) break;
                std::string txt = read_text_file(path_join(mdir, fd.cFileName));
                if (txt.empty()) continue;
                Json j;
                if (!Json::parse(txt, j) || !j.is_obj()) continue;
                std::wstring dn;
                if (const Json* d = j.find(L"DisplayName"); d && d->is_str()) dn = d->as_wstr();
                if (!dn.empty()) names.insert(dn);
                if (const Json* loc = j.find(L"InstallLocation"); loc && loc->is_str()) {
                    std::wstring L = loc->as_wstr();
                    if (path_exists(L)) {
                        dirs.push_back(L);
                        if (dn.empty()) names.insert(path_base(L));
                    }
                }
                if (const Json* ex = j.find(L"LaunchExecutable"); ex && ex->is_str()) {
                    std::wstring e = ex->as_wstr();
                    if (!e.empty()) names.insert(path_stem(e));
                }
            } while (::FindNextFileW(h, &fd));
            ::FindClose(h);
        }
        for (wchar_t d : std::wstring(L"CDEFGH")) {
            std::wstring p = std::wstring(d + std::wstring(L":\\EpicGames"));
            if (path_is_dir(p)) add_names_from_dir(p, names, dirs, 200, false);
        }
    }

    {
        std::vector<std::pair<std::wstring, bool>> bases;
        wchar_t pf[MAX_PATH], pf86[MAX_PATH];
        std::wstring P = L"C:\\Program Files", P86 = L"C:\\Program Files (x86)";
        if (::GetEnvironmentVariableW(L"ProgramFiles", pf, MAX_PATH)) P = pf;
        if (::GetEnvironmentVariableW(L"ProgramFiles(x86)", pf86, MAX_PATH)) P86 = pf86;
        bases.push_back({path_join3(P86, L"GOG Galaxy", L"Games"), false});
        bases.push_back({path_join3(P, L"GOG Galaxy", L"Games"), false});
        bases.push_back({path_join3(path_join(P86, L"Ubisoft"), L"Ubisoft Game Launcher", L"games"), false});
        bases.push_back({path_join3(path_join(P, L"Ubisoft"), L"Ubisoft Game Launcher", L"games"), false});
        bases.push_back({path_join(P86, L"Riot Games"), false});
        bases.push_back({path_join(P, L"Riot Games"), false});
        bases.push_back({path_join(P, L"EA Games"), false});
        bases.push_back({path_join(P86, L"EA Games"), false});
        bases.push_back({path_join(P86, L"Origin Games"), false});
        bases.push_back({path_join(P, L"Origin Games"), false});
        for (wchar_t d : std::wstring(L"CDEFGHIJ")) {
            bases.push_back({std::wstring(d + std::wstring(L":\\Riot Games")), false});
            bases.push_back({std::wstring(d + std::wstring(L":\\XboxGames")), true});
            bases.push_back({std::wstring(d + std::wstring(L":\\GOG Games")), false});
            bases.push_back({std::wstring(d + std::wstring(L":\\Games")), false});
            bases.push_back({path_join(std::wstring(d + std::wstring(L":\\WeGameApps")), L"rail_apps"), true});
        }
        for (auto& b : bases)
            if (path_is_dir(b.first)) add_names_from_dir(b.first, names, dirs, 400, b.second);
    }

    static const wchar_t* kDrop[] = {
        L"steam", L"steamapps", L"common", L"content", L"launcher", L"directx", L"vcredist",
        L"redist", L"support", L"bin", L"binaries", L"asset", L"assets",
        L"epicgameslauncher", L"goggalaxy", L"ubisoftgamelauncher", L"riot client",
        L"riotclientservices", L"origin", L"eabackgroundservice", L"runtime", L"dxsetup",
        L"dotnet", L"prerequisites", L"_commonredist", L"softwaredistribution"};
    std::vector<std::wstring> clean;
    for (auto& n : names) {
        std::wstring c = compact_s(n);
        if (c.empty() || len_cp(c) < 2) continue;
        bool drop = false;
        for (auto* d : kDrop)
            if (c == d) { drop = true; break; }
        if (!drop && (starts_with(c, L"microsoft") || starts_with(c, L"directx") ||
                      starts_with(c, L"visualc") || starts_with(c, L"vcredist")))
            drop = true;
        if (drop) continue;
        clean.push_back(trim_w(n));
    }
    std::sort(clean.begin(), clean.end());
    clean.erase(std::unique(clean.begin(), clean.end()), clean.end());

    std::vector<std::wstring> ded;
    std::set<std::wstring> seen;
    for (auto& d : dirs) {
        std::wstring k = lower_w(d);
        if (!seen.count(k)) {
            seen.insert(k);
            ded.push_back(d);
        }
    }

    Json out = Json::make_obj();
    out.set(L"ts", (int)::time(nullptr));
    Json na = Json::make_arr();
    for (auto& n : clean) na.push(Json::make_str(n));
    out.set(L"names", std::move(na));
    Json da = Json::make_arr();
    for (auto& d : ded) da.push(Json::make_str(d));
    out.set(L"dirs", std::move(da));
    return out;
}

Json gamelib_load_cached(bool force_refresh) {
    const long long CACHE_TTL = 7LL * 24 * 3600;
    if (!force_refresh) {
        Json c;
        if (json_read_file(local_games_file(), c) && c.is_obj()) {
            const Json* names = c.find(L"names");
            const Json* ts = c.find(L"ts");
            long long now = (long long)(time(nullptr));
            if (names && names->is_arr() && names->size() > 0 && ts && ts->type == Json::NUM) {
                if (now - ts->as_int() < CACHE_TTL) return c;
            }
        }
    }
    Json data = gamelib_scan();
    json_write_file(local_games_file(), data, -1);
    return data;
}

bool shell_open(const std::wstring& path) {
    if (path.empty()) return false;

    wchar_t env_no_open[8]{};
    if (::GetEnvironmentVariableW(L"DOCKBOX_NO_OPEN", env_no_open, 8) > 0 &&
        std::wstring(env_no_open) == L"1") {
        logf(L"shell_open：测试钩子 DOCKBOX_NO_OPEN=1，跳过实际打开（%ls）", path.c_str());
        return true;
    }

    if (path.rfind(L"::", 0) == 0) {
        PIDLIST_ABSOLUTE pidl = nullptr;
        if (FAILED(::SHParseDisplayName(path.c_str(), nullptr, &pidl, 0, nullptr)) || !pidl)
            return false;
        SHELLEXECUTEINFOW sei{};
        sei.cbSize = sizeof(sei);
        sei.fMask = SEE_MASK_IDLIST;
        sei.lpVerb = L"open";
        sei.lpIDList = pidl;
        sei.nShow = SW_SHOWNORMAL;
        const BOOL ok = ::ShellExecuteExW(&sei);
        ::CoTaskMemFree(pidl);
        return ok != FALSE;
    }
    HINSTANCE r = ::ShellExecuteW(nullptr, L"open", path.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
    return (INT_PTR)r > 32;
}

bool shell_reveal(const std::wstring& path) {
    if (path.empty()) return false;
    std::wstring args = L"/select,\"" + path + L"\"";
    HINSTANCE r = ::ShellExecuteW(nullptr, L"open", L"explorer.exe", args.c_str(), nullptr,
                                  SW_SHOWNORMAL);
    return (INT_PTR)r > 32;
}

static const GUID kCLSID_ShellLink = {0x00021401, 0x0000, 0x0000,
                                      {0xC0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x46}};
static const GUID kIID_IShellLinkW = {0x000214F9, 0x0000, 0x0000,
                                      {0xC0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x46}};
static const GUID kIID_IPersistFile = {0x0000010b, 0x0000, 0x0000,
                                       {0xC0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x46}};

std::wstring shortcut_target(const std::wstring& path) {
    if (path.empty() || path_ext_lower(path) != L".lnk") return L"";
    if (!path_exists(path)) return L"";

    HRESULT hr_ci = ::CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    bool need_uninit = SUCCEEDED(hr_ci);

    std::wstring target;
    IShellLinkW* sl = nullptr;
    if (SUCCEEDED(::CoCreateInstance(kCLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER,
                                     kIID_IShellLinkW, (void**)&sl)) &&
        sl) {
        IPersistFile* pf = nullptr;
        if (SUCCEEDED(sl->QueryInterface(kIID_IPersistFile, (void**)&pf)) && pf) {
            if (SUCCEEDED(pf->Load(path.c_str(), STGM_READ))) {
                wchar_t buf[MAX_PATH * 2]{};
                WIN32_FIND_DATAW fd{};

                if (SUCCEEDED(sl->GetPath(buf, MAX_PATH * 2, &fd, 0)) && buf[0])
                    target = buf;
            }
            pf->Release();
        }
        sl->Release();
    }
    if (need_uninit) ::CoUninitialize();
    return target;
}

bool shell_reveal_real(const std::wstring& path) {
    if (path.empty()) return false;
    std::wstring t = shortcut_target(path);
    if (!t.empty()) {
        DWORD at = ::GetFileAttributesW(t.c_str());
        if (at != INVALID_FILE_ATTRIBUTES) {
            if (at & FILE_ATTRIBUTE_DIRECTORY) {

                HINSTANCE r = ::ShellExecuteW(nullptr, L"open", t.c_str(), nullptr, nullptr,
                                              SW_SHOWNORMAL);
                if ((INT_PTR)r > 32) return true;
            } else {

                std::wstring args = L"/select,\"" + t + L"\"";
                HINSTANCE r = ::ShellExecuteW(nullptr, L"open", L"explorer.exe", args.c_str(),
                                              nullptr, SW_SHOWNORMAL);
                if ((INT_PTR)r > 32) return true;
            }
        }
    }

    return shell_reveal(path);
}

bool shell_delete_to_recycle_bin(const std::wstring& path) {
    if (path.empty() || !path_exists(path)) return false;

    std::wstring from = path;
    from.push_back(L'\0');
    from.push_back(L'\0');
    SHFILEOPSTRUCTW op{};
    op.wFunc = FO_DELETE;
    op.pFrom = from.c_str();

    op.fFlags = FOF_ALLOWUNDO | FOF_NOCONFIRMATION | FOF_SILENT | FOF_NOERRORUI;
    const int rc = ::SHFileOperationW(&op);

    const bool gone = (::GetFileAttributesW(path.c_str()) == INVALID_FILE_ATTRIBUTES);
    if (op.fAnyOperationsAborted || !gone) {
        log_line(L"送回收站失败：rc=" + itow_((long long)rc) + L"、文件仍在 · " + path);
        return false;
    }
    if (rc != 0)
        log_line(L"送回收站：SHFileOperationW 返回 " + itow_((long long)rc) +
                 L"（本机已知误报，文件已进回收站）· " + path);
    return true;
}
