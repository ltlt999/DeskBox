#pragma once

#include <string>
#include <vector>

#include "i18n.h"

enum class ItemKind { Shortcut, Url, Folder, File, SysIcon };

struct DockItem {
    std::wstring path;
    std::wstring name;
    ItemKind kind = ItemKind::Shortcut;
    std::wstring category = L"other";
    std::wstring display_name;
    std::wstring target;
    std::wstring icon_source;
    std::wstring keywords;
    std::wstring target_base;
    std::wstring product;
    std::wstring desc;
    std::wstring company;
    std::wstring path_hint;
    std::wstring aumid;

    std::wstring args;
    std::wstring match_exe;
    std::wstring real_exe;
    bool healed = false;
    int match_score = 0;
    std::wstring match_reason;

    std::wstring lower_path() const;
    std::wstring ext() const;
};

struct Category {
    std::wstring id;
    std::wstring label_zh;
    std::wstring label_en;
    std::wstring emoji = L"📦";

    std::wstring icon_file;
    std::vector<std::wstring> exes;
    std::vector<std::wstring> name_kw;
    std::vector<std::wstring> product_kw;
    bool hidden = false;

    std::wstring title() const {
        const std::wstring& lab = (i18n::english() && !label_en.empty()) ? label_en : label_zh;
        return emoji + L" " + lab;
    }
};
