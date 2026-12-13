#include "settings_internal.hpp"

namespace aqb {

using namespace settings_ui;

void SettingsWindow::renderProvidersPage(Graphics &g, float cx, float cw, float &y, const RectF &viewR) {
    bool dark = draft.effectiveDark();
    const auto &pal = glassPalette(dark);
    Pen divPen(pal.border, 1.f);
    // =========================================================================
    // PAGE 4: Antigravity (AGY) — Compact Card Layout (0-scroll)
    // =========================================================================
    if (page == SettingsPage::Antigravity) {
        drawPageHeader(*this, g, pal, cx, cw, y, L"Antigravity (AGY)", L"任务栏精简显示 Gemini 5h/7d，悬浮卡展示 Gemini + Claude 四条额度、AI Credits 与 7 日统计。");

        auto drawCompactCheck = [&](int id, RectF r, bool on, const std::wstring &title, const std::wstring &sub) {
            Color bg = on ? Color(dark ? 44 : 28, pal.accent.GetR(), pal.accent.GetG(), pal.accent.GetB())
                          : (hoverId == id ? pal.hover : (dark ? Color(145, 22, 25, 33) : Color(235, 244, 247, 252)));
            Color bd = on ? Color(dark ? 150 : 185, pal.accent.GetR(), pal.accent.GetG(), pal.accent.GetB()) : pal.border;
            drawPanel(g, r, pxf(8), bg, bd);
            RectF chk(r.X + pxf(10), r.Y + (r.Height - pxf(16)) * 0.5f, pxf(16), pxf(16));
            if (on) {
                fillRound(g, chk, pxf(4), pal.accent);
                drawUiText(g, L"✓", chk, pxf(11), dark ? Color(255, 10, 18, 30) : Color(255, 255, 255, 255), true, true);
            } else {
                drawPanel(g, chk, pxf(4), Color(0, 0, 0, 0), pal.muted);
            }
            drawUiText(g, title, RectF(chk.GetRight() + pxf(8), r.Y + pxf(6), r.GetRight() - chk.GetRight() - pxf(14), pxf(17)),
                       pxf(12), on ? pal.ink : pal.secondary, on, false);
            drawUiText(g, sub, RectF(chk.GetRight() + pxf(8), r.Y + pxf(24), r.GetRight() - chk.GetRight() - pxf(14), pxf(14)),
                       pxf(10.2), pal.muted, false, false);
            addHit(*this, id, r, 1, viewR);
        };

        auto drawInlineDrop = [&](int id, float x0, float y0, float w0, const std::wstring &lbl, const std::wstring &val) {
            drawUiText(g, lbl, RectF(x0, y0, pxf(54), pxf(24)), pxf(11.2), pal.muted, false, false);
            RectF br(x0 + pxf(56), y0, std::max(pxf(60), w0 - pxf(56)), pxf(24));
            drawPanel(g, br, pxf(5), hoverId == id ? pal.active : pal.hover, pal.border);
            drawUiText(g, val, RectF(br.X + pxf(8), br.Y, br.Width - pxf(20), br.Height), pxf(11.2), pal.ink, false, false);
            drawUiText(g, L"▾", RectF(br.GetRight() - pxf(16), br.Y, pxf(12), br.Height), pxf(10), pal.secondary, false, true);
            addHit(*this, id, br, 2, viewR);
        };

        // Top Enable Card
        RectF enCard(cx, y, cw, pxf(48));
        drawPanel(g, enCard, pxf(10), pal.card, pal.border);
        drawUiText(g, L"启用 Antigravity 额度监控", RectF(enCard.X + pxf(14), enCard.Y + pxf(6), enCard.Width - pxf(76), pxf(18)), pxf(13), pal.ink, true, false);
        drawUiText(g, L"与悬浮卡顶部 AGY 开关同步（四项不可全关）。", RectF(enCard.X + pxf(14), enCard.Y + pxf(26), enCard.Width - pxf(76), pxf(15)), pxf(11), pal.muted, false, false);
        RectF enSw(enCard.GetRight() - pxf(54), enCard.Y + (enCard.Height - pxf(22)) * 0.5f, pxf(42), pxf(22));
        drawSwitch(g, enSw, draft.agyEnabled, pal.accent, dark);
        addHit(*this, IdAgyEnable, enSw, 1, viewR);
        y = enCard.GetBottom() + pxf(10);

        // Card 1: Display Content (2x2 Check-Chips + Compact Dropdown Row)
        RectF dispCard(cx, y, cw, pxf(176));
        drawPanel(g, dispCard, pxf(10), pal.card, pal.border);
        drawUiText(g, L"显示内容", RectF(dispCard.X + pxf(14), dispCard.Y + pxf(9), dispCard.Width * 0.4f, pxf(18)), pxf(12.5), pal.ink, true, false);
        drawUiText(g, L"勾选任务栏与悬浮卡要展示的模块", RectF(dispCard.X + dispCard.Width * 0.45f, dispCard.Y + pxf(10), dispCard.Width * 0.55f - pxf(14), pxf(16)), pxf(10.8), pal.muted, false, false, true);

        float cg = pxf(8);
        float c2w = (dispCard.Width - pxf(28) - cg) * 0.5f;
        float ch = pxf(44);
        float cy1 = dispCard.Y + pxf(34);
        float cy2 = cy1 + ch + pxf(8);
        drawCompactCheck(IdAgy5h, RectF(dispCard.X + pxf(14), cy1, c2w, ch), draft.agyShow5h, L"任务栏 5h 额度", L"Gemini 5 小时窗口");
        drawCompactCheck(IdAgy7d, RectF(dispCard.X + pxf(14) + c2w + cg, cy1, c2w, ch), draft.agyShow7d, L"任务栏 7d 额度", L"Gemini 每周窗口");
        drawCompactCheck(IdAgyCredits, RectF(dispCard.X + pxf(14), cy2, c2w, ch), draft.agyShowCredits, L"浮窗 AI Credits", L"悬浮卡右上角展示余额");
        drawCompactCheck(IdAgyShowStats, RectF(dispCard.X + pxf(14) + c2w + cg, cy2, c2w, ch), draft.agyShowStats, L"浮窗 7 日数据统计", L"关闭后停止后台日志扫描");

        float barY = cy2 + ch + pxf(10);
        g.DrawLine(&divPen, dispCard.X + pxf(14), barY, dispCard.GetRight() - pxf(14), barY);
        float dY = barY + pxf(8);
        float dGap = pxf(10);
        float dW = (dispCard.Width - pxf(28) - dGap * 2.f) / 3.f;
        std::wstring planVal = draft.agyPlanBadge == "auto" ? L"自动检测"
                             : (draft.agyPlanBadge == "none" ? L"隐藏" : wide(draft.agyPlanBadge));
        drawInlineDrop(IdAgyFollow, dispCard.X + pxf(14), dY, dW, L"显示时机", draft.agyFollowApp ? L"跟随 AGY" : L"始终常驻");
        drawInlineDrop(IdAgyStatsMetric, dispCard.X + pxf(14) + dW + dGap, dY, dW, L"浮窗指标", draft.agyStatsMetric == "pct" ? L"周额度 %" : L"Token 用量");
        drawInlineDrop(IdAgyPlan, dispCard.X + pxf(14) + (dW + dGap) * 2.f, dY, dW, L"订阅徽章", planVal);
        y = dispCard.GetBottom() + pxf(10);

        // Card 2: CLI Path & Refresh
        RectF cliCard(cx, y, cw, pxf(114));
        drawPanel(g, cliCard, pxf(10), pal.card, pal.border);
        drawUiText(g, L"CLI 路径与刷新", RectF(cliCard.X + pxf(14), cliCard.Y + pxf(9), cliCard.Width * 0.45f, pxf(18)), pxf(12.5), pal.ink, true, false);
        drawUiText(g, L"复用本机 Antigravity 官方登录态", RectF(cliCard.X + cliCard.Width * 0.45f, cliCard.Y + pxf(10), cliCard.Width * 0.55f - pxf(14), pxf(16)), pxf(10.8), pal.muted, false, false, true);

        auto detected = findAgyBinary(draft.agyPath);
        std::wstring pathSub = detected.empty() ? L"未检测到 agy.exe，点击右侧一键安装" : detected.wstring();
        float pY = cliCard.Y + pxf(33);
        drawUiText(g, L"Antigravity CLI (agy.exe)", RectF(cliCard.X + pxf(14), pY, cliCard.Width - pxf(200), pxf(16)), pxf(11.8), pal.ink, false, false);
        drawUiText(g, pathSub, RectF(cliCard.X + pxf(14), pY + pxf(17), cliCard.Width - pxf(200), pxf(15)), pxf(10.5), pal.muted, false, false);
        RectF instBtn(cliCard.GetRight() - pxf(102), pY + pxf(4), pxf(88), pxf(24));
        RectF brwBtn(instBtn.X - pxf(72), pY + pxf(4), pxf(66), pxf(24));
        drawPanel(g, brwBtn, pxf(5), hoverId == IdAgyBrowse ? pal.active : pal.hover, pal.border);
        drawUiText(g, L"浏览...", brwBtn, pxf(11.2), pal.ink, false, true);
        addHit(*this, IdAgyBrowse, brwBtn, 0, viewR);
        drawPanel(g, instBtn, pxf(5), hoverId == IdAgyInstall ? pal.active : pal.hover, pal.border);
        drawUiText(g, L"一键安装 agy", instBtn, pxf(11.2), pal.ink, false, true);
        addHit(*this, IdAgyInstall, instBtn, 0, viewR);

        float rY = pY + pxf(39);
        g.DrawLine(&divPen, cliCard.X + pxf(14), rY, cliCard.GetRight() - pxf(14), rY);
        drawInlineDrop(IdAgyInterval, cliCard.X + pxf(14), rY + pxf(9), pxf(166), L"刷新间隔", std::to_wstring(draft.agyInterval) + L" 秒");
        RectF slSw(cliCard.GetRight() - pxf(52), rY + pxf(12), pxf(38), pxf(19));
        drawSwitch(g, slSw, draft.agyUseStatusLine, pal.accent, dark);
        drawUiText(g, L"agy StatusLine 实时联动", RectF(cliCard.X + pxf(200), rY + pxf(9), slSw.X - cliCard.X - pxf(208), pxf(24)),
                   pxf(11.5), pal.secondary, false, false, true);
        addHit(*this, IdAgyStatusLine, RectF(cliCard.X + pxf(200), rY + pxf(6), cliCard.GetRight() - cliCard.X - pxf(200), pxf(30)), 1, viewR);
        y = cliCard.GetBottom() + pxf(10);
    }

    // =========================================================================
    // PAGE 5: Codex (CDX) — Compact Card Layout (0-scroll)
    // =========================================================================
    else if (page == SettingsPage::Codex) {
        drawPageHeader(*this, g, pal, cx, cw, y, L"Codex (CDX)", L"自动复用本机 Codex 桌面端自带的 codex.exe，支持切号热同步、重置卡监控与 7 日统计。");

        auto drawCompactCheck = [&](int id, RectF r, bool on, const std::wstring &title, const std::wstring &sub) {
            Color bg = on ? Color(dark ? 44 : 28, pal.accent.GetR(), pal.accent.GetG(), pal.accent.GetB())
                          : (hoverId == id ? pal.hover : (dark ? Color(145, 22, 25, 33) : Color(235, 244, 247, 252)));
            Color bd = on ? Color(dark ? 150 : 185, pal.accent.GetR(), pal.accent.GetG(), pal.accent.GetB()) : pal.border;
            drawPanel(g, r, pxf(8), bg, bd);
            RectF chk(r.X + pxf(10), r.Y + (r.Height - pxf(16)) * 0.5f, pxf(16), pxf(16));
            if (on) {
                fillRound(g, chk, pxf(4), pal.accent);
                drawUiText(g, L"✓", chk, pxf(11), dark ? Color(255, 10, 18, 30) : Color(255, 255, 255, 255), true, true);
            } else {
                drawPanel(g, chk, pxf(4), Color(0, 0, 0, 0), pal.muted);
            }
            drawUiText(g, title, RectF(chk.GetRight() + pxf(8), r.Y + pxf(6), r.GetRight() - chk.GetRight() - pxf(14), pxf(17)),
                       pxf(12), on ? pal.ink : pal.secondary, on, false);
            drawUiText(g, sub, RectF(chk.GetRight() + pxf(8), r.Y + pxf(24), r.GetRight() - chk.GetRight() - pxf(14), pxf(14)),
                       pxf(10.2), pal.muted, false, false);
            addHit(*this, id, r, 1, viewR);
        };

        auto drawInlineDrop = [&](int id, float x0, float y0, float w0, const std::wstring &lbl, const std::wstring &val) {
            drawUiText(g, lbl, RectF(x0, y0, pxf(54), pxf(24)), pxf(11.2), pal.muted, false, false);
            RectF br(x0 + pxf(56), y0, std::max(pxf(60), w0 - pxf(56)), pxf(24));
            drawPanel(g, br, pxf(5), hoverId == id ? pal.active : pal.hover, pal.border);
            drawUiText(g, val, RectF(br.X + pxf(8), br.Y, br.Width - pxf(20), br.Height), pxf(11.2), pal.ink, false, false);
            drawUiText(g, L"▾", RectF(br.GetRight() - pxf(16), br.Y, pxf(12), br.Height), pxf(10), pal.secondary, false, true);
            addHit(*this, id, br, 2, viewR);
        };

        // Top Enable Card
        RectF enCard(cx, y, cw, pxf(48));
        drawPanel(g, enCard, pxf(10), pal.card, pal.border);
        drawUiText(g, L"启用 Codex 额度监控", RectF(enCard.X + pxf(14), enCard.Y + pxf(6), enCard.Width - pxf(76), pxf(18)), pxf(13), pal.ink, true, false);
        drawUiText(g, L"与悬浮卡顶部 CDX 开关同步（关闭后停用后台进程）。", RectF(enCard.X + pxf(14), enCard.Y + pxf(26), enCard.Width - pxf(76), pxf(15)), pxf(11), pal.muted, false, false);
        RectF enSw(enCard.GetRight() - pxf(54), enCard.Y + (enCard.Height - pxf(22)) * 0.5f, pxf(42), pxf(22));
        drawSwitch(g, enSw, draft.cdxEnabled, pal.accent, dark);
        addHit(*this, IdCdxEnable, enSw, 1, viewR);
        y = enCard.GetBottom() + pxf(10);

        // Card 1: Display Content (2x2 Check-Chips + Auto Plan Button + Compact Dropdown Row)
        RectF dispCard(cx, y, cw, pxf(176));
        drawPanel(g, dispCard, pxf(10), pal.card, pal.border);
        drawUiText(g, L"显示内容", RectF(dispCard.X + pxf(14), dispCard.Y + pxf(9), dispCard.Width * 0.4f, pxf(18)), pxf(12.5), pal.ink, true, false);
        RectF planBtn(dispCard.GetRight() - pxf(112), dispCard.Y + pxf(7), pxf(98), pxf(21));
        drawPanel(g, planBtn, pxf(5), hoverId == IdCdxPlanDef ? pal.active : pal.hover, pal.border);
        drawUiText(g, L"按套餐自动选择", planBtn, pxf(10.8), pal.secondary, false, true);
        addHit(*this, IdCdxPlanDef, planBtn, 0, viewR);

        float cg = pxf(8);
        float c2w = (dispCard.Width - pxf(28) - cg) * 0.5f;
        float ch = pxf(44);
        float cy1 = dispCard.Y + pxf(34);
        float cy2 = cy1 + ch + pxf(8);
        drawCompactCheck(IdCdx5h, RectF(dispCard.X + pxf(14), cy1, c2w, ch), draft.cdxHourVisible(app->cdx), L"任务栏 5h 额度", L"Plus 默认开 / Pro 默认关");
        drawCompactCheck(IdCdx7d, RectF(dispCard.X + pxf(14) + c2w + cg, cy1, c2w, ch), draft.cdxWeekVisible(app->cdx), L"任务栏 7d 额度", L"每周窗口独立开关");
        drawCompactCheck(IdCdxResetCards, RectF(dispCard.X + pxf(14), cy2, c2w, ch), draft.cdxShowResetCards, L"浮窗重置卡", L"展示可用张数与最近过期");
        drawCompactCheck(IdCdxShowStats, RectF(dispCard.X + pxf(14) + c2w + cg, cy2, c2w, ch), draft.cdxShowStats, L"浮窗 7 日数据统计", L"关闭后停止 sessions 扫描");

        float barY = cy2 + ch + pxf(10);
        g.DrawLine(&divPen, dispCard.X + pxf(14), barY, dispCard.GetRight() - pxf(14), barY);
        float dY = barY + pxf(8);
        float dW = (dispCard.Width - pxf(28) - pxf(12)) * 0.5f;
        drawInlineDrop(IdCdxFollow, dispCard.X + pxf(14), dY, dW, L"显示时机", draft.cdxFollowApp ? L"跟随 ChatGPT / Codex" : L"始终常驻显示");
        drawInlineDrop(IdCdxStatsMetric, dispCard.X + pxf(14) + dW + pxf(12), dY, dW, L"浮窗指标", draft.cdxStatsMetric == "pct" ? L"周额度 %" : L"Token 用量");
        y = dispCard.GetBottom() + pxf(10);

        // Card 2: CLI Path & Refresh
        RectF cliCard(cx, y, cw, pxf(114));
        drawPanel(g, cliCard, pxf(10), pal.card, pal.border);
        drawUiText(g, L"CLI 路径与刷新", RectF(cliCard.X + pxf(14), cliCard.Y + pxf(9), cliCard.Width * 0.45f, pxf(18)), pxf(12.5), pal.ink, true, false);
        drawUiText(g, L"同时监听 rateLimits/updated 实时事件", RectF(cliCard.X + cliCard.Width * 0.42f, cliCard.Y + pxf(10), cliCard.Width * 0.58f - pxf(14), pxf(16)), pxf(10.8), pal.muted, false, false, true);

        auto detectedC = findCodexBinary(draft.cdxPath);
        std::wstring cSub = detectedC.empty() ? L"未检测到 codex.exe，请手动指定" : detectedC.wstring();
        float pY = cliCard.Y + pxf(33);
        drawUiText(g, L"Codex CLI (codex.exe)", RectF(cliCard.X + pxf(14), pY, cliCard.Width - pxf(110), pxf(16)), pxf(11.8), pal.ink, false, false);
        drawUiText(g, cSub, RectF(cliCard.X + pxf(14), pY + pxf(17), cliCard.Width - pxf(110), pxf(15)), pxf(10.5), pal.muted, false, false);
        RectF brwBtn(cliCard.GetRight() - pxf(80), pY + pxf(4), pxf(66), pxf(24));
        drawPanel(g, brwBtn, pxf(5), hoverId == IdCdxBrowse ? pal.active : pal.hover, pal.border);
        drawUiText(g, L"浏览...", brwBtn, pxf(11.2), pal.ink, false, true);
        addHit(*this, IdCdxBrowse, brwBtn, 0, viewR);

        float rY = pY + pxf(39);
        g.DrawLine(&divPen, cliCard.X + pxf(14), rY, cliCard.GetRight() - pxf(14), rY);
        drawInlineDrop(IdCdxInterval, cliCard.X + pxf(14), rY + pxf(9), pxf(166), L"刷新间隔", std::to_wstring(draft.cdxInterval) + L" 秒");
        y = cliCard.GetBottom() + pxf(10);
    }

    // =========================================================================
    // PAGE 6: MiniMax (M Plan) — Compact Card Layout (0-scroll)
    // =========================================================================
    else if (page == SettingsPage::MiniMax) {
        mmxApiKeyRect = {};
        drawPageHeader(*this, g, pal, cx, cw, y, L"MiniMax", L"支持国内站 / 国际站实时 5h 与 7d 额度与本地 7 日消耗统计。");

        auto drawCompactCheck = [&](int id, RectF r, bool on, const std::wstring &title, const std::wstring &sub) {
            Color bg = on ? Color(dark ? 44 : 28, pal.accent.GetR(), pal.accent.GetG(), pal.accent.GetB())
                          : (hoverId == id ? pal.hover : (dark ? Color(145, 22, 25, 33) : Color(235, 244, 247, 252)));
            Color bd = on ? Color(dark ? 150 : 185, pal.accent.GetR(), pal.accent.GetG(), pal.accent.GetB()) : pal.border;
            drawPanel(g, r, pxf(8), bg, bd);
            RectF chk(r.X + pxf(10), r.Y + (r.Height - pxf(16)) * 0.5f, pxf(16), pxf(16));
            if (on) {
                fillRound(g, chk, pxf(4), pal.accent);
                drawUiText(g, L"✓", chk, pxf(11), dark ? Color(255, 10, 18, 30) : Color(255, 255, 255, 255), true, true);
            } else {
                drawPanel(g, chk, pxf(4), Color(0, 0, 0, 0), pal.muted);
            }
            drawUiText(g, title, RectF(chk.GetRight() + pxf(8), r.Y + pxf(6), r.GetRight() - chk.GetRight() - pxf(14), pxf(17)),
                       pxf(12), on ? pal.ink : pal.secondary, on, false);
            drawUiText(g, sub, RectF(chk.GetRight() + pxf(8), r.Y + pxf(24), r.GetRight() - chk.GetRight() - pxf(14), pxf(14)),
                       pxf(10.2), pal.muted, false, false);
            addHit(*this, id, r, 1, viewR);
        };

        auto drawInlineDrop = [&](int id, float x0, float y0, float w0, const std::wstring &lbl, const std::wstring &val) {
            drawUiText(g, lbl, RectF(x0, y0, pxf(54), pxf(24)), pxf(11.2), pal.muted, false, false);
            RectF br(x0 + pxf(56), y0, std::max(pxf(60), w0 - pxf(56)), pxf(24));
            drawPanel(g, br, pxf(5), hoverId == id ? pal.active : pal.hover, pal.border);
            drawUiText(g, val, RectF(br.X + pxf(8), br.Y, br.Width - pxf(20), br.Height), pxf(11.2), pal.ink, false, false);
            drawUiText(g, L"▾", RectF(br.GetRight() - pxf(16), br.Y, pxf(12), br.Height), pxf(10), pal.secondary, false, true);
            addHit(*this, id, br, 2, viewR);
        };

        // Top Enable Card
        RectF enCard(cx, y, cw, pxf(46));
        drawPanel(g, enCard, pxf(10), pal.card, pal.border);
        drawUiText(g, L"启用 MiniMax 监控", RectF(enCard.X + pxf(14), enCard.Y + pxf(5), enCard.Width - pxf(76), pxf(18)), pxf(13), pal.ink, true, false);
        drawUiText(g, L"与悬浮卡顶部 MMX 开关同步；关闭后完全停止后台请求。", RectF(enCard.X + pxf(14), enCard.Y + pxf(24), enCard.Width - pxf(76), pxf(15)), pxf(11), pal.muted, false, false);
        RectF enSw(enCard.GetRight() - pxf(54), enCard.Y + (enCard.Height - pxf(22)) * 0.5f, pxf(42), pxf(22));
        drawSwitch(g, enSw, draft.mmxEnabled, pal.accent, dark);
        addHit(*this, IdMmxEnable, enSw, 1, viewR);
        y = enCard.GetBottom() + pxf(10);

        // Card 1: Display & Site (3 Check-Chips + 3 Inline Dropdowns)
        RectF dispCard(cx, y, cw, pxf(126));
        drawPanel(g, dispCard, pxf(10), pal.card, pal.border);
        drawUiText(g, L"显示与站点", RectF(dispCard.X + pxf(14), dispCard.Y + pxf(9), dispCard.Width * 0.4f, pxf(18)), pxf(12.5), pal.ink, true, false);
        drawUiText(g, L"Scale 套餐自动仅展示每周额度", RectF(dispCard.X + dispCard.Width * 0.45f, dispCard.Y + pxf(10), dispCard.Width * 0.55f - pxf(14), pxf(16)), pxf(10.8), pal.muted, false, false, true);

        float cg = pxf(8);
        float c3w = (dispCard.Width - pxf(28) - cg * 2.f) / 3.f;
        float ch = pxf(42);
        float cy1 = dispCard.Y + pxf(33);
        drawCompactCheck(IdMmx5h, RectF(dispCard.X + pxf(14), cy1, c3w, ch), draft.mmxShow5h, L"任务栏 5h 额度", L"5 小时滚动窗口");
        drawCompactCheck(IdMmx7d, RectF(dispCard.X + pxf(14) + c3w + cg, cy1, c3w, ch), draft.mmxShow7d, L"任务栏 7d 额度", L"每周窗口独立开关");
        drawCompactCheck(IdMmxShowStats, RectF(dispCard.X + pxf(14) + (c3w + cg) * 2.f, cy1, c3w, ch), draft.mmxShowStats, L"浮窗 7 日额度统计", L"本地采样记录消耗");

        float barY = cy1 + ch + pxf(10);
        g.DrawLine(&divPen, dispCard.X + pxf(14), barY, dispCard.GetRight() - pxf(14), barY);
        float dY = barY + pxf(8);
        float dGap = pxf(10);
        float dW = (dispCard.Width - pxf(28) - dGap * 2.f) / 3.f;
        std::wstring mmxPlanVal = draft.mmxPlanBadge == "auto" ? L"自动检测"
                                : (draft.mmxPlanBadge == "none" ? L"隐藏" : wide(draft.mmxPlanBadge));
        drawInlineDrop(IdMmxRegion, dispCard.X + pxf(14), dY, dW, L"服务站点", draft.mmxRegion == "global" ? L"国际站" : L"国内站");
        drawInlineDrop(IdMmxPlan, dispCard.X + pxf(14) + dW + dGap, dY, dW, L"订阅徽章", mmxPlanVal);
        drawInlineDrop(IdMmxInterval, dispCard.X + pxf(14) + (dW + dGap) * 2.f, dY, dW, L"刷新间隔", std::to_wstring(draft.mmxInterval / 60) + L" 分钟");
        y = dispCard.GetBottom() + pxf(10);

        // Card 2: M Plan API Key (Single Clean Credential)
        RectF credCard(cx, y, cw, pxf(98));
        drawPanel(g, credCard, pxf(10), pal.card, pal.border);
        std::wstring mStat = !mmxStatus.empty() ? mmxStatus
            : (minimaxApiKey().empty() ? L"请填入 M Plan 订阅 Key 并点击「保存并测试」"
                                       : L"已安全加密保存于 Windows 凭据管理器");
        drawUiText(g, L"M Plan 订阅 Key", RectF(credCard.X + pxf(14), credCard.Y + pxf(9), pxf(118), pxf(18)), pxf(12.5), pal.ink, true, false);
        drawUiText(g, mStat, RectF(credCard.X + pxf(130), credCard.Y + pxf(10), credCard.Width - pxf(238), pxf(16)),
                   pxf(10.5), !mmxStatus.empty() ? pal.accent : pal.muted, !mmxStatus.empty(), false, true);
        RectF testBtn(credCard.GetRight() - pxf(102), credCard.Y + pxf(7), pxf(88), pxf(22));
        drawPanel(g, testBtn, pxf(5), hoverId == IdMmxTest ? pal.active : pal.hover, pal.border);
        drawUiText(g, mmxTestBusy ? L"测试中..." : L"保存并测试", testBtn, pxf(11), pal.ink, true, true);
        addHit(*this, IdMmxTest, testBtn, 0, viewR);

        float r1Y = credCard.Y + pxf(36);
        drawUiText(g, L"订阅 API Key（sk-cp-...，用于实时 5h / 7d 额度，官方长期有效）",
                   RectF(credCard.X + pxf(14), r1Y, credCard.Width - pxf(28), pxf(15)), pxf(11), pal.secondary, false, false);
        float ed1Y = r1Y + pxf(18);
        float btnW = pxf(74);
        mmxApiKeyRect = {LONG(credCard.X + pxf(14)), LONG(ed1Y), LONG(credCard.GetRight() - pxf(14) - btnW - pxf(8)), LONG(ed1Y + pxf(26))};
        RectF clrApi(credCard.GetRight() - pxf(14) - btnW, ed1Y, btnW, pxf(26));
        drawPanel(g, clrApi, pxf(5), hoverId == IdMmxClearApi ? pal.active : pal.hover, pal.border);
        drawUiText(g, clearMmxApiKey ? L"将清除" : L"清除 Key", clrApi, pxf(11), clearMmxApiKey ? pal.warn : pal.ink, false, true);
        addHit(*this, IdMmxClearApi, clrApi, 0, viewR);
        y = credCard.GetBottom() + pxf(10);
    }

    // =========================================================================
    // PAGE 7: DeepSeek (DSH)
    // =========================================================================
    else if (page == SettingsPage::DeepSeek) {
        drawPageHeader(*this, g, pal, cx, cw, y, L"DeepSeek (DSH)", L"显示账户余额、北京时间当日消费、近 7 日柱图及新版模型（deepseek-v4-pro / flash）明细。");
        drawToggleRow(*this, g, pal, dark, viewR, cx, cw, y, IdDshEnable, L"启用 DeepSeek (DSH) 监控", L"与悬浮卡顶部 DSH 开关同步，支持合体或独立拖动。", draft.dshEnabled);
        drawDropdownRow(*this, g, pal, viewR, cx, cw, y, IdDshFollow, L"显示时机", L"默认始终常驻，也可仅随 Harness 运行显示。",
                        draft.dshFollowHarness ? L"仅随 Harness 运行显示" : L"始终常驻显示");

        std::wstring credState = !tokenStatus.empty() ? tokenStatus
                                 : (deepSeekCredential().empty() ? L"当前未保存凭证；可点击右侧从 Edge/Chrome 一键获取"
                                                                 : L"已安全保存于 Windows 凭据管理器（输入框留空即保留）");
        drawActionRow(*this, g, pal, dark, viewR, cx, cw, y, IdDshAcquire, L"平台登录凭证（userToken）", credState, tokenBusy ? L"正在获取..." : L"一键获取凭证");
        // Space reserved for native password EDIT box + Clear button on the right
        RectF clrCred(cx + cw - pxf(96), y + pxf(2), pxf(96), pxf(28));
        drawPanel(g, clrCred, pxf(6), hoverId == IdDshClearCred ? pal.active : pal.hover, pal.border);
        drawUiText(g, clearDshCred ? L"将清除凭证" : L"清除凭证", clrCred, pxf(12), clearDshCred ? pal.warn : pal.ink, false, true);
        addHit(*this, IdDshClearCred, clrCred, 0, viewR);
        y += pxf(42);

        drawDropdownRow(*this, g, pal, viewR, cx, cw, y, IdDshInterval, L"DeepSeek 刷新间隔", L"账单按北京时间（UTC+8）零点切日。", std::to_wstring(draft.dshInterval / 60) + L" 分钟");
    }

    // =========================================================================
    // PAGE 8: MiMo
    // =========================================================================
    else if (page == SettingsPage::MiMo) {
        drawPageHeader(*this, g, pal, cx, cw, y, L"MiMo", L"通过小米开放平台官方财务接口实时展示可用余额、今日消费、近 7 日柱图及模型明细。");
        drawToggleRow(*this, g, pal, dark, viewR, cx, cw, y, IdMimoEnable, L"启用 MiMo 余额监控", L"与悬浮卡顶部 MiMo 开关同步；关闭后完全停止后台请求（0 唤醒）。", draft.mimoEnabled);

        std::wstring mState = !mimoStatus.empty() ? mimoStatus
                              : (mimoCredential().empty() ? L"当前未保存 API Key；请在下方输入 sk-... 并点击保存测试"
                                                          : L"已安全保存于 Windows 凭据管理器（输入框留空即保留）");
        drawActionRow(*this, g, pal, dark, viewR, cx, cw, y, IdMimoTest, L"MiMo 开放平台 API Key（sk-...）", mState, mimoTestBusy ? L"正在测试..." : L"保存并测试");
        // Space reserved for native password EDIT box + Clear button on the right
        RectF clrMimo(cx + cw - pxf(96), y + pxf(2), pxf(96), pxf(28));
        drawPanel(g, clrMimo, pxf(6), hoverId == IdMimoClearCred ? pal.active : pal.hover, pal.border);
        drawUiText(g, clearMimoCred ? L"将清除 Key" : L"清除 Key", clrMimo, pxf(12), clearMimoCred ? pal.warn : pal.ink, false, true);
        addHit(*this, IdMimoClearCred, clrMimo, 0, viewR);
        y += pxf(42);

        drawDropdownRow(*this, g, pal, viewR, cx, cw, y, IdMimoInterval, L"MiMo 刷新间隔", L"仅调用官方财务查询接口（零推理 Token 消耗），按 UTC 自然日聚合当日消费。", std::to_wstring(draft.mimoInterval / 60) + L" 分钟");
    }


}

bool SettingsWindow::handleProvidersClick(int id, POINT menuPt) {
    switch (id) {
        case IdAgyEnable:
            if (draft.canToggleOff(BarKind::Agy) || !draft.agyEnabled) { draft.agyEnabled = !draft.agyEnabled; render(); }
            break;
        case IdAgyFollow: {
            int c = showChoiceMenu(window, menuPt, {L"始终常驻显示", L"跟随 Antigravity 运行"}, draft.agyFollowApp ? 1 : 0);
            if (c >= 0) { draft.agyFollowApp = (c == 1); render(); }
            break;
        }
        case IdAgy5h: draft.agyShow5h = !draft.agyShow5h; render(); break;
        case IdAgy7d: draft.agyShow7d = !draft.agyShow7d; render(); break;
        case IdAgyCredits: draft.agyShowCredits = !draft.agyShowCredits; render(); break;
        case IdAgyShowStats: draft.agyShowStats = !draft.agyShowStats; render(); break;
        case IdAgyStatsMetric: {
            int c = showChoiceMenu(window, menuPt, {L"Token 用量", L"周额度消耗 %"}, draft.agyStatsMetric == "pct" ? 1 : 0);
            if (c >= 0) { draft.agyStatsMetric = (c == 1) ? "pct" : "tokens"; render(); }
            break;
        }
        case IdAgyPlan: {
            static const std::vector<std::string> vals{"Plus", "Pro", "Ultra", "Free", "auto", "none"};
            static const std::vector<std::wstring> lbls{L"Plus", L"Pro", L"Ultra", L"Free", L"自动检测", L"隐藏徽章"};
            int cur = 1;
            for (size_t i = 0; i < vals.size(); ++i) if (vals[i] == draft.agyPlanBadge) cur = int(i);
            int c = showChoiceMenu(window, menuPt, lbls, cur);
            if (c >= 0) { draft.agyPlanBadge = vals[c]; render(); }
            break;
        }
        case IdAgyBrowse: if (browseExe(draft.agyPath, L"选择 Antigravity CLI (agy.exe)")) render(); break;
        case IdAgyInstall: launchAgyOfficialInstaller(window); break;
        case IdAgyStatusLine: draft.agyUseStatusLine = !draft.agyUseStatusLine; render(); break;
        case IdAgyInterval: {
            int cur = 1;
            std::vector<std::wstring> opts;
            for (int i = 0; i < 5; ++i) {
                if (RefreshIntervals[i] == draft.agyInterval) cur = i;
                opts.push_back(std::to_wstring(RefreshIntervals[i]) + L" 秒");
            }
            int c = showChoiceMenu(window, menuPt, opts, cur);
            if (c >= 0) { draft.agyInterval = RefreshIntervals[c]; render(); }
            break;
        }

        case IdCdxEnable:
            if (draft.canToggleOff(BarKind::Codex) || !draft.cdxEnabled) { draft.cdxEnabled = !draft.cdxEnabled; render(); }
            break;
        case IdCdxFollow: {
            int c = showChoiceMenu(window, menuPt, {L"始终常驻显示", L"跟随 ChatGPT / Codex 运行"}, draft.cdxFollowApp ? 1 : 0);
            if (c >= 0) { draft.cdxFollowApp = (c == 1); render(); }
            break;
        }
        case IdCdx5h: draft.cdxShow5h = !draft.cdxHourVisible(app->cdx); render(); break;
        case IdCdx7d: draft.cdxShow7d = !draft.cdxWeekVisible(app->cdx); render(); break;
        case IdCdxPlanDef: draft.cdxShow5h.reset(); draft.cdxShow7d.reset(); render(); break;
        case IdCdxResetCards: draft.cdxShowResetCards = !draft.cdxShowResetCards; render(); break;
        case IdCdxShowStats: draft.cdxShowStats = !draft.cdxShowStats; render(); break;
        case IdCdxStatsMetric: {
            int c = showChoiceMenu(window, menuPt, {L"Token 用量", L"周额度消耗 %"}, draft.cdxStatsMetric == "pct" ? 1 : 0);
            if (c >= 0) { draft.cdxStatsMetric = (c == 1) ? "pct" : "tokens"; render(); }
            break;
        }
        case IdCdxBrowse: if (browseExe(draft.cdxPath, L"选择 Codex CLI (codex.exe)")) render(); break;
        case IdCdxInterval: {
            int cur = 1;
            std::vector<std::wstring> opts;
            for (int i = 0; i < 5; ++i) {
                if (RefreshIntervals[i] == draft.cdxInterval) cur = i;
                opts.push_back(std::to_wstring(RefreshIntervals[i]) + L" 秒");
            }
            int c = showChoiceMenu(window, menuPt, opts, cur);
            if (c >= 0) { draft.cdxInterval = RefreshIntervals[c]; render(); }
            break;
        }

        case IdMmxEnable:
            if (draft.canToggleOff(BarKind::MiniMax) || !draft.mmxEnabled) { draft.mmxEnabled = !draft.mmxEnabled; render(); }
            break;
        case IdMmx5h: draft.mmxShow5h = !draft.mmxShow5h; render(); break;
        case IdMmx7d: draft.mmxShow7d = !draft.mmxShow7d; render(); break;
        case IdMmxShowStats: draft.mmxShowStats = !draft.mmxShowStats; render(); break;
        case IdMmxRegion: {
            int c = showChoiceMenu(window, menuPt, {L"国内站 (minimax.cn)", L"国际站 (minimax.io)"}, draft.mmxRegion == "global" ? 1 : 0);
            if (c >= 0) { draft.mmxRegion = (c == 1) ? "global" : "cn"; render(); }
            break;
        }
        case IdMmxInterval: {
            int cur = 0;
            std::vector<std::wstring> opts = {L"1 分钟", L"2 分钟", L"5 分钟"};
            for (int i = 0; i < 3; ++i) if (DeepSeekIntervals[i] == draft.mmxInterval) cur = i;
            int c = showChoiceMenu(window, menuPt, opts, cur);
            if (c >= 0) { draft.mmxInterval = DeepSeekIntervals[c]; render(); }
            break;
        }
        case IdMmxTest: startMiniMaxTest(); break;
        case IdMmxPlan: {
            static const std::vector<std::string> vals{"Go", "Explore", "Build", "Scale", "auto", "none"};
            static const std::vector<std::wstring> lbls{L"Go", L"Explore", L"Build", L"Scale", L"自动检测", L"隐藏徽章"};
            int cur = 0;
            for (size_t i = 0; i < vals.size(); ++i) if (vals[i] == draft.mmxPlanBadge) cur = int(i);
            int c = showChoiceMenu(window, menuPt, lbls, cur);
            if (c >= 0) { draft.mmxPlanBadge = vals[c]; render(); }
            break;
        }
        case IdMmxClearApi: clearMmxApiKey = !clearMmxApiKey; render(); break;

        case IdDshEnable:
            if (draft.canToggleOff(BarKind::DeepSeek) || !draft.dshEnabled) { draft.dshEnabled = !draft.dshEnabled; render(); }
            break;
        case IdDshFollow: {
            int c = showChoiceMenu(window, menuPt, {L"始终常驻显示", L"仅随 Harness 运行显示"}, draft.dshFollowHarness ? 1 : 0);
            if (c >= 0) { draft.dshFollowHarness = (c == 1); render(); }
            break;
        }
        case IdDshIcon: draft.dshShowIcon = !draft.dshShowIcon; render(); break;
        case IdDshAcquire: startBrowserTokenFetch(); break;
        case IdDshClearCred: clearDshCred = !clearDshCred; render(); break;
        case IdDshInterval: {
            int cur = 0;
            std::vector<std::wstring> opts = {L"1 分钟", L"2 分钟", L"5 分钟"};
            for (int i = 0; i < 3; ++i) if (DeepSeekIntervals[i] == draft.dshInterval) cur = i;
            int c = showChoiceMenu(window, menuPt, opts, cur);
            if (c >= 0) { draft.dshInterval = DeepSeekIntervals[c]; render(); }
            break;
        }

        case IdMimoEnable:
            if (draft.canToggleOff(BarKind::MiMo) || !draft.mimoEnabled) { draft.mimoEnabled = !draft.mimoEnabled; render(); }
            break;
        case IdMimoIcon: draft.mimoShowIcon = !draft.mimoShowIcon; render(); break;
        case IdMimoTest: startMiMoKeyTest(); break;
        case IdMimoClearCred: clearMimoCred = !clearMimoCred; render(); break;
        case IdMimoInterval: {
            int cur = 0;
            std::vector<std::wstring> opts = {L"1 分钟", L"2 分钟", L"5 分钟"};
            for (int i = 0; i < 3; ++i) if (DeepSeekIntervals[i] == draft.mimoInterval) cur = i;
            int c = showChoiceMenu(window, menuPt, opts, cur);
            if (c >= 0) { draft.mimoInterval = DeepSeekIntervals[c]; render(); }
            break;
        }

        default: return false;
    }
    return true;
}

void SettingsWindow::startBrowserTokenFetch() {
    if (tokenBusy) return;
    // Cancel + join any previous worker BEFORE resetting the flag (see stopAsyncTests()).
    tokenStop = true;
    if (tokenThread.joinable()) tokenThread.join();
    tokenStop = false;
    tokenBusy = true;
    tokenStatus = L"正在读取 Edge / Chrome DeepSeek 登录凭证...";
    render();
    HWND hwnd = window;
    tokenThread = std::thread([this, hwnd]() {
        auto *res = new BrowserTokenResult(acquireDefaultBrowserDeepSeekToken(hwnd, tokenStop));
        if (!PostMessageW(hwnd, MsgTokenDone, 0, reinterpret_cast<LPARAM>(res))) delete res;
    });
}

void SettingsWindow::startMiMoKeyTest() {
    if (mimoTestBusy) return;
    std::string candidate;
    if (mimoKeyEdit) candidate = normalizeMiMoCredential(readEditTextUtf8(mimoKeyEdit));
    if (candidate.empty()) candidate = mimoCredential();
    if (candidate.empty()) {
        mimoStatus = L"请先在下方输入框粘贴 sk-... API Key";
        render();
        return;
    }
    // Cancel + join any previous worker BEFORE resetting the flag.
    mimoTestStop = true;
    if (mimoTestThread.joinable()) mimoTestThread.join();
    mimoTestStop = false;
    mimoTestBusy = true;
    mimoStatus = L"正在连接 api.xiaomimimo.com 验证余额...";
    render();
    HWND hwnd = window;
    mimoTestThread = std::thread([this, hwnd, candidate]() {
        auto st = readMiMo(candidate, mimoTestStop);
        auto *res = new std::pair<std::string, MiMoState>(candidate, std::move(st));
        if (!PostMessageW(hwnd, MsgMiMoTestDone, 0, reinterpret_cast<LPARAM>(res))) delete res;
    });
}

void SettingsWindow::startMiniMaxTest() {
    if (mmxTestBusy) return;
    std::string candKey;
    if (mmxApiKeyEdit) candKey = normalizeMiniMaxCredential(readEditTextUtf8(mmxApiKeyEdit));
    if (candKey.empty() && !clearMmxApiKey) candKey = minimaxApiKey();
    if (candKey.empty()) {
        mmxStatus = L"请先在下方输入框粘贴 M Plan 订阅 Key";
        render();
        return;
    }
    // Cancel + join any previous worker BEFORE resetting the flag.
    mmxTestStop = true;
    if (mmxTestThread.joinable()) mmxTestThread.join();
    mmxTestStop = false;
    mmxTestBusy = true;
    std::string reg = draft.mmxRegion;
    mmxStatus = (reg == "global") ? L"正在连接 api.minimax.io 验证额度..." : L"正在连接 api.minimaxi.com 验证额度...";
    render();
    HWND hwnd = window;
    mmxTestThread = std::thread([this, hwnd, candKey, reg]() {
        auto st = readMiniMax(candKey, reg, mmxTestStop);
        auto *res = new MiniMaxTestResult{candKey, std::move(st)};
        if (!PostMessageW(hwnd, MsgMiniMaxTestDone, 0, reinterpret_cast<LPARAM>(res))) delete res;
    });
}


} // namespace aqb
