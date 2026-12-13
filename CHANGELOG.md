# Changelog

本项目版本更新记录（采用 `vMAJOR.MINOR` 版本号，每个正式版本均对应一个 Git Tag）。

## [v1.4] - 2026-12-13

### Changed
- **设置窗口模块化拆分与强类型枚举统一**：
  - 将原 `settings_window.cpp`（3,000+ 行）拆分为 `settings_window.cpp`（窗口宿主、`layoutPage()` 与事件分发）、`settings_general.cpp`（外观 / 常规 / 通知 / 高级）、`settings_stats.hpp/.cpp`（纯数据聚合 `buildStatsView()` 与统计视图）及 `settings_providers.cpp`（5 平台配置页），共享原语抽至 `settings_internal.hpp`。
  - 在 `core.hpp` 新增 `enum class Platform`、`enum class StatsScope` 与 `enum class SettingsPage`，替换原分散的 3 套平台数字索引。
  - 将 MiMo 30 日用量/账单 JSON 解析抽为纯函数 `parseMiMo30UsageDailyJson()` 与 `parseMiMo30BillingDailyJson()`，统一 7 日与 30 日账单不重复累加规则。
  - `buildStatsView()` 增加短数组（`<7` / `<30`）安全截断与 `selectedDay` 钳位，以及总览视图跨币种（如 USD + CNY）分列展示保护。
- **版本号与文档同步**：统一更新 `AppVersion`、`User-Agent`、`app.rc`、`app.manifest`（`1.4.0.0`）、`README.md` 与 `CHANGELOG.md` 至 `v1.4`。

### Added
- **补齐核心自测盲区（`--self-test`）**：
  - 新增 MiniMax 固定样本 `resetsAt` 稳定性、`±90s` 抖动容错、同周期低额度防重与真实跨周期重置单次通知测试。
  - 新增 MiMo 7 日与 30 日同日 `usage + billing` 口径一致性测试。
  - 新增统计页短数组越界保护与跨币种边界测试。

---

## [v1.3] - 2026-12-11

### Added
- **接入 MiniMax（稀宇科技）M Plan 额度监控**：
  - 支持国内站（`minimaxi.com`）与国际站（`minimax.io`）双区域，通过官方 `M Plan` API Key 实时读取 `5h` 滚动窗口与 `7d` 周额度余量、套餐档位（Go / Explore / Build / Scale 等）及重置倒计时。
  - API Key 加密托管于 Windows 凭据管理器，任务栏升级为「五合一」自由合并 / 独立拆分形态，支持 5 模块自定义排序（旧版 4 模块配置自动迁移将 MiniMax 插入 Codex 之后）。
  - 支持 MiniMax 5h/7d 独立低额度预警、重置通知与 `LocalUsageTracker` 7/30 日额度消耗统计。
- **内置自测扩展至 58 项**：新增 6 项单元测试覆盖 MiniMax `remains` JSON 解析、`M Plan` 字段解析、`LocalUsageTracker` 额度追踪、品牌低额度通知及旧版 `moduleOrder` 自动迁移。

### Changed
- 统一更新版本号为 `v1.3`（`core.hpp`、`app.rc`）。

---

## [v1.2] - 2026-12-08

### Added
- **「外观」设置页常驻吸顶实时预览 + 3 分组子标签重构**：
  - 顶部新增常驻固定实时预览坞，调参过程中即时呈现任务栏变化；新增 **「模拟低额度预警」** 与「▶ 预览动画」按钮，可一键预演低额度琥珀黄与 `¥0.00` 警告红效果。
  - 拆分为 **「布局与排序」**（横向 4 卡片 `← / →` 实时模块排序）、**「样式与配色」**（7 种样式升级为可点击即时对比的胶囊按钮组 + 独立配色）与 **「显示细节」** 三个清晰子标签。
- **「通知」设置页 3 分组子标签重构**：拆分为 **「预警阈值」**、**「重置与重置卡」**、**「勿扰模式」** 三个子标签，免去长列表滚动，配置更直观。
- **锁屏解锁 & 网络变更自动延迟刷新**：链接 `wtsapi32` 与 `iphlpapi`，监听 Windows 锁屏解锁（`WTS_SESSION_UNLOCK`，2 秒延迟刷新）及网络接口变更/恢复（`NotifyIpInterfaceChange`，3 秒延迟刷新）。
- **系统托盘实时摘要 Tooltip**：悬停系统托盘图标即可查看四平台最新额度与余额摘要（`AGY 5h/7d · CDX 5h/7d` + `DS / MiMo 余额`），随后台更新自动同步。

### Changed
- **像素级字形视觉居中对齐**：任务栏紧凑数字与中文标签引入实际字形墨迹边界计算（`glyphInkCenterY`），消除中英文与数字在不同 DPI 下的基线偏置。
- 统一更新版本号为 `v1.2`（`core.hpp`、`app.rc`、`app.manifest` 与 HTTP User-Agent）。

---

## [v1.1] - 2026-12-08

### Added
- **任务栏与悬浮卡自定义模块排序**：在「外观」设置页支持使用 `↑ / ↓` 按钮自由调整 Antigravity / Codex / DeepSeek / 小米 MiMo 四个模块的排列顺序（支持一键恢复默认），同步生效于合并模式任务栏条与悬浮详情卡。
- **「数据统计」全局「总览」跨平台对比视图**：新增「总览」标签页，支持在近 7 天 / 30 天维度下切换 **API 花费对比（DeepSeek + MiMo）** 与 **Token 消耗对比（Antigravity + Codex）**，一目了然掌握多平台总开销与占比。
- **四平台独立自定义预警阈值 + 联动变色**：
  - 将 Antigravity 与 Codex 的低额度预警升级为 4 项完全独立可配的百分比阈值（AGY 5h / 7d、Codex 5h / 7d，`1%–99%`，附带快捷预设按钮），并与 DeepSeek / MiMo 余额预警一起联动任务栏数字预警变色。
- **通知免打扰模式（Do Not Disturb）**：
  - 支持 **全屏应用自动静音** 与 **夜间勿扰时段**（支持跨午夜时段，如 `23:00–08:00`）。
  - 支持 **余额归零（`¥0.00`）紧急穿透**，免打扰期间仍可放行账户余额耗尽提醒，避免 API 调用意外中断。
- **内置自测扩展至 52 项**：新增 11 项单元测试覆盖模块排序校验、AGY/Codex 自定义百分比阈值、全屏/跨零点免打扰及 `¥0.00` 穿透逻辑。

### Changed
- 统一更新版本号为 `v1.1`（`core.hpp`、`app.rc`、`app.manifest` 与 HTTP User-Agent）。

---

## [v1.0] - 2026-12-08

### Added
- **接入小米 MiMo 平台监测**：支持官方财务 OpenAPI（`api.xiaomimimo.com`），实时获取总可用余额 / 现金余额 / 赠金余额、今日消费、近 7 天 / 30 天每日账单柱状图及分模型/插件缓存命中明细；API Key 加密托管于 Windows 凭据管理器，任务栏升级为「四合一」自由合并/拆分形态。
- **全新「数据统计」中心（7 天 / 30 天）**：
  - 支持 Antigravity、Codex、DeepSeek、MiMo 四平台统一查看近 7 天 / 30 天柱状图，点击任意日期柱子即可下钻查看当日分模型明细。
  - Antigravity 离线增量解析 `~/.gemini/antigravity/brain/*/transcript.jsonl`（零网络请求），统计 Gemini / Claude 分组 Token 消耗（新输入 / 缓存命中 / 输出 / 轮次）。
  - Codex 离线增量解析 `~/.codex/sessions` JSONL，支持精确去重与 `rate_limits` 时间线周/5h 额度消耗回溯。
  - 引入周期低水位线（Low-Watermark）算法避免接口 ±0.5% 抖动重复计入，并支持从历史 `quota-history.json` 自动回填。
- **悬浮详情卡增强**：AGY / Codex / DeepSeek / MiMo 均支持在悬浮卡内直接展开 7 日柱状图、切换 Token / 额度% 视图、点击单日柱子查看模型明细与滚轮滚动。
- **DeepSeek 7 日 / 30 日历史消费分析**：新增近 7 天与 30 天按日成本汇总及分日模型明细。
- **DeepSeek / MiMo 余额预警通知**：新增自定义人民币余额预警阈值（默认 `¥5.00`）与余额耗尽（`¥0.00`）紧急通知，支持专属品牌图标 Toast，充值后自动解除锁定重新布防。
- **零弹窗 `--statusline-sink` 接收模式**：以纯原生 GUI 进程替代 `cmd` / `powershell` 桥接脚本接收 Antigravity StatusLine 数据流，消除后台终端闪现。
- **内置自测扩展至 41 项**：覆盖 MiMo OpenAPI 解析、AGY/Codex 本地日志解析、低水位线防抖、DeepSeek 30 日解析及余额预警防骚扰状态机。

### Changed
- 设置中心升级为 9 标签页（外观、常规、通知、数据统计、Antigravity、Codex、DeepSeek、MiMo、高级），统一更新版本号为 `v1.0`。
- 优化任务栏悬停与动画定时器按需启停策略，进一步降低空闲 CPU 占用。

### Fixed
- 修复任务栏部分紧凑样式在 `100%` 满额时的文字截断问题（新增 `drawTightNumber` 自适应紧凑数字渲染）。

---

## [v0.1] - 2026-12-07

### Added
- 首个公开版本：原生 C++17 / Win32 Windows 11 任务栏 AI 额度监控条。
- 支持 Antigravity（Gemini / Claude 5h & 7d + AI Credits）、OpenAI Codex（5h & 7d + 重置卡）与 DeepSeek（余额 / 当日消费 / Token 明细）三合一实时监控。
- 内置 7 种任务栏视觉样式、深浅色 DWM Acrylic 悬浮详情卡、UIA 智能避让任务栏图标与多显示器坐标持久化。
- 支持独立单模型/单窗口 Windows 11 系统通知与一键只读提取 Edge / Chrome DeepSeek 登录态。
- 支持全屏自动隐藏（过滤常见截图工具与桌面壳层窗口）及系统休眠唤醒静默恢复。
