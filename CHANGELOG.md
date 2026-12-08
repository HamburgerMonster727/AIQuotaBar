# Changelog

本项目版本更新记录（采用 `vMAJOR.MINOR` 版本号，每个正式版本均对应一个 Git Tag）。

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
