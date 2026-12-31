#pragma once

#include <set>
#include <string>
#include <unordered_map>
#include <vector>

#include "core.h"
#include "model.h"

constexpr int W_EXE_EXACT = 100;
constexpr int W_EXE_ALPHA = 90;
constexpr int W_NAME_EXACT = 95;
constexpr int W_PATH = 80;
constexpr int W_DIR_NAME = 80;
constexpr int W_PROD_EXACT = 75;
constexpr int W_PROD_SUB = 45;
constexpr int W_TOKEN = 50;
constexpr int W_NAME_SUB_CJK = 40;
constexpr int W_NAME_SUB_EN = 30;
constexpr int W_FALLBACK = 20;
constexpr int W_MIN_HIT = 30;
constexpr int W_PROTO = 120;
constexpr int W_LOCAL_NAME = 130;
constexpr int W_LOCAL_PATH = 110;
constexpr int USER_BONUS = 10;
constexpr int USER_HIGH_BONUS = 1000;

std::wstring norm_s(const std::wstring& s);

std::wstring compact_s(const std::wstring& s);
bool has_cjk(const std::wstring& s);
std::vector<std::wstring> tokens_of(const std::wstring& s);

size_t len_cp(const std::wstring& s);

std::wstring strip_tail_num(const std::wstring& s);

struct RuleHit {
    std::wstring cid;
    int w;
    std::wstring why;
};

class RulesEngine {
public:
    explicit RulesEngine(const std::vector<Category>& cats);

    const std::vector<Category>& categories() const { return cats_; }
    bool has_category(const std::wstring& id) const { return by_id_.count(id) > 0; }
    const Category* category(const std::wstring& id) const;

    std::wstring label_of(const std::wstring& id) const;

    void set_local_games(const Json& data);
    bool has_local_games() const { return !local_names_.empty() || !local_dirs_.empty(); }
    void refresh_local_games(bool force);

    using Scores = std::vector<std::pair<std::wstring, int>>;
    Scores score_all(const DockItem& item, std::vector<RuleHit>* trace) const;

    std::wstring classify(DockItem& item);

    void explain_text(const DockItem& item, std::wstring& out_cid, int& out_score,
                      std::wstring& out_label, std::wstring& out_why) const;

    void set_override(const std::wstring& path, const std::wstring& cat_id);
    void clear_override(const std::wstring& path);
    void reload_overrides();
    bool has_override(const std::wstring& path) const;
    std::wstring override_of(const std::wstring& path) const;
    std::vector<std::pair<std::wstring, std::wstring>> all_overrides() const;

    void reload_ai_cache();
    bool has_ai_entry(const std::wstring& path) const;
    std::wstring ai_cat_of(const std::wstring& path) const;
    void ai_cache_apply(const std::vector<std::pair<std::wstring, std::wstring>>& results);

private:
    using PairList = std::vector<std::pair<std::wstring, int>>;
    using Index = std::unordered_map<std::wstring, PairList>;

    void compile_builtin();
    void compile_user();
    void dedup_sub();
    void bucket_all();

    static std::vector<std::pair<std::wstring, std::wstring>> dedup(
        const std::vector<std::pair<std::wstring, std::wstring>>& items);
    void add(Index& idx_map, const std::wstring& key, const std::wstring& cid, int w);

    std::wstring text_of(const DockItem& it) const;
    std::wstring text_all_of(const DockItem& it) const;
    std::wstring path_of(const DockItem& it) const;
    std::wstring prod_of(const DockItem& it) const;
    std::wstring pick(const Scores& scores, int& best_score) const;
    std::wstring fallback_id(const DockItem& it) const;
    bool in_local_game_dir(const std::wstring& raw) const;
    std::vector<std::pair<std::wstring, int>> fallback_pairs(const DockItem& it) const;

    static void add_score(Scores& s, const std::wstring& cid, int w, std::vector<RuleHit>* trace,
                          const std::wstring& why);
    Scores::const_iterator find_score(const Scores& s, const std::wstring& cid) const;

    std::vector<Category> cats_;
    std::unordered_map<std::wstring, size_t> by_id_;
    std::vector<std::wstring> order_;
    std::unordered_map<std::wstring, std::wstring> label_of_;

    Index exe_exact_;
    std::vector<std::pair<std::wstring, PairList>> exe_exact_order_;
    Index exe_alpha_;
    Index name_exact_;
    Index prod_exact_;
    Index token_map_;
    Index dir_name_set_;

    std::vector<std::tuple<std::wstring, std::wstring, int>> exe_prefix_;

    std::vector<std::pair<std::wstring, std::wstring>> name_sub_;
    std::vector<std::pair<std::wstring, std::wstring>> prod_sub_;
    std::vector<std::pair<std::wstring, std::wstring>> path_sub_;
    std::vector<std::tuple<std::wstring, std::wstring, int>> name_sub_w_;
    std::vector<std::tuple<std::wstring, std::wstring, int>> prod_sub_w_;
    std::vector<std::tuple<std::wstring, std::wstring, int>> path_sub_w_;
    std::vector<std::tuple<std::wstring, std::wstring, int>> dir_name_w_;
    std::unordered_map<wchar_t, std::vector<std::tuple<std::wstring, std::wstring, int>>> name_idx_;
    std::unordered_map<wchar_t, std::vector<std::tuple<std::wstring, std::wstring, int>>> prod_idx_;
    std::unordered_map<wchar_t, std::vector<std::tuple<std::wstring, std::wstring, int>>> path_idx_;

    std::unordered_map<std::wstring, std::vector<std::wstring>> exclude_;

    std::set<std::wstring> local_names_;
    std::unordered_map<std::wstring, std::vector<std::wstring>> local_dirs_;

    Json overrides_;
    bool ov_loaded_ = false;

    std::unordered_map<std::wstring, std::wstring> ov_by_name_;
    void rebuild_ov_by_name_();
    Json ai_cache_;
    bool ai_loaded_ = false;
};

void build_default_rules_file_if_missing();
std::vector<Category> default_categories();
std::vector<Category> load_categories();
bool save_categories(const std::vector<Category>& cats);

void rules_reassign_deleted_category(const std::wstring& old_id);

std::wstring cat_icon_path(const std::wstring& p);
