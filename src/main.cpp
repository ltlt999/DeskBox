#include <windows.h>
#include <shellapi.h>

#include <algorithm>
#include <string>
#include <vector>

#include "ai.h"
#include "core.h"
#include "d2d_layer.h"
#include "desktophost.h"
#include "gpu.h"
#include "hyperglass.h"
#include "i18n.h"
#include "panels.h"
#include "settings.h"
#include "rules.h"
#include "sys.h"
#include "ui.h"
#include "version.h"

#ifndef MOD_NOREPEAT
#define MOD_NOREPEAT 0x4000
#endif

#define WM_TRAY (WM_APP + 41)
#define IDI_TRAY 1

namespace {

const wchar_t* kMsgClass = L"DeskBoxMsgWnd";
const wchar_t* kMutexName = L"Local\\DeskBox_SingleInstance_v1";
const wchar_t* kRunKey = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
const wchar_t* kRunValue = L"DeskBox";
const UINT_PTR kTimerPoll = 1;
const UINT_PTR kTimerLayer = 2;
const UINT_PTR kTimerHost = 3;
const UINT_PTR kTimerGpu = 4;
const UINT kPollMs = 2000;
const UINT kLayerMs = 300;
const UINT kHostMs = 1000;
const UINT kGpuMs = 90;
const int kHotkeyId = 1;

HWND g_msgwnd = nullptr;
NOTIFYICONDATAW g_nid{};
bool g_tray_added = false;
bool g_tray_v4 = false;
UINT g_taskbar_created = 0;
bool g_hotkey_reg = false;
std::wstring g_last_sig;
bool g_ai_manual = false;

HICON load_app_icon(int size) {
    HINSTANCE h = ::GetModuleHandleW(nullptr);
    HICON ic = (HICON)::LoadImageW(h, L"APPICON", IMAGE_ICON, size, size, LR_DEFAULTCOLOR);
    if (!ic) ic = (HICON)::LoadImageW(nullptr, IDI_APPLICATION, IMAGE_ICON, size, size, 0);
    return ic;
}

std::wstring tray_tip() {
    std::wstring t = std::wstring(L"DeskBox v") + app_version();
    const bool on = desk_cfg().organize_mode;
    t += on ? L"\n桌面整理中（左键打开设置 · Ctrl+Alt+D 切换系统桌面）"
            : L"\n系统桌面（左键打开设置 · Ctrl+Alt+D 切换整理桌面）";
    t += L"\n分类页签 " + itow_((long long)panels_count()) + L" 个";
    return t;
}

void tray_add() {
    if (g_tray_added) return;
    g_nid = NOTIFYICONDATAW{};
    g_nid.cbSize = sizeof(g_nid);
    g_nid.hWnd = g_msgwnd;
    g_nid.uID = IDI_TRAY;
    g_nid.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
    g_nid.uCallbackMessage = WM_TRAY;
    g_nid.hIcon = load_app_icon(::GetSystemMetrics(SM_CXSMICON));
    std::wstring tip = tray_tip();
    wcsncpy(g_nid.szTip, tip.c_str(), 127);
    ::Shell_NotifyIconW(NIM_ADD, &g_nid);
    g_nid.uVersion = NOTIFYICON_VERSION_4;
    g_tray_v4 = (::Shell_NotifyIconW(NIM_SETVERSION, &g_nid) != FALSE);
    g_tray_added = true;
    logf(L"托盘：注册完成，NOTIFYICON_VERSION_4 = %d", g_tray_v4 ? 1 : 0);
}

void tray_update_tip() {
    if (!g_tray_added) return;
    std::wstring tip = tray_tip();
    wcsncpy(g_nid.szTip, tip.c_str(), 127);
    g_nid.uFlags = NIF_TIP;
    ::Shell_NotifyIconW(NIM_MODIFY, &g_nid);
}

void tray_remove() {
    if (!g_tray_added) return;
    ::Shell_NotifyIconW(NIM_DELETE, &g_nid);
    g_tray_added = false;
}

void tray_balloon(const std::wstring& title, const std::wstring& text, DWORD icon = NIIF_INFO) {
    if (!g_tray_added) return;
    NOTIFYICONDATAW nid = g_nid;
    nid.uFlags = NIF_INFO;
    nid.dwInfoFlags = icon;
    nid.uTimeout = 8000;
    wcsncpy(nid.szInfoTitle, title.c_str(), 63);
    nid.szInfoTitle[63] = 0;
    wcsncpy(nid.szInfo, text.c_str(), 255);
    nid.szInfo[255] = 0;
    ::Shell_NotifyIconW(NIM_MODIFY, &nid);
}

void restore_attr_hide_if_any() {
    if (!desktop_files_hidden()) return;
    RestoreResult r = restore_desktop_files();
    logf(L"整理模式：桌面文件隐藏已恢复（还原 %d 个，找不到 %d，失败 %d）", r.restored, r.missing,
         r.failed);
}

void ensure_desktop_files_hidden() {
    if (desktop_files_hidden()) {
        bool need = false;
        for (const auto& p : desktop_files()) {
            DWORD a = ::GetFileAttributesW(p.c_str());
            if (a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_HIDDEN)) {
                need = true;
                break;
            }
        }
        if (!need) return;
    }
    HideResult hr = hide_desktop_files(true);
    logf(L"整理模式：桌面文件已隐藏 %d 个（跳过 %d，失败 %d），系统图标保留在桌面", hr.added,
         hr.skipped, hr.failed);
    if (hr.explorer_adjusted)
        log_line(L"整理模式：资源管理器原本「显示隐藏文件」，已临时改为不显示（退出时还原）");
    if (hr.blocked) log_line(L"整理模式：资源管理器「显示隐藏文件」未能关闭，桌面文件可能仍然可见");
}

void apply_organize(bool on) {
    DeskConfig& c = desk_cfg();
    c.organize_mode = on;
    desk_cfg_save();
    if (on) {
        if (c.sys_icons_in_bar) {
            restore_attr_hide_if_any();
            const bool hid = dh_set_native_icons_hidden(true);
            panels_set_visible(true);

            panels_repaint_desktop_under_bar();
            logf(L"整理模式：开启 → 原生桌面图标隐藏=%ls，整理盒 %d 个", hid ? L"是" : L"否",
                 panels_count());
        } else {
            if (dh_native_hidden_by_us()) dh_set_native_icons_hidden(false);
            ensure_desktop_files_hidden();
            panels_set_visible(true);
            logf(L"整理模式：开启 → 桌面文件已隐藏（系统图标保留在桌面），整理盒 %d 个",
                 panels_count());
        }
    } else {
        if (dh_native_hidden_by_us()) dh_set_native_icons_hidden(false);
        restore_attr_hide_if_any();
        panels_set_visible(false);
        log_line(L"整理模式：关闭 → 恢复系统桌面图标，隐藏整理盒");
    }
    tray_update_tip();
}

std::wstring desktop_signature() {
    auto paths = scan_desktop(true);
    std::sort(paths.begin(), paths.end(),
              [](const std::wstring& a, const std::wstring& b) { return path_key(a) < path_key(b); });
    std::wstring s;
    for (auto& p : paths) {
        WIN32_FILE_ATTRIBUTE_DATA d{};
        if (!::GetFileAttributesExW(p.c_str(), GetFileExInfoStandard, &d)) continue;
        s += path_key(p);
        s += L"|";
        s += itow_((long long)d.nFileSizeLow);
        s += L"|";
        s += itow_((long long)d.ftLastWriteTime.dwHighDateTime * 1000000LL +
                   (long long)d.ftLastWriteTime.dwLowDateTime / 1000);
        s += L"|";
        s += itow_((long long)d.dwFileAttributes);
        s += L"\n";
    }
    return hash_hex(s);
}

void ai_maybe_auto();

void rescan_desktop(const wchar_t* why) {
    const unsigned long long t0 = now_ms();
    const DeskConfig& cfg = desk_cfg();
    auto paths = scan_desktop(true);
    std::vector<DockItem> items;
    items.reserve(paths.size() + 8);
    RulesEngine& eng = panels_engine();
    for (auto& p : paths) {
        DockItem it = build_item(p);
        eng.classify(it);
        items.push_back(std::move(it));
    }

    if (cfg.sys_icons_in_bar && eng.has_category(L"sysicon")) {
        for (const auto& ic : system_icons()) {
            DockItem it;
            it.path = std::wstring(L"::") + ic.clsid;
            it.name = ic.label;
            it.display_name = ic.label;
            it.kind = ItemKind::SysIcon;
            it.category = L"sysicon";
            it.match_score = 1000;
            it.match_reason = L"系统图标";
            items.push_back(std::move(it));
        }
    }

    if (cfg.organize_mode && !cfg.sys_icons_in_bar) ensure_desktop_files_hidden();
    g_last_sig = desktop_signature();
    const int n_items = (int)items.size();
    panels_rebuild(std::move(items));
    if (!panels_attached()) panels_sync_desktop_layer();

    if (cfg.organize_mode && cfg.sys_icons_in_bar && dh_native_icons_visible()) {
        dh_set_native_icons_hidden(true);

        panels_repaint_desktop_under_bar();
    }

    logf(L"扫描桌面（%ls）：条目 %d 个，整理盒 %d 个，%ls，用时 %lld ms", why, n_items,
         panels_count(), panels_attached() ? L"桌面层挂载" : L"浮窗回退", (long long)(now_ms() - t0));
    ai_maybe_auto();
}

void ai_maybe_auto() {
    const DeskConfig& c = desk_cfg();
    if (!c.ai_enabled || !c.ai_auto) return;
    if (ai_classify_running() || ai_in_cooldown()) return;
    if (panels_unknown_items(true).empty()) return;
    std::wstring m;
    g_ai_manual = false;
    ai_start_classify(false, false, m);
}

void hotkey_apply() {
    if (g_hotkey_reg) {
        ::UnregisterHotKey(g_msgwnd, kHotkeyId);
        g_hotkey_reg = false;
    }
    if (desk_cfg().hotkey_enabled) {
        g_hotkey_reg = ::RegisterHotKey(g_msgwnd, kHotkeyId, MOD_CONTROL | MOD_ALT | MOD_NOREPEAT,
                                        'D') != FALSE;
        logf(L"全局热键 Ctrl+Alt+D：%ls", g_hotkey_reg ? L"已注册" : L"注册失败（可能被其它程序占用）");
    } else {
        log_line(L"全局热键：已关闭");
    }
}

void autostart_apply(bool on) {
    if (on) {
        const std::wstring cmd = L"\"" + exe_path() + L"\"";
        const bool ok = reg_write_str(HKEY_CURRENT_USER, kRunKey, kRunValue, cmd);
        logf(L"开机自启动：%ls（%ls）", ok ? L"已写入注册表" : L"写入失败", cmd.c_str());
    } else {
        const bool existed = reg_value_exists(HKEY_CURRENT_USER, kRunKey, kRunValue);
        const bool ok = reg_delete_value(HKEY_CURRENT_USER, kRunKey, kRunValue);
        logf(L"开机自启动：%ls（原本%ls）", ok ? L"已移除" : L"移除失败",
             existed ? L"存在" : L"不存在");
    }
}

void autostart_sync_on_start() {
    DeskConfig& c = desk_cfg();
    std::wstring cur;
    const bool has = reg_read_str(HKEY_CURRENT_USER, kRunKey, kRunValue, cur);
    const std::wstring want = L"\"" + exe_path() + L"\"";
    if (c.auto_start) {
        if (!has) {
            c.auto_start = false;
            desk_cfg_save();
            log_line(L"开机自启动：注册表项已被外部移除 → 同步关闭开关");
        } else if (cur != want) {
            autostart_apply(true);
        }
    } else if (has) {
        autostart_apply(false);
    }
}

void tray_menu() {
    POINT pt{};
    ::GetCursorPos(&pt);
    HMENU m = ::CreatePopupMenu();
    std::wstring ver = std::wstring(L"DeskBox v") + app_version();
    const std::wstring built = app_build_stamp();
    if (!built.empty()) ver += L" \u00b7 构建 " + built;
    i18n::menu_add(m, MF_STRING | MF_GRAYED, 0, ver.c_str());
    i18n::menu_add(m, MF_SEPARATOR, 0, nullptr);
    const bool org = desk_cfg().organize_mode;
    i18n::menu_add(m, MF_STRING | (org ? MF_CHECKED : 0), 1,
                   org ? L"切换到系统桌面（恢复原生图标）" : L"切换到整理桌面（隐藏原生图标）");
    i18n::menu_add(m, MF_STRING, 2, L"重新扫描桌面");
    i18n::menu_add(m, MF_STRING, 3, L"设置…");
    if (!panels_attached()) {
        i18n::menu_add(m, MF_STRING | (desk_cfg().topmost ? MF_CHECKED : 0), 4, L"浮窗置顶（回退模式）");
    }
    i18n::menu_add(m, MF_SEPARATOR, 0, nullptr);
    i18n::menu_add(m, MF_STRING, 9, L"退出 DeskBox（恢复桌面图标）");

    ::SetForegroundWindow(g_msgwnd);
    const int cmd = (int)::TrackPopupMenu(m, TPM_RETURNCMD | TPM_RIGHTBUTTON | TPM_NONOTIFY,
                                          pt.x, pt.y, 0, g_msgwnd, nullptr);
    ::DestroyMenu(m);
    ::PostMessageW(g_msgwnd, WM_NULL, 0, 0);

    switch (cmd) {
        case 1:
            apply_organize(!desk_cfg().organize_mode);
            break;
        case 2:
            rescan_desktop(L"托盘刷新");
            tray_update_tip();
            break;
        case 3:
            ::PostMessageW(g_msgwnd, WM_DESKBOX_OPEN_SETTINGS, 0, 0);
            break;
        case 4:
            desk_cfg().topmost = !desk_cfg().topmost;
            desk_cfg_save();
            panels_sync_zorder();
            logf(L"浮窗置顶：%d", desk_cfg().topmost ? 1 : 0);
            break;
        case 9:
            ::PostMessageW(g_msgwnd, WM_CLOSE, 0, 0);
            break;
        default:
            break;
    }
}

LRESULT CALLBACK msg_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
        case WM_TRAY: {
            if (g_tray_v4) {

                const UINT ev = LOWORD(lp);
                if (ev == NIN_SELECT || ev == NIN_KEYSELECT) {

                    log_line(L"托盘：左键 → 打开设置窗口");
                    ::PostMessageW(hwnd, WM_DESKBOX_OPEN_SETTINGS, 0, 0);
                } else if (ev == WM_CONTEXTMENU) {
                    tray_menu();
                } else if (ev == NIN_BALLOONUSERCLICK) {
                    log_line(L"托盘：点击通知气泡 → 打开设置（AI 归类）");
                    ::PostMessageW(hwnd, WM_DESKBOX_OPEN_SETTINGS, 1, 0);
                }
            } else {
                if (lp == WM_LBUTTONUP) {
                    log_line(L"托盘：左键 → 打开设置窗口");
                    ::PostMessageW(hwnd, WM_DESKBOX_OPEN_SETTINGS, 0, 0);
                } else if (lp == WM_RBUTTONUP) {
                    tray_menu();
                } else if (lp == NIN_BALLOONUSERCLICK) {
                    log_line(L"托盘：点击通知气泡 → 打开设置（AI 归类）");
                    ::PostMessageW(hwnd, WM_DESKBOX_OPEN_SETTINGS, 1, 0);
                }
            }
            return 0;
        }
        case WM_HOTKEY:
            if ((int)wp == kHotkeyId) {
                const bool to = !desk_cfg().organize_mode;
                apply_organize(to);
                tray_balloon(to ? L"已切换到整理桌面" : L"已切换到系统桌面",
                             to ? L"原生桌面图标已隐藏，桌面只显示顶部整理栏。再按 Ctrl+Alt+D 切回。"
                                : L"原生桌面图标已恢复，整理栏已隐藏。");
            }
            return 0;
        case WM_TIMER:
            if (wp == kTimerPoll) {
                const std::wstring sig = desktop_signature();
                if (sig != g_last_sig) {
                    log_line(L"检测到桌面变化 → 自动重扫");
                    rescan_desktop(L"桌面变化");
                    tray_update_tip();
                }
            } else if (wp == kTimerLayer) {
                panels_sync_desktop_layer();
            } else if (wp == kTimerHost) {
                if (dh_refresh()) {
                    log_line(L"桌面宿主变化（Explorer 重启 / 桌面窗口重建）→ 重建整理盒并重挂");
                    rescan_desktop(L"宿主重建");
                    tray_update_tip();
                }
            } else if (wp == kTimerGpu) {
                gpu::tick();
            }
            return 0;
        case WM_DESKBOX_RESCAN:
            rescan_desktop(L"手动刷新");
            tray_update_tip();
            return 0;
        case WM_DESKBOX_ORGANIZE:
            apply_organize(wp != 0);
            return 0;
        case WM_DESKBOX_OPEN_SETTINGS:
            settings_open_tab((int)wp == 1 ? 1 : 0);
            return 0;
        case WM_DESKBOX_AI_DONE: {
            AiOutcome out;
            if (ai_classify_take(out)) {
                const bool manual = g_ai_manual;
                const int processed = out.recognized + out.unknown_kept;
                if (out.err.empty()) {
                    panels_engine().ai_cache_apply(out.results);

                    ai_set_last_msg(L"✅ 识别完成：共 " + itow_((long long)out.total) + L" 个，AI 归类 " +
                                    itow_((long long)out.recognized) + L" 个，仍未知 " +
                                    itow_((long long)out.unknown_kept) + L" 个");
                    logf(L"AI 识别：共 %d 个，AI 归类 %d 个，仍未知 %d 个", out.total,
                         out.recognized, out.unknown_kept);

                    const std::wstring ai_sum =
                        L"共 " + itow_((long long)out.total) + L" 个未分类条目：AI 归类 " +
                        itow_((long long)out.recognized) + L" 个，仍未知 " +
                        itow_((long long)out.unknown_kept) + L" 个";
                    const wchar_t* title = manual ? L"AI 归类完成" : L"AI 自动归类完成";
                    tray_balloon(title, ai_sum + L"。点击查看「AI 归类」设置。");
                    logf(L"托盘气泡：%ls（%ls）", title, ai_sum.c_str());
                    rescan_desktop(L"AI 归类");
                    tray_update_tip();
                } else if (processed > 0) {

                    panels_engine().ai_cache_apply(out.results);
                    const std::wstring tail =
                        itow_((long long)out.total) + L" 个：AI 归类 " +
                        itow_((long long)out.recognized) + L" 个，仍未知 " +
                        itow_((long long)out.unknown_kept) + L" 个，失败 " +
                        itow_((long long)out.failed) + L" 个（" + out.err + L"）";
                    ai_set_last_msg(L"⚠️ 部分完成：共 " + tail);
                    logf(L"AI 识别（部分完成）：共 %ls", tail.c_str());
                    const std::wstring brief = out.err.size() > 60 ? out.err.substr(0, 60) + L"\u2026"
                                                                   : out.err;
                    const wchar_t* title = manual ? L"AI 归类部分完成" : L"AI 自动归类部分完成";
                    tray_balloon(title, L"共 " + itow_((long long)out.total) + L" 个未分类条目：已归类 " +
                                             itow_((long long)out.recognized) + L" 个，仍未知 " +
                                             itow_((long long)out.unknown_kept) + L" 个，失败 " +
                                             itow_((long long)out.failed) + L" 个（" + brief +
                                             L"）。点击查看「AI 归类」设置。",
                                NIIF_WARNING);
                    logf(L"托盘气泡：%ls（失败 %d 个：%ls）", title, out.failed, brief.c_str());
                    rescan_desktop(L"AI 归类");
                    tray_update_tip();
                } else {
                    ai_set_last_msg(L"❌ 识别失败：" + out.err);
                    logf(L"AI 识别（失败）：%ls", out.err.c_str());
                    const std::wstring brief =
                        out.err.size() > 90 ? out.err.substr(0, 90) + L"\u2026" : out.err;
                    tray_balloon(L"AI 归类失败", brief + L"。点击查看「AI 归类」设置。", NIIF_WARNING);
                    logf(L"托盘气泡：AI 归类失败（%ls）", brief.c_str());
                }
            }
            return 0;
        }
        case WM_DESKBOX_AI_KICK: {
            std::wstring m;
            g_ai_manual = true;
            if (!ai_start_classify(true, true, m)) {
                ai_set_last_msg(m);
                logf(L"AI 识别：未开始（%ls）", m.c_str());
            }
            return 0;
        }
        case WM_CLOSE:
            ::DestroyWindow(hwnd);
            return 0;
        case WM_QUERYENDSESSION:

            if (dh_native_hidden_by_us()) dh_set_native_icons_hidden(false);
            restore_attr_hide_if_any();
            return TRUE;
        case WM_ENDSESSION:
            if (wp) {
                if (dh_native_hidden_by_us()) dh_set_native_icons_hidden(false);
                restore_attr_hide_if_any();
            }
            return 0;
        case WM_DESTROY:
            ::PostQuitMessage(0);
            return 0;
        default:
            break;
    }
    if (msg == g_taskbar_created && msg != 0) {

        g_tray_added = false;
        tray_add();
        return 0;
    }
    return ::DefWindowProcW(hwnd, msg, wp, lp);
}

}

void desk_hotkey_apply() { hotkey_apply(); }
void desk_autostart_apply(bool on) { autostart_apply(on); }

HWND desk_msg_window() { return g_msgwnd; }

int WINAPI wWinMain(HINSTANCE, HINSTANCE, LPWSTR, int) {

    HANDLE mutex = ::CreateMutexW(nullptr, TRUE, kMutexName);
    if (mutex && ::GetLastError() == ERROR_ALREADY_EXISTS) {
        if (HWND m = ::FindWindowW(kMsgClass, nullptr)) {
            ::PostMessageW(m, WM_DESKBOX_OPEN_SETTINGS, 0, 0);
        }
        ::CloseHandle(mutex);
        return 0;
    }

    ::SetProcessDPIAware();

    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = msg_proc;
    wc.hInstance = ::GetModuleHandleW(nullptr);
    wc.lpszClassName = kMsgClass;
    ::RegisterClassExW(&wc);
    g_msgwnd = ::CreateWindowExW(0, kMsgClass, kAppDisplayName, WS_POPUP, 0, 0, 0, 0, nullptr,
                                 nullptr, ::GetModuleHandleW(nullptr), nullptr);
    if (!g_msgwnd) return 1;
    g_taskbar_created = ::RegisterWindowMessageW(L"TaskbarCreated");

    gdiplus_ensure();
    dpi_init(::GetDesktopWindow());
    log_open(path_join(data_root(), L"deskbox.log"));
    logf(L"---- DeskBox 启动 v%ls (dpi=%d, portable=%d, home=%ls) ----",
         app_version_line().c_str(), g_dpi, is_portable() ? 1 : 0, data_root().c_str());

    {
        const bool gpu_ok = gpu::init(true);
        log_line(L"GPU 合成：" + (gpu_ok ? gpu::info() : (L"未启用（" + gpu::info() + L"）")));
        const bool hg_ok = hg::init(gpu_ok);
        log_line(L"HyperGlass：" + (hg_ok ? hg::info() : (L"未启用（" + hg::info() + L"）")));
    }
    log_line(L"D2D 绘制层：" + (d2d::available() ? d2d::info() : (L"未启用（" + d2d::info() + L"）")));
    for (const auto& d : desktop_dirs()) log_line(L"桌面目录：" + d);

    desk_cfg_load();
    ui_font_set(desk_cfg().font_face, desk_cfg().font_scale);
    i18n::set_lang(desk_cfg().lang);

    panels_init();
    log_line(dh_describe());
    tray_add();
    hotkey_apply();
    autostart_sync_on_start();

    rescan_desktop(L"启动");

    if (desk_cfg().organize_mode) {
        apply_organize(true);
    } else {
        dh_set_native_icons_hidden(false);
        restore_attr_hide_if_any();
        panels_set_visible(false);
        tray_update_tip();
    }

    ::SetTimer(g_msgwnd, kTimerPoll, kPollMs, nullptr);
    ::SetTimer(g_msgwnd, kTimerLayer, kLayerMs, nullptr);
    ::SetTimer(g_msgwnd, kTimerHost, kHostMs, nullptr);
    ::SetTimer(g_msgwnd, kTimerGpu, kGpuMs, nullptr);

    MSG m{};
    while (::GetMessageW(&m, nullptr, 0, 0) > 0) {
        ::TranslateMessage(&m);
        ::DispatchMessageW(&m);
    }

    ::KillTimer(g_msgwnd, kTimerPoll);
    ::KillTimer(g_msgwnd, kTimerLayer);
    ::KillTimer(g_msgwnd, kTimerHost);
    ::KillTimer(g_msgwnd, kTimerGpu);
    if (g_hotkey_reg) ::UnregisterHotKey(g_msgwnd, kHotkeyId);
    settings_close();
    bool restored = false;
    if (dh_native_hidden_by_us()) {
        dh_set_native_icons_hidden(false);
        restored = true;
    } else if (!dh_native_icons_visible()) {
        log_line(L"退出：原生桌面图标处于隐藏状态（非本程序所为，保持不动）");
    }
    if (desktop_files_hidden()) {
        restore_attr_hide_if_any();
        restored = true;
    }
    if (restored) log_line(L"退出还原：原生桌面图标已恢复");
    panels_destroy_all();
    tray_remove();
    hg::shutdown();
    gpu::shutdown();
    d2d::shutdown();
    log_line(L"---- DeskBox 退出 ----");
    log_close();
    gdiplus_release();
    if (mutex) ::CloseHandle(mutex);
    return 0;
}
