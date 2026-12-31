#include "locator.h"

#include <shellapi.h>
#include <shlobj.h>

#include <algorithm>
#include <functional>
#include <vector>

namespace loc {
namespace {

bool file_exists(const std::wstring& p) {
    return !p.empty() && ::GetFileAttributesW(p.c_str()) != INVALID_FILE_ATTRIBUTES;
}

bool is_dir(const std::wstring& p) {
    if (p.empty()) return false;
    const DWORD a = ::GetFileAttributesW(p.c_str());
    return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY);
}

std::wstring strip_version_prefix(std::wstring s) {
    s = lower_w(std::move(s));
    static const wchar_t* kPfx[] = {L"version-", L"release-", L"app-", L"ver-"};
    for (auto* p : kPfx) {
        const size_t n = wcslen(p);
        if (s.size() > n && s.compare(0, n, p) == 0) return s.substr(n);
    }
    if (s.size() > 1 && s[0] == L'v' && s[1] >= L'0' && s[1] <= L'9') return s.substr(1);
    return s;
}

std::vector<int> version_tuple(const std::wstring& folder_name) {
    const std::wstring s = strip_version_prefix(folder_name);
    std::vector<int> parts;
    int cur = 0;
    bool in_num = false;
    for (wchar_t ch : s) {
        if (ch >= L'0' && ch <= L'9') {
            cur = cur * 10 + (ch - L'0');
            in_num = true;
        } else {
            if (in_num) {
                parts.push_back(cur);
                cur = 0;
                in_num = false;
            }
        }
    }
    if (in_num) parts.push_back(cur);
    return parts;
}

int cmp_version(const std::vector<int>& a, const std::vector<int>& b) {
    const size_t n = (std::max)(a.size(), b.size());
    for (size_t i = 0; i < n; ++i) {
        const int va = i < a.size() ? a[i] : 0;
        const int vb = i < b.size() ? b[i] : 0;
        if (va != vb) return va < vb ? -1 : 1;
    }
    return 0;
}

bool generic_launcher(const std::wstring& exe_lower) {
    return exe_lower == L"update.exe" || exe_lower == L"ksolaunch.exe" ||
           exe_lower == L"launcher.exe" || exe_lower == L"applauncher.exe";
}

std::wstring find_versioned_child_exe(const std::wstring& dir, const std::wstring& exe_name) {
    if (dir.empty() || exe_name.empty() || !is_dir(dir)) return L"";
    WIN32_FIND_DATAW fd{};
    HANDLE h = ::FindFirstFileW((dir + L"\\*").c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE) return L"";
    std::wstring best;
    std::vector<int> best_ver;
    FILETIME best_time{};
    do {
        if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) continue;
        if (!looks_like_version_dir(fd.cFileName)) continue;
        const std::wstring cand = dir + L"\\" + fd.cFileName + L"\\" + exe_name;
        if (!file_exists(cand)) continue;
        const std::vector<int> ver = version_tuple(fd.cFileName);
        const int c = best.empty() ? 1 : cmp_version(ver, best_ver);
        if (c > 0 || (c == 0 && ::CompareFileTime(&fd.ftLastWriteTime, &best_time) > 0)) {
            best = cand;
            best_ver = ver;
            best_time = fd.ftLastWriteTime;
        }
    } while (::FindNextFileW(h, &fd));
    ::FindClose(h);
    if (!best.empty()) {

        wchar_t buf[MAX_PATH * 4];
        const DWORD n = ::GetLongPathNameW(best.c_str(), buf, MAX_PATH * 4);
        if (n > 0 && n < MAX_PATH * 4) best.assign(buf, n);
    }
    return best;
}

std::wstring expand_or_self(const std::wstring& s) {
    std::wstring out;
    if (!expand_env(s, out)) return s;
    return out;
}

}

bool expand_env(const std::wstring& in, std::wstring& out) {
    out = in;
    if (in.find(L'%') == std::wstring::npos) return true;
    const DWORD need = ::ExpandEnvironmentStringsW(in.c_str(), nullptr, 0);
    if (need == 0) return false;
    std::wstring buf(need, L'\0');
    const DWORD n = ::ExpandEnvironmentStringsW(in.c_str(), buf.data(), need);
    if (n == 0 || n > need) return false;
    buf.resize(wcslen(buf.c_str()));
    out = buf;
    return true;
}

bool looks_like_version_dir(const std::wstring& name) {
    std::wstring s = strip_version_prefix(name);
    if (s.empty() || s[0] < L'0' || s[0] > L'9') return false;
    bool has_dot = false;
    for (wchar_t ch : s) {
        if (ch == L'.') {
            has_dot = true;
        } else if (!((ch >= L'0' && ch <= L'9') || ch == L'_' || ch == L'-')) {
            return false;
        }
    }
    return has_dot;
}

std::wstring resolve_versioned_exe(const std::wstring& missing_path) {
    const std::wstring file = path_base(missing_path);
    const std::wstring ver_dir = path_dir(missing_path);
    const std::wstring ver_name = path_base(ver_dir);
    const std::wstring grand = path_dir(ver_dir);
    if (file.empty() || grand.empty() || !looks_like_version_dir(ver_name)) return L"";

    const std::wstring stub = grand + L"\\" + file;
    if (file_exists(stub)) return stub;
    return find_versioned_child_exe(grand, file);
}

std::wstring launcher_exe_from_args(const std::wstring& args) {
    if (args.empty()) return L"";
    const std::wstring low = lower_w(args);
    size_t pos = 0;
    std::wstring token;
    while ((pos = low.find(L"--processstart", pos)) != std::wstring::npos) {

        const size_t after = pos + wcslen(L"--processstart");
        const bool left_ok = (pos == 0 || args[pos - 1] == L' ' || args[pos - 1] == L'\t' ||
                              args[pos - 1] == L'"');
        if (!left_ok || (after < args.size() && args[after] != L' ' && args[after] != L'\t' &&
                         args[after] != L'=')) {
            pos = after;
            continue;
        }
        size_t i = after;
        while (i < args.size() && (args[i] == L' ' || args[i] == L'\t' || args[i] == L'=')) ++i;
        if (i >= args.size()) break;
        if (args[i] == L'"') {
            ++i;
            const size_t e = args.find(L'"', i);
            token = (e == std::wstring::npos) ? args.substr(i) : args.substr(i, e - i);
        } else {
            const size_t e = args.find_first_of(L" \t", i);
            token = (e == std::wstring::npos) ? args.substr(i) : args.substr(i, e - i);
        }
        break;
    }
    if (token.empty()) return L"";
    return exe_name_lower(token);
}

bool has_embedded_icon(const std::wstring& path) {
    if (!file_exists(path)) return false;
    if (ends_with_i(path, L".ico")) return true;
    return ::ExtractIconExW(path.c_str(), -1, nullptr, nullptr, 0) > 0;
}

std::wstring exe_name_lower(const std::wstring& path_or_name) {
    const std::wstring b = path_base(trim_w(path_or_name));
    return lower_w(b);
}

bool find_matching_shortcut(const std::wstring& name, const std::wstring& exe_hint,
                            ShortcutInfo& out,
                            const std::vector<std::wstring>* search_roots) {
    const std::wstring want_exe = exe_name_lower(exe_hint);
    const std::wstring want_name = lower_w(name);
    if (want_exe.empty() && want_name.empty()) return false;

    struct Root {
        std::wstring dir;
        int depth = 0;
    };
    std::vector<Root> roots;
    if (search_roots) {
        for (const auto& d : *search_roots)
            if (!d.empty() && is_dir(d)) roots.push_back({d, 2});
    } else {
        auto add_root = [&](int csidl, int depth) {
            const std::wstring d = get_folder_path(csidl);
            if (!d.empty() && is_dir(d)) roots.push_back({d, depth});
        };
        add_root(CSIDL_PROGRAMS, 2);
        add_root(CSIDL_COMMON_PROGRAMS, 2);
        add_root(CSIDL_DESKTOPDIRECTORY, 0);
        add_root(CSIDL_COMMON_DESKTOPDIRECTORY, 0);
    }

    int best_score = 0;
    ShortcutInfo best;

    std::function<void(const std::wstring&, int)> scan = [&](const std::wstring& dir, int depth) {
        WIN32_FIND_DATAW fd{};
        HANDLE h = ::FindFirstFileW((dir + L"\\*").c_str(), &fd);
        if (h == INVALID_HANDLE_VALUE) return;
        do {
            if (fd.cFileName[0] == L'.' &&
                (fd.cFileName[1] == 0 || (fd.cFileName[1] == L'.' && fd.cFileName[2] == 0)))
                continue;
            const std::wstring full = dir + L"\\" + fd.cFileName;
            if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
                if (depth > 0) scan(full, depth - 1);
                continue;
            }
            if (!ends_with_i(fd.cFileName, L".lnk")) continue;

            const ShortcutInfo si = parse_shortcut(full);
            const std::wstring target = expand_or_self(si.target);
            if (target.empty() || !file_exists(target)) continue;

            std::wstring icon = expand_or_self(si.icon_location);
            int icon_idx = si.icon_index;
            if (icon.empty() || !file_exists(icon)) {
                icon = target;
                icon_idx = 0;
            }
            const std::wstring lnk_stem = lower_w(path_stem(full));
            const std::wstring target_exe = exe_name_lower(target);
            const std::wstring proc_exe = launcher_exe_from_args(si.args);
            const std::wstring icon_exe = ends_with_i(icon, L".exe") ? exe_name_lower(icon) : L"";

            int score = 0;
            if (!want_exe.empty()) {
                if (target_exe == want_exe) {
                    const bool in_ver = looks_like_version_dir(path_base(path_dir(target)));
                    score = (std::max)(score, in_ver ? 85 : 100);
                }
                if (!proc_exe.empty() && proc_exe == want_exe) score = (std::max)(score, 95);
                if (!icon_exe.empty() && icon_exe == want_exe) score = (std::max)(score, 90);
            }
            if (!want_name.empty() && lnk_stem == want_name) score = (std::max)(score, 60);

            if (score > best_score) {
                best_score = score;
                best.name = path_stem(full);
                best.target = target;
                best.args = si.args;
                best.icon_location = icon;
                best.icon_index = icon_idx;
                best.aumid.clear();
            }
        } while (::FindNextFileW(h, &fd));
        ::FindClose(h);
    };
    for (const auto& r : roots) scan(r.dir, r.depth);
    if (best_score > 0) {
        out = best;
        return true;
    }
    return false;
}

Resolution resolve_shortcut(const std::wstring& shortcut_path, const ShortcutInfo& si,
                            const std::vector<std::wstring>* search_roots) {
    (void)shortcut_path;
    Resolution out;
    out.via = L"none";
    out.args = si.args;

    std::wstring target = expand_or_self(si.target);
    std::wstring icon_loc = expand_or_self(si.icon_location);
    out.icon_index = si.icon_index;

    bool target_ok = !target.empty() && file_exists(target);
    if (!target.empty() && !target_ok) {

        const std::wstring v = resolve_versioned_exe(target);
        if (!v.empty()) {
            target = v;
            target_ok = true;
            out.via = L"versioned";
            out.healed = true;
        } else {

            const std::wstring proc_exe = launcher_exe_from_args(si.args);
            ShortcutInfo sc;
            if (find_matching_shortcut(si.name, proc_exe.empty() ? target : proc_exe, sc,
                                       search_roots)) {
                target = sc.target;
                target_ok = !target.empty() && file_exists(target);
                if (!sc.args.empty()) out.args = sc.args;
                if (!sc.icon_location.empty()) {
                    icon_loc = expand_or_self(sc.icon_location);
                    out.icon_index = sc.icon_index;
                }
                out.via = L"startmenu";
                out.healed = target_ok;
            }
        }
    }
    if (target_ok && out.via == L"none") out.via = L"direct";
    out.target = target;

    const std::wstring proc_exe = launcher_exe_from_args(out.args);
    std::wstring match;
    if (!proc_exe.empty() && !generic_launcher(proc_exe)) match = proc_exe;
    if (match.empty()) {
        const std::wstring t_exe = exe_name_lower(target);
        if (!t_exe.empty() && !generic_launcher(t_exe)) match = t_exe;
    }

    std::wstring real;
    if (!match.empty() && target_ok) {
        const std::wstring tdir = path_dir(target);
        real = find_versioned_child_exe(tdir, match);
        if (real.empty() && looks_like_version_dir(path_base(tdir)))
            real = find_versioned_child_exe(path_dir(tdir), match);
    }
    if (match.empty() && !real.empty()) match = exe_name_lower(real);
    out.match_exe = match;
    out.real_exe = real;

    auto usable_icon = [](const std::wstring& p) {
        if (p.empty() || !file_exists(p)) return false;
        if (ends_with_i(p, L".exe")) return has_embedded_icon(p);
        return true;
    };
    std::wstring icon;
    if (usable_icon(icon_loc)) {
        icon = icon_loc;
    } else {
        if (usable_icon(real)) icon = real;
        if (icon.empty() && usable_icon(target) &&
            exe_name_lower(target) != L"explorer.exe")
            icon = target;
        if (icon != icon_loc) out.icon_index = 0;
    }
    out.icon_file = icon;
    return out;
}

}
