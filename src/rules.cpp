#include "rules.h"

#include <algorithm>
#include <cstring>

#include "rules_data.h"
#include "sys.h"

static inline bool is_ascii_alnum_ok(wchar_t c) {
    return (c >= L'a' && c <= L'z') || (c >= L'0' && c <= L'9');
}
static inline bool is_cjk_cp(wchar_t c) {
    return (c >= 0x3400 && c <= 0x4DBF) || (c >= 0x4E00 && c <= 0x9FFF) ||
           (c >= 0xF900 && c <= 0xFAFF);
}

std::wstring norm_s(const std::wstring& s) {
    if (s.empty()) return std::wstring();
    std::wstring low = lower_w(s);
    std::wstring out;
    out.reserve(low.size());
    bool pending_space = false;
    for (wchar_t c : low) {
        if (is_ascii_alnum_ok(c) || is_cjk_cp(c)) {
            if (pending_space && !out.empty()) out.push_back(L' ');
            pending_space = false;
            out.push_back(c);
        } else {
            pending_space = true;
        }
    }
    return out;
}

std::wstring compact_s(const std::wstring& s) {
    std::wstring n = norm_s(s);
    std::wstring out;
    out.reserve(n.size());
    for (wchar_t c : n)
        if (c != L' ') out.push_back(c);
    return out;
}

bool has_cjk(const std::wstring& s) {
    for (wchar_t c : s)
        if (is_cjk_cp(c)) return true;
    return false;
}

std::vector<std::wstring> tokens_of(const std::wstring& s) {
    std::wstring n = norm_s(s);
    std::vector<std::wstring> out;
    if (n.empty()) return out;
    std::wstring cur;
    for (wchar_t c : n) {
        if (c == L' ') {
            if (!cur.empty()) { out.push_back(cur); cur.clear(); }
        } else {
            cur.push_back(c);
        }
    }
    if (!cur.empty()) out.push_back(cur);
    return out;
}

size_t len_cp(const std::wstring& s) {
    size_t n = 0;
    for (size_t i = 0; i < s.size(); ++i) {
        wchar_t c = s[i];
        if (c >= 0xD800 && c <= 0xDBFF && i + 1 < s.size() && s[i + 1] >= 0xDC00 &&
            s[i + 1] <= 0xDFFF)
            ++i;
        ++n;
    }
    return n;
}

std::wstring strip_tail_num(const std::wstring& s) {
    size_t e = s.size();
    while (e > 0 && s[e - 1] >= L'0' && s[e - 1] <= L'9') --e;
    if (e == s.size() || e == 0) return s;
    wchar_t prev = s[e - 1];
    if (prev >= L'a' && prev <= L'z') return s.substr(0, e);
    return s;
}

namespace {
inline bool is_alpha_ascii(wchar_t c) {
    return (c >= L'a' && c <= L'z') || (c >= L'A' && c <= L'Z');
}
inline bool is_digit(wchar_t c) { return c >= L'0' && c <= L'9'; }
inline bool is_py_space(wchar_t c) {
    return c == L' ' || c == L'\t' || c == L'\n' || c == L'\r' || c == L'\f' || c == L'\v';
}
inline bool is_ws_or_us(wchar_t c) { return is_py_space(c) || c == L'_'; }
inline bool is_ws_us_dash(wchar_t c) { return is_py_space(c) || c == L'_' || c == L'-'; }

bool rx_dotted_version(const std::wstring& s, size_t& at) {
    size_t n = s.size();
    for (size_t i = 0; i < n; ++i) {
        if (!is_alpha_ascii(s[i])) continue;
        size_t j = i + 1;
        while (j < n && is_ws_or_us(s[j])) ++j;
        size_t k = j;
        while (k < n && is_digit(s[k])) ++k;
        if (k == j) continue;
        size_t p = k;
        int groups = 0;
        while (p < n && s[p] == L'.') {
            size_t q = p + 1;
            while (q < n && is_digit(s[q])) ++q;
            if (q == p + 1) break;
            ++groups;
            p = q;
        }
        if (groups >= 1 && p == n) { at = i; return true; }
    }
    return false;
}

bool rx_long_tail_num(const std::wstring& s, size_t& at) {
    size_t n = s.size();
    for (size_t i = 0; i < n; ++i) {
        if (!is_alpha_ascii(s[i])) continue;
        size_t j = i + 1;
        while (j < n && is_ws_or_us(s[j])) ++j;
        size_t k = j;
        while (k < n && is_digit(s[k])) ++k;
        if (k - j >= 3 && k == n) { at = i; return true; }
    }
    return false;
}

const wchar_t* kSuffixWords[] = {L"x64",     L"x86",     L"portable", L"setup",
                                 L"installer", L"launcher", L"uninstall"};
bool rx_suffix_word(const std::wstring& s, size_t& at) {
    size_t n = s.size();
    for (size_t i = 0; i < n; ++i) {
        size_t j = i;
        while (j < n && is_ws_us_dash(s[j])) ++j;
        size_t wend = j;
        while (wend < n && ((s[wend] >= L'a' && s[wend] <= L'z') ||
                            (s[wend] >= L'A' && s[wend] <= L'Z') || is_digit(s[wend])))
            ++wend;
        if (wend == j) continue;
        std::wstring word = lower_w(s.substr(j, wend - j));
        bool ok = false;
        for (auto* w : kSuffixWords)
            if (word == w) { ok = true; break; }
        if (!ok) continue;
        size_t p = wend;

        size_t q = p;
        while (q < n && is_ws_us_dash(s[q])) ++q;
        size_t e2 = q;
        while (e2 < n && ((s[e2] >= L'a' && s[e2] <= L'z') || (s[e2] >= L'A' && s[e2] <= L'Z') ||
                          is_digit(s[e2])))
            ++e2;
        if (e2 > q) {
            std::wstring w2 = lower_w(s.substr(q, e2 - q));
            if (w2 == L"x64" || w2 == L"x86") p = e2;
        }
        if (p == n) { at = i; return true; }
    }
    return false;
}

bool rx_paren_tail(const std::wstring& s, size_t& at) {
    size_t n = s.size();
    if (n == 0 || s[n - 1] != L')') return false;
    size_t close = n - 1;
    size_t open = close;
    while (open > 0 && s[open] != L'(') --open;
    if (s[open] != L'(') return false;
    size_t i = open;
    while (i > 0 && is_ws_us_dash(s[i - 1])) --i;
    at = i;
    return true;
}
}

std::wstring shortcut_base_name(const std::wstring& exe_path) {
    if (exe_path.empty()) return L"";
    std::wstring base = trim_w(path_base(exe_path));
    if (base.empty()) return L"";
    std::wstring low = lower_w(base);
    static const wchar_t* kExts[] = {L".exe", L".dll", L".com", L".bat", L".cmd", L".url"};
    for (auto* e : kExts) {
        size_t l = wcslen(e);
        if (low.size() > l && low.compare(low.size() - l, l, e) == 0) {
            base = base.substr(0, base.size() - l);
            break;
        }
    }
    size_t at = 0;
    if (rx_dotted_version(base, at)) base = base.substr(0, at + 1);
    if (rx_long_tail_num(base, at)) base = base.substr(0, at + 1);
    if (rx_suffix_word(base, at)) base = base.substr(0, at);
    if (rx_paren_tail(base, at)) base = base.substr(0, at);
    base = trim_chars(base, L" ._-");
    return lower_w(base);
}

static const wchar_t* kDocExts[] = {L".doc", L".docx", L".xls", L".xlsx", L".ppt", L".pptx",
                                    L".pdf", L".txt", L".md",   L".rtf", L".csv", L".pages",
                                    L".key", L".numbers", L".wps", L".et", L".dps", L".epub",
                                    L".mobi"};
static const wchar_t* kMediaExts[] = {L".mp3", L".wav",  L".flac", L".mp4", L".mkv", L".avi",
                                      L".mov", L".wmv",  L".flv",  L".rmvb", L".webm", L".m4a",
                                      L".aac", L".ogg",  L".ts"};
static const wchar_t* kImgExts[] = {L".png", L".jpg", L".jpeg", L".gif", L".bmp", L".webp",
                                    L".svg", L".ico", L".psd",  L".ai",  L".tif", L".tiff",
                                    L".heic"};

static bool in_list(const wchar_t* const* list, size_t n, const std::wstring& v) {
    for (size_t i = 0; i < n; ++i)
        if (v == list[i]) return true;
    return false;
}
bool is_doc_ext(const std::wstring& e) { return in_list(kDocExts, _countof(kDocExts), e); }
bool is_media_ext(const std::wstring& e) { return in_list(kMediaExts, _countof(kMediaExts), e); }
bool is_img_ext(const std::wstring& e) { return in_list(kImgExts, _countof(kImgExts), e); }
static bool is_plain_ext(const std::wstring& e) {
    return is_doc_ext(e) || is_media_ext(e) || is_img_ext(e);
}

static const wchar_t* kGameProto[] = {
    L"steam", L"com.epicgames.launcher", L"epicgames", L"epic",   L"wegame",
    L"tgp",   L"tencent",                L"qqgame",   L"uplay",  L"ubisoft",
    L"origin", L"ea",                    L"goggalaxy", L"gog",   L"battlenet",
    L"battle.net", L"blizzard",          L"riot",     L"leagueoflegends",
    L"minecraft", L"xbox",               L"msxbox",   L"nvidia", L"geforcenow"};

static const wchar_t* kVagueKw[] = {
    L"launcher", L"启动器", L"client", L"客户端",  L"software", L"软件",  L"studio",
    L"system",   L"系统",   L"程序",   L"应用",    L"工具",     L"tool",  L"setup",
    L"安装",     L"update", L"更新",   L"helper",  L"service"};

static bool is_vague(const std::wstring& c) {
    for (auto* v : kVagueKw)
        if (c == v) return true;
    return false;
}

std::wstring DockItem::lower_path() const { return lower_w(path); }
std::wstring DockItem::ext() const { return path_ext_lower(path); }

RulesEngine::RulesEngine(const std::vector<Category>& cats) : cats_(cats) {
    for (size_t i = 0; i < cats_.size(); ++i) {
        by_id_[cats_[i].id] = i;
        order_.push_back(cats_[i].id);
        label_of_[cats_[i].id] = cats_[i].label_zh;
    }
    compile_builtin();
    compile_user();
    dedup_sub();
}

const Category* RulesEngine::category(const std::wstring& id) const {
    auto it = by_id_.find(id);
    if (it == by_id_.end()) return nullptr;
    return &cats_[it->second];
}

std::wstring RulesEngine::label_of(const std::wstring& id) const {
    auto it = label_of_.find(id);
    return it == label_of_.end() ? id : it->second;
}

void RulesEngine::add(Index& idx_map, const std::wstring& key, const std::wstring& cid, int w) {
    if (key.empty()) return;
    idx_map[key].push_back({cid, w});
}

void RulesEngine::compile_builtin() {
    for (int ci = 0; ci < kSoftlibCount; ++ci) {
        const RuleCatData& d = kSoftlib[ci];
        std::wstring cid = d.id;
        if (!by_id_.count(cid)) continue;

        for (int i = 0; i < d.exe_n; ++i) {
            std::wstring b = shortcut_base_name(d.exe[i]);
            if (b.empty()) continue;
            if (!exe_exact_.count(b)) exe_exact_order_.push_back({b, PairList()});
            add(exe_exact_, b, cid, W_EXE_EXACT);
            std::wstring a = strip_tail_num(b);
            if (!a.empty() && a != b && len_cp(a) >= 3) add(exe_alpha_, a, cid, W_EXE_EXACT);
        }
        for (int i = 0; i < d.name_n; ++i) {
            std::wstring c = compact_s(d.name[i]);
            if (c.empty()) continue;
            add(name_exact_, c, cid, W_NAME_EXACT);
            name_sub_w_.push_back({c, cid, has_cjk(c) ? W_NAME_SUB_CJK : W_NAME_SUB_EN});
        }
        for (int i = 0; i < d.token_n; ++i) add(token_map_, compact_s(d.token[i]), cid, W_TOKEN);
        for (int i = 0; i < d.prod_n; ++i) {
            std::wstring c = compact_s(d.prod[i]);
            if (c.empty()) continue;
            add(prod_exact_, c, cid, W_PROD_EXACT);
            prod_sub_w_.push_back({c, cid, W_PROD_SUB});
        }
        for (int i = 0; i < d.path_n; ++i) {
            std::wstring c = norm_s(d.path[i]);
            if (!c.empty()) path_sub_w_.push_back({c, cid, W_PATH});
        }
        for (int i = 0; i < d.dir_n; ++i) {
            std::wstring c = norm_s(d.dir[i]);
            if (!c.empty()) dir_name_w_.push_back({c, cid, W_DIR_NAME});
        }
        for (int i = 0; i < d.exclude_n; ++i) {
            std::wstring c = compact_s(d.exclude[i]);
            if (!c.empty()) exclude_[cid].push_back(c);
        }
    }

    for (auto& kv : exe_exact_order_) {
        for (auto& pr : exe_exact_[kv.first]) {
            if (len_cp(kv.first) >= 4)
                exe_prefix_.push_back({kv.first, pr.first, W_EXE_EXACT - 45});
        }
    }
    std::stable_sort(exe_prefix_.begin(), exe_prefix_.end(),
                     [](const std::tuple<std::wstring, std::wstring, int>& a,
                        const std::tuple<std::wstring, std::wstring, int>& b) {
                         return len_cp(std::get<0>(a)) > len_cp(std::get<0>(b));
                     });
}

void RulesEngine::compile_user() {
    for (const Category& cat : cats_) {
        const std::wstring& cid = cat.id;
        bool is_builtin = false;
        for (int i = 0; i < kSoftlibCount; ++i)
            if (cid == kSoftlib[i].id) { is_builtin = true; break; }
        int bonus = is_builtin ? USER_BONUS : USER_HIGH_BONUS;

        for (const auto& exe : cat.exes) {
            std::wstring b = shortcut_base_name(exe);
            if (!b.empty()) add(exe_exact_, b, cid, W_EXE_EXACT + bonus);
        }
        for (const auto& kw : cat.name_kw) {
            std::wstring c = compact_s(kw);
            if (c.empty()) continue;
            if (is_builtin && is_vague(c)) continue;
            add(name_exact_, c, cid, W_NAME_EXACT + bonus);
            if (has_cjk(c)) {
                if (len_cp(c) >= 2) name_sub_w_.push_back({c, cid, W_NAME_SUB_CJK + bonus});
            } else if (len_cp(c) >= 5) {
                name_sub_w_.push_back({c, cid, W_NAME_SUB_EN + bonus});
            } else if (len_cp(c) >= 2) {
                add(token_map_, c, cid, W_TOKEN + bonus);
            }
        }
        for (const auto& kw : cat.product_kw) {
            std::wstring c = compact_s(kw);
            if (c.empty()) continue;
            add(prod_exact_, c, cid, W_PROD_EXACT + bonus);
            prod_sub_w_.push_back({c, cid, W_PROD_SUB + bonus});
        }
    }
}

std::vector<std::pair<std::wstring, std::wstring>> RulesEngine::dedup(
    const std::vector<std::pair<std::wstring, std::wstring>>& items) {
    std::vector<std::pair<std::wstring, std::wstring>> out;
    for (auto& it : items) {
        const std::wstring& kw = it.first;
        const std::wstring& cid = it.second;
        bool drop = false;
        for (size_t i = 0; i < out.size(); ++i) {
            const std::wstring& kw2 = out[i].first;
            const std::wstring& cid2 = out[i].second;
            if (cid2 != cid) continue;
            if (len_cp(kw) < len_cp(kw2) && contains(kw2, kw)) { drop = true; break; }
            if (len_cp(kw2) < len_cp(kw) && contains(kw, kw2)) {
                out[i] = it;
                drop = true;
                break;
            }
        }
        if (!drop) out.push_back(it);
    }
    return out;
}

void RulesEngine::dedup_sub() {

    auto dedup3 = [](const std::vector<std::tuple<std::wstring, std::wstring, int>>& items) {
        std::vector<std::tuple<std::wstring, std::wstring, int>> out;
        for (auto& it : items) {
            const std::wstring& kw = std::get<0>(it);
            const std::wstring& cid = std::get<1>(it);
            bool drop = false;
            for (size_t i = 0; i < out.size(); ++i) {
                const std::wstring& kw2 = std::get<0>(out[i]);
                const std::wstring& cid2 = std::get<1>(out[i]);
                if (cid2 != cid) continue;
                if (len_cp(kw) < len_cp(kw2) && contains(kw2, kw)) { drop = true; break; }
                if (len_cp(kw2) < len_cp(kw) && contains(kw, kw2)) {
                    out[i] = it;
                    drop = true;
                    break;
                }
            }
            if (!drop) out.push_back(it);
        }
        return out;
    };

    name_sub_w_ = dedup3(name_sub_w_);
    prod_sub_w_ = dedup3(prod_sub_w_);
    path_sub_w_ = dedup3(path_sub_w_);

    auto bucket = [](const std::vector<std::tuple<std::wstring, std::wstring, int>>& items) {
        std::unordered_map<wchar_t, std::vector<std::tuple<std::wstring, std::wstring, int>>> b;
        for (auto& it : items) {
            const std::wstring& kw = std::get<0>(it);
            if (kw.empty()) continue;
            b[kw[0]].push_back(it);
        }
        return b;
    };
    name_idx_ = bucket(name_sub_w_);
    prod_idx_ = bucket(prod_sub_w_);
    path_idx_ = bucket(path_sub_w_);

    dir_name_set_.clear();
    for (auto& it : dir_name_w_) {
        const std::wstring& kw = std::get<0>(it);
        if (!kw.empty()) dir_name_set_[kw].push_back({std::get<1>(it), std::get<2>(it)});
    }
}

void RulesEngine::set_local_games(const Json& data) {
    local_names_.clear();
    local_dirs_.clear();
    if (!data.is_obj()) return;
    if (const Json* v = data.find(L"names"); v && v->is_arr()) {
        for (auto& e : v->arr) {
            std::wstring c = compact_s(e.as_wstr());
            if (len_cp(c) >= 2) local_names_.insert(c);
        }
    }
    if (const Json* v = data.find(L"dirs"); v && v->is_arr()) {
        for (auto& e : v->arr) {
            std::wstring dl = lower_w(e.as_wstr());
            while (!dl.empty() && (dl.back() == L'\\' || dl.back() == L'/')) dl.pop_back();
            if (len_cp(dl) >= 4 && !dl.empty()) local_dirs_[dl.substr(0, 1)].push_back(dl);
        }
    }
}

void RulesEngine::refresh_local_games(bool force) {
    try {
        set_local_games(gamelib_load_cached(force));
    } catch (...) {
    }
}

bool RulesEngine::in_local_game_dir(const std::wstring& raw) const {
    if (raw.empty() || local_dirs_.empty()) return false;
    std::wstring pl = lower_w(raw);
    if (pl.empty()) return false;
    auto it = local_dirs_.find(pl.substr(0, 1));
    if (it == local_dirs_.end()) return false;
    for (auto& d : it->second)
        if (starts_with(pl, d)) return true;
    return false;
}

std::wstring RulesEngine::text_of(const DockItem& it) const {
    std::wstring s = it.name;
    if (s.empty()) s = it.display_name;
    return compact_s(s);
}
std::wstring RulesEngine::text_all_of(const DockItem& it) const {
    std::wstring s = it.keywords;
    if (s.empty()) s = it.name;
    return compact_s(s);
}
std::wstring RulesEngine::path_of(const DockItem& it) const {
    std::wstring p = norm_s(it.path_hint.empty() ? it.target : it.path_hint);
    if (p.empty() && (it.kind == ItemKind::Folder || it.kind == ItemKind::File)) p = norm_s(it.path);
    return p;
}
std::wstring RulesEngine::prod_of(const DockItem& it) const {
    std::vector<std::wstring> parts;
    if (!it.product.empty()) parts.push_back(it.product);
    if (!it.desc.empty()) parts.push_back(it.desc);
    if (!it.company.empty()) parts.push_back(it.company);
    return compact_s(join_w(parts, L" "));
}

RulesEngine::Scores::const_iterator RulesEngine::find_score(const Scores& s,
                                                            const std::wstring& cid) const {
    for (auto it = s.begin(); it != s.end(); ++it)
        if (it->first == cid) return it;
    return s.end();
}

void RulesEngine::add_score(Scores& s, const std::wstring& cid, int w,
                            std::vector<RuleHit>* trace, const std::wstring& why) {
    for (auto& kv : s)
        if (kv.first == cid) {
            kv.second += w;
            if (trace) trace->push_back({cid, w, why});
            return;
        }
    s.push_back({cid, w});
    if (trace) trace->push_back({cid, w, why});
}

RulesEngine::Scores RulesEngine::score_all(const DockItem& item,
                                           std::vector<RuleHit>* trace) const {
    Scores scores;
    const std::wstring text = text_of(item);
    const std::wstring text_all = text_all_of(item);
    const std::wstring path = path_of(item);
    const std::wstring prod = prod_of(item);

    auto add = [&](const std::wstring& cid, int w, const std::wstring& why) {
        if (by_id_.count(cid)) add_score(scores, cid, w, trace, why);
    };
    auto candidates = [](const std::unordered_map<
                             wchar_t, std::vector<std::tuple<std::wstring, std::wstring, int>>>& idx,
                         const std::wstring& t) {
        std::vector<std::tuple<std::wstring, std::wstring, int>> out;
        std::vector<wchar_t> seen;
        for (wchar_t c : t) {
            bool dup = false;
            for (wchar_t s : seen)
                if (s == c) { dup = true; break; }
            if (dup) continue;
            seen.push_back(c);
            auto it = idx.find(c);
            if (it != idx.end())
                for (auto& e : it->second) out.push_back(e);
        }
        return out;
    };

    const std::wstring& raw_target = item.target;
    if (raw_target.find(L"://") != std::wstring::npos) {
        std::wstring scheme = lower_w(raw_target.substr(0, raw_target.find(L"://")));
        scheme = trim_w(scheme);
        if (!scheme.empty()) {
            for (auto* p : kGameProto) {
                std::wstring ps = p;
                if (scheme == ps || starts_with(scheme, ps + L".")) {
                    add(L"game", W_PROTO, L"平台协议 " + scheme + L"://");
                    break;
                }
            }
        }
    }

    std::wstring lt = lower_w(raw_target);
    if (ends_with(lt, L"-win64-shipping.exe") || ends_with(lt, L"-win32-shipping.exe") ||
        ends_with(lt, L"-shipping.exe"))
        add(L"game", 110, L"虚幻引擎打包特征（-Shipping.exe）");

    if (!local_names_.empty()) {
        std::vector<std::wstring> cands;
        cands.push_back(compact_s(item.name));
        cands.push_back(compact_s(item.display_name));
        if (!raw_target.empty() && raw_target.find(L"://") == std::wstring::npos) {
            std::wstring b = path_base(raw_target);
            size_t dot = b.rfind(L'.');
            if (dot != std::wstring::npos) b = b.substr(0, dot);
            cands.push_back(compact_s(b));
        }
        for (auto& c : cands) {
            if (!c.empty() && local_names_.count(c)) {
                add(L"game", W_LOCAL_NAME, L"命中本机已装游戏「" + item.name + L"」");
                break;
            }
        }
    }
    if (!local_dirs_.empty() &&
        (in_local_game_dir(raw_target) || in_local_game_dir(item.path)))
        add(L"game", W_LOCAL_PATH, L"目标位于本机游戏安装目录内");

    std::wstring base = compact_s(item.target_base);
    if (!base.empty()) {
        auto it = exe_exact_.find(base);
        if (it != exe_exact_.end())
            for (auto& pr : it->second) add(pr.first, pr.second, L"目标程序为 " + base + L".exe");
        std::wstring a = strip_tail_num(base);
        if (!a.empty() && a != base) {
            auto ia = exe_alpha_.find(a);
            if (ia != exe_alpha_.end())
                for (auto& pr : ia->second)
                    add(pr.first, W_EXE_ALPHA, L"目标程序为 " + a + L".exe（忽略版本数字）");
            auto ie = exe_exact_.find(a);
            if (ie != exe_exact_.end())
                for (auto& pr : ie->second)
                    add(pr.first, W_EXE_ALPHA, L"目标程序为 " + a + L".exe（忽略版本数字）");
        }
        for (auto& pr : exe_prefix_) {
            const std::wstring& prefix = std::get<0>(pr);
            if (starts_with(base, prefix)) {
                add(std::get<1>(pr), std::get<2>(pr), L"目标程序名以 " + prefix + L" 开头");
                break;
            }
        }
    }

    if (!text.empty()) {
        auto it = name_exact_.find(text);
        if (it != name_exact_.end())
            for (auto& pr : it->second) add(pr.first, pr.second, L"名称完全等于「" + text + L"」");
    }

    if (!path.empty()) {
        std::wstring padded = L" " + path + L" ";
        for (auto& pr : candidates(path_idx_, path)) {
            const std::wstring& kw = std::get<0>(pr);
            std::wstring k = trim_w(kw);
            if (k.empty()) continue;
            if (kw == k) {
                if (contains(path, k))
                    add(std::get<1>(pr), std::get<2>(pr), L"安装路径含「" + k + L"」");
            } else {
                if (contains(padded, L" " + k + L" "))
                    add(std::get<1>(pr), std::get<2>(pr), L"安装路径含「" + k + L"」");
            }
        }
        if (!dir_name_set_.empty()) {
            for (auto& seg : split_w(path, L' ')) {
                if (seg.empty()) continue;
                auto it = dir_name_set_.find(seg);
                if (it == dir_name_set_.end()) continue;
                for (auto& pr : it->second)
                    add(pr.first, pr.second, L"所在文件夹名为「" + seg + L"」");
            }
        }
    }

    if (!prod.empty()) {
        auto it = prod_exact_.find(prod);
        if (it != prod_exact_.end())
            for (auto& pr : it->second) add(pr.first, pr.second, L"产品名完全等于「" + prod + L"」");
        for (auto& pr : candidates(prod_idx_, prod)) {
            const std::wstring& kw = std::get<0>(pr);
            if (len_cp(kw) >= 4 && contains(prod, kw))
                add(std::get<1>(pr), std::get<2>(pr), L"产品名含「" + kw + L"」");
        }
    }

    if (!text_all.empty()) {
        for (auto& t : tokens_of(text_all)) {
            auto it = token_map_.find(t);
            if (it == token_map_.end()) continue;
            for (auto& pr : it->second) add(pr.first, pr.second, L"名称含简称「" + t + L"」");
        }
    }

    if (!text_all.empty()) {
        for (auto& pr : candidates(name_idx_, text_all)) {
            const std::wstring& kw = std::get<0>(pr);
            if (has_cjk(kw)) {
                if (len_cp(kw) >= 2 && contains(text_all, kw))
                    add(std::get<1>(pr), std::get<2>(pr), L"名称含「" + kw + L"」");
            } else if (len_cp(kw) >= 5 && contains(text_all, kw)) {
                add(std::get<1>(pr), std::get<2>(pr), L"名称含「" + kw + L"」");
            }
        }
    }

    for (size_t i = 0; i < scores.size();) {
        const std::wstring& cid = scores[i].first;
        bool killed = false;
        auto it = exclude_.find(cid);
        if (it != exclude_.end()) {
            for (auto& ex : it->second) {
                if (!ex.empty() && contains(text, ex)) { killed = true; break; }
            }
        }
        if (killed) scores.erase(scores.begin() + (long)i);
        else ++i;
    }

    for (auto& pr : fallback_pairs(item)) add(pr.first, pr.second, L"按文件类型兜底");
    return scores;
}

std::wstring RulesEngine::pick(const Scores& scores, int& best_score) const {
    best_score = 0;
    if (scores.empty()) return L"";
    std::wstring best;
    for (auto& cid : order_) {
        auto it = find_score(scores, cid);
        int s = (it == scores.end()) ? 0 : it->second;
        if (s > best_score) { best = cid; best_score = s; }
    }
    return best;
}

std::vector<std::pair<std::wstring, int>> RulesEngine::fallback_pairs(const DockItem& item) const {
    std::vector<std::pair<std::wstring, int>> out;
    if (item.kind == ItemKind::Folder) {
        out.push_back({L"folder", W_FALLBACK});
        return out;
    }
    if (!item.target.empty() && path_is_dir(item.target)) {
        if (by_id_.count(L"folder")) out.push_back({L"folder", W_FALLBACK});
        return out;
    }
    std::wstring ext = item.ext();
    if (is_doc_ext(ext)) out.push_back({L"docs", W_FALLBACK});
    else if (is_media_ext(ext)) out.push_back({L"media", W_FALLBACK});
    else if (is_img_ext(ext)) out.push_back({L"design", W_FALLBACK});
    return out;
}

std::wstring RulesEngine::fallback_id(const DockItem& item) const {
    if (item.kind == ItemKind::Folder && by_id_.count(L"folder")) return L"folder";
    if (!item.target.empty() && path_is_dir(item.target) && by_id_.count(L"folder"))
        return L"folder";
    std::wstring ext = item.ext();
    if (is_doc_ext(ext) && by_id_.count(L"docs")) return L"docs";
    if (is_media_ext(ext) && by_id_.count(L"media")) return L"media";
    if (is_img_ext(ext) && by_id_.count(L"design")) return L"design";
    if (by_id_.count(L"other")) return L"other";
    return order_.empty() ? L"other" : order_.back();
}

std::wstring RulesEngine::classify(DockItem& item) {

    std::wstring manual = override_of(item.lower_path());
    if (!manual.empty() && by_id_.count(manual)) {
        item.match_score = 1000;
        item.match_reason = L"手动指定";
        item.category = manual;
        return manual;
    }
    if (item.kind == ItemKind::File && is_plain_ext(item.ext())) {
        std::wstring fb = fallback_id(item);
        item.match_score = W_FALLBACK;
        item.match_reason = L"按文件类型";
        item.category = fb;
        return fb;
    }
    Scores scores = score_all(item, nullptr);
    int best_score = 0;
    std::wstring best = pick(scores, best_score);
    if (best_score < W_MIN_HIT) {
        best = fallback_id(item);
        auto it = find_score(scores, best);
        best_score = (it == scores.end()) ? 0 : it->second;
    }

    if (best == L"other") {
        const std::wstring ai = ai_cat_of(item.lower_path());
        if (!ai.empty() && ai != L"other" && by_id_.count(ai)) {
            item.match_score = 900;
            item.match_reason = L"AI 归类";
            item.category = ai;
            return ai;
        }
    }
    item.match_score = best_score;
    item.category = best;

    std::vector<std::pair<std::wstring, int>> sorted(scores.begin(), scores.end());
    std::stable_sort(sorted.begin(), sorted.end(),
                     [](const std::pair<std::wstring, int>& a,
                        const std::pair<std::wstring, int>& b) { return a.second > b.second; });
    std::vector<std::wstring> top;
    for (size_t i = 0; i < sorted.size() && i < 3; ++i)
        top.push_back(sorted[i].first + L":" + itow_(sorted[i].second));
    item.match_reason = top.empty() ? L"兜底" : join_w(top, L" > ");
    return best;
}

void RulesEngine::explain_text(const DockItem& item, std::wstring& out_cid, int& out_score,
                               std::wstring& out_label, std::wstring& out_why) const {
    std::vector<RuleHit> trace;
    Scores scores = score_all(item, &trace);
    int sc = 0;
    std::wstring cid = pick(scores, sc);
    if (sc < W_MIN_HIT || !by_id_.count(cid)) {
        cid = fallback_id(item);
        auto it = find_score(scores, cid);
        sc = (it == scores.end()) ? 0 : it->second;
        std::wstring why = L"没有任何规则命中，只能是兜底";
        if (!trace.empty()) {
            const RuleHit* top = &trace[0];
            for (auto& t : trace)
                if (t.w > top->w) top = &t;
            why = fmt_w(L"最强信号只有 %d 分（%s），低于 %d 分阈值", top->w, top->why.c_str(),
                        W_MIN_HIT);
        }
        out_cid = cid;
        out_score = sc;
        out_label = label_of(cid);
        out_why = why;
        return;
    }
    std::vector<RuleHit> mine;
    for (auto& t : trace)
        if (t.cid == cid) mine.push_back(t);
    if (mine.empty()) {
        out_cid = cid;
        out_score = sc;
        out_label = label_of(cid);
        out_why = L"手动指定";
        return;
    }
    int w_max = mine[0].w;
    for (auto& t : mine) w_max = (t.w > w_max) ? t.w : w_max;
    std::vector<std::wstring> whys;
    for (auto& t : mine) {
        if (t.w != w_max || t.why.empty()) continue;
        bool dup = false;
        for (auto& s : whys) if (s == t.why) { dup = true; break; }
        if (!dup) whys.push_back(t.why);
    }
    out_cid = cid;
    out_score = sc;
    out_label = label_of(cid);
    out_why = join_w(whys, L" + ");
}

void RulesEngine::reload_overrides() {
    overrides_ = Json();
    json_read_file(overrides_file(), overrides_);
    if (!overrides_.is_obj()) overrides_ = Json::make_obj();
    ov_loaded_ = true;
    rebuild_ov_by_name_();
}

void RulesEngine::rebuild_ov_by_name_() {
    ov_by_name_.clear();
    std::unordered_map<std::wstring, int> cnt;
    for (auto& kv : overrides_.obj) {
        if (!kv.second.is_str()) continue;
        const std::wstring k = lower_w(path_base(from_utf8(kv.first)));
        if (k.empty()) continue;
        ++cnt[k];
        ov_by_name_[k] = kv.second.as_wstr();
    }
    for (auto& kv : cnt)
        if (kv.second > 1) ov_by_name_.erase(kv.first);
}

std::wstring RulesEngine::override_of(const std::wstring& path) const {
    if (!ov_loaded_) const_cast<RulesEngine*>(this)->reload_overrides();
    const Json* v = overrides_.find(to_utf8(lower_w(path)));
    if (v && v->is_str()) return v->as_wstr();

    const std::wstring base = lower_w(path_base(path));
    if (!base.empty()) {
        auto it = ov_by_name_.find(base);
        if (it != ov_by_name_.end()) return it->second;
    }
    return L"";
}

bool RulesEngine::has_override(const std::wstring& path) const {
    return !override_of(path).empty();
}

void RulesEngine::set_override(const std::wstring& path, const std::wstring& cat_id) {
    if (!ov_loaded_) reload_overrides();
    std::wstring k = lower_w(path);
    if (by_id_.count(cat_id)) {
        overrides_.set(k, cat_id);
    } else {

        std::string key = to_utf8(k);
        for (size_t i = 0; i < overrides_.obj.size(); ++i) {
            if (overrides_.obj[i].first == key) {
                overrides_.obj.erase(overrides_.obj.begin() + (long)i);
                break;
            }
        }
    }
    json_write_file(overrides_file(), overrides_, 2);
    rebuild_ov_by_name_();
}

void RulesEngine::clear_override(const std::wstring& path) {
    if (!ov_loaded_) reload_overrides();
    std::string key = to_utf8(lower_w(path));
    for (size_t i = 0; i < overrides_.obj.size(); ++i) {
        if (overrides_.obj[i].first == key) {
            overrides_.obj.erase(overrides_.obj.begin() + (long)i);
            json_write_file(overrides_file(), overrides_, 2);
            rebuild_ov_by_name_();
            return;
        }
    }
}

std::vector<std::pair<std::wstring, std::wstring>> RulesEngine::all_overrides() const {
    if (!ov_loaded_) const_cast<RulesEngine*>(this)->reload_overrides();
    std::vector<std::pair<std::wstring, std::wstring>> out;
    for (auto& kv : overrides_.obj)
        out.push_back({from_utf8(kv.first), kv.second.as_wstr()});
    return out;
}

void RulesEngine::reload_ai_cache() {
    ai_cache_ = Json();
    json_read_file(ai_cache_file(), ai_cache_);
    if (!ai_cache_.is_obj()) ai_cache_ = Json::make_obj();
    ai_loaded_ = true;
}

bool RulesEngine::has_ai_entry(const std::wstring& path) const {
    if (!ai_loaded_) const_cast<RulesEngine*>(this)->reload_ai_cache();
    return ai_cache_.find(to_utf8(lower_w(path))) != nullptr;
}

std::wstring RulesEngine::ai_cat_of(const std::wstring& path) const {
    if (!ai_loaded_) const_cast<RulesEngine*>(this)->reload_ai_cache();
    const Json* v = ai_cache_.find(to_utf8(lower_w(path)));
    return (v && v->is_str()) ? v->as_wstr() : L"";
}

void RulesEngine::ai_cache_apply(const std::vector<std::pair<std::wstring, std::wstring>>& results) {
    if (!ai_loaded_) reload_ai_cache();
    for (auto& kv : results) {
        if (kv.first.empty() || kv.second.empty()) continue;
        ai_cache_.set(lower_w(kv.first), kv.second);
    }
    json_write_file(ai_cache_file(), ai_cache_, 2);
}

std::vector<Category> default_categories() {
    std::vector<Category> out;
    for (int i = 0; i < kSeedCatsCount; ++i) {
        const RuleCatData& d = kSeedCats[i];
        Category c;
        c.id = d.id;
        c.label_zh = d.label_zh;
        c.label_en = d.label_en;
        c.emoji = d.emoji;
        for (int k = 0; k < d.exe_n; ++k) c.exes.push_back(d.exe[k]);
        for (int k = 0; k < d.name_n; ++k) c.name_kw.push_back(d.name[k]);
        for (int k = 0; k < d.prod_n; ++k) c.product_kw.push_back(d.prod[k]);
        out.push_back(std::move(c));
    }
    return out;
}

static Json cat_to_json(const Category& c) {
    Json j = Json::make_obj();
    j.set(L"id", c.id);
    j.set(L"label_zh", c.label_zh);
    j.set(L"label_en", c.label_en);
    j.set(L"emoji", c.emoji);
    j.set(L"icon_file", c.icon_file);
    j.set_wstr_list(L"exes", c.exes);
    j.set_wstr_list(L"name_kw", c.name_kw);
    j.set_wstr_list(L"product_kw", c.product_kw);
    j.set(L"hidden", c.hidden);
    return j;
}

void build_default_rules_file_if_missing() {
    if (path_exists(rules_file())) return;
    Json arr = Json::make_arr();
    for (auto& c : default_categories()) arr.push(cat_to_json(c));
    json_write_file(rules_file(), arr, 2);
}

bool save_categories(const std::vector<Category>& cats) {
    Json arr = Json::make_arr();
    for (auto& c : cats) arr.push(cat_to_json(c));
    return json_write_file(rules_file(), arr, 2);
}

std::vector<Category> load_categories() {
    Json raw;
    if (!json_read_file(rules_file(), raw) || !raw.is_arr()) return default_categories();
    std::vector<Category> cats;
    for (auto& r : raw.arr) {
        if (!r.is_obj()) continue;
        Category c;
        const Json* id = r.find(L"id");
        if (!id || !id->is_str()) continue;
        c.id = id->as_wstr();
        const Json* lz = r.find(L"label_zh");
        c.label_zh = (lz && lz->is_str()) ? lz->as_wstr() : c.id;
        if (const Json* le = r.find(L"label_en")) c.label_en = le->as_wstr();
        if (const Json* em = r.find(L"emoji")) { std::wstring e = em->as_wstr(); if (!e.empty()) c.emoji = e; }
        if (const Json* v = r.find(L"icon_file")) c.icon_file = v->as_wstr();
        if (const Json* v = r.find(L"exes")) c.exes = v->as_wstr_list();
        if (const Json* v = r.find(L"name_kw")) c.name_kw = v->as_wstr_list();
        if (const Json* v = r.find(L"product_kw")) c.product_kw = v->as_wstr_list();
        if (const Json* v = r.find(L"hidden")) c.hidden = v->as_bool();
        cats.push_back(std::move(c));
    }
    if (cats.empty()) return default_categories();

    bool has_sysicon = false;
    for (auto& c : cats)
        if (c.id == L"sysicon") has_sysicon = true;
    if (!has_sysicon) {
        Category sc;
        sc.id = L"sysicon";
        sc.label_zh = L"系统图标";
        sc.label_en = L"System Icons";
        sc.emoji = L"🖥️";
        size_t pos = cats.size();
        for (size_t i = 0; i < cats.size(); ++i)
            if (cats[i].id == L"other") {
                pos = i;
                break;
            }
        cats.insert(cats.begin() + (ptrdiff_t)pos, std::move(sc));
    }
    bool has_other = false;
    for (auto& c : cats)
        if (c.id == L"other") has_other = true;
    if (!has_other) {
        auto def = default_categories();
        if (!def.empty()) cats.push_back(def.back());
    }
    return cats;
}

void rules_reassign_deleted_category(const std::wstring& old_id) {
    if (old_id.empty() || old_id == L"other") return;
    auto patch = [&](const std::wstring& file) {
        Json j;
        if (!json_read_file(file, j) || !j.is_obj()) return;
        bool changed = false;
        for (auto& kv : j.obj) {
            if (kv.second.is_str() && kv.second.as_wstr() == old_id) {
                kv.second = Json::make_str(L"other");
                changed = true;
            }
        }
        if (changed) json_write_file(file, j, 2);
    };
    patch(overrides_file());
    patch(ai_cache_file());
}

std::wstring cat_icon_path(const std::wstring& p) {
    if (p.empty()) return p;
    const bool abs_path = (p.size() >= 2 && p[1] == L':') ||
                          (p.size() >= 2 && (p[0] == L'\\' || p[0] == L'/') &&
                           (p[1] == L'\\' || p[1] == L'/'));
    if (abs_path) return p;
    return path_join(data_root(), p);
}
