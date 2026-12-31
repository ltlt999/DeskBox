#pragma once

#include <windows.h>

#include <string>
#include <utility>
#include <vector>

#include "model.h"

struct AiItem {
    std::wstring path;
    std::wstring name;
    std::wstring target;
    std::wstring vendor;
};

struct AiHttpResponse {
    bool ok = false;
    std::string body;
    std::wstring err;
    double ms = 0;
    DWORD status = 0;
    DWORD winerr = 0;
    bool timed_out = false;
    bool retryable = false;
};

AiHttpResponse ai_http(const std::wstring& api_base, const std::wstring& api_key,
                       const std::wstring& path, const std::string* json_body, int timeout_ms,
                       bool skip_ssl);

bool ai_list_models(const std::wstring& api_base, const std::wstring& api_key, bool skip_ssl,
                    std::vector<std::wstring>& out_models, std::wstring& out_err, double& ms);

bool ai_test_connection(const std::wstring& api_base, const std::wstring& api_key,
                        const std::wstring& model, bool skip_ssl, std::wstring& out_report);

void ai_test_start(const std::wstring& api_base, const std::wstring& api_key,
                   const std::wstring& model, bool skip_ssl);
bool ai_test_running();
bool ai_test_take(std::wstring& out_report, bool& out_ok);

void ai_models_start(const std::wstring& api_base, const std::wstring& api_key, bool skip_ssl);
bool ai_models_running();

bool ai_models_take(std::vector<std::wstring>& out_models, std::wstring& out_err);

struct AiOutcome {
    std::wstring err;
    int total = 0;
    int recognized = 0;
    int unknown_kept = 0;
    int failed = 0;

    std::vector<std::pair<std::wstring, std::wstring>> results;
};

void ai_classify_start(const std::vector<AiItem>& items, const std::vector<Category>& cats,
                       const std::wstring& api_base, const std::wstring& api_key,
                       const std::wstring& model, bool skip_ssl, bool manual);
bool ai_classify_running();
int ai_classify_total();
int ai_classify_progress();
bool ai_classify_take(AiOutcome& out);

std::wstring ai_last_msg();
void ai_set_last_msg(const std::wstring& s);

bool ai_in_cooldown();

bool ai_start_classify(bool include_asked, bool manual, std::wstring& out_msg);
