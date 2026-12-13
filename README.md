# AI Quota Bar

[![Version](https://img.shields.io/badge/version-v1.4-blue.svg)](https://github.com/HamburgerMonster727/AIQuotaBar/releases)
[![Platform](https://img.shields.io/badge/platform-Windows%2011%20%7C%2010%20x64-0078D6.svg)](#编译与运行)
[![Language](https://img.shields.io/badge/C%2B%2B-17%20Win32%20Native-00599C.svg)](#技术架构与实现亮点)

**原生 Windows 11 任务栏 AI 额度与用量监控条（v1.4）** —— 采用纯 C++17 与 Win32 API 静态编译构建，单文件便携运行（约 2.3 MB，零外部运行时依赖），在任务栏一站式实时呈现 **Antigravity（Gemini / Claude）**、**OpenAI Codex**、**MiniMax（稀宇科技）**、**DeepSeek** 与 **小米 MiMo** 五大平台的额度余量、账户余额、重置倒计时与 7/30 日多模型消耗统计。

![任务栏五合一与独立拆分展示](docs/images/taskbar-bar.png)

> **v1.4 新增亮点**
> - **设置中心模块化架构拆分**：将原 3,000+ 行设置窗口按职责拆分为 `settings_window.cpp`（窗口宿主与 `layoutPage()`）、`settings_general.cpp`（外观/常规/通知/高级）、`settings_stats.cpp`（纯聚合函数 `buildStatsView()` 与统计视图）及 `settings_providers.cpp`（五大平台配置页），统一使用强类型 `enum class Platform / StatsScope / SettingsPage`。
> - **核心自测闭环与边界加固**：新增 MiniMax `resetsAt` 稳定性与周期防重、MiMo 7/30 日 `usage + billing` 口径一致性、统计页短数组（`<7`/`<30`）越界保护与跨币种（USD + CNY）分列展示自测。
> - **全口径版本对齐**：同步 `AppVersion`、`User-Agent`、`app.rc`、`app.manifest`、文档与 5 平台说明至 `v1.4`。

> **v1.3 新增亮点**
> - **接入 MiniMax（稀宇科技）M Plan 额度监控**：支持国内站（`minimaxi.com`）与国际站（`minimax.io`）双区域，实时展示 `5h` / `7d` 剩余额度、套餐档位与重置倒计时；API Key 加密托管于 Windows 凭据管理器。
> - **五合一任务栏与统计扩展**：任务栏支持 AGY / Codex / MiniMax / DeepSeek / MiMo 五模块自由合并或独立拆分排序（旧版配置自动平滑迁移）；同步接入 MiniMax 独立低额度/重置通知与 7/30 日额度消耗统计，内置自测扩展至 58 项。
>
> **v1.2 新增亮点**
> - **「外观」常驻吸顶实时预览 + 3 分组子标签**：顶部实时预览坞常驻固定，新增「模拟低额度预警」与「▶ 预览动画」；下方按「布局与排序（横向 `← / →` 卡片）」「样式与配色（7 样式胶囊对比）」「显示细节」清爽分组。
> - **「通知」3 分组子标签重构**：拆分为「预警阈值」「重置与重置卡」「勿扰模式」，免滚动快速配置。
> - **锁屏解锁 & 切网自动刷新**：基于 `wtsapi32` 与 `iphlpapi` 监听系统解锁和网络接口变更，休眠/切网/解锁后自动延迟刷新数据。
> - **托盘实时摘要 Tooltip & 像素级字形居中**：悬停系统托盘图标即显示四平台实时额度/余额摘要；任务栏数字与中文标签采用实际墨迹边界视觉居中对齐。
>
> **v1.1 核心特性**：自定义模块排序、数据统计「总览」跨平台对比（API 花费 / Token 消耗）、全平台独立自定义预警阈值 + 联动任务栏变色、全屏与夜间免打扰（DND）及 `¥0.00` 紧急穿透。

---

## 目录

- [运行界面预览](#运行界面预览)
- [核心功能](#核心功能)
- [技术架构与实现亮点](#技术架构与实现亮点)
- [目录结构](#目录结构)
- [编译与运行](#编译与运行)
- [命令行参数与数据路径](#命令行参数与数据路径)
- [版本记录与第三方依赖](#版本记录与第三方依赖)

---

## 运行界面预览

### 1. 悬停毛玻璃详情卡（深色 / 浅色双主题自适应）

鼠标悬停在任务栏组件上即弹出非抢占焦点的 Win11 Acrylic 悬浮卡片：顶部支持一键开关各平台与切换「合并 / 拆分」形态；卡片内置五大平台近 7 日柱状图，点击任意日期柱子即可查看当日分模型 Token、额度消耗或消费明细，AGY 与 Codex 还支持一键切换 `Token` / `额度%` 统计口径。

| 深色模式（含 MiMo 明细展开） | 浅色模式（五平台紧凑总览） |
| :---: | :---: |
| ![深色悬浮详情卡](docs/images/flyout-dark.png) | ![浅色悬浮详情卡](docs/images/flyout-light.png) |

### 2. 七种内置任务栏视觉样式

原生内置 **7 种任务栏样式**，支持自由切换、各窗口独立配色、低额度自动预警变色、底色/内容透明度调节以及 60%–140% 无级缩放（`100%` 满额自适应紧凑排版无截断）：

![7种任务栏视觉样式](docs/images/styles-showcase.png)

### 3. 原生毛玻璃设置中心（10 标签页）

右键点击任务栏组件或系统托盘图标即可打开 10 标签页设置窗口（外观、常规、通知、数据统计、Antigravity、Codex、MiniMax、DeepSeek、MiMo、高级）：

- **外观定制、5 模块排序与实时预览**

![设置中心-外观](docs/images/settings-appearance.png)

- **五平台 7 天 / 30 天数据统计中心**（含「总览」跨平台对比 + 单平台离线日志/采样/账单下钻）

| 全局总览（跨平台花费 / Token 对比） | 单平台详情（点击柱子下钻当日模型明细） |
| :---: | :---: |
| ![设置中心-数据统计总览](docs/images/settings-stats-overview.png) | ![设置中心-数据统计](docs/images/settings-stats.png) |

- **五大平台独立配置页**（自动发现 CLI、一键获取浏览器登录态、Windows 凭据管理器加密托管与一键连通性测试）

| Antigravity (AGY) | OpenAI Codex (CDX) |
| :---: | :---: |
| ![Antigravity设置](docs/images/settings-agy.png) | ![Codex设置](docs/images/settings-codex.png) |

| MiniMax (MMX) | DeepSeek (DSH) |
| :---: | :---: |
| ![MiniMax设置](docs/images/settings-minimax.png) | ![DeepSeek设置](docs/images/settings-deepseek.png) |

| 小米 MiMo |
| :---: |
| ![MiMo设置](docs/images/settings-mimo.png) |

- **精细化独立通知与自定义余额预警**

![设置中心-通知](docs/images/settings-notify.png)

![Windows 11 系统通知弹窗示例](docs/images/notifications-showcase.png)

---

## 核心功能

### 五大 AI 平台全维度实时监测

| 平台 | 任务栏与悬浮卡监控指标 | 特色与数据获取方式 |
| :--- | :--- | :--- |
| **Antigravity (AGY)** | Gemini `5h` / `7d` 剩余额度、Claude `5h` / `7d` 剩余额度、AI Credits、订阅徽标（Plus / Pro / Ultra / Free）、近 7/30 日 Token 与额度统计 | 自动发现官方 `agy` CLI（`usage --json` + `/credits`）；支持零弹窗 `--statusline-sink` 实时桥接；离线增量解析 `transcript.jsonl` 统计分模型 Token |
| **OpenAI Codex (CDX)** | `5h` / `7d` 剩余额度、计划类型（Plus / Pro / Pro Lite / Team 等）、**重置卡（Reset Credits）**数量与最近过期时间、近 7/30 日 Token 与额度统计 | 自动定位 Codex 桌面端或全局 `codex.exe`，持久化 `app-server` JSON-RPC 通信；监听 `auth.json` 切号热重连；离线增量解析 `~/.codex/sessions` JSONL |
| **MiniMax (MMX)** | `5h` / `7d` 剩余额度、套餐档位（Go / Explore / Build / Scale 等）、重置倒计时、近 7/30 日额度消耗柱状图 | 支持国内站（`minimaxi.com`）与国际站（`minimax.io`）双区域；`M Plan` API Key 加密托管于 Windows 凭据管理器，内置一键连通性测试 |
| **DeepSeek (DSH)** | 钱包余额（CNY / USD）、今日（北京时间）消费、近 7/30 日每日成本柱状图、分模型缓存命中 / 未命中 / 输出 Token 与请求次数 | 原生 WinHTTP 直连官方接口；支持一键从本机 Edge / Chrome 只读提取 `userToken` 并加密托管于 Windows 凭据管理器 |
| **小米 MiMo (MiMo)** | 总可用余额 / 现金余额 / 赠金余额、今日消费、近 7/30 日每日账单柱状图、分模型与插件缓存命中 / 未命中金额及请求次数 | 对接官方财务 OpenAPI（`api.xiaomimimo.com`）；API Key 加密托管于 Windows 凭据管理器，内置一键连通性测试 |

### Windows 11 任务栏深度融合

- **五合一合并 / 独立拆分**：默认紧凑单条嵌入任务栏，也可一键拆分为 AGY / CDX / MMX / DSH / MiMo 五个独立可拖拽小组件，并内置「最少保留 1 个激活组件」防误关保护。
- **UIA 智能避让系统图标**：通过 Windows UI Automation 实时探测任务栏开始按钮、固定应用图标与托盘区边界，自动求解无重叠空位，配合 240ms 三次缓出动画平滑滑移。
- **多显示器与全屏智能感知**：支持全部显示器 / 仅主屏 / 指定显示器，按「显示器 + 组件类型」分别记忆坐标；自动识别全屏游戏/视频并隐藏（智能忽略 Snipaste、PixPin、微信/QQ 截图等悬浮壳层窗口）。
- **高可靠生命周期恢复与托盘摘要**：监听 `TaskbarCreated`（Explorer 重启自动重建）、`WM_POWERBROADCAST`（休眠唤醒静默重建通知基线）、`WM_WTSSESSION_CHANGE`（锁屏解锁自动刷新）与 IP Helper 网络接口变更（切网/重连自动刷新）；鼠标悬停系统托盘图标可实时查看五平台额度与余额摘要。

### 独立通知引擎、自定义阈值与免打扰

- **单模型单窗口严格独立**：Gemini 5h/7d、Claude 5h/7d、Codex 5h/7d 与 MiniMax 5h/7d 的重置提醒与低额度预警各自独立推送；AGY / Codex / MiniMax 5h 与 7d 均支持 **1%–99% 独立自定义阈值** 与快捷预设，并联动任务栏数字变色；同周期防重，支持「仅曾消耗过才发重置提醒」，切号与唤醒时静默重建基线杜绝误报。
- **Codex 重置卡专项提醒**：实时监测可用重置卡新增（`+N` 立即推送）、本地自然日差 1 天「明天到期提醒」与到期前 1 小时紧急预警。
- **DeepSeek / MiMo 自定义余额预警**：支持独立开关、自定义人民币预警阈值（默认 `¥5.00`，含快捷预设）及余额耗尽（`¥0.00`）紧急提醒，推送带有平台专属品牌图标的 Win11 通知，充值后自动复位重新布防。
- **全屏与夜间免打扰（DND）**：支持全屏游戏/视频自动静音通知及自定义夜间静默时段（支持跨午夜如 `23:00–08:00`），同时提供 `¥0.00` 余额耗尽紧急穿透选项。

---

## 技术架构与实现亮点

本项目坚持 **纯原生 Win32 + C++17** 架构，不依赖 Electron、WebView2、Qt 或 .NET 运行时，最终编译产物为单个静态链接可执行文件（约 2.3 MB），空闲内存与 CPU 占用极低。

```mermaid
flowchart LR
    subgraph Workers["后台并发工作线程"]
        W1["AGY Worker<br/>agy CLI / --statusline-sink"]
        W2["Codex Worker<br/>codex app-server JSON-RPC"]
        W3["DeepSeek Worker<br/>WinHTTP + 只读 LevelDB"]
        W4["MiMo Worker<br/>WinHTTP Financial OpenAPI"]
        W5["LocalStats & 30d Worker<br/>本地日志增量解析 / 30日账单"]
        W6["UIA Worker<br/>IUIAutomation2 任务栏探测"]
    end

    subgraph Core["主线程消息循环与核心引擎"]
        APP["Application Controller<br/>多屏调度 / 托盘 / 唤醒恢复"]
        STATS["LocalUsageTracker & QuotaHistory<br/>文件增量缓存 + 周期低水位线"]
        NOTIF["NotificationEngine<br/>独立窗口 + 余额预警状态机"]
    end

    subgraph UI["原生 GDI+ / DWM 渲染层"]
        OV["TaskbarOverlay<br/>Layered Window 嵌入任务栏"]
        FLY["FlyoutController<br/>Acrylic 非激活交互详情卡"]
        SET["SettingsWindow<br/>9 标签页自定义毛玻璃设置"]
    end

    W1 & W2 & W3 & W4 & W5 --> APP
    W6 --> APP
    APP --> STATS
    APP --> NOTIF
    APP --> OV & FLY & SET
```

### 关键实现细节

1. **Antigravity 双通道采集与零弹窗 Sink（[providers.cpp](src/providers.cpp) / [main.cpp](src/main.cpp)）**
   - 通过隐藏无窗口管道进程执行 `agy usage --json`（带 TSV 文本回退）及 `/credits` JSON 查询，并绑定 Windows Job Object（`JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE`）防止僵尸进程。
   - 可选 StatusLine Hook 直接调用 `AIQuotaBar.exe --statusline-sink`，以原生 GUI 子系统进程读取标准输入并原子写入 `live-state.json`，彻底消除 `cmd` / `powershell` 闪窗。

2. **Codex 持久化 JSON-RPC 客户端（[providers.cpp](src/providers.cpp)）**
   - 匿名管道常驻拉起官方 `codex app-server`，完成 `initialize` / `initialized` 握手后持续轮询 `account/rateLimits/read` 与服务端推送事件；监听 `%USERPROFILE%\.codex\auth.json`（或 `CODEX_HOME`）修改时间戳实现无缝切号。

3. **DeepSeek 与小米 MiMo 财务级精度与安全托管（[deepseek.cpp](src/deepseek.cpp) / [mimo.cpp](src/mimo.cpp)）**
   - 全程使用系统原生 `WinHTTP`（自动遵循系统代理，禁用重定向）；所有金额均以 `1e8` 定点整数（`MoneyScale`）运算避免浮点精度误差。
   - DeepSeek `userToken` 与 MiMo `API Key` 均加密托管于 Windows 凭据管理器（`CredWriteW` / `CredReadW`），绝不明文落盘。
   - 内置纯 C++ 零依赖 **只读 Chromium LevelDB 解析器**（完整实现 MANIFEST、SST/LDB、WAL Log、CRC32C 校验与 Snappy 解压），以共享只读方式提取 Edge / Chrome 中的 DeepSeek `userToken`，不锁定、不修改浏览器数据。

4. **本地离线用量统计与低水位线防抖（[usage_stats.cpp](src/usage_stats.cpp)）**
   - 按文件路径 + `mtime` + `size` 维护增量解析缓存，离线扫描 Antigravity `transcript.jsonl` 与 Codex `sessions` JSONL，零额外网络请求即可聚合 7/30 日分模型 Token 与配额消耗。
   - 对 Codex 精确扣除缓存复用部分（`fresh = input - cached`），对多周期额度消耗采用周期低水位线（Low-Watermark）算法消除接口 ±0.5% 抖动导致的重复计费。

5. **UIA 回溯防重叠布局与高 DPI 毛玻璃管线（[taskbar_uia.cpp](src/taskbar_uia.cpp) / [drawing.cpp](src/drawing.cpp)）**
   - `IUIAutomation2` 配合 `FindAllBuildCache` 批量扫描任务栏控件，通过回溯算法 `arrangeTaskbarWidgets` 求解多拆分组件距期望位置总距离最小的无冲突坐标。
   - 声明 `PerMonitorV2` 高 DPI 感知，任务栏组件采用 `WS_EX_LAYERED` + 32bpp 预乘 Alpha DIB（`UpdateLayeredWindow`）像素级融合，悬浮卡与设置窗口通过 `DwmSetWindowAttribute`（`DWMSBT_TRANSIENTWINDOW` / 圆角 / 深色标题栏）与 `SetWindowCompositionAttribute` 优雅降级呈现毛玻璃效果。

---

## 目录结构

```text
.
├── assets/                     # 应用图标与嵌入式品牌 PNG 资源（编译进 exe RCDATA）
│   ├── app.ico
│   ├── icon_agy.png
│   ├── icon_codex_dark.png
│   ├── icon_codex_light.png
│   ├── icon_deepseek.png
│   ├── icon_mimo.png
│   └── icon_minimax.png
├── docs/images/                # 项目说明文档运行截图
├── scripts/
│   └── build.ps1               # MSYS2 UCRT64 一键静态编译脚本
├── src/
│   ├── main.cpp                # 入口、单实例互斥锁、--statusline-sink 与 74 项自测套件
│   ├── core.hpp / core.cpp     # 数据模型、Platform 枚举、Settings 序列化、多显示器/全屏/开机自启
│   ├── providers.hpp / .cpp    # Antigravity (agy CLI / StatusLine) & Codex (JSON-RPC)
│   ├── deepseek.hpp / .cpp     # DeepSeek WinHTTP、30日账单、WinCred 与只读 LevelDB 解析
│   ├── mimo.hpp / .cpp         # 小米 MiMo 官方财务 OpenAPI、7/30日账单与 WinCred 托管
│   ├── minimax.hpp / .cpp      # MiniMax M Plan 双区域 API、5h/7d 额度与 WinCred 托管
│   ├── usage_stats.hpp / .cpp  # 本地 transcript/sessions 增量解析与周期低水位线统计
│   ├── history_notify.hpp/.cpp # 历史采样持久化、独立窗口 + 余额预警引擎与 Win11 Toast
│   ├── taskbar_uia.hpp / .cpp  # UI Automation 任务栏控件探测与无重叠回溯布局求解
│   ├── drawing.hpp / .cpp      # DWM 毛玻璃、GDI+ 7 种任务栏样式与五平台交互悬浮卡
│   ├── app.hpp / .cpp          # 任务栏嵌入层、悬浮卡控制器、托盘菜单与多线程协调
│   ├── settings_window.hpp/.cpp# 10 标签页设置窗口宿主、layoutPage() 与事件分发
│   ├── settings_internal.hpp   # 设置页共享控件 ID、绘图原语声明
│   ├── settings_general.cpp    # 外观（吸顶预览）、常规、通知与高级设置页
│   ├── settings_stats.hpp/.cpp # 纯统计聚合 buildStatsView() 与 5 平台数据统计页
│   ├── settings_providers.cpp  # Antigravity / Codex / MiniMax / DeepSeek / MiMo 配置页
│   ├── app.manifest            # PerMonitorV2 DPI 感知、v1.4.0.0 与 Common-Controls v6 清单
│   ├── app.rc                  # 图标、v1.4 版本信息与内嵌品牌 PNG 资源定义
│   └── vendor/
│       ├── json.hpp            # nlohmann/json 单头文件 JSON 库
│       └── LICENSE-json.txt
├── CHANGELOG.md                # 版本变更记录
└── README.md                   # 项目中文介绍文档
```

---

## 编译与运行

### 环境要求

- **操作系统**：Windows 11 x64（兼容 Windows 10 x64，毛玻璃效果自动降级）
- **编译工具链**：[MSYS2](https://www.msys2.org/) UCRT64 环境下的 `g++` 与 `windres`（默认路径 `C:\msys64\ucrt64\bin\`）

### 一键编译

在 PowerShell 中执行构建脚本即可生成静态链接单文件 `artifacts\AIQuotaBar.exe`：

```powershell
# Release 构建（默认 -Os -s 体积优化并去除符号）
powershell -ExecutionPolicy Bypass -File .\scripts\build.ps1

# Debug 构建（保留调试符号 -O0 -g）
powershell -ExecutionPolicy Bypass -File .\scripts\build.ps1 -DebugBuild

# 自定义编译器路径
powershell -ExecutionPolicy Bypass -File .\scripts\build.ps1 -Compiler 'D:\msys64\ucrt64\bin\g++.exe' -Windres 'D:\msys64\ucrt64\bin\windres.exe'
```

### 运行内置单元测试

项目内置 **74 项单元测试**（覆盖 AGY / Codex / MiniMax / DeepSeek / MiMo 解析、MiniMax `resetsAt` 稳定性与周期防重、MiMo 7/30 日账单一致性、统计页短数组与跨币种边界、模块排序、本地日志增量统计、低水位线防抖、自定义低额度/余额预警与免打扰状态机、UIA 无重叠布局）：

```powershell
.\artifacts\AIQuotaBar.exe --self-test
Get-Content .\artifacts\self-test.log
```

---

## 命令行参数与数据路径

### 支持的启动参数

| 参数 | 说明 |
| :--- | :--- |
| `--mock` | 使用内置五平台模拟数据启动（含 AGY、Codex、MiniMax、DeepSeek、MiMo 与 7/30 日统计示例），便于无账号预览与外观调试 |
| `--settings` | 启动后直接打开设置窗口（若程序已在运行，二次启动也会自动唤醒已有实例的设置窗口） |
| `--self-test` | 运行内置 74 项单元测试并将结果写入可执行文件同目录下的 `self-test.log` 后退出 |
| `--statusline-sink` | Antigravity StatusLine Hook 专用的零弹窗标准输入接收模式（由程序自动配置调用） |

### 本地数据与便携卸载

- **配置与统计数据目录**：`%LOCALAPPDATA%\AIQuotaBar\`
  - `settings.json`：外观、多屏坐标、通知阈值与各平台配置
  - `quota-history.json` / `daily-quota-stats.json`：分周期历史与按日额度消耗记录（原子写入）
  - `live-state.json`：可选的 Antigravity StatusLine 实时桥接文件
- **敏感凭证存储**：
  - DeepSeek `userToken`：Windows 凭据管理器（`AIQuotaBar.DeepSeek.PlatformToken`）
  - 小米 MiMo `API Key`：Windows 凭据管理器（`AIQuotaBar.MiMo.ApiKey`）
- **一键便携卸载**：在「设置 → 高级」中点击便携卸载，即可自动清除开机自启项、StatusLine Hook、凭据管理器条目与本地数据目录。

---

## 版本记录与第三方依赖

- **完整更新日志**：请参阅 [CHANGELOG.md](CHANGELOG.md)。
- **第三方依赖**：
  - [nlohmann/json](https://github.com/nlohmann/json)（MIT License，源码见 [src/vendor/LICENSE-json.txt](src/vendor/LICENSE-json.txt)）
  - 其余全部基于 Windows 原生系统库（`gdiplus`、`dwmapi`、`comctl32`、`uiautomation`、`winhttp`、`credui`、`wtsapi32`、`iphlpapi` 等）构建。
