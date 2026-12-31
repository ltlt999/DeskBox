#include "desktophost.h"

#include <windows.h>

#include "core.h"

namespace {

DeskHost g_h;
bool g_located = false;
bool g_hid_by_us = false;

void locate() {
    DeskHost n;
    HWND pm = ::FindWindowW(L"Progman", L"Program Manager");
    n.progman = pm;
    HWND dv = nullptr, host = nullptr;
    if (pm) {
        HWND d = ::FindWindowExW(pm, nullptr, L"SHELLDLL_DefView", nullptr);
        if (d) {
            dv = d;
            host = pm;
        }
    }
    if (!dv) {

        HWND w = nullptr;
        HWND fallback_w = nullptr, fallback_d = nullptr;
        while ((w = ::FindWindowExW(nullptr, w, L"WorkerW", nullptr))) {
            HWND d = ::FindWindowExW(w, nullptr, L"SHELLDLL_DefView", nullptr);
            if (!d) continue;
            if (::IsWindowVisible(d) && ::IsWindowVisible(w)) {
                dv = d;
                host = w;
                break;
            }
            if (!fallback_d) {
                fallback_d = d;
                fallback_w = w;
            }
        }
        if (!dv && fallback_d) {
            dv = fallback_d;
            host = fallback_w;
        }
    }
    n.defview = dv;
    n.worker = host;
    if (dv) n.listview = ::FindWindowExW(dv, nullptr, L"SysListView32", L"FolderView");
    g_h = n;
    g_located = true;
}

std::wstring hx(HWND h) {
    wchar_t b[32] = {};
    ::wsprintfW(b, L"0x%p", (void*)h);
    return b;
}

}

const DeskHost& dh_host() {
    if (!g_located || (g_h.defview && !::IsWindow(g_h.defview))) locate();
    return g_h;
}

bool dh_available() {
    const DeskHost& h = dh_host();
    if (!h.valid()) return false;

    if (h.worker && ::IsWindow(h.worker) && !::IsWindowVisible(h.worker)) return false;
    return true;
}

bool dh_refresh() {
    const HWND old_dv = g_h.defview;
    const HWND old_lv = g_h.listview;
    locate();
    const bool changed = (g_h.defview != old_dv) || (g_h.listview != old_lv);
    if (changed) {
        g_hid_by_us = false;
        logf(L"桌面宿主变化：defview %ls → %ls，listview %ls → %ls", hx(old_dv).c_str(),
             hx(g_h.defview).c_str(), hx(old_lv).c_str(), hx(g_h.listview).c_str());
    }
    return changed;
}

bool dh_attach(HWND hwnd) {
    if (!hwnd || !::IsWindow(hwnd)) return false;
    const DeskHost& h = dh_host();
    if (!dh_available()) return false;
    if (::GetParent(hwnd) != h.defview) {
        ::SetParent(hwnd, h.defview);
        LONG_PTR st = ::GetWindowLongPtrW(hwnd, GWL_STYLE);
        st = (st & ~(LONG_PTR)WS_POPUP) | WS_CHILD | WS_CLIPSIBLINGS;
        ::SetWindowLongPtrW(hwnd, GWL_STYLE, st);
    }

    ::SetWindowPos(hwnd, HWND_TOP, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    return ::GetParent(hwnd) == h.defview;
}

void dh_detach(HWND hwnd) {
    if (!hwnd || !::IsWindow(hwnd)) return;
    if (::GetParent(hwnd) == nullptr) return;
    ::SetParent(hwnd, nullptr);
    LONG_PTR st = ::GetWindowLongPtrW(hwnd, GWL_STYLE);
    st = (st & ~(LONG_PTR)(WS_CHILD | WS_CLIPSIBLINGS)) | WS_POPUP;
    ::SetWindowLongPtrW(hwnd, GWL_STYLE, st);
}

bool dh_is_attached(HWND hwnd) {
    if (!hwnd || !::IsWindow(hwnd)) return false;
    const DeskHost& h = dh_host();
    return h.valid() && ::GetParent(hwnd) == h.defview;
}

bool dh_native_icons_visible() {
    const DeskHost& h = dh_host();
    if (!h.listview || !::IsWindow(h.listview)) return true;
    return ::IsWindowVisible(h.listview) != FALSE;
}

bool dh_set_native_icons_hidden(bool hidden) {
    HWND lv = dh_host().listview;
    if (!lv || !::IsWindow(lv)) {
        dh_refresh();
        lv = dh_host().listview;
        if (!lv || !::IsWindow(lv)) return false;
    }
    if (hidden) {
        if (!::IsWindowVisible(lv)) {
            g_hid_by_us = true;
            return true;
        }
        ::ShowWindow(lv, SW_HIDE);
        const bool ok = !::IsWindowVisible(lv);
        if (ok) g_hid_by_us = true;
        logf(L"原生桌面图标：已隐藏（listview %ls）", hx(lv).c_str());
        return ok;
    }
    if (::IsWindowVisible(lv)) {
        if (g_hid_by_us) log_line(L"原生桌面图标：本来就可见，无需恢复");
        g_hid_by_us = false;
        return true;
    }
    ::ShowWindow(lv, SW_SHOW);
    const bool ok = ::IsWindowVisible(lv) != FALSE;
    if (ok) {
        g_hid_by_us = false;
        logf(L"原生桌面图标：已恢复显示（listview %ls）", hx(lv).c_str());
    }
    return ok;
}

bool dh_native_hidden_by_us() { return g_hid_by_us; }

std::wstring dh_describe() {
    const DeskHost& h = dh_host();
    std::wstring s = L"桌面宿主：progman=" + hx(h.progman) + L" worker=" + hx(h.worker) +
                     L" defview=" + hx(h.defview) + L" listview=" + hx(h.listview);
    s += h.valid() ? (dh_available() ? L"（可用）" : L"（宿主不可见）") : L"（未找到）";
    if (h.listview && ::IsWindow(h.listview))
        s += ::IsWindowVisible(h.listview) ? L" 原生图标可见" : L" 原生图标已隐藏";
    return s;
}
