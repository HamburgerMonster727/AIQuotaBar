# AI Quota Bar

**原生 Windows 11 任务栏 AI 额度实时监控条** —— 使用纯 C++17 与 Win32 API 构建，单文件便携运行（约 1.9 MB，零外部运行时依赖），在任务栏一站式实时呈现 **Antigravity（Gemini / Claude）**、**OpenAI Codex** 与 **DeepSeek** 的额度消耗、余额与重置倒计时。

![任务栏组件展示](docs/images/taskbar-bar.png)

---

## 目录

- [运行界面预览](#运行界面预览)
- [核心功能](#核心功能)
- [技术架构与实现亮点](#技术架构与实现亮点)
- [目录结构](#目录结构)
- [编译与运行](#编译与运行)
- [命令行参数与数据路径](#命令行参数与数据路径)
- [第三方依赖](#第三方依赖)

---

## 运行界面预览

### 1. 悬停毛玻璃详情卡（深色 / 浅色双主题自适应）

鼠标悬停在任务栏组件上即可弹出非抢占焦点的 Win11 Acrylic 悬浮卡片，支持一键切换显示/隐藏单项组件、合并/拆分任务栏形态、手动刷新，以及展开 DeepSeek 分小时柱状图与分模型 Token 明细。

| 深色模式（含 DeepSeek 明细展开） | 浅色模式（紧凑双栏布局） |
| :---: | :---: |
| ![深色悬浮详情卡](docs/images/flyout-dark.png) | ![浅色悬浮详情卡](docs/images/flyout-light.png) |

### 2. 七种内置任务栏视觉样式

原生支持 **7 种高辨识度样式**，可按个人偏好自由切换，同时支持独立配色、低额度自动变色、透明底色与 60%–140% 无级缩放：

![7种任务栏视觉样式](docs/images/styles-showcase.png)

### 3. 原生毛玻璃设置中心

右键点击任务栏组件或托盘图标即可打开 8 标签页设置窗口（外观、常规、通知、趋势图表、Antigravity、Codex、DeepSeek、高级）：

- **外观定制与实时预览**

![设置中心-外观](docs/images/settings-appearance.png)

- **多模型本地消耗趋势图表**（支持 5 小时 / 每周 7 天切换、均匀消耗参考线与 20% 低额度预警线）

![设置中心-趋势图表](docs/images/settings-trends.png)

- **单模型单窗口独立通知配置**

![设置中心-通知](docs/images/settings-notify.png)

---

## 核心功能

### 三大 AI 平台全维度实时监测

| 平台 | 监控指标 | 特色支持 |
| :--- | :--- | :--- |
| **Antigravity (AGY)** | Gemini `5h` / `7d` 剩余额度、Claude `5h` / `7d` 剩余额度、AI Credits 余额、订阅徽标（Plus / Pro / Ultra / Free） | 自动发现官方 `agy` CLI；支持一键配置 StatusLine 实时桥接；支持一键打开官方安装脚本 |
| **OpenAI Codex (CDX)** | `5h` / `7d` 剩余额度、计划类型（Plus / Pro / Pro Lite / Team 等）、**重置卡（Reset Credits）**可用数量与最近过期时间 | 自动定位 Codex 桌面端内置或全局 `codex.exe`；监听 `auth.json` 修改时间，切号自动热重连 |
| **DeepSeek (DSH)** | 钱包余额（CNY / USD）、当日（北京时间）消费金额、24 小时分时消费柱状图、分模型缓存命中 / 未命中 / 输出 Token 与请求次数 | 支持一键从本机 Edge / Chrome 只读提取平台 `userToken` 并加密存入 Windows 凭据管理器 |

### Windows 11 任务栏深度融合

- **合并 / 拆分自由切换**：默认「三合一单条」紧凑显示，也可一键拆分为 AGY / CDX / DSH 三个独立可拖拽小组件，并内置「最少保留 1 个激活组件」防误关保护。
- **UIA 智能避让图标**：通过 Windows UI Automation 实时探测任务栏开始按钮、固定图标与托盘区域，自动求解无重叠空位，拖动或图标数量变化时以 240ms 三次缓出动画平滑避让。
- **多显示器与全屏感知**：支持全部显示器 / 仅主屏 / 指定显示器显示，按「显示器 + 组件类型」分别持久化坐标；检测到全屏游戏或视频时自动隐藏。
- **稳健的生命周期恢复**：监听 `TaskbarCreated` 消息，Explorer 重启后自动重建任务栏嵌入与托盘图标；系统休眠唤醒后自动静默重建通知基线并触发刷新。

### 精细化独立通知系统

- **严格独立推送**：Gemini 5h/7d、Claude 5h/7d、Codex 5h/7d 各自的重置提醒与低额度预警严格按「单模型 · 单窗口」独立发送，绝不混写。
- **防打扰机制**：支持「仅曾消耗过才发重置提醒」、同周期低额度（5h `<= 20%`、7d `<= 10%`）仅提醒 1 次、切换账号或休眠唤醒时静默重建基线，避免误报。
- **Codex 重置卡专项提醒**：实时监测可用重置卡新增（`+N` 立即推送）、本地自然日差 1 天「明天到期提醒」以及到期前 1 小时紧急预警。

---

## 技术架构与实现亮点

本项目坚持 **纯原生 Win32 + C++17** 技术路线，不引入 Electron、WebView2、Qt 或 .NET 运行时，最终编译产物为单个静态链接可执行文件（约 1.9 MB），常驻内存占用极低。

```mermaid
flowchart LR
    subgraph Workers["后台工作线程"]
        W1["AGY Worker<br/>agy CLI / StatusLine JSON"]
        W2["Codex Worker<br/>codex app-server JSON-RPC"]
        W3["DeepSeek Worker<br/>WinHTTP HTTPS API"]
        W4["UIA Worker<br/>IUIAutomation2 任务栏探测"]
    end

    subgraph Core["主线程消息循环与引擎"]
        APP["Application Controller<br/>多屏调度 / 托盘 / 唤醒恢复"]
        HIST["QuotaHistory<br/>本地分周期采样持久化"]
        NOTIF["NotificationEngine<br/>独立窗口状态机 + Win11 Toast"]
    end

    subgraph UI["原生 GDI+ / DWM 渲染层"]
        OV["TaskbarOverlay<br/>Layered Window 嵌入任务栏"]
        FLY["FlyoutController<br/>Acrylic 非激活悬浮详情卡"]
        SET["SettingsWindow<br/>8 标签页自定义毛玻璃设置"]
    end

    W1 & W2 & W3 --> APP
    W4 --> APP
    APP --> HIST
    APP --> NOTIF
    APP --> OV & FLY & SET
```

### 关键实现细节

1. **Antigravity 双通道数据读取（[providers.cpp](src/providers.cpp)）**
   - 优先读取可选的 StatusLine 实时桥接文件（`live-state.json`，20 秒内新鲜度优先），否则通过隐藏无窗口管道进程执行 `agy usage --json`（内置 TSV 文本回退解析）及 `/credits` JSON 查询，并绑定 Windows Job Object（`JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE`）杜绝僵尸子进程。

2. **Codex 持久化 JSON-RPC 客户端（[providers.cpp](src/providers.cpp)）**
   - 直接以匿名管道拉起官方 `codex app-server`，完成 `initialize` / `initialized` 握手后持续通信，轮询 `account/rateLimits/read` 并实时接收服务端推送事件；同时监测 `%USERPROFILE%\.codex\auth.json`（或 `CODEX_HOME`）文件时间戳实现无缝切号。

3. **DeepSeek 零依赖加密凭证与只读 LevelDB 解析（[deepseek.cpp](src/deepseek.cpp)）**
   - 使用系统原生 `WinHTTP` 直连 `platform.deepseek.com`（禁用重定向，自动遵循系统代理）；所有金额采用 `1e8` 定点整数（`MoneyScale`）运算避免浮点精度误差。
   - 凭证通过 Windows 凭据管理器（`CredWriteW` / `CredReadW`）加密托管，不落地明文配置。
   - 内置轻量级纯 C++ **只读 Chromium LevelDB 解析器**（完整实现 MANIFEST、SST/LDB、WAL Log、CRC32C 校验与 Snappy 解压），以共享只读方式安全提取 Edge / Chrome 中的平台 `userToken`，不锁定、不修改浏览器数据。

4. **任务栏 UIA 无重叠回溯布局求解器（[taskbar_uia.cpp](src/taskbar_uia.cpp)）**
   - 利用 `IUIAutomation2`（`CLSID_CUIAutomation8`）配合批量属性缓存（`FindAllBuildCache`）扫描任务栏所有可见控件边界，在拆分多组件场景下通过递归回溯算法（`arrangeTaskbarWidgets`）寻找离用户期望位置总曼哈顿距离最小的无冲突坐标方案。

5. **Win11 原生毛玻璃与高 DPI 渲染管线（[drawing.cpp](src/drawing.cpp)）**
   - 清单声明 `PerMonitorV2` 感知，每个显示器独立按实际 DPI 缩放绘制；任务栏小组件使用 `WS_EX_LAYERED` + 32bpp 预乘 Alpha DIB（`UpdateLayeredWindow`）实现全透明像素级融合，悬浮卡与设置窗口通过 `DwmSetWindowAttribute`（`DWMSBT_TRANSIENTWINDOW` / 圆角 / 深色标题栏）与 `SetWindowCompositionAttribute` 优雅降级呈现毛玻璃质感。

---

## 目录结构

```text
.
├── assets/                     # 应用图标与嵌入式品牌 PNG 资源（编译进 exe RCDATA）
│   ├── app.ico
│   ├── icon_agy.png
│   ├── icon_codex_dark.png
│   ├── icon_codex_light.png
│   └── icon_deepseek.png
├── docs/images/                # 项目说明文档运行截图
├── scripts/
│   └── build.ps1               # MSYS2 UCRT64 一键静态编译脚本
└── src/
    ├── main.cpp                # 程序入口、单实例互斥锁、命令行参数与内置自测套件
    ├── core.hpp / core.cpp     # 数据模型、Settings JSON 序列化、多显示器/全屏/开机自启
    ├── providers.hpp / .cpp    # Antigravity (agy CLI / StatusLine) & Codex (JSON-RPC)
    ├── deepseek.hpp / .cpp     # DeepSeek WinHTTP 客户端、WinCred 托管、LevelDB 只读解析
    ├── history_notify.hpp/.cpp # 历史采样持久化、独立窗口通知引擎、Win11 通知中心投递
    ├── taskbar_uia.hpp / .cpp  # UI Automation 任务栏控件探测与无重叠布局求解
    ├── drawing.hpp / .cpp      # DWM 毛玻璃、GDI+ 7 种任务栏样式与悬浮详情卡绘制
    ├── app.hpp / .cpp          # 任务栏嵌入层、悬浮卡控制器、托盘菜单与多线程协调
    ├── settings_window.hpp/.cpp# 8 标签页原生毛玻璃设置窗口与交互式趋势图绘制
    ├── app.manifest            # PerMonitorV2 DPI 感知与 Common-Controls v6 清单
    ├── app.rc                  # 图标、版本信息与内嵌 PNG 资源定义
    └── vendor/
        ├── json.hpp            # nlohmann/json 单头文件 JSON 库
        └── LICENSE-json.txt
```

---

## 编译与运行

### 环境要求

- **操作系统**：Windows 11 x64（兼容 Windows 10 x64，毛玻璃效果自动降级）
- **编译工具链**：[MSYS2](https://www.msys2.org/) UCRT64 环境下的 `g++` 与 `windres`（默认路径 `C:\msys64\ucrt64\bin\`）

### 一键编译

在 PowerShell 中运行构建脚本即可生成静态链接的单文件程序 `artifacts\AIQuotaBar.exe`：

```powershell
# Release 构建（默认 -Os -s 体积优化并去除符号）
.\scripts\build.ps1

# Debug 构建（保留调试符号 -O0 -g）
.\scripts\build.ps1 -DebugBuild

# 自定义编译器路径
.\scripts\build.ps1 -Compiler 'D:\msys64\ucrt64\bin\g++.exe' -Windres 'D:\msys64\ucrt64\bin\windres.exe'
```

### 运行内置单元测试

项目内置核心逻辑自测套件（覆盖 AGY/Codex 解析、最少激活保护、独立通知状态机与重置卡预警、UIA 三组件无重叠布局）：

```powershell
.\artifacts\AIQuotaBar.exe --self-test
Get-Content .\artifacts\self-test.log
```

---

## 命令行参数与数据路径

### 支持的启动参数

| 参数 | 说明 |
| :--- | :--- |
| `--mock` | 使用内置模拟数据启动（包含 AGY、Codex、DeepSeek 与趋势图示例数据），便于外观调试与无账号预览 |
| `--settings` | 启动后直接打开设置窗口（若程序已在运行，二次启动也会自动唤醒已有实例的设置窗口） |
| `--self-test` | 运行内置单元测试并将结果写入可执行文件同目录下的 `self-test.log` 后退出 |

### 本地数据与便携卸载

- **配置与历史数据目录**：`%LOCALAPPDATA%\AIQuotaBar\`
  - `settings.json`：外观、布局坐标、通知与各平台配置
  - `quota-history.json`：分账号、分周期的本地消耗趋势采样（原子临时文件替换写入）
  - `live-state.json` / `statusline-bridge.cmd`：可选的 Antigravity StatusLine 实时桥接文件
- **敏感凭证存储**：DeepSeek `userToken` 保存在 Windows 凭据管理器（目标名 `AIQuotaBar.DeepSeek.PlatformToken`）。
- **一键清理卸载**：可在「设置 → 高级」中点击便携卸载，自动清除开机自启项、StatusLine Hook、凭据管理器条目与本地数据目录。

---

## 第三方依赖

- [nlohmann/json](https://github.com/nlohmann/json)（MIT License，源码见 [src/vendor/LICENSE-json.txt](src/vendor/LICENSE-json.txt)）
- 其余全部基于 Windows 原生系统库（`gdiplus`、`dwmapi`、`comctl32`、`uiautomation`、`winhttp`、`credui` 等）构建。
