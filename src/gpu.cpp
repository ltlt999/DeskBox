#include "gpu.h"

#include <d3d11.h>
#include <dcomp.h>
#include <dxgi1_2.h>
#include <dxgi1_3.h>

#include <cstdio>
#include <cstdlib>
#include <map>
#include <memory>
#include <vector>

#include "core.h"

#ifndef WS_EX_NOREDIRECTIONBITMAP
#define WS_EX_NOREDIRECTIONBITMAP 0x00200000L
#endif

namespace gpu {
namespace {

struct Surface {
    HWND hwnd = nullptr;
    IDXGISwapChain1* sc = nullptr;
    IDCompositionVisual* visual = nullptr;
    IDCompositionTarget* target = nullptr;
    ID3D11Texture2D* upload = nullptr;
    int w = 0, h = 0;
};

ID3D11Device* g_dev = nullptr;
ID3D11DeviceContext* g_ctx = nullptr;
IDXGIFactory2* g_factory = nullptr;
IDCompositionDevice* g_dcomp = nullptr;
IDXGIDevice3* g_dxgi3 = nullptr;
bool g_active = false;
bool g_want = false;
std::wstring g_info = L"未启用";
std::map<HWND, std::unique_ptr<Surface>> g_surfaces;

DWORD g_last_present_ms = 0;
DWORD g_started_ms = 0;
bool g_trimmed = false;
bool g_present_fail_logged = false;
bool g_lost_logged = false;
bool g_sim_lost_done = false;

const DWORD kIdleTrimMs = 5000u;

std::wstring hr_text(HRESULT hr) {
    wchar_t b[32] = {};
    ::swprintf(b, 32, L"0x%08X", (unsigned)hr);
    return b;
}

std::wstring class_of(HWND h) {
    wchar_t cn[64] = {};
    if (h) ::GetClassNameW(h, cn, 63);
    return cn;
}

bool is_device_lost(HRESULT hr) {
    return hr == DXGI_ERROR_DEVICE_REMOVED || hr == DXGI_ERROR_DEVICE_RESET ||
           hr == DXGI_ERROR_DEVICE_HUNG;
}

void release_surface(Surface& s) {
    if (s.visual && s.target) {

        if (g_dcomp) {
            s.target->SetRoot(nullptr);
            g_dcomp->Commit();
        }
    }
    if (s.upload) { s.upload->Release(); s.upload = nullptr; }
    if (s.visual) { s.visual->Release(); s.visual = nullptr; }
    if (s.target) { s.target->Release(); s.target = nullptr; }
    if (s.sc) { s.sc->Release(); s.sc = nullptr; }
    s.w = s.h = 0;
}

DWORD idle_release_ms() {
    static DWORD ms = 0;
    if (ms == 0) {
        ms = 45000u;
        wchar_t b[32] = {};
        if (::GetEnvironmentVariableW(L"DOCKBOX_GPU_IDLE_RELEASE_SEC", b, 31) > 0) {
            long s = ::wcstol(b, nullptr, 10);
            if (s >= 1 && s <= 3600) ms = (DWORD)s * 1000u;
        }
    }
    return ms;
}

bool env_flag(const wchar_t* name) {
    wchar_t b[16] = {};
    if (::GetEnvironmentVariableW(name, b, 15) == 0) return false;
    return std::wstring(b) == L"1";
}

bool create_device() {
    if (g_active) return true;
    ID3D11Device* dev = nullptr;
    ID3D11DeviceContext* ctx = nullptr;
    D3D_FEATURE_LEVEL fl{};
    const D3D_FEATURE_LEVEL want_fl[] = {D3D_FEATURE_LEVEL_11_1, D3D_FEATURE_LEVEL_11_0,
                                         D3D_FEATURE_LEVEL_10_1, D3D_FEATURE_LEVEL_10_0};
    HRESULT hr = ::D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr,
                                     D3D11_CREATE_DEVICE_BGRA_SUPPORT, want_fl, 4,
                                     D3D11_SDK_VERSION, &dev, &fl, &ctx);
    if (FAILED(hr) || !dev) {
        g_info = L"本机不支持 D3D11（" + hr_text(hr) + L"），回退 UpdateLayeredWindow";
        return false;
    }

    IDXGIDevice* dxgi_dev = nullptr;
    hr = dev->QueryInterface(__uuidof(IDXGIDevice), (void**)&dxgi_dev);
    IDXGIFactory2* fac = nullptr;
    IDXGIAdapter* adapter = nullptr;
    if (SUCCEEDED(hr) && dxgi_dev) {
        dxgi_dev->GetAdapter(&adapter);
        if (adapter) adapter->GetParent(__uuidof(IDXGIFactory2), (void**)&fac);
    }
    IDCompositionDevice* dcomp = nullptr;
    if (fac) hr = ::DCompositionCreateDevice(dxgi_dev, __uuidof(IDCompositionDevice), (void**)&dcomp);
    else hr = E_FAIL;
    if (!fac || !dcomp) {
        g_info = L"DirectComposition 不可用（" + hr_text(hr) + L"），回退 UpdateLayeredWindow";
        if (dcomp) dcomp->Release();
        if (fac) fac->Release();
        if (adapter) adapter->Release();
        if (dxgi_dev) dxgi_dev->Release();
        ctx->Release();
        dev->Release();
        return false;
    }

    IDXGIDevice3* dxgi3 = nullptr;
    dxgi_dev->QueryInterface(__uuidof(IDXGIDevice3), (void**)&dxgi3);
    dxgi_dev->Release();

    g_dev = dev;
    g_ctx = ctx;
    g_factory = fac;
    g_dcomp = dcomp;
    g_dxgi3 = dxgi3;
    g_active = true;

    std::wstring desc = L"未知适配器";
    if (adapter) {
        DXGI_ADAPTER_DESC d{};
        if (SUCCEEDED(adapter->GetDesc(&d))) desc = d.Description;
        adapter->Release();
    }
    const wchar_t* flname = L"未知";
    switch (fl) {
        case D3D_FEATURE_LEVEL_11_1: flname = L"11.1"; break;
        case D3D_FEATURE_LEVEL_11_0: flname = L"11.0"; break;
        case D3D_FEATURE_LEVEL_10_1: flname = L"10.1"; break;
        case D3D_FEATURE_LEVEL_10_0: flname = L"10.0"; break;
        default: break;
    }
    g_info = desc + L" · D3D " + flname + L" · DirectComposition";
    const DWORD now = ::GetTickCount();
    g_last_present_ms = now;
    g_started_ms = now;
    g_trimmed = false;
    g_present_fail_logged = false;
    g_lost_logged = false;
    return true;
}

void destroy_device() {
    for (auto& kv : g_surfaces) release_surface(*kv.second);
    if (g_dcomp) { g_dcomp->Release(); g_dcomp = nullptr; }
    if (g_dxgi3) { g_dxgi3->Release(); g_dxgi3 = nullptr; }
    if (g_factory) { g_factory->Release(); g_factory = nullptr; }
    if (g_ctx) { g_ctx->Release(); g_ctx = nullptr; }
    if (g_dev) { g_dev->Release(); g_dev = nullptr; }
    g_active = false;
}

bool attach_to_surface(Surface& s) {
    if (!g_dev || !g_factory || !g_dcomp || !s.hwnd) return false;
    if (s.sc) return true;
    if (!::IsWindow(s.hwnd)) return false;

    DXGI_SWAP_CHAIN_DESC1 sd{};
    sd.Width = 1;
    sd.Height = 1;
    sd.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    sd.SampleDesc.Count = 1;
    sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    sd.BufferCount = 2;
    sd.Scaling = DXGI_SCALING_STRETCH;
    sd.SwapEffect = DXGI_SWAP_EFFECT_FLIP_SEQUENTIAL;
    sd.AlphaMode = DXGI_ALPHA_MODE_PREMULTIPLIED;

    HRESULT hr = g_factory->CreateSwapChainForComposition(g_dev, &sd, nullptr, &s.sc);
    if (FAILED(hr) || !s.sc) {
        log_line(L"GPU 合成：CreateSwapChainForComposition 失败 " + hr_text(hr) + L"（" +
                 class_of(s.hwnd) + L"）");
        return false;
    }
    hr = g_dcomp->CreateTargetForHwnd(s.hwnd, TRUE, &s.target);
    if (FAILED(hr) || !s.target) {
        log_line(L"GPU 合成：CreateTargetForHwnd 失败 " + hr_text(hr) + L"（" + class_of(s.hwnd) +
                 L"）");
        release_surface(s);
        return false;
    }
    hr = g_dcomp->CreateVisual(&s.visual);
    if (FAILED(hr) || !s.visual) {
        log_line(L"GPU 合成：CreateVisual 失败 " + hr_text(hr));
        release_surface(s);
        return false;
    }
    s.visual->SetContent(s.sc);
    s.target->SetRoot(s.visual);
    g_dcomp->Commit();
    s.w = s.h = 0;
    return true;
}

bool ensure_device() {
    if (g_active) return true;
    if (!g_want) return false;
    if (!create_device()) {
        log_line(L"GPU 合成：设备重建失败（" + g_info + L"）");
        g_want = false;
        return false;
    }
    int n = 0;
    for (auto& kv : g_surfaces) {
        if (!kv.second->sc && attach_to_surface(*kv.second)) ++n;
    }
    if (n > 0)
        log_line(L"GPU 合成：设备就绪，挂载 " + std::to_wstring(n) + L" 个交换链");
    return true;
}

void recover_device(HRESULT why) {
    if (!g_lost_logged) {
        g_lost_logged = true;
        log_line(L"GPU 合成：设备丢失（" + hr_text(why) + L"）→ 重建设备与交换链");
    }
    destroy_device();
    if (ensure_device()) {
        log_line(L"GPU 合成：重建设备成功（" + g_info + L"）");
    }
}

bool ensure_size(Surface& s, int tw, int th) {
    if (s.w == tw && s.h == th && s.upload) return true;
    if (!s.sc || !g_dev) return false;

    if (s.upload) { s.upload->Release(); s.upload = nullptr; }
    HRESULT hr = s.sc->ResizeBuffers(2, (UINT)tw, (UINT)th, DXGI_FORMAT_B8G8R8A8_UNORM, 0);
    if (FAILED(hr)) {
        log_line(L"GPU 合成：" + class_of(s.hwnd) + L" ResizeBuffers(" + std::to_wstring(tw) +
                 L"x" + std::to_wstring(th) + L") 失败 " + hr_text(hr));
        s.w = s.h = 0;
        return false;
    }

    D3D11_TEXTURE2D_DESC td{};
    td.Width = (UINT)tw;
    td.Height = (UINT)th;
    td.MipLevels = 1;
    td.ArraySize = 1;
    td.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    td.SampleDesc.Count = 1;
    td.Usage = D3D11_USAGE_DEFAULT;
    td.BindFlags = 0;
    td.CPUAccessFlags = 0;
    td.MiscFlags = 0;
    hr = g_dev->CreateTexture2D(&td, nullptr, &s.upload);
    if (FAILED(hr) || !s.upload) {
        log_line(L"GPU 合成：上传纹理创建失败 " + hr_text(hr));
        s.upload = nullptr;
        s.w = s.h = 0;
        return false;
    }
    s.w = tw;
    s.h = th;
    return true;
}

HRESULT present_surface(Surface& s, const void* bits, int canvas_w, int tw, int th,
                        BYTE global_alpha) {
    if (!ensure_size(s, tw, th)) return E_FAIL;

    D3D11_BOX box{0, 0, 0, (UINT)tw, (UINT)th, 1};
    if (global_alpha == 255) {
        g_ctx->UpdateSubresource(s.upload, 0, &box, bits, (UINT)canvas_w * 4u, 0);
    } else {

        std::vector<BYTE> tmp((size_t)tw * th * 4);
        for (int y = 0; y < th; ++y) {
            const BYTE* src = (const BYTE*)bits + (size_t)y * canvas_w * 4;
            BYTE* dst = tmp.data() + (size_t)y * tw * 4;
            for (int x = 0; x < tw * 4; ++x)
                dst[x] = (BYTE)((src[x] * (int)global_alpha + 127) / 255);
        }
        g_ctx->UpdateSubresource(s.upload, 0, &box, tmp.data(), (UINT)tw * 4u, 0);
    }

    HRESULT first_fail = S_OK;
    ID3D11Texture2D* bb = nullptr;
    HRESULT hr = s.sc->GetBuffer(0, __uuidof(ID3D11Texture2D), (void**)&bb);
    if (SUCCEEDED(hr) && bb) {
        g_ctx->CopyResource(bb, s.upload);
        bb->Release();
    } else {
        first_fail = hr;
        if (!g_present_fail_logged && !is_device_lost(hr)) {
            g_present_fail_logged = true;
            log_line(L"GPU 合成：GetBuffer 失败 " + hr_text(hr));
        }
    }

    hr = s.sc->Present(0, 0);
    if (FAILED(hr)) {
        if (first_fail == S_OK) first_fail = hr;
        if (!g_present_fail_logged && !is_device_lost(hr)) {
            g_present_fail_logged = true;
            log_line(L"GPU 合成：Present 失败 " + hr_text(hr));
        }
    }
    return first_fail;
}

bool all_hosted_hidden() {
    if (g_surfaces.empty()) return false;
    for (auto& kv : g_surfaces)
        if (::IsWindowVisible(kv.first)) return false;
    return true;
}

}

bool init(bool want) {
    if (g_active) return true;
    g_lost_logged = false;
    g_present_fail_logged = false;
    if (!want) {
        g_want = false;
        g_info = L"配置关闭（want=false）";
        return false;
    }
    wchar_t env[16] = {};
    if (::GetEnvironmentVariableW(L"DOCKBOX_GPU", env, 16) > 0 && std::wstring(env) == L"0") {
        g_want = false;
        g_info = L"环境变量 DOCKBOX_GPU=0 强制关闭";
        return false;
    }
    g_want = true;
    if (!create_device()) {
        g_want = false;
        return false;
    }
    return true;
}

void shutdown() {
    destroy_device();
    g_surfaces.clear();
    g_want = false;
}

bool enabled() { return g_active; }

DWORD window_ex_style() { return g_active ? (DWORD)WS_EX_NOREDIRECTIONBITMAP : (DWORD)WS_EX_LAYERED; }

bool attach(HWND hwnd) {
    if (!hwnd) return false;
    auto it = g_surfaces.find(hwnd);
    if (it != g_surfaces.end() && it->second->sc) return true;
    if (!g_want) return false;

    if (!g_active && !ensure_device()) {

        return it != g_surfaces.end();
    }

    if (it == g_surfaces.end()) {
        auto s = std::make_unique<Surface>();
        s->hwnd = hwnd;
        if (!attach_to_surface(*s)) return false;
        g_surfaces[hwnd] = std::move(s);
    } else {
        it->second->hwnd = hwnd;
        if (!attach_to_surface(*it->second)) return false;
    }
    log_line(L"GPU 合成：挂载 " + class_of(hwnd) + L"（DirectComposition 交换链）");
    return true;
}

void detach(HWND hwnd) {
    auto it = g_surfaces.find(hwnd);
    if (it == g_surfaces.end()) return;
    release_surface(*it->second);
    g_surfaces.erase(it);
}

bool hosted(HWND hwnd) { return g_surfaces.find(hwnd) != g_surfaces.end(); }

bool present(HWND hwnd, const void* bits, int canvas_w, int tw, int th, BYTE global_alpha) {
    auto it = g_surfaces.find(hwnd);
    if (it == g_surfaces.end()) return false;

    if (!g_active) {
        if (!ensure_device()) return true;
        it = g_surfaces.find(hwnd);
        if (it == g_surfaces.end()) return true;
    }
    Surface* s = it->second.get();
    if (!s->sc && !attach_to_surface(*s)) return true;
    if (!bits || canvas_w <= 0 || tw <= 0 || th <= 0) return true;

    if (g_dev && g_dev->GetDeviceRemovedReason() != S_OK) {
        recover_device(DXGI_ERROR_DEVICE_REMOVED);
        it = g_surfaces.find(hwnd);
        if (it == g_surfaces.end() || !it->second->sc) return true;
        s = it->second.get();
    }

    g_last_present_ms = ::GetTickCount();
    g_trimmed = false;
    HRESULT hr = present_surface(*s, bits, canvas_w, tw, th, global_alpha);
    if (is_device_lost(hr)) {

        g_lost_logged = false;
        recover_device(hr);
        it = g_surfaces.find(hwnd);
        if (it != g_surfaces.end() && it->second->sc) {
            present_surface(*it->second, bits, canvas_w, tw, th, global_alpha);
        }
    }
    return true;
}

void tick() {

    for (auto it = g_surfaces.begin(); it != g_surfaces.end();) {
        if (!::IsWindow(it->first)) {
            release_surface(*it->second);
            it = g_surfaces.erase(it);
        } else {
            ++it;
        }
    }
    if (!g_active) return;
    const DWORD now = ::GetTickCount();

    if (!g_sim_lost_done && !g_surfaces.empty()) {
        static const bool sim = env_flag(L"DOCKBOX_GPU_SIMULATE_LOST");
        if (sim && (DWORD)(now - g_started_ms) >= 1500u) {
            g_sim_lost_done = true;
            log_line(L"GPU 合成：测试钩子 DOCKBOX_GPU_SIMULATE_LOST → 模拟设备丢失");
            g_lost_logged = false;
            recover_device(DXGI_ERROR_DEVICE_REMOVED);
            return;
        }
    }

    if (g_surfaces.empty()) return;
    const DWORD idle = (DWORD)(now - g_last_present_ms);

    if (!g_trimmed && g_dxgi3 && idle >= kIdleTrimMs) {
        g_dxgi3->Trim();
        g_trimmed = true;
        static bool s_trim_logged = false;
        if (!s_trim_logged) {
            s_trim_logged = true;
            log_line(L"GPU 合成：空闲 5 秒 → Trim 释放驱动缓存分配");
        }
    }

    if (idle >= idle_release_ms() && all_hosted_hidden()) {
        log_line(L"GPU 合成：空闲 " + std::to_wstring(idle_release_ms() / 1000u) +
                 L" 秒且窗口均隐藏 → 释放设备（下次提交自动重建）");
        destroy_device();
    }
}

std::wstring info() { return g_info; }

}
