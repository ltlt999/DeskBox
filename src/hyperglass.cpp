#include "hyperglass.h"

#include <d3d11.h>
#include <d3dcompiler.h>
#include <dxgi1_2.h>

#include <cmath>
#include <cstdio>
#include <cstring>

#include "core.h"

namespace hg {
namespace {

using PFN_D3DCompile = HRESULT(WINAPI*)(LPCVOID, SIZE_T, LPCSTR, const D3D_SHADER_MACRO*, ID3DInclude*,
                                        LPCSTR, LPCSTR, UINT, UINT, ID3DBlob**, ID3DBlob**);

const char* kShaderSrc = R"(
cbuffer CB : register(b0) { float2 g_step; float g_lod; float g_pad; };
Texture2D src : register(t0);
SamplerState smp : register(s0);

struct VSOut { float4 pos : SV_Position; float2 uv : TEXCOORD0; };

VSOut vs_main(uint id : SV_VertexID) {
    VSOut o;
    float2 p = float2((id << 1) & 2, id & 2);
    o.uv = p;
    o.pos = float4(p.x * 2.0 - 1.0, 1.0 - p.y * 2.0, 0.0, 1.0);
    return o;
}

float4 ps_main(VSOut i) : SV_Target {
    float2 uv = i.uv;
    float3 acc = src.SampleLevel(smp, uv, g_lod).rgb * 4.0;
    float2 a = g_step * 1.4;
    float2 b = g_step * 2.8;
    acc += (src.SampleLevel(smp, uv + float2(a.x, 0.0), g_lod).rgb
          + src.SampleLevel(smp, uv - float2(a.x, 0.0), g_lod).rgb
          + src.SampleLevel(smp, uv + float2(0.0, a.y), g_lod).rgb
          + src.SampleLevel(smp, uv - float2(0.0, a.y), g_lod).rgb) * 2.0;
    acc += (src.SampleLevel(smp, uv + a, g_lod).rgb
          + src.SampleLevel(smp, uv + float2(a.x, -a.y), g_lod).rgb
          + src.SampleLevel(smp, uv - a, g_lod).rgb
          + src.SampleLevel(smp, uv - float2(a.x, -a.y), g_lod).rgb);
    acc += (src.SampleLevel(smp, uv + float2(b.x, 0.0), g_lod).rgb
          + src.SampleLevel(smp, uv - float2(b.x, 0.0), g_lod).rgb
          + src.SampleLevel(smp, uv + float2(0.0, b.y), g_lod).rgb
          + src.SampleLevel(smp, uv - float2(0.0, b.y), g_lod).rgb);
    return float4(acc / 20.0, 1.0);
}
)";

struct CB {
    float stepx, stepy, lod, pad;
};

ID3D11Device* g_dev = nullptr;
ID3D11DeviceContext* g_ctx = nullptr;
ID3D11VertexShader* g_vs = nullptr;
ID3D11PixelShader* g_ps = nullptr;
ID3D11SamplerState* g_smp = nullptr;
ID3D11RasterizerState* g_rs = nullptr;
ID3D11Buffer* g_cb = nullptr;

IDXGIOutput1* g_out1 = nullptr;
IDXGIOutputDuplication* g_dupl = nullptr;
RECT g_out_rc{};
bool g_out_rc_valid = false;
bool g_dupl_primed = false;

int g_w = 0, g_h = 0, g_ws = 0, g_hs = 0;
ID3D11Texture2D* g_cap = nullptr;
ID3D11ShaderResourceView* g_cap_srv = nullptr;
ID3D11Texture2D* g_rt = nullptr;
ID3D11RenderTargetView* g_rtv = nullptr;
ID3D11Texture2D* g_stg = nullptr;
bool g_cap_has_frame = false;

std::vector<BYTE> g_last;
int g_last_w = 0, g_last_h = 0, g_last_sx = 0, g_last_sy = 0;

bool g_want = false;
bool g_ok = false;
std::wstring g_info = L"未启用";
Tier g_tier = Tier::Hidden;
bool g_tier_seen[4] = {false, false, false, false};

std::wstring hr_text(HRESULT hr) {
    wchar_t b[32] = {};
    ::swprintf(b, 32, L"0x%08X", (unsigned)hr);
    return b;
}

const wchar_t* tier_name(Tier t) {
    switch (t) {
        case Tier::Front: return L"Front";
        case Tier::Behind: return L"Behind";
        case Tier::Frozen: return L"Frozen";
        default: return L"Hidden";
    }
}

bool env_flag(const wchar_t* name, bool defval) {
    wchar_t b[16] = {};
    if (::GetEnvironmentVariableW(name, b, 15) == 0) return defval;
    return std::wstring(b) != L"0";
}

void set_tier(Tier t) {
    if (t == g_tier) return;
    g_tier = t;
    const int i = (int)t;
    if (!g_tier_seen[i]) {
        g_tier_seen[i] = true;
        log_line(L"HyperGlass：GlassCare 进入 " + std::wstring(tier_name(t)));
    }
}

PFN_D3DCompile compile_fn() {
    static const PFN_D3DCompile fn = []() -> PFN_D3DCompile {
        HMODULE m = ::LoadLibraryW(L"d3dcompiler_47.dll");
        if (!m) return nullptr;
        return reinterpret_cast<PFN_D3DCompile>(
            reinterpret_cast<void*>(::GetProcAddress(m, "D3DCompile")));
    }();
    return fn;
}

void release_bufs() {
    if (g_cap_srv) { g_cap_srv->Release(); g_cap_srv = nullptr; }
    if (g_cap) { g_cap->Release(); g_cap = nullptr; }
    if (g_rtv) { g_rtv->Release(); g_rtv = nullptr; }
    if (g_rt) { g_rt->Release(); g_rt = nullptr; }
    if (g_stg) { g_stg->Release(); g_stg = nullptr; }
    g_w = g_h = g_ws = g_hs = 0;
    g_cap_has_frame = false;
}

void release_dupl() {
    if (g_dupl) { g_dupl->Release(); g_dupl = nullptr; }
    if (g_out1) { g_out1->Release(); g_out1 = nullptr; }
    g_out_rc_valid = false;
    g_dupl_primed = false;
}

void release_gpu() {
    release_bufs();
    release_dupl();
    if (g_cb) { g_cb->Release(); g_cb = nullptr; }
    if (g_rs) { g_rs->Release(); g_rs = nullptr; }
    if (g_smp) { g_smp->Release(); g_smp = nullptr; }
    if (g_ps) { g_ps->Release(); g_ps = nullptr; }
    if (g_vs) { g_vs->Release(); g_vs = nullptr; }
    if (g_ctx) { g_ctx->Release(); g_ctx = nullptr; }
    if (g_dev) { g_dev->Release(); g_dev = nullptr; }
    g_last.clear();
    g_last_w = g_last_h = g_last_sx = g_last_sy = 0;
    g_cap_has_frame = false;
}

bool create_gpu() {
    PFN_D3DCompile comp = compile_fn();
    if (!comp) {
        g_info = L"d3dcompiler_47 不可用（无法编译模糊着色器）";
        return false;
    }
    ID3D11Device* dev = nullptr;
    ID3D11DeviceContext* ctx = nullptr;
    D3D_FEATURE_LEVEL fl{};
    const D3D_FEATURE_LEVEL want[] = {D3D_FEATURE_LEVEL_11_1, D3D_FEATURE_LEVEL_11_0};
    HRESULT hr = ::D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr,
                                     D3D11_CREATE_DEVICE_BGRA_SUPPORT, want, 2,
                                     D3D11_SDK_VERSION, &dev, &fl, &ctx);
    if (FAILED(hr) || !dev || !ctx) {
        g_info = L"D3D11 特效设备创建失败（" + hr_text(hr) + L"）";
        return false;
    }

    ID3DBlob* vsb = nullptr;
    ID3DBlob* psb = nullptr;
    ID3DBlob* err = nullptr;
    hr = comp(kShaderSrc, ::strlen(kShaderSrc), nullptr, nullptr, nullptr, "vs_main", "vs_4_0", 0, 0,
              &vsb, &err);
    if (FAILED(hr) || !vsb) {
        g_info = L"顶点着色器编译失败（" + hr_text(hr) + L"）";
        if (err) err->Release();
        ctx->Release();
        dev->Release();
        return false;
    }
    if (err) { err->Release(); err = nullptr; }
    hr = comp(kShaderSrc, ::strlen(kShaderSrc), nullptr, nullptr, nullptr, "ps_main", "ps_4_0", 0, 0,
              &psb, &err);
    if (FAILED(hr) || !psb) {
        g_info = L"像素着色器编译失败（" + hr_text(hr) + L"）";
        if (err) err->Release();
        vsb->Release();
        ctx->Release();
        dev->Release();
        return false;
    }
    if (err) { err->Release(); err = nullptr; }

    ID3D11VertexShader* vs = nullptr;
    ID3D11PixelShader* ps = nullptr;
    dev->CreateVertexShader(vsb->GetBufferPointer(), vsb->GetBufferSize(), nullptr, &vs);
    dev->CreatePixelShader(psb->GetBufferPointer(), psb->GetBufferSize(), nullptr, &ps);
    vsb->Release();
    psb->Release();
    if (!vs || !ps) {
        g_info = L"着色器对象创建失败";
        if (vs) vs->Release();
        if (ps) ps->Release();
        ctx->Release();
        dev->Release();
        return false;
    }

    D3D11_SAMPLER_DESC sd{};
    sd.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
    sd.AddressU = sd.AddressV = sd.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
    sd.ComparisonFunc = D3D11_COMPARISON_NEVER;
    sd.MaxLOD = D3D11_FLOAT32_MAX;
    ID3D11SamplerState* smp = nullptr;
    dev->CreateSamplerState(&sd, &smp);

    D3D11_RASTERIZER_DESC rd{};
    rd.FillMode = D3D11_FILL_SOLID;
    rd.CullMode = D3D11_CULL_NONE;
    rd.DepthClipEnable = TRUE;
    ID3D11RasterizerState* rs = nullptr;
    dev->CreateRasterizerState(&rd, &rs);

    D3D11_BUFFER_DESC bd{};
    bd.ByteWidth = sizeof(CB);
    bd.Usage = D3D11_USAGE_DEFAULT;
    bd.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
    ID3D11Buffer* cb = nullptr;
    dev->CreateBuffer(&bd, nullptr, &cb);
    if (!smp || !rs || !cb) {
        g_info = L"静态管线对象创建失败";
        if (smp) smp->Release();
        if (rs) rs->Release();
        if (cb) cb->Release();
        vs->Release();
        ps->Release();
        ctx->Release();
        dev->Release();
        return false;
    }

    g_dev = dev;
    g_ctx = ctx;
    g_vs = vs;
    g_ps = ps;
    g_smp = smp;
    g_rs = rs;
    g_cb = cb;
    g_info = L"独立特效设备 · Desktop Duplication · 13-tap mip blur";
    return true;
}

bool ensure_dupl(int sx, int sy, int w, int h) {
    IDXGIDevice* dxgi = nullptr;
    if (FAILED(g_dev->QueryInterface(__uuidof(IDXGIDevice), (void**)&dxgi)) || !dxgi) return false;
    IDXGIAdapter* ad = nullptr;
    dxgi->GetAdapter(&ad);
    dxgi->Release();
    if (!ad) return false;

    IDXGIOutput* best = nullptr;
    RECT bestrc{};
    int bestArea = -1;
    for (UINT i = 0;; ++i) {
        IDXGIOutput* o = nullptr;
        if (ad->EnumOutputs(i, &o) != S_OK || !o) break;
        DXGI_OUTPUT_DESC od{};
        o->GetDesc(&od);
        const RECT r = od.DesktopCoordinates;
        const int l = (sx > r.left) ? sx : r.left;
        const int t = (sy > r.top) ? sy : r.top;
        const int rr = (sx + w < r.right) ? sx + w : r.right;
        const int bb = (sy + h < r.bottom) ? sy + h : r.bottom;
        const int area = (rr > l && bb > t) ? (rr - l) * (bb - t) : 0;
        if (area > bestArea) {
            if (best) best->Release();
            best = o;
            bestrc = r;
            bestArea = area;
        } else {
            o->Release();
        }
    }
    ad->Release();
    if (!best) return false;
    if (bestArea <= 0 || sx < bestrc.left || sy < bestrc.top || sx + w > bestrc.right ||
        sy + h > bestrc.bottom) {
        best->Release();
        return false;
    }
    if (g_out1 && g_dupl && g_out_rc_valid && g_out_rc.left == bestrc.left &&
        g_out_rc.top == bestrc.top && g_out_rc.right == bestrc.right &&
        g_out_rc.bottom == bestrc.bottom) {
        best->Release();
        return true;
    }
    release_dupl();
    best->QueryInterface(__uuidof(IDXGIOutput1), (void**)&g_out1);
    best->Release();
    if (!g_out1) return false;
    g_out_rc = bestrc;
    g_out_rc_valid = true;
    return true;
}

bool create_dupl() {
    if (g_dupl) { g_dupl->Release(); g_dupl = nullptr; }
    if (!g_out1 || !g_dev) return false;
    HRESULT hr = g_out1->DuplicateOutput(g_dev, &g_dupl);
    if (FAILED(hr) || !g_dupl) {
        g_dupl = nullptr;
        log_line(L"HyperGlass：DuplicateOutput 失败 " + hr_text(hr));
        return false;
    }
    g_dupl_primed = false;
    return true;
}

void prime_dupl() {
    if (g_dupl_primed || !g_dupl) return;
    DXGI_OUTDUPL_FRAME_INFO fi{};
    IDXGIResource* res = nullptr;
    const HRESULT hr = g_dupl->AcquireNextFrame(0, &fi, &res);
    if (res) res->Release();
    if (hr == S_OK) g_dupl->ReleaseFrame();
    g_dupl_primed = true;
}

bool ensure_bufs(int w, int h) {
    if (g_w == w && g_h == h && g_cap) return true;
    release_bufs();
    int sw = (w + kSmallScale - 1) / kSmallScale;
    int sh = (h + kSmallScale - 1) / kSmallScale;
    if (sw < 1) sw = 1;
    if (sh < 1) sh = 1;

    D3D11_TEXTURE2D_DESC td{};
    td.Width = (UINT)w;
    td.Height = (UINT)h;
    td.MipLevels = 0;
    td.ArraySize = 1;
    td.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    td.SampleDesc.Count = 1;
    td.Usage = D3D11_USAGE_DEFAULT;
    td.BindFlags = D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_RENDER_TARGET;
    td.MiscFlags = D3D11_RESOURCE_MISC_GENERATE_MIPS;
    if (FAILED(g_dev->CreateTexture2D(&td, nullptr, &g_cap)) || !g_cap) return false;

    D3D11_SHADER_RESOURCE_VIEW_DESC sv{};
    sv.Format = td.Format;
    sv.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
    sv.Texture2D.MostDetailedMip = 0;
    sv.Texture2D.MipLevels = (UINT)-1;
    if (FAILED(g_dev->CreateShaderResourceView(g_cap, &sv, &g_cap_srv)) || !g_cap_srv) {
        release_bufs();
        return false;
    }

    D3D11_TEXTURE2D_DESC rd{};
    rd.Width = (UINT)sw;
    rd.Height = (UINT)sh;
    rd.MipLevels = 1;
    rd.ArraySize = 1;
    rd.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    rd.SampleDesc.Count = 1;
    rd.Usage = D3D11_USAGE_DEFAULT;
    rd.BindFlags = D3D11_BIND_RENDER_TARGET;
    if (FAILED(g_dev->CreateTexture2D(&rd, nullptr, &g_rt)) || !g_rt) {
        release_bufs();
        return false;
    }
    if (FAILED(g_dev->CreateRenderTargetView(g_rt, nullptr, &g_rtv)) || !g_rtv) {
        release_bufs();
        return false;
    }

    D3D11_TEXTURE2D_DESC st = rd;
    st.Usage = D3D11_USAGE_STAGING;
    st.BindFlags = 0;
    st.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    if (FAILED(g_dev->CreateTexture2D(&st, nullptr, &g_stg)) || !g_stg) {
        release_bufs();
        return false;
    }
    g_w = w;
    g_h = h;
    g_ws = sw;
    g_hs = sh;
    g_cap_has_frame = false;
    return true;
}

bool cache_matches(int w, int h, int sx, int sy) {
    const int sw = (w + kSmallScale - 1) / kSmallScale;
    const int sh = (h + kSmallScale - 1) / kSmallScale;
    return !g_last.empty() && g_last_w == sw && g_last_h == sh && g_last_sx == sx &&
           g_last_sy == sy;
}

}

bool init(bool want) {
    g_tier_seen[0] = g_tier_seen[1] = g_tier_seen[2] = g_tier_seen[3] = false;
    if (!want) {
        g_want = false;
        g_info = L"GPU 合成未启用";
        return false;
    }
    if (!env_flag(L"DOCKBOX_HYPER", true)) {
        g_want = false;
        g_info = L"环境变量 DOCKBOX_HYPER=0 强制关闭";
        return false;
    }
    g_want = true;
    if (!create_gpu()) {
        g_ok = false;
        g_want = false;
        return false;
    }
    g_ok = true;
    return true;
}

void shutdown() {
    release_gpu();
    g_ok = false;
    g_want = false;
}

bool available() { return g_ok; }
bool wanted() { return g_want; }
std::wstring info() { return g_info; }
Tier tier() { return g_tier; }

void note_hidden() {
    if (!g_ok || !g_want) return;
    set_tier(Tier::Hidden);
}

bool small_blur(std::vector<BYTE>& out, int w, int h, int sx, int sy) {
    if (!g_ok || !g_want || w <= 0 || h <= 0) return false;
    if (!g_dev) {
        if (!create_gpu()) return false;
    }
    if (g_dev->GetDeviceRemovedReason() != S_OK) {
        log_line(L"HyperGlass：特效设备丢失 → 重建");
        release_gpu();
        if (!create_gpu()) return false;
    }
    if (!ensure_dupl(sx, sy, w, h)) {
        if (cache_matches(w, h, sx, sy)) {
            out = g_last;
            set_tier(Tier::Frozen);
            return true;
        }
        return false;
    }
    if (!ensure_bufs(w, h)) return false;

    const RECT local{sx - g_out_rc.left, sy - g_out_rc.top, sx - g_out_rc.left + w,
                     sy - g_out_rc.top + h};

    bool fresh = false;
    for (int attempt = 0; attempt < 2 && !fresh; ++attempt) {
        if (!g_dupl && !create_dupl()) break;
        const bool first = !g_dupl_primed;
        prime_dupl();
        DXGI_OUTDUPL_FRAME_INFO fi{};
        IDXGIResource* res = nullptr;
        HRESULT hr = g_dupl->AcquireNextFrame(first ? 60u : 0u, &fi, &res);
        if (hr == S_OK) {
            ID3D11Texture2D* tex = nullptr;
            if (res) {
                res->QueryInterface(__uuidof(ID3D11Texture2D), (void**)&tex);
                res->Release();
            }
            if (tex) {
                const D3D11_BOX box{(UINT)local.left, (UINT)local.top, 0, (UINT)local.right,
                                    (UINT)local.bottom, 1};
                g_ctx->CopySubresourceRegion(g_cap, 0, 0, 0, 0, tex, 0, &box);
                tex->Release();
                g_ctx->Flush();
                fresh = true;
                g_cap_has_frame = true;
            }
            g_dupl->ReleaseFrame();
            break;
        }
        if (hr == DXGI_ERROR_WAIT_TIMEOUT) {
            if (res) res->Release();
            if (g_cap_has_frame && cache_matches(w, h, sx, sy)) {

                out = g_last;
                set_tier(Tier::Behind);
                return true;
            }

            break;
        }
        if (res) res->Release();
        if (hr == DXGI_ERROR_ACCESS_LOST || hr == DXGI_ERROR_SESSION_DISCONNECTED ||
            hr == DXGI_ERROR_DEVICE_REMOVED || hr == DXGI_ERROR_DEVICE_RESET) {
            log_line(L"HyperGlass：抓屏连接失效（" + hr_text(hr) + L"）→ 下一拍重建");
        }
        release_dupl();
        break;
    }

    if (!fresh) {
        if (cache_matches(w, h, sx, sy)) {
            out = g_last;
            set_tier(Tier::Frozen);
            return true;
        }
        return false;
    }

    CB cb;
    cb.stepx = 1.0f / (float)g_ws;
    cb.stepy = 1.0f / (float)g_hs;
    cb.lod = (float)std::log2((double)w / (double)g_ws);
    cb.pad = 0.0f;
    g_ctx->UpdateSubresource(g_cb, 0, nullptr, &cb, 0, 0);
    g_ctx->GenerateMips(g_cap_srv);

    g_ctx->IASetInputLayout(nullptr);
    g_ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    g_ctx->VSSetShader(g_vs, nullptr, 0);
    g_ctx->PSSetShader(g_ps, nullptr, 0);
    g_ctx->PSSetShaderResources(0, 1, &g_cap_srv);
    g_ctx->PSSetSamplers(0, 1, &g_smp);
    g_ctx->PSSetConstantBuffers(0, 1, &g_cb);
    g_ctx->RSSetState(g_rs);
    ID3D11RenderTargetView* rtv = g_rtv;
    g_ctx->OMSetRenderTargets(1, &rtv, nullptr);
    const D3D11_VIEWPORT vp{0.0f, 0.0f, (float)g_ws, (float)g_hs, 0.0f, 1.0f};
    g_ctx->RSSetViewports(1, &vp);
    g_ctx->Draw(3, 0);

    ID3D11ShaderResourceView* nul = nullptr;
    g_ctx->PSSetShaderResources(0, 1, &nul);
    g_ctx->OMSetRenderTargets(0, nullptr, nullptr);

    g_ctx->CopyResource(g_stg, g_rt);
    D3D11_MAPPED_SUBRESOURCE map{};
    HRESULT hr = g_ctx->Map(g_stg, 0, D3D11_MAP_READ, 0, &map);
    if (FAILED(hr) || !map.pData) {
        log_line(L"HyperGlass：小图回读失败 " + hr_text(hr));
        return cache_matches(w, h, sx, sy) ? (out = g_last, true) : false;
    }
    g_last.resize((size_t)g_ws * g_hs * 3);
    const BYTE* src = (const BYTE*)map.pData;
    for (int y = 0; y < g_hs; ++y) {
        const BYTE* row = src + (size_t)y * map.RowPitch;
        BYTE* dst = g_last.data() + (size_t)y * g_ws * 3;
        for (int x = 0; x < g_ws; ++x) {
            dst[x * 3 + 0] = row[x * 4 + 0];
            dst[x * 3 + 1] = row[x * 4 + 1];
            dst[x * 3 + 2] = row[x * 4 + 2];
        }
    }
    g_ctx->Unmap(g_stg, 0);
    g_last_w = g_ws;
    g_last_h = g_hs;
    g_last_sx = sx;
    g_last_sy = sy;
    out = g_last;
    set_tier(Tier::Front);
    return true;
}

}
