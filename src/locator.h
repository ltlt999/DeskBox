#pragma once

#include <string>
#include <vector>

#include "sys.h"

namespace loc {

struct Resolution {
    std::wstring target;
    std::wstring args;
    std::wstring match_exe;
    std::wstring real_exe;
    std::wstring icon_file;
    int icon_index = 0;
    std::wstring via;
    bool healed = false;
};

bool expand_env(const std::wstring& in, std::wstring& out);

bool looks_like_version_dir(const std::wstring& name);

std::wstring resolve_versioned_exe(const std::wstring& missing_path);

std::wstring launcher_exe_from_args(const std::wstring& args);

bool has_embedded_icon(const std::wstring& path);

bool find_matching_shortcut(const std::wstring& name, const std::wstring& exe_hint,
                            ShortcutInfo& out,
                            const std::vector<std::wstring>* search_roots = nullptr);

Resolution resolve_shortcut(const std::wstring& shortcut_path, const ShortcutInfo& si,
                            const std::vector<std::wstring>* search_roots = nullptr);

std::wstring exe_name_lower(const std::wstring& path_or_name);

}
