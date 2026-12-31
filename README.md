# DeskBox

DeskBox 是一个 Windows 桌面整理工具：把散落在桌面上的图标按分类收进屏幕顶部一条常驻的**整理栏**里，桌面保持干净。它只做「分类显示」——**不移动、不改名、不删除任何桌面文件**。

当前版本：**v1.10.0**

**下载**：[Releases 页面](https://github.com/ltlt999/DeskBox/releases/latest) → `DeskBox.exe`（免安装，双击运行）。

![DeskBox 顶栏与展开面板](docs/images/hero_desktop.png)

## 预览

| 展开面板（深夜） | 展开面板（浅色） |
|---|---|
| ![深夜主题](docs/images/panel_dark.png) | ![浅色主题](docs/images/panel_light.png) |

| 分类面板：文档资料 | 贴边隐藏（鼠标到屏幕顶端滑出） |
|---|---|
| ![文档资料](docs/images/panel_docs.png) | ![贴边隐藏](docs/images/edge_autohide.png) |

| 设置页：常规（深夜） | 设置页：常规（浅色） |
|---|---|
| ![设置页-常规](docs/images/settings_dark.png) | ![设置页-浅色](docs/images/settings_light.png) |

| 设置页：AI 归类 |
|---|
| ![设置页-AI归类](docs/images/settings_ai.png) |

## 功能

### 顶栏与面板
- **单窗一体**：顶栏（分类页签 + 共 N 项 / 刷新 / 设置）与展开面板是同一个窗口，宽度永远一致，展开时向下延展并带高度过渡动画。
- **悬停展开**：鼠标移到页签上自动展开，移开自动收起；也可以关闭悬停，改为点击页签展开 / 再点收起。
- **贴边隐藏**：开启后导航栏贴住屏幕顶部边缘，平时整条收在屏幕之外；鼠标移到屏幕最顶端即滑出，移开自动滑回（面板展开时会先收面板再滑回，右键菜单弹出期间不隐藏）。
- **收起延迟可调**：设置 →「交互」→「移开后收起延迟」滑块，0–5000 ms（0 显示「立即」），默认 350 ms。
- **应用打开方式**：设置 →「交互」→「应用打开方式」，可选「双击打开」（默认）或「单击打开」。
- **卡片网格**：图标大小、每行最多列数、最多显示行数、整理栏不透明度均可调；超出可滚轮翻页；支持按名称 / 修改时间 / 类型排序。
- **主题**：深夜 / 浅色两套配色，设置页同步切换。

### 桌面整理模式
- 开启后隐藏系统桌面图标，桌面只显示顶部整理栏；`Win+D` 与「显示桌面」保持同步。
- `Ctrl+Alt+D` 全局热键切换整理模式（可在设置里关闭）。
- 退出程序或关闭整理模式时恢复原生桌面图标；文件本身从未被移动。
- 托盘左键打开设置窗口，右键菜单可切换整理模式、退出。
- 支持开机自启动。

### 分类与 AI 归类
- 内置规则按名称、快捷方式目标、文件类型等自动分类，首次运行生成可编辑的 `categorize.json`。
- 可接入任意 **OpenAI 兼容接口**做 AI 归类：在设置 →「AI 归类」里填接口地址、API 密钥、模型（可点「获取模型」拉取列表），支持「测试连接」「立即识别」与「自动识别新出现的未分类条目」。
- 规则认不出的条目才会询问 AI，结果本地缓存；未识别的图标会在列表里显示图标、名称、路径与所在栏目。
- 设置页输入框支持点击定位光标、拖选 / Shift 选区、`Ctrl+A` 全选、`Ctrl+C` / `Ctrl+X` / `Ctrl+V` 复制剪切粘贴、超长内容横向滚动。
- 未识别列表支持**右键条目**→「分配到分类」直接手动指定，或「恢复自动分类」交还给规则。
- 密钥只保存在本机 `deskbox.json`，日志不记录内容。

### 渲染与性能
- 整理栏使用 D3D11 + DirectComposition 合成与交换链呈现，背景毛玻璃（抓取桌面帧做模糊）；Direct2D 文字渲染。
- 不支持的机器自动回落到分层窗口 + GDI 路径，也可用环境变量强制关闭：
  - `DOCKBOX_GPU=0`：关闭 GPU 合成（分层窗口 + GDI 模糊）
  - `DOCKBOX_HYPER=0`：仅关闭毛玻璃特效
  - `DOCKBOX_D2D=0`：关闭 Direct2D 文字层
- 显卡设备丢失（驱动重置、休眠唤醒等）会自动重建并重新挂载；空闲时释放临时资源。

## 使用

1. 从 [Releases](https://github.com/ltlt999/DeskBox/releases/latest) 下载 `DeskBox.exe`（Windows 10 / 11 64 位，免安装，双击运行）；也可以按下方「从源码构建」自行编译。
2. 首次运行按默认配置进入整理模式；托盘左键或顶栏右上角「设置」打开设置窗口。
3. 数据目录：exe 同目录存在 `data\` 文件夹时使用它（便携模式），否则使用 `%APPDATA%\DeskBox`。

### 设置项一览

**常规**
- 桌面整理：启用整理模式 / 全局热键 Ctrl+Alt+D 切换整理模式 / 开机自动启动 / 悬停展开 / 贴边隐藏（导航栏收在屏幕顶部，鼠标移到顶端才滑出）
- 外观与排列：图标大小 / 整理栏不透明度 / 每行最多列数 / 最多显示行数 / 界面主题 / 条目排序
- 交互：应用打开方式（双击打开｜单击打开）/ 移开后收起延迟（0–5000 ms）
- 重置布局 / 重新扫描桌面 / 完成

**AI 归类**
- 启用 AI 归类 / 自动识别新出现的未分类条目 / 跳过 SSL 证书验证
- 接口地址 / API 密钥 / 模型（获取模型）/ 测试连接 / 立即识别
- 状态与未识别图标列表（右键可分配到分类）

### 配置文件 `deskbox.json`（节选）

```json
{
  "icon_size": 64,
  "opacity": 90,
  "max_cols": 4,
  "max_rows": 6,
  "organize_mode": true,
  "hotkey_enabled": true,
  "auto_start": false,
  "hover_expand": true,
  "bar_autohide": false,
  "auto_collapse_ms": 350,
  "open_mode": 0,
  "theme": 0,
  "sort_by": 0,
  "ai_enabled": false,
  "ai_auto": false,
  "ai_skip_ssl": false,
  "ai_api_base": "",
  "ai_api_key": "",
  "ai_model": ""
}
```

- `bar_autohide`：贴边隐藏开关（`true` = 导航栏收在屏幕顶部，鼠标移到顶端滑出）
- `auto_collapse_ms`：鼠标移开后自动收起延迟（0–5000 ms，0 = 立即）
- `open_mode`：`0` 双击打开（默认），`1` 单击打开
- `theme`：`0` 深夜，`1` 浅色；`sort_by`：`0` 名称，`1` 修改时间，`2` 类型

## 从源码构建

需要 Windows 与 MinGW-w64 工具链（`g++` 支持 C++17、`windres`）：

```bash
./build.sh          # 发布构建 → dist/DeskBox.exe（静态链接、strip）
./build.sh debug    # 调试构建 → build/DeskBox_dbg.exe
./build.sh clean    # 清理中间产物
```

`DESKBOX_OUT` 可指定输出路径。脚本会自动在 PATH 中查找 `g++`，找不到时请把工具链的 `bin` 目录加入 PATH。

构建产物输出到 `dist/`，该目录不提交到仓库。

## 目录结构

```
DeskBox/
├─ src/             C++ 源码（Win32 + GDI+/Direct2D + D3D11/DirectComposition）
├─ res/             图标、清单与应用资源
├─ build.sh         构建脚本（产物输出到 dist/）
└─ docs/images/     README 截图
```

## 许可

免费用于个人用途。
