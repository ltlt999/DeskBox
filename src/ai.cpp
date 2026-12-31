#include "ai.h"

#include <windows.h>
#include <winhttp.h>

#include <objbase.h>

#include <algorithm>
#include <atomic>
#include <cstdlib>
#include <mutex>
#include <thread>

#include "core.h"
#include "panels.h"
#include "rules.h"

AiHttpResponse ai_http(const std::wstring& api_base, const std::wstring& api_key,
                       const std::wstring& path, const std::string* json_body, int timeout_ms,
                       bool skip_ssl) {
    AiHttpResponse r;
    if (api_base.empty()) {
        r.err = L"还没填接口地址";
        return r;
    }
    std::wstring url = trim_w(api_base);
    while (!url.empty() && url.back() == L'/') url.pop_back();
    url += path;

    URL_COMPONENTS uc{};
    uc.dwStructSize = sizeof(uc);
    uc.dwSchemeLength = (DWORD)-1;
    uc.dwHostNameLength = (DWORD)-1;
    uc.dwUrlPathLength = (DWORD)-1;
    uc.dwExtraInfoLength = (DWORD)-1;
    if (!::WinHttpCrackUrl(url.c_str(), (DWORD)url.size(), 0, &uc)) {
        r.err = L"接口地址格式不对：" + url;
        return r;
    }
    std::wstring host(uc.lpszHostName, uc.dwHostNameLength);
    std::wstring urlpath(uc.lpszUrlPath, uc.dwUrlPathLength);
    if (uc.dwExtraInfoLength > 0) urlpath.append(uc.lpszExtraInfo, uc.dwExtraInfoLength);

    HINTERNET session = ::WinHttpOpen(L"DeskBox/1.6", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,
                                      WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!session) {
        r.err = L"初始化网络失败";
        return r;
    }

    ::WinHttpSetTimeouts(session, 10000, 15000, 60000, timeout_ms);

    HINTERNET conn = ::WinHttpConnect(session, host.c_str(), (INTERNET_PORT)uc.nPort, 0);
    if (!conn) {
        r.err = L"连不上服务器：" + host;
        ::WinHttpCloseHandle(session);
        return r;
    }
    DWORD flags = (uc.nScheme == INTERNET_SCHEME_HTTPS) ? WINHTTP_FLAG_SECURE : 0;
    HINTERNET req = ::WinHttpOpenRequest(conn, json_body ? L"POST" : L"GET", urlpath.c_str(),
                                         nullptr, WINHTTP_NO_REFERER,
                                         WINHTTP_DEFAULT_ACCEPT_TYPES, flags);
    if (!req) {
        r.err = L"创建请求失败";
        ::WinHttpCloseHandle(conn);
        ::WinHttpCloseHandle(session);
        return r;
    }
    if (skip_ssl) {
        DWORD sec = SECURITY_FLAG_IGNORE_UNKNOWN_CA | SECURITY_FLAG_IGNORE_CERT_DATE_INVALID |
                    SECURITY_FLAG_IGNORE_CERT_CN_INVALID | SECURITY_FLAG_IGNORE_CERT_WRONG_USAGE;
        ::WinHttpSetOption(req, WINHTTP_OPTION_SECURITY_FLAGS, &sec, sizeof(sec));
    }
    std::wstring headers = L"Content-Type: application/json\r\n";
    if (!api_key.empty()) headers += L"Authorization: Bearer " + api_key + L"\r\n";

    DWORD t0 = ::GetTickCount();
    BOOL sent = ::WinHttpSendRequest(
        req, headers.c_str(), (DWORD)-1L,
        json_body ? (LPVOID)json_body->data() : WINHTTP_NO_REQUEST_DATA,
        json_body ? (DWORD)json_body->size() : 0, json_body ? (DWORD)json_body->size() : 0, 0);
    if (!sent) {
        DWORD e = ::GetLastError();
        r.winerr = e;
        r.timed_out = (e == 12002);
        r.retryable = (e == 12002 || e == 12029 || e == 12007 || e == 12030 || e == 12031);
        std::wstring hint;
        if (e == 12002) hint = L"发送请求超时（错误码 12002）—— 网络太慢或服务器无响应";
        else if (e == 12029 || e == 12007) hint = L"连不上服务器（网络不通或地址错误）";
        else hint = fmt_w(L"发送请求失败（错误码 %u）", e);
        if (skip_ssl) hint += L"；若为自签名证书可稍后重试";
        r.err = hint;
        r.ms = (double)(::GetTickCount() - t0);
        ::WinHttpCloseHandle(req);
        ::WinHttpCloseHandle(conn);
        ::WinHttpCloseHandle(session);
        return r;
    }
    if (!::WinHttpReceiveResponse(req, nullptr)) {
        DWORD e = ::GetLastError();
        r.winerr = e;
        r.timed_out = (e == 12002);
        r.retryable = (e == 12002 || e == 12029 || e == 12030 || e == 12031);
        if (e == 12175) {
            r.err = L"HTTPS 证书验证失败——证书无效或已过期。"
                    L"若为自签名证书：勾选「跳过 SSL 证书验证」后重试";
        } else if (e == 12002) {
            r.err = L"接收响应超时（错误码 12002）—— 服务器响应太慢";
        } else {
            r.err = fmt_w(L"接收响应失败（错误码 %u）", e);
        }
        r.ms = (double)(::GetTickCount() - t0);
        ::WinHttpCloseHandle(req);
        ::WinHttpCloseHandle(conn);
        ::WinHttpCloseHandle(session);
        return r;
    }

    DWORD status = 0, len = sizeof(status);
    ::WinHttpQueryHeaders(req, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                          WINHTTP_HEADER_NAME_BY_INDEX, &status, &len, WINHTTP_NO_HEADER_INDEX);

    std::string body;
    DWORD read_err = 0;
    for (;;) {
        DWORD avail = 0;
        if (!::WinHttpQueryDataAvailable(req, &avail)) {
            read_err = ::GetLastError();
            break;
        }
        if (avail == 0) break;
        if (body.size() + avail > 8u * 1024 * 1024) break;
        std::string chunk(avail, '\0');
        DWORD got = 0;
        if (!::WinHttpReadData(req, &chunk[0], avail, &got)) {
            read_err = ::GetLastError();
            break;
        }
        if (got == 0) break;
        body.append(chunk, 0, got);
        if (got < avail) break;
    }
    r.ms = (double)(::GetTickCount() - t0);
    r.status = status;
    if (read_err != 0 && body.empty()) {

        r.winerr = read_err;
        r.timed_out = (read_err == 12002);
        r.retryable = (read_err == 12002 || read_err == 12029 || read_err == 12030 || read_err == 12031);
        r.err = r.timed_out ? L"接收响应超时（错误码 12002）—— 服务器响应太慢"
                            : fmt_w(L"接收响应失败（错误码 %u）", read_err);
        ::WinHttpCloseHandle(req);
        ::WinHttpCloseHandle(conn);
        ::WinHttpCloseHandle(session);
        return r;
    }
    r.body = body;
    ::WinHttpCloseHandle(req);
    ::WinHttpCloseHandle(conn);
    ::WinHttpCloseHandle(session);

    if (status >= 400) {
        std::wstring detail;
        Json j;
        if (Json::parse(body, j) && j.is_obj()) {
            const Json* e = j.find(L"error");
            if (e) {
                if (e->is_str()) detail = e->as_wstr();
                else if (e->is_obj()) {
                    const Json* m = e->find(L"message");
                    if (m && m->is_str()) detail = m->as_wstr();
                }
            }
        }
        std::wstring hint;
        switch (status) {
            case 401: hint = L"密钥被拒绝（401）—— 请检查密钥是否正确、是否过期"; break;
            case 403: hint = L"没有访问权限（403）—— 该密钥可能不允许访问此模型"; break;
            case 404: hint = L"接口不存在（404）—— 接口地址可能少了 /v1，或该中继不提供此能力"; break;
            case 429: hint = L"请求过于频繁或余额不足（429）"; break;
            default: hint = fmt_w(L"HTTP %u", status); break;
        }
        if (!detail.empty()) hint += L"：" + detail;
        r.err = hint;
        r.ok = false;
        r.retryable = (status == 429 || status >= 500);
        return r;
    }
    r.ok = true;
    return r;
}

bool ai_list_models(const std::wstring& api_base, const std::wstring& api_key, bool skip_ssl,
                    std::vector<std::wstring>& out_models, std::wstring& out_err, double& ms) {
    out_models.clear();
    AiHttpResponse r = ai_http(api_base, api_key, L"/models", nullptr, 20000, skip_ssl);
    ms = r.ms;
    if (!r.ok) {
        out_err = r.err;
        return false;
    }
    Json j;
    if (!Json::parse(r.body, j) || !j.is_obj()) {
        out_err = L"返回内容不是合法 JSON（地址可能填错了）";
        return false;
    }
    const Json* data = j.find(L"data");
    if (data && data->is_arr()) {
        for (auto& m : data->arr) {
            std::wstring id;
            if (const Json* i = m.find(L"id"); i && i->is_str()) id = i->as_wstr();
            else if (const Json* n = m.find(L"name"); n && n->is_str()) id = n->as_wstr();
            if (!id.empty()) out_models.push_back(id);
        }
    }
    if (out_models.empty()) {
        out_err = L"接口没返回任何模型（可能是空列表或格式不同）";
        return false;
    }
    std::sort(out_models.begin(), out_models.end());
    return true;
}

bool ai_test_connection(const std::wstring& api_base, const std::wstring& api_key,
                        const std::wstring& model, bool skip_ssl, std::wstring& out_report) {
    std::vector<std::wstring> lines;
    if (api_base.empty()) {
        out_report = L"❌ 请先填写接口地址";
        return false;
    }
    if (api_key.empty()) {
        out_report = L"❌ 请先填写密钥";
        return false;
    }
    if (model.empty()) {
        out_report = L"❌ 请先填写或选择一个模型";
        return false;
    }
    std::wstring base = api_base;
    while (!base.empty() && base.back() == L'/') base.pop_back();
    lines.push_back(L"接口：" + base);
    lines.push_back(L"模型：" + model);

    std::vector<std::wstring> models;
    std::wstring merr;
    double mms = 0;
    if (ai_list_models(api_base, api_key, skip_ssl, models, merr, mms)) {
        bool in_list = std::find(models.begin(), models.end(), model) != models.end();
        lines.push_back(L"模型列表：✅ 可用（" + itow_((long long)models.size()) + L" 个，" +
                        itow_((long long)mms) + L" ms）");
        if (in_list) {
            lines.push_back(L"✅ 当前模型在列表中");
        } else {
            std::vector<std::wstring> head(models.begin(),
                                           models.begin() + (models.size() > 8 ? 8 : models.size()));
            lines.push_back(L"⚠️ 当前模型不在列表里（列表前 8 个：" + join_w(head, L"、") + L"）");
        }
    } else {
        lines.push_back(L"模型列表：⚠️ 拉不到（" + merr + L"）——不影响对话，继续测试…");
    }

    Json payload = Json::make_obj();
    payload.set(L"model", model);
    payload.set(L"temperature", 0);
    payload.set(L"max_tokens", 16);
    Json msgs = Json::make_arr();
    Json m1 = Json::make_obj();
    m1.set(L"role", L"user");
    m1.set(L"content", L"只回复 pong，不要其它内容");
    msgs.push(std::move(m1));
    payload.set(L"messages", std::move(msgs));
    std::string body = payload.dump(-1);

    AiHttpResponse r = ai_http(api_base, api_key, L"/chat/completions", &body, 20000, skip_ssl);
    if (!r.ok) {
        lines.push_back(L"对话测试：❌ 失败（" + r.err + L"）");
        out_report = join_w(lines, L"\n");
        return false;
    }
    Json j;
    std::wstring reply;
    if (Json::parse(r.body, j)) {
        const Json* ch = j.find(L"choices");
        if (ch && ch->is_arr() && ch->arr.size() > 0) {
            const Json* msg = ch->arr[0].find(L"message");
            if (msg) {
                const Json* c = msg->find(L"content");
                if (c && c->is_str()) reply = trim_w(c->as_wstr());
            }
        }
    }
    lines.push_back(L"对话测试：✅ 成功（" + itow_((long long)r.ms) + L" ms）");
    if (!reply.empty()) {
        std::wstring cut = reply.size() > 60 ? reply.substr(0, 60) : reply;
        lines.push_back(L"模型回复：" + cut);
    }
    out_report = join_w(lines, L"\n");
    return true;
}

static const int AI_BATCH = 16;
static const int AI_CLS_TIMEOUT_MS = 45000;

static std::wstring clip_mid(const std::wstring& s, size_t maxlen) {
    if (s.size() <= maxlen || maxlen < 8) return s;
    const size_t head = maxlen / 3, tail = maxlen - head - 1;
    return s.substr(0, head) + L"\u2026" + s.substr(s.size() - tail);
}

static std::wstring build_prompt(const std::vector<AiItem>& items, const std::vector<size_t>& idx,
                                 const std::vector<Category>& cats) {
    std::wstring out =
        L"你是 Windows 桌面图标归类助手。判断下面每个桌面条目属于哪个分类。\n"
        L"只能从下列分类 id 中选择；完全不确定就选 other。\n\n可选分类：\n";
    for (auto& c : cats) {
        out += L"- " + c.id + L": " + c.label_zh;
        if (!c.label_en.empty()) out += L"（" + c.label_en + L"）";
        out += L"\n";
    }
    out += L"\n待分类条目（序号 | 名称 | 目标程序路径 | 厂商/产品名）：\n";
    int n = 0;
    for (size_t i : idx) {
        ++n;
        out += itow_(n) + L" | " + clip_mid(items[i].name, 60) + L" | " +
               clip_mid(items[i].target, 72) + L" | " + clip_mid(items[i].vendor, 40) + L"\n";
    }
    out += L"\n只回复 JSON，形如 {\"1\":\"game\",\"2\":\"browser\"}，不要任何解释。";
    return out;
}

static bool extract_json_obj(const std::wstring& text_in, Json& out) {
    std::wstring text = trim_w(text_in);
    if (starts_with(text, L"```")) {
        size_t e = text.find(L"\n");
        if (e != std::wstring::npos) text = text.substr(e + 1);
        size_t tail = text.rfind(L"```");
        if (tail != std::wstring::npos) text = text.substr(0, tail);
        text = trim_w(text);
    }
    size_t s = text.find(L'{');
    size_t e = text.rfind(L'}');
    if (s == std::wstring::npos || e == std::wstring::npos || e <= s) return false;
    return Json::parse(to_utf8(text.substr(s, e - s + 1)), out);
}

namespace {

std::mutex g_mu;
bool g_cls_running = false;
int g_cls_total = 0;
int g_cls_prog = 0;
bool g_have_outcome = false;
AiOutcome g_outcome;
DWORD g_last_fail_tick = 0;

bool g_test_running = false;
bool g_have_test = false;
std::wstring g_test_report;
bool g_test_ok = false;

bool g_models_running = false;
bool g_have_models = false;
std::vector<std::wstring> g_models_result;
std::wstring g_models_err;

std::wstring g_last_msg;

std::wstring get_last_msg() {
    std::lock_guard<std::mutex> lk(g_mu);
    return g_last_msg;
}

struct ClassifyCtx {
    const std::vector<AiItem>& items;
    const std::vector<Category>& cats;
    const std::wstring& api_base;
    const std::wstring& api_key;
    const std::wstring& model;
    bool skip_ssl = false;
    AiOutcome& out;
    bool fatal = false;

    void add_prog(int n) {
        std::lock_guard<std::mutex> lk(g_mu);
        g_cls_prog += n;
    }
};

static void process_range(ClassifyCtx& cx, int from, int to) {
    if (cx.fatal || from >= to) return;
    const int n = to - from;
    std::vector<size_t> chunk;
    chunk.reserve((size_t)n);
    for (int i = from; i < to; ++i) chunk.push_back((size_t)i);

    AiHttpResponse r;
    for (int attempt = 0; attempt < 2; ++attempt) {
        Json payload = Json::make_obj();
        payload.set(L"model", cx.model);
        Json msgs = Json::make_arr();
        Json sys = Json::make_obj();
        sys.set(L"role", L"system");
        sys.set(L"content", L"你是一个精确的桌面图标分类器，只输出 JSON。");
        msgs.push(std::move(sys));
        Json usr = Json::make_obj();
        usr.set(L"role", L"user");
        usr.set(L"content", build_prompt(cx.items, chunk, cx.cats));
        msgs.push(std::move(usr));
        payload.set(L"messages", std::move(msgs));
        payload.set(L"temperature", 0);

        std::string body = payload.dump(-1);
        r = ai_http(cx.api_base, cx.api_key, L"/chat/completions", &body, AI_CLS_TIMEOUT_MS,
                    cx.skip_ssl);
        if (r.ok) break;
        if (r.timed_out && n > 1) break;
        if (!r.retryable) break;
        ::Sleep(1000);
    }
    if (!r.ok) {
        if (r.timed_out && n > 1) {
            const int mid = from + n / 2;
            logf(L"AI 识别：%d 个一批请求超时，自动拆成两批重试", n);
            process_range(cx, from, mid);
            process_range(cx, mid, to);
            return;
        }
        if (r.timed_out) {

            cx.out.failed += n;
            cx.add_prog(n);
            logf(L"AI 识别：%d 个条目请求超时（已重试），跳过", n);
            return;
        }
        cx.out.err = r.err;
        cx.fatal = true;
        return;
    }
    Json j;
    if (!Json::parse(r.body, j)) {
        cx.out.err = L"返回内容不是合法 JSON（接口地址可能填错，或中继返回了网页）";
        cx.fatal = true;
        return;
    }
    std::wstring content;
    const Json* ch = j.find(L"choices");
    if (ch && ch->is_arr() && ch->arr.size() > 0) {
        const Json* m = ch->arr[0].find(L"message");
        if (m) {
            const Json* c = m->find(L"content");
            if (c && c->is_str()) content = c->as_wstr();
        }
    }
    Json mapping;
    if (!extract_json_obj(content, mapping) || !mapping.is_obj()) {

        cx.out.unknown_kept += n;
        cx.add_prog(n);
        return;
    }

    std::vector<bool> answered(chunk.size(), false);
    for (auto& kv : mapping.obj) {
        const int idx = _wtoi(from_utf8(kv.first).c_str()) - 1;
        if (idx < 0 || idx >= n) continue;
        if (!kv.second.is_str()) continue;
        const std::wstring cid = kv.second.as_wstr();
        answered[(size_t)idx] = true;
        if (cid.empty() || cid == L"other" ||
            !std::any_of(cx.cats.begin(), cx.cats.end(),
                         [&](const Category& c) { return c.id == cid; })) {
            cx.out.results.push_back({cx.items[chunk[(size_t)idx]].path, L"other"});
            ++cx.out.unknown_kept;
            continue;
        }
        cx.out.results.push_back({cx.items[chunk[(size_t)idx]].path, cid});
        ++cx.out.recognized;
    }
    for (int k = 0; k < n; ++k) {
        if (!answered[(size_t)k]) {
            cx.out.results.push_back({cx.items[chunk[(size_t)k]].path, L"other"});
            ++cx.out.unknown_kept;
        }
    }
    cx.add_prog(n);
}

void classify_worker(std::vector<AiItem> items, std::vector<Category> cats, std::wstring api_base,
                     std::wstring api_key, std::wstring model, bool skip_ssl, bool manual) {
    ::CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    const int total = (int)items.size();
    {
        std::lock_guard<std::mutex> lk(g_mu);
        g_cls_total = total;
        g_cls_prog = 0;
    }
    AiOutcome out;
    out.total = total;

    ClassifyCtx cx{items, cats, api_base, api_key, model, skip_ssl, out, false};
    for (int from = 0; from < total && !cx.fatal; from += AI_BATCH) {
        const int to = from + AI_BATCH > total ? total : from + AI_BATCH;
        process_range(cx, from, to);
    }
    if (out.err.empty() && out.failed > 0) out.err = L"部分条目请求超时（模型响应太慢）";

    {
        std::lock_guard<std::mutex> lk(g_mu);
        g_outcome = std::move(out);
        g_have_outcome = true;
        g_cls_running = false;
        if (!g_outcome.err.empty() && !manual) {
            g_last_fail_tick = ::GetTickCount();
        } else if (g_outcome.err.empty()) {
            g_last_fail_tick = 0;
        }
    }
    ::CoUninitialize();
    HWND target = desk_msg_window();
    if (target) ::PostMessageW(target, WM_DESKBOX_AI_DONE, 0, 0);
}

void models_worker(std::wstring api_base, std::wstring api_key, bool skip_ssl) {
    ::CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    std::vector<std::wstring> models;
    std::wstring err;
    double ms = 0;
    if (!ai_list_models(api_base, api_key, skip_ssl, models, err, ms)) models.clear();
    {
        std::lock_guard<std::mutex> lk(g_mu);
        g_models_result = std::move(models);
        g_models_err = err;
        g_have_models = true;
        g_models_running = false;
    }
    ::CoUninitialize();
}

void test_worker(std::wstring api_base, std::wstring api_key, std::wstring model, bool skip_ssl) {
    ::CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    std::wstring report;
    const bool ok = ai_test_connection(api_base, api_key, model, skip_ssl, report);
    {
        std::lock_guard<std::mutex> lk(g_mu);
        g_test_report = report;
        g_test_ok = ok;
        g_have_test = true;
        g_test_running = false;
    }
    ::CoUninitialize();
}

}

void ai_test_start(const std::wstring& api_base, const std::wstring& api_key,
                   const std::wstring& model, bool skip_ssl) {
    {
        std::lock_guard<std::mutex> lk(g_mu);
        if (g_test_running) return;
        g_test_running = true;
        g_have_test = false;
    }
    std::thread(test_worker, api_base, api_key, model, skip_ssl).detach();
}

bool ai_test_running() {
    std::lock_guard<std::mutex> lk(g_mu);
    return g_test_running;
}

bool ai_test_take(std::wstring& out_report, bool& out_ok) {
    std::lock_guard<std::mutex> lk(g_mu);
    if (!g_have_test) return false;
    out_report = g_test_report;
    out_ok = g_test_ok;
    g_have_test = false;
    return true;
}

void ai_models_start(const std::wstring& api_base, const std::wstring& api_key, bool skip_ssl) {
    {
        std::lock_guard<std::mutex> lk(g_mu);
        if (g_models_running) return;
        g_models_running = true;
        g_have_models = false;
        g_models_result.clear();
        g_models_err.clear();
    }
    std::thread(models_worker, api_base, api_key, skip_ssl).detach();
}

bool ai_models_running() {
    std::lock_guard<std::mutex> lk(g_mu);
    return g_models_running;
}

bool ai_models_take(std::vector<std::wstring>& out_models, std::wstring& out_err) {
    std::lock_guard<std::mutex> lk(g_mu);
    if (!g_have_models) return false;
    out_models = g_models_result;
    out_err = g_models_err;
    g_have_models = false;
    return true;
}

void ai_classify_start(const std::vector<AiItem>& items, const std::vector<Category>& cats,
                       const std::wstring& api_base, const std::wstring& api_key,
                       const std::wstring& model, bool skip_ssl, bool manual) {
    {
        std::lock_guard<std::mutex> lk(g_mu);
        g_cls_running = true;
        g_cls_total = (int)items.size();
        g_cls_prog = 0;
    }

    std::thread(classify_worker, items, cats, api_base, api_key, model, skip_ssl, manual).detach();
}

bool ai_classify_running() {
    std::lock_guard<std::mutex> lk(g_mu);
    return g_cls_running;
}

int ai_classify_total() {
    std::lock_guard<std::mutex> lk(g_mu);
    return g_cls_total;
}

int ai_classify_progress() {
    std::lock_guard<std::mutex> lk(g_mu);
    return g_cls_prog;
}

bool ai_classify_take(AiOutcome& out) {
    std::lock_guard<std::mutex> lk(g_mu);
    if (!g_have_outcome) return false;
    out = std::move(g_outcome);
    g_outcome = AiOutcome{};
    g_have_outcome = false;
    return true;
}

std::wstring ai_last_msg() { return get_last_msg(); }

void ai_set_last_msg(const std::wstring& s) {
    std::lock_guard<std::mutex> lk(g_mu);
    g_last_msg = s;
}

bool ai_in_cooldown() {
    std::lock_guard<std::mutex> lk(g_mu);
    if (g_last_fail_tick == 0) return false;
    return (::GetTickCount() - g_last_fail_tick) < 60000;
}

bool ai_start_classify(bool include_asked, bool manual, std::wstring& out_msg) {
    if (ai_classify_running()) {
        out_msg = L"正在识别中，请稍候…";
        return false;
    }
    const DeskConfig& c = desk_cfg();
    if (trim_w(c.ai_api_base).empty() || trim_w(c.ai_api_key).empty() ||
        trim_w(c.ai_model).empty()) {
        out_msg = L"请先填写接口地址、密钥和模型";
        return false;
    }

    std::vector<PanelUnknown> us = panels_unknown_items(!include_asked);
    if (us.empty()) {
        out_msg = include_asked ? L"没有未分类的条目" : L"没有新的未分类条目";
        return false;
    }
    std::vector<AiItem> items;
    items.reserve(us.size());
    for (auto& u : us) {
        AiItem it;
        it.path = u.path;
        it.name = u.name;
        it.target = u.target;
        it.vendor = u.vendor;
        items.push_back(std::move(it));
    }
    const std::vector<Category> cats = panels_engine().categories();
    ai_classify_start(items, cats, c.ai_api_base, c.ai_api_key, c.ai_model, c.ai_skip_ssl, manual);
    ai_set_last_msg(L"正在识别 " + itow_((long long)items.size()) + L" 个未分类条目…");
    logf(L"AI 识别（开始）：%d 个未分类条目（%ls）", (int)items.size(), manual ? L"手动" : L"自动");
    return true;
}
