#include "i18n.h"

#include <unordered_map>

namespace i18n {
namespace {

std::wstring g_lang = L"zh-CN";

const std::unordered_map<std::wstring, std::wstring>& dict() {
    static const std::unordered_map<std::wstring, std::wstring> m = {

        {L"🗂 收纳", L"🗂 Organize"},
        {L"🧠 识别", L"🧠 Classify"},

        {L"🗂  收纳", L"🗂  Organize"},
        {L"🧠  识别", L"🧠  Classify"},
        {L"·  收纳", L"·  Organize"},
        {L"·  识别", L"·  Classify"},
        {L"恢复默认", L"Reset"},
        {L"取消", L"Cancel"},
        {L"保存并生效", L"Save & Apply"},
        {L"恢复默认字体", L"Reset font"},
        {L"↻ 重建 Dock", L"↻ Rebuild Dock"},
        {L"🔤 界面字体与字号", L"🔤 Interface font & size"},
        {L"🖥 Dock 显示", L"🖥 Dock display"},
        {L"🧩 桌面图标", L"🧩 Desktop icons"},
        {L"🗂 收纳分类", L"🗂 Categories"},
        {L"📦 历史收纳还原", L"📦 Legacy vault"},
        {L"🔧 运行方式", L"🔧 Behavior"},
        {L"💾 数据与备份", L"💾 Data & backup"},
        {L"ℹ️ 关于", L"ℹ️ About"},
        {L"📊 识别概览", L"📊 Overview"},
        {L"✨ AI 兜底识别", L"✨ AI fallback"},
        {L"🧾 识别结果审阅", L"🧾 Review results"},
        {L"⚙️ 自定义规则", L"⚙️ Custom rules"},
        {L"🔬 规则测试器", L"🔬 Rule tester"},
        {L"🔍 未识别条目", L"🔍 Unclassified"},

        {L"界面语言：", L"Language:"},
        {L"已保存", L"Saved"},
        {L"就绪。", L"Ready."},
        {L"✅ 设置已保存并生效", L"✅ Settings saved & applied"},
        {L"显示模式：", L"Display mode:"},
        {L"停靠边缘：", L"Dock edge:"},
        {L"胶囊收纳盒", L"Capsules"},
        {L"顶部菜单栏", L"Top menu bar"},
        {L"屏幕左侧", L"Left"},
        {L"屏幕右侧", L"Right"},
        {L"Dock 所在显示器：", L"Dock monitor:"},
        {L"自动（主显示器）", L"Auto (primary)"},
        {L"自动", L"Auto"},
        {L"界面圆角", L"Corner radius"},
        {L"界面不透明度", L"Opacity"},
        {L"收纳盒图标大小", L"Icon size"},
        {L"自动收起延时(0=立即)", L"Auto-collapse delay (0=instant)"},
        {L"字体：", L"Font:"},
        {L"字号缩放", L"Font scale"},
        {L"鼠标悬停展开收纳盒（默认点击展开）", L"Open box on hover (default: click)"},
        {L"自动隐藏：鼠标移到屏幕边缘才唤出（不常驻遮挡）",
         L"Auto-hide: reveal only at screen edge (don't stay on top)"},
        {L"收纳盒置顶显示（浮在所有窗口之上）", L"Always on top (above all windows)"},
        {L"全屏守护：全屏应用时自动隐藏 Dock", L"Fullscreen guard: hide Dock in fullscreen apps"},
        {L"GPU 合成加速（DirectComposition；重启 Dock 生效，不支持时自动回落）",
         L"GPU composition (DirectComposition; restart Dock to apply, auto-fallback if unsupported)"},
        {L"方形圆角图标（squircle）：方形图标的四角修成连续圆角（macOS 风格）",
         L"Squircle icons: round square icon corners into a continuous curve (macOS style)"},
        {L"显示图标名称提示", L"Show icon tooltips"},
        {L"顶栏显示「没有条目的分类」（排在最后、颜色更淡）",
         L"Show empty categories (placed last, dimmed)"},
        {L"顶栏宽度自动适应分类数量（一行显示全部分类，不用横向滚）",
         L"Auto-fit top bar width to categories (no horizontal scroll)"},
        {L"启动后自动最小化（不弹主窗口）", L"Start minimized (don't open main window)"},
        {L"托盘驻留运行（关掉主窗口也不退出）", L"Keep running in tray (closing window doesn't exit)"},
        {L"开机自动启动", L"Start with Windows"},
        {L"启动后自动隐藏桌面上的文件图标（保留勾选的系统图标）",
         L"Hide desktop file icons on startup (keep selected system icons)"},
        {L"运行时收纳：把已归类的图标收进 Dock，退出 DockBox 时自动全部还原",
         L"Session organize: hide classified desktop icons while running; restore all on exit"},
        {L"开启 AI 兜底（只用未识别的图标去问，默认关闭）",
         L"Enable AI fallback (only for unclassified items; off by default)"},
        {L"最低分（低于此分算未识别）", L"Min score (below = unclassified)"},
        {L"跳过 SSL 证书验证（仅建议对自己搭建的中继使用）",
         L"Skip SSL certificate check (only for self-hosted relays)"},
        {L"清理时同时删除本地整理方案备份（.dockbox）",
         L"Also delete local scheme backups (.dockbox) when clearing"},

        {L"🙈 隐藏桌面图标（保留勾选的系统图标）",
         L"🙈 Hide desktop icons (keep checked system icons)"},
        {L"👁 显示桌面图标", L"👁 Show desktop icons"},
        {L"👁 全部显示系统图标", L"👁 Show all system icons"},
        {L"打开 Windows 桌面图标设置", L"Open Windows desktop icon settings"},
        {L"➕ 添加分类", L"➕ Add category"},
        {L"✏️ 编辑", L"✏️ Edit"},
        {L"🗑 删除", L"🗑 Delete"},
        {L"↩️ 全部放回桌面", L"↩️ Put all back on desktop"},
        {L"📂 打开收纳库目录", L"📂 Open vault folder"},
        {L"⬇️ 导出方案…", L"⬇️ Export scheme…"},
        {L"📥 从文件还原…", L"📥 Restore from file…"},
        {L"💾 保存时间点备份", L"💾 Save backup"},
        {L"↩️ 还原所选", L"↩️ Restore selected"},
        {L"🗑 删除所选", L"🗑 Delete selected"},
        {L"♻️ 清理缓存", L"♻️ Clear cache"},
        {L"🏭 恢复出厂设置", L"🏭 Factory reset"},
        {L"📋 获取模型列表", L"📋 Fetch models"},
        {L"🔌 测试连接", L"🔌 Test connection"},
        {L"✨ 立即识别未归类", L"✨ Classify unclassified now"},
        {L"⏹ 停止", L"⏹ Stop"},
        {L"✅ 应用选中", L"✅ Apply selected"},
        {L"全部应用", L"Apply all"},
        {L"丢弃", L"Discard"},
        {L"⬇️ 导出未识别清单 CSV", L"⬇️ Export unclassified CSV"},
        {L"🎮 重扫本机游戏库", L"🎮 Rescan local games"},
        {L"➕ 添加规则", L"➕ Add rule"},
        {L"🗑 删除一条规则", L"🗑 Remove rule"},
        {L"测试", L"Test"},
        {L"刷新", L"Refresh"},
        {L"设置", L"Settings"},

        {L"打开 DockBox 主控窗口", L"Open DockBox"},
        {L"🔁 立即重新分类", L"🔁 Reclassify now"},
        {L"🖥 重建 Dock 窗口", L"🖥 Rebuild Dock window"},
        {L"👁 显示桌面图标（清掉隐藏标记）", L"👁 Show desktop icons (clear hidden flags)"},
        {L"👁 显示桌面图标（清掉隐藏标记，并关掉启动自动隐藏）",
         L"👁 Show desktop icons (clear flags & disable startup auto-hide)"},
        {L"🙈 隐藏桌面图标（保留系统图标）", L"🙈 Hide desktop icons (keep system icons)"},
        {L"🙈 自动隐藏 Dock（移到屏幕边缘唤出）",
         L"🙈 Auto-hide Dock (reveal at screen edge)"},
        {L"📌 常驻显示 Dock（关掉自动隐藏）", L"📌 Keep Dock visible (disable auto-hide)"},
        {L"❌ 退出 DockBox", L"❌ Exit DockBox"},
        {L"上一次扫描还没结束，稍等一两秒再点。",
         L"Previous scan still running — try again in a moment."},
        {L"桌面图标本来就是正常显示的，无需恢复。",
         L"Desktop icons are already visible."},

        {L"🖥 放回桌面（移出 Dock，显示到桌面）", L"🖥 Put back on desktop (remove from Dock)"},
        {L"🖥 放回桌面", L"🖥 Put back on desktop"},
        {L"🗑 删除到回收站（可还原）", L"🗑 Delete to Recycle Bin (restorable)"},
        {L"🗑 删除到回收站", L"🗑 Delete to Recycle Bin"},
        {L"📂 打开文件位置（真实位置）", L"📂 Open file location"},
        {L"✏️ 在 Dock 中重命名", L"✏️ Rename in Dock"},
        {L"↩️ 清除手动指定（回到自动分类）", L"↩️ Clear manual assignment (auto classify)"},
        {L"🔒 锁定位置", L"🔒 Lock position"},
        {L"🔓 取消锁定位置", L"🔓 Unlock position"},
        {L"🙈 在 Dock 中隐藏（不删文件）", L"🙈 Hide in Dock (keep file)"},
        {L"🙈 本箱从 Dock 隐藏", L"🙈 Hide this box from Dock"},
        {L"📁 移动到其它分类", L"📁 Move to another category"},
        {L"👁 恢复 Dock 中隐藏的项", L"👁 Restore items hidden in Dock"},
        {L"👁 恢复从 Dock 移除的项", L"👁 Restore items removed from Dock"},

        {L"确定", L"OK"},
        {L"删除", L"Delete"},
        {L"重命名", L"Rename"},
        {L"知道了", L"Got it"},
        {L"输入在 Dock 中的显示名：", L"Display name in Dock:"},
        {L"设置项已改动，点右下角「保存并生效」后写入。",
         L"Settings changed — click \"Save & Apply\" to write."},
    };
    return m;
}

}

void set_lang(const std::wstring& code) {
    g_lang = (code == L"en-US" || code == L"en") ? L"en-US" : L"zh-CN";
}

const std::wstring& lang() { return g_lang; }
bool english() { return g_lang == L"en-US"; }

std::wstring tr(const std::wstring& zh) {
    if (!english() || zh.empty()) return zh;
    const auto& m = dict();
    auto it = m.find(zh);
    if (it != m.end()) return it->second;

    if (zh.size() > 4 && zh.compare(0, 3, L"共 ") == 0) {
        const size_t p = zh.find(L" 项");
        if (p != std::wstring::npos && p + 2 == zh.size()) {
            bool digits = true;
            for (size_t i = 3; i < p; ++i)
                if (zh[i] < L'0' || zh[i] > L'9') {
                    digits = false;
                    break;
                }
            if (digits) return zh.substr(3, p - 3) + L" items";
        }
    }
    return zh;
}

BOOL menu_add(HMENU m, UINT flags, UINT_PTR id, LPCWSTR text) {
    if (!text) return ::AppendMenuW(m, flags, id, nullptr);
    const std::wstring t = tr(text);
    return ::AppendMenuW(m, flags, id, t.c_str());
}

}
