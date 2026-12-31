#pragma once

#include <windows.h>

#include <string>

struct DeskHost {
    HWND progman = nullptr;
    HWND worker = nullptr;
    HWND defview = nullptr;
    HWND listview = nullptr;
    bool valid() const { return defview != nullptr && ::IsWindow(defview); }
};

const DeskHost& dh_host();

bool dh_available();

bool dh_refresh();

bool dh_attach(HWND hwnd);

void dh_detach(HWND hwnd);

bool dh_is_attached(HWND hwnd);

bool dh_native_icons_visible();

bool dh_set_native_icons_hidden(bool hidden);

bool dh_native_hidden_by_us();

std::wstring dh_describe();
