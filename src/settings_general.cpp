#include "settings_internal.hpp"

namespace aqb {

using namespace settings_ui;

void SettingsWindow::renderGeneralPage(Graphics &g, float cx, float cw, float &y, const RectF &outerViewR, int W, int H) {
    bool dark = draft.effectiveDark();
    const auto &pal = glassPalette(dark);
    Pen divPen(pal.border, 1.f);
    float topBarH = pxf(36);
    float footH = pxf(56);
    RectF viewR = outerViewR;
    (void)W;
    // =========================================================================
    // PAGE 0: 外观 (Appearance: Sticky Top Live Preview + 3 Sub-Tabs)
    // =========================================================================
    if (page == SettingsPage::Appearance) {
        // Pinned fixed top area (does NOT scroll with sub-tab content)
        y = topBarH + pxf(8);
        float headerY = y;
        drawPageHeader(*this, g, pal, cx, cw, y, L"外观", L"上方实时预览常驻固定，切换下方分组调参即刻可见效果。");
        // Theme dropdown top-right
        std::wstring themeLbl = draft.themeMode == "dark" ? L"深色模式" : (draft.themeMode == "light" ? L"浅色模式" : L"跟随系统");
        RectF tr(cx + cw - pxf(116), headerY + pxf(2), pxf(116), pxf(28));
        drawPanel(g, tr, pxf(6), hoverId == IdTheme ? pal.active : pal.hover, pal.border);
        drawUiText(g, themeLbl + L"  ▾", tr, pxf(12), pal.ink, false, true);
        addHit(*this, IdTheme, tr, 2, viewR);

        // Sticky Live Preview Dock
        RectF dockBox(cx, y, cw, pxf(88));
        drawPanel(g, dockBox, pxf(10), dark ? Color(185, 16, 19, 26) : Color(230, 232, 238, 246), pal.border);
        {
            AgyState mockA = makeMockAgyState();
            CodexState mockC = makeMockCodexState();
            MiniMaxState mockMmx = makeMockMiniMaxState();
            DeepSeekState mockD;
            mockD.day = beijingDay(utcNow());
            mockD.balances = {{"CNY", int64_t((previewWarnSim ? 3.20 : 13.66) * MoneyScale)}};
            mockD.costs = {{"CNY", 0}};
            mockD.balanceAt = mockD.costAt = utcNow();
            MiMoState mockM = makeMockMiMoState();
            if (previewWarnSim) {
                if (mockA.gemini5h) mockA.gemini5h->remaining = std::max(1.0, double(draft.notifyAgyLow5hThreshold) - 4.0);
                if (mockA.gemini7d) mockA.gemini7d->remaining = 62.0;
                if (mockC.hour) mockC.hour->remaining = 0.0;
                if (mockC.week) mockC.week->remaining = std::max(1.0, double(draft.notifyCdxLow7dThreshold) - 2.0);
                if (mockMmx.hour) mockMmx.hour->remaining = std::max(1.0, double(draft.notifyMmxLow5hThreshold) - 3.0);
                if (mockMmx.week) mockMmx.week->remaining = 74.0;
                mockM.totalAvailable = 0;
            }
            SlotAnim pAnim;
            if (animPreviewStart >= 0) pAnim.restartAll(animPreviewStart);
            int64_t nowMs = int64_t(GetTickCount64());
            auto ml = measureBarWidget(BarKind::Merged, draft, mockA, mockC, mockMmx, mockD, mockM, dpi, px(44));
            Surface ps(ml.width, ml.height);
            paintBarWidget(ps, BarKind::Merged, draft, mockA, mockC, mockMmx, mockD, mockM, pAnim, nowMs, dpi, false, true);
            RectF stageR(dockBox.X + pxf(10), dockBox.Y + pxf(6), dockBox.Width - pxf(20), pxf(48));
            float drawW = std::min(float(ml.width), stageR.Width);
            float drawH = float(ml.height) * (drawW / float(ml.width));
            if (drawH > stageR.Height) { drawW *= (stageR.Height / drawH); drawH = stageR.Height; }
            g.DrawImage(ps.bitmap.get(), RectF(stageR.X + (stageR.Width - drawW) * 0.5f,
                                               stageR.Y + (stageR.Height - drawH) * 0.5f, drawW, drawH));
        }
        // Preview Dock Footer Bar
        float footY = dockBox.GetBottom() - pxf(28);
        g.DrawLine(&divPen, dockBox.X + pxf(10), footY, dockBox.GetRight() - pxf(10), footY);
        drawUiText(g, previewWarnSim ? L"已开启低额度 / 归零预警模拟（对照通知阈值）" : L"模拟数据实时预览（常驻吸顶）",
                   RectF(dockBox.X + pxf(12), footY + pxf(3), dockBox.Width - pxf(210), pxf(22)),
                   pxf(10.8), previewWarnSim ? pal.warn : pal.muted, previewWarnSim, false);

        RectF animBtn(dockBox.GetRight() - pxf(92), footY + pxf(4), pxf(82), pxf(20));
        drawPanel(g, animBtn, pxf(5), hoverId == IdPreviewAnim ? pal.active : pal.hover, pal.border);
        drawUiText(g, L"▶ 预览动画", animBtn, pxf(10.8), pal.ink, false, true);
        addHit(*this, IdPreviewAnim, animBtn, 0, viewR);

        RectF warnSimBtn(animBtn.X - pxf(106), footY + pxf(4), pxf(100), pxf(20));
        Color wsFill = previewWarnSim ? Color(dark ? 60 : 220, 245, 158, 11)
                                      : (hoverId == IdPreviewWarnSim ? pal.active : pal.hover);
        Color wsEdge = previewWarnSim ? Color(255, 251, 191, 36) : pal.border;
        Color wsTxt = previewWarnSim ? (dark ? Color(255, 253, 224, 71) : Color(255, 255, 255, 255)) : pal.secondary;
        drawPanel(g, warnSimBtn, pxf(5), wsFill, wsEdge);
        drawUiText(g, L"模拟低额度预警", warnSimBtn, pxf(10.8), wsTxt, previewWarnSim, true);
        addHit(*this, IdPreviewWarnSim, warnSimBtn, 0, viewR);
        y = dockBox.GetBottom() + pxf(10);

        // 3 Sub-Tabs
        static const wchar_t *kSubTabs[3] = {L"布局与排序", L"样式与配色", L"显示细节"};
        float stGap = pxf(6);
        float stW = (cw - stGap * 2.f) / 3.f;
        for (int i = 0; i < 3; ++i) {
            RectF sr(cx + float(i) * (stW + stGap), y, stW, pxf(28));
            bool sel = (appearSubTab == i);
            Color sf = sel ? Color(dark ? 65 : 225, pal.accent.GetR(), pal.accent.GetG(), pal.accent.GetB())
                           : (hoverId == IdAppSubTabBase + i ? pal.hover : pal.card);
            Color st = sel ? (dark ? pal.ink : Color(255, 255, 255, 255)) : pal.secondary;
            drawPanel(g, sr, pxf(7), sf, sel ? pal.accent : pal.border);
            drawUiText(g, kSubTabs[i], sr, pxf(12), st, sel, true);
            addHit(*this, IdAppSubTabBase + i, sr, 0, viewR);
        }
        y += pxf(36);

        // Switch clip to scrollable sub-tab viewport below sticky dock
        float bodyTop = y;
        viewR = RectF(viewR.X, bodyTop, viewR.Width, std::max(1.f, float(H) - footH - bodyTop));
        g.SetClip(viewR);
        y = bodyTop + pxf(2) - float(scrollY);

        if (appearSubTab == 0) {
            // SUB-TAB 0: 布局与排序
            drawDropdownRow(*this, g, pal, viewR, cx, cw, y, IdCombo, L"任务栏组合形态", L"与悬浮卡「拆分 / 合并」按钮双向同步。",
                            draft.merged ? L"合并为一条" : L"拆分为独立条（可互换）");

            if (draft.merged) {
                RectF ordBox(cx, y + pxf(4), cw, pxf(88));
                drawPanel(g, ordBox, pxf(9), pal.card, pal.border);
                drawUiText(g, L"任务栏模块排序（点 ← → 实时重排上方预览）",
                           RectF(ordBox.X + pxf(12), ordBox.Y + pxf(7), ordBox.Width - pxf(104), pxf(18)),
                           pxf(11.5), pal.secondary, false, false);
                RectF resetOrdBtn(ordBox.GetRight() - pxf(78), ordBox.Y + pxf(6), pxf(68), pxf(20));
                drawPanel(g, resetOrdBtn, pxf(5), hoverId == IdOrderReset ? pal.active : pal.hover, pal.border);
                drawUiText(g, L"恢复默认", resetOrdBtn, pxf(10.8), pal.secondary, false, true);
                addHit(*this, IdOrderReset, resetOrdBtn, 0, viewR);

                draft.sanitizeModuleOrder();
                float cGap = pxf(6);
                float chipW = (ordBox.Width - pxf(24) - cGap * 4.f) / 5.f;
                float chipY = ordBox.Y + pxf(31);
                float chipH = pxf(48);
                for (int i = 0; i < 5; ++i) {
                    const std::string &id = draft.moduleOrder[size_t(i)];
                    RectF cr3(ordBox.X + pxf(12) + float(i) * (chipW + cGap), chipY, chipW, chipH);
                    drawPanel(g, cr3, pxf(7), dark ? Color(145, 22, 25, 33) : Color(235, 244, 247, 252), pal.border);

                    RectF icR(cr3.X + pxf(6), cr3.Y + pxf(6), pxf(13), pxf(13));
                    std::wstring shortName;
                    bool mEn = true;
                    if (id == "agy") { drawAgyGlyph(g, icR, draft.agyEnabled, !dark); shortName = L"AGY"; mEn = draft.agyEnabled; }
                    else if (id == "cdx") { drawCodexGlyph(g, icR, draft.cdxEnabled, !dark); shortName = L"Codex"; mEn = draft.cdxEnabled; }
                    else if (id == "mmx") { drawMiniMaxGlyph(g, icR, draft.mmxEnabled, !dark); shortName = L"MiniMax"; mEn = draft.mmxEnabled; }
                    else if (id == "dsh") { drawDeepSeekGlyph(g, icR, draft.dshEnabled, !dark); shortName = L"DeepSeek"; mEn = draft.dshEnabled; }
                    else { drawMiMoGlyph(g, icR, draft.mimoEnabled, !dark); shortName = L"MiMo"; mEn = draft.mimoEnabled; }

                    drawUiText(g, shortName, RectF(icR.GetRight() + pxf(5), cr3.Y + pxf(4), cr3.Width - pxf(25), pxf(18)),
                               pxf(11.0), mEn ? pal.ink : pal.muted, mEn, false);

                    float bw = (cr3.Width - pxf(16)) * 0.5f;
                    RectF leftBtn(cr3.X + pxf(6), cr3.Y + pxf(24), bw, pxf(19));
                    RectF rightBtn(leftBtn.GetRight() + pxf(4), cr3.Y + pxf(24), bw, pxf(19));
                    bool canL = (i > 0), canR = (i < 4);
                    drawPanel(g, leftBtn, pxf(4), canL && hoverId == IdOrderUpBase + i ? pal.active : pal.hover, pal.border);
                    drawUiText(g, L"←", leftBtn, pxf(11), canL ? pal.ink : pal.muted, canL, true);
                    if (canL) addHit(*this, IdOrderUpBase + i, leftBtn, 0, viewR);
                    drawPanel(g, rightBtn, pxf(4), canR && hoverId == IdOrderDownBase + i ? pal.active : pal.hover, pal.border);
                    drawUiText(g, L"→", rightBtn, pxf(11), canR ? pal.ink : pal.muted, canR, true);
                    if (canR) addHit(*this, IdOrderDownBase + i, rightBtn, 0, viewR);
                }
                y = ordBox.GetBottom() + pxf(8);
            }

            drawSliderRow(*this, g, pal, dark, viewR, cx, cw, y, IdScaleSlider, L"任务栏显示大小", L"60% – 140% 缩放，过大时自动适配 Win11 任务栏高度。",
                          (draft.scale - 0.6) / 0.8, std::to_wstring(int(std::lround(draft.scale * 100))) + L"%");
            drawSliderRow(*this, g, pal, dark, viewR, cx, cw, y, IdFlyoutScaleSlider, L"悬浮毛玻璃窗口大小", L"70% – 140% 等比缩放悬浮详情卡（文字、进度条与按钮同步缩放）。",
                          (draft.flyoutScale - 0.7) / 0.7, std::to_wstring(int(std::lround(draft.flyoutScale * 100))) + L"%");
        } else if (appearSubTab == 1) {
            // SUB-TAB 1: 样式与配色
            y += pxf(6);
            drawUiText(g, L"任务栏额度样式（点击胶囊即时对比 7 种样式）", RectF(cx, y, cw, pxf(18)), pxf(12.5), pal.ink, false, false);
            y += pxf(24);
            static const wchar_t *kShortStyle[7] = {L"双刻度", L"双仪表", L"细线", L"双徽标", L"纯数字", L"圆框数字", L"侧边数字"};
            float spx = cx;
            int curStyleIdx = draft.styleIndex();
            for (int i = 0; i < 7; ++i) {
                float pw = pxf(i >= 5 ? 68 : 56);
                if (spx + pw > cx + cw + 1.f) { spx = cx; y += pxf(30); }
                RectF sr(spx, y, pw, pxf(24));
                bool sel = (i == curStyleIdx);
                Color sf = sel ? Color(dark ? 65 : 225, pal.accent.GetR(), pal.accent.GetG(), pal.accent.GetB())
                               : (hoverId == IdStylePillBase + i ? pal.hover : pal.card);
                Color st = sel ? (dark ? pal.ink : Color(255, 255, 255, 255)) : pal.secondary;
                drawPanel(g, sr, pxf(6), sf, sel ? pal.accent : pal.border);
                drawUiText(g, kShortStyle[i], sr, pxf(11.2), st, sel, true);
                addHit(*this, IdStylePillBase + i, sr, 0, viewR);
                spx += pw + pxf(6);
            }
            y += pxf(34);

            // 4 Color Pickers + Default
            g.DrawLine(&divPen, cx, y, cx + cw, y);
            y += pxf(10);
            drawUiText(g, L"进度条独立配色", RectF(cx, y, cw * 0.5f, pxf(20)), pxf(13), pal.ink, false, false);
            RectF rDef(cx + cw - pxf(76), y - pxf(1), pxf(76), pxf(22));
            drawPanel(g, rDef, pxf(5), hoverId == IdColReset ? pal.active : pal.hover, pal.border);
            drawUiText(g, L"默认颜色", rDef, pxf(11), pal.ink, false, true);
            addHit(*this, IdColReset, rDef, 0, viewR);
            y += pxf(26);
            struct CP { int id; const wchar_t *name; std::string hex; } cps[6] = {
                {IdColAgy5h, L"AGY 5h", draft.agy5hColor}, {IdColAgy7d, L"AGY 7d", draft.agy7dColor},
                {IdColCdx5h, L"CDX 5h", draft.cdx5hColor}, {IdColCdx7d, L"CDX 7d", draft.cdx7dColor},
                {IdColMmx5h, L"MMX 5h", draft.mmx5hColor}, {IdColMmx7d, L"MMX 7d", draft.mmx7dColor}
            };
            float cpx = cx;
            for (auto &cp : cps) {
                float pw = pxf(92);
                if (cpx + pw > cx + cw + 1.f) { cpx = cx; y += pxf(32); }
                RectF cr2(cpx, y, pw, pxf(26));
                drawPanel(g, cr2, pxf(6), hoverId == cp.id ? pal.active : pal.card, pal.border);
                SolidBrush dot(parseColor(cp.hex, pal.accent));
                g.FillEllipse(&dot, cr2.X + pxf(8), cr2.Y + pxf(7), pxf(12), pxf(12));
                drawUiText(g, cp.name, RectF(cr2.X + pxf(25), cr2.Y, cr2.Width - pxf(29), cr2.Height), pxf(11.5), pal.ink, false, false);
                addHit(*this, cp.id, cr2, 0, viewR);
                cpx += pxf(98);
            }
            y += pxf(36);

            drawToggleRow(*this, g, pal, dark, viewR, cx, cw, y, IdWarnColor, L"低额度 / 低余额联动预警变色", L"5h / 7d 百分比与 DS / MiMo 余额低于通知预警阈值时变琥珀黄，归零变警告红。", draft.warnColoring);
            drawSliderRow(*this, g, pal, dark, viewR, cx, cw, y, IdBgOpSlider, L"底色不透明度", L"适用于全部组件，0% 为全透明融入任务栏。",
                          draft.backgroundOpacity / 100.0, std::to_wstring(draft.backgroundOpacity) + L"%");
            drawSliderRow(*this, g, pal, dark, viewR, cx, cw, y, IdFgOpSlider, L"内容不透明度", L"调节图形与数字透明度，最低 10%。",
                          (draft.iconOpacity - 10) / 90.0, std::to_wstring(draft.iconOpacity) + L"%");
        } else {
            // SUB-TAB 2: 显示细节
            drawToggleRow(*this, g, pal, dark, viewR, cx, cw, y, IdShowIcons, L"显示官方品牌图标", L"在任务栏各段左侧显示 Antigravity、Codex、DeepSeek、MiMo 官方图标。", draft.showBrandIcons);
            drawToggleRow(*this, g, pal, dark, viewR, cx, cw, y, IdLetters, L"仪表中间显示 H 和 W", L"双仪表样式中显示 H（5 小时）与 W（每周）。", draft.letters);
            drawToggleRow(*this, g, pal, dark, viewR, cx, cw, y, IdShowRemaining, L"在图标上展示余量", L"关闭后保持完整纯色图形；按样式分别保存。", draft.pref().remaining);
            drawToggleRow(*this, g, pal, dark, viewR, cx, cw, y, IdShowPercent, L"显示百分号", L"关闭后仅显示数字，更省任务栏宽度；按样式分别保存。", draft.pref().percent);
            drawToggleRow(*this, g, pal, dark, viewR, cx, cw, y, IdAnimate, L"启动与额度重置动画", L"图形渐满与数字过渡动画。", draft.pref().animate);
        }
    }


    // =========================================================================
    // PAGE 1: 常规 (General)
    // =========================================================================
    else if (page == SettingsPage::General) {
        drawPageHeader(*this, g, pal, cx, cw, y, L"常规", L"管理显示屏幕、开机自启、悬浮卡排版与任务栏图标避让。");
        std::wstring dispTxt = draft.displayMode == "all" ? L"所有屏幕" : L"仅主屏幕";
        drawDropdownRow(*this, g, pal, viewR, cx, cw, y, IdDisplayMode, L"显示屏幕", L"选择任务栏组件出现的显示器（支持多屏独立记忆落位）。", dispTxt);
        drawToggleRow(*this, g, pal, dark, viewR, cx, cw, y, IdStartup, L"随 Windows 登录启动", L"写入当前用户启动项，免管理员权限，开机自动监听。", startupDraft);
        drawDropdownRow(*this, g, pal, viewR, cx, cw, y, IdFlyoutLayout, L"悬浮卡内部排版", L"Antigravity 四条额度在悬浮毛玻璃卡中的展示方式。",
                        draft.flyoutGrid ? L"2×2 分组并排（推荐）" : L"纵向四条列表");
        drawToggleRow(*this, g, pal, dark, viewR, cx, cw, y, IdAvoidIcons, L"图标自动避让", L"通过 Win11 UI Automation 自动避开任务栏原生图标，空间不足暂时隐藏。", draft.avoidIcons);
        drawToggleRow(*this, g, pal, dark, viewR, cx, cw, y, IdHideFullscreen, L"全屏应用自动隐藏", L"全屏游戏、视频或演示时自动隐藏所在屏幕组件，退出后恢复。", draft.hideFullscreen);
    }


    // =========================================================================
    // PAGE 2: 通知 (Sticky Master Toggle + 3 Sub-Tabs)
    // =========================================================================
    else if (page == SettingsPage::Notifications) {
        agy5hThreshRect = agy7dThreshRect = cdx5hThreshRect = cdx7dThreshRect = {};
        mmx5hThreshRect = mmx7dThreshRect = {};
        dshThreshRect = mimoThreshRect = {};

        // Pinned fixed top area (does NOT scroll)
        y = topBarH + pxf(8);
        float hy = y;
        drawPageHeader(*this, g, pal, cx, cw, y, L"通知", L"按「单模型 · 单窗口」独立提醒，自定义阈值同步联动任务栏数字变色。");
        RectF testBtn(cx + cw - pxf(104), hy + pxf(2), pxf(104), pxf(28));
        drawPanel(g, testBtn, pxf(6), hoverId == IdTestToast ? pal.active : pal.hover, pal.border);
        drawUiText(g, L"发送测试通知", testBtn, pxf(12), pal.ink, false, true);
        addHit(*this, IdTestToast, testBtn, 0, viewR);

        // Master Windows 11 Notifications Card
        RectF mCard(cx, y, cw, pxf(46));
        drawPanel(g, mCard, pxf(9), pal.card, pal.border);
        drawUiText(g, L"启用 Windows 11 系统通知", RectF(mCard.X + pxf(14), mCard.Y + pxf(6), mCard.Width - pxf(76), pxf(18)), pxf(13), pal.ink, true, false);
        drawUiText(g, L"总开关；关闭后不再向 Win11 通知中心发送任何提醒。",
                   RectF(mCard.X + pxf(14), mCard.Y + pxf(25), mCard.Width - pxf(76), pxf(15)), pxf(11), pal.muted, false, false);
        RectF mSw(mCard.GetRight() - pxf(54), mCard.Y + (mCard.Height - pxf(22)) * 0.5f, pxf(42), pxf(22));
        drawSwitch(g, mSw, draft.notifyEnabled, pal.accent, dark);
        addHit(*this, IdNotifyMaster, mSw, 1, viewR);
        y = mCard.GetBottom() + pxf(10);

        // 3 Sub-Tabs
        static const wchar_t *kNSubTabs[3] = {L"预警阈值", L"重置与重置卡", L"勿扰模式"};
        float stGap = pxf(6);
        float stW = (cw - stGap * 2.f) / 3.f;
        for (int i = 0; i < 3; ++i) {
            RectF sr(cx + float(i) * (stW + stGap), y, stW, pxf(28));
            bool sel = (notifySubTab == i);
            Color sf = sel ? Color(dark ? 65 : 225, pal.accent.GetR(), pal.accent.GetG(), pal.accent.GetB())
                           : (hoverId == IdNotifySubTabBase + i ? pal.hover : pal.card);
            Color st = sel ? (dark ? pal.ink : Color(255, 255, 255, 255)) : pal.secondary;
            drawPanel(g, sr, pxf(7), sf, sel ? pal.accent : pal.border);
            drawUiText(g, kNSubTabs[i], sr, pxf(12), st, sel, true);
            addHit(*this, IdNotifySubTabBase + i, sr, 0, viewR);
        }
        y += pxf(36);

        // Switch clip to scrollable body below sticky top
        float bodyTop = y;
        notifyBodyTop = int(std::ceil(bodyTop));
        viewR = RectF(viewR.X, bodyTop, viewR.Width, std::max(1.f, float(H) - footH - bodyTop));
        g.SetClip(viewR);
        y = bodyTop + pxf(2) - float(scrollY);

        if (notifySubTab == 0) {
            // SUB-TAB 0: 预警阈值 (4 platforms fit cleanly on 1 screen)
            auto drawPctThreshRow = [&](int toggleId, bool enabled, const std::wstring &lbl, int curPct,
                                        int presetBaseId, const int presets[4], Color accentCol, RECT &outEditRect) {
                RectF box(cx, y, cw, pxf(32));
                drawPanel(g, box, pxf(7), pal.card, pal.border);
                RectF sw(box.X + pxf(10), box.Y + (box.Height - pxf(16)) * 0.5f, pxf(30), pxf(16));
                drawSwitch(g, sw, enabled, accentCol, dark);
                addHit(*this, toggleId, RectF(box.X, box.Y, pxf(142), box.Height), 1, viewR);
                drawUiText(g, lbl, RectF(sw.GetRight() + pxf(8), box.Y, pxf(96), box.Height),
                           pxf(11.5), enabled ? pal.ink : pal.muted, enabled, false);

                if (enabled) {
                    float ex = box.X + pxf(148), ey = box.Y + pxf(4), ew = pxf(50), eh = pxf(24);
                    outEditRect = {LONG(ex), LONG(ey), LONG(ex + ew), LONG(ey + eh)};
                    drawUiText(g, L"%", RectF(ex + ew + pxf(4), box.Y, pxf(16), box.Height), pxf(12), pal.secondary, true, false);

                    float pw = pxf(40), pGap = pxf(5);
                    float pxRight = box.GetRight() - pxf(10);
                    for (int i = 3; i >= 0; --i) {
                        RectF pr(pxRight - pw, box.Y + pxf(4), pw, pxf(24));
                        bool active = (curPct == presets[i]);
                        Color pf = active ? Color(dark ? 65 : 220, accentCol.GetR(), accentCol.GetG(), accentCol.GetB())
                                          : (hoverId == presetBaseId + i ? pal.active : pal.hover);
                        Color pe = active ? accentCol : pal.border;
                        Color pt = active ? (dark ? pal.ink : Color(255, 255, 255, 255)) : pal.secondary;
                        drawPanel(g, pr, pxf(5), pf, pe);
                        drawUiText(g, std::to_wstring(presets[i]) + L"%", pr, pxf(11), pt, active, true);
                        addHit(*this, presetBaseId + i, pr, 0, viewR);
                        pxRight = pr.X - pGap;
                    }
                }
                y += pxf(36);
            };

            auto drawMoneyThreshRow = [&](int toggleId, bool enabled, const std::wstring &lbl, double curVal,
                                          int presetBaseId, Color accentCol, RECT &outEditRect) {
                RectF box(cx, y, cw, pxf(32));
                drawPanel(g, box, pxf(7), pal.card, pal.border);
                RectF sw(box.X + pxf(10), box.Y + (box.Height - pxf(16)) * 0.5f, pxf(30), pxf(16));
                drawSwitch(g, sw, enabled, accentCol, dark);
                addHit(*this, toggleId, RectF(box.X, box.Y, pxf(142), box.Height), 1, viewR);
                drawUiText(g, lbl, RectF(sw.GetRight() + pxf(8), box.Y, pxf(96), box.Height),
                           pxf(11.5), enabled ? pal.ink : pal.muted, enabled, false);

                if (enabled) {
                    drawUiText(g, L"¥", RectF(box.X + pxf(134), box.Y, pxf(14), box.Height), pxf(12), pal.secondary, true, false);
                    float ex = box.X + pxf(148), ey = box.Y + pxf(4), ew = pxf(56), eh = pxf(24);
                    outEditRect = {LONG(ex), LONG(ey), LONG(ex + ew), LONG(ey + eh)};

                    static const double presets[4] = {5.0, 10.0, 20.0, 50.0};
                    static const wchar_t *pLbls[4] = {L"¥5", L"¥10", L"¥20", L"¥50"};
                    float pw = pxf(40), pGap = pxf(5);
                    float pxRight = box.GetRight() - pxf(10);
                    for (int i = 3; i >= 0; --i) {
                        RectF pr(pxRight - pw, box.Y + pxf(4), pw, pxf(24));
                        bool active = std::abs(curVal - presets[i]) < 0.01;
                        Color pf = active ? Color(dark ? 65 : 220, accentCol.GetR(), accentCol.GetG(), accentCol.GetB())
                                          : (hoverId == presetBaseId + i ? pal.active : pal.hover);
                        Color pe = active ? accentCol : pal.border;
                        Color pt = active ? (dark ? pal.ink : Color(255, 255, 255, 255)) : pal.secondary;
                        drawPanel(g, pr, pxf(5), pf, pe);
                        drawUiText(g, pLbls[i], pr, pxf(11), pt, active, true);
                        addHit(*this, presetBaseId + i, pr, 0, viewR);
                        pxRight = pr.X - pGap;
                    }
                }
                y += pxf(36);
            };

            auto drawPlatHeader = [&](BarKind k, const std::wstring &title, const std::wstring &rightHint) {
                RectF ic(cx, y + pxf(2), pxf(14), pxf(14));
                if (k == BarKind::Agy) drawAgyGlyph(g, ic, true, !dark);
                else if (k == BarKind::Codex) drawCodexGlyph(g, ic, true, !dark);
                else if (k == BarKind::MiniMax) drawMiniMaxGlyph(g, ic, true, !dark);
                else if (k == BarKind::DeepSeek) drawDeepSeekGlyph(g, ic, true, !dark);
                else drawMiMoGlyph(g, ic, true, !dark);
                drawUiText(g, title, RectF(ic.GetRight() + pxf(7), y, cw * 0.6f, pxf(18)), pxf(11.8), pal.ink, true, false);
                if (!rightHint.empty()) {
                    drawUiText(g, rightHint, RectF(cx + cw * 0.55f, y, cw * 0.45f, pxf(18)), pxf(10.8), pal.muted, false, false, true);
                }
                y += pxf(21);
            };

            static const int kPresets5h[4] = {10, 20, 30, 50};
            static const int kPresets7d[4] = {5, 10, 20, 30};
            Color agyCol = dark ? Color(255, 96, 165, 250) : Color(255, 37, 99, 235);
            Color cdxCol = dark ? Color(255, 52, 211, 153) : Color(255, 5, 150, 105);
            Color mmxCol = dark ? Color(255, 244, 63, 94) : Color(255, 225, 29, 72);
            Color dshCol = dark ? Color(255, 99, 102, 241) : Color(255, 79, 70, 229);
            Color mimoCol = dark ? Color(255, 255, 105, 0) : Color(255, 234, 88, 12);

            drawPlatHeader(BarKind::Agy, L"Antigravity 低额度提醒", L"含 Gemini / Claude");
            drawPctThreshRow(IdNotifyAgy5h, draft.notifyAgyLow5h, L"5h 窗口 ≤", draft.notifyAgyLow5hThreshold,
                             IdNotifyAgy5hPresetBase, kPresets5h, agyCol, agy5hThreshRect);
            drawPctThreshRow(IdNotifyAgy7d, draft.notifyAgyLow7d, L"7d 周额度 ≤", draft.notifyAgyLow7dThreshold,
                             IdNotifyAgy7dPresetBase, kPresets7d, agyCol, agy7dThreshRect);

            y += pxf(3);
            drawPlatHeader(BarKind::Codex, L"Codex 低额度提醒", L"");
            drawPctThreshRow(IdNotifyCdx5h, draft.notifyCdxLow5h, L"5h 窗口 ≤", draft.notifyCdxLow5hThreshold,
                             IdNotifyCdx5hPresetBase, kPresets5h, cdxCol, cdx5hThreshRect);
            drawPctThreshRow(IdNotifyCdx7d, draft.notifyCdxLow7d, L"7d 周额度 ≤", draft.notifyCdxLow7dThreshold,
                             IdNotifyCdx7dPresetBase, kPresets7d, cdxCol, cdx7dThreshRect);

            y += pxf(3);
            drawPlatHeader(BarKind::MiniMax, L"MiniMax 低额度提醒", L"");
            drawPctThreshRow(IdNotifyMmx5h, draft.notifyMmxLow5h, L"5h 窗口 ≤", draft.notifyMmxLow5hThreshold,
                             IdNotifyMmx5hPresetBase, kPresets5h, mmxCol, mmx5hThreshRect);
            drawPctThreshRow(IdNotifyMmx7d, draft.notifyMmxLow7d, L"7d 周额度 ≤", draft.notifyMmxLow7dThreshold,
                             IdNotifyMmx7dPresetBase, kPresets7d, mmxCol, mmx7dThreshRect);

            y += pxf(3);
            drawPlatHeader(BarKind::DeepSeek, L"DeepSeek 余额预警", L"");
            drawMoneyThreshRow(IdNotifyDshLow, draft.notifyDshLowBalance, L"余额 ≤", draft.notifyDshLowThreshold,
                               IdNotifyDshPresetBase, dshCol, dshThreshRect);

            y += pxf(3);
            drawPlatHeader(BarKind::MiMo, L"Xiaomi MiMo 余额预警", L"");
            drawMoneyThreshRow(IdNotifyMimoLow, draft.notifyMimoLowBalance, L"余额 ≤", draft.notifyMimoLowThreshold,
                               IdNotifyMimoPresetBase, mimoCol, mimoThreshRect);
        } else if (notifySubTab == 1) {
            // SUB-TAB 1: 重置与重置卡 (2 compact check-chip cards replacing 7 verbose rows)
            auto drawCheckChip = [&](int id, RectF r, bool on, const std::wstring &title, const std::wstring &sub) {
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
                drawUiText(g, title, RectF(chk.GetRight() + pxf(8), r.Y + pxf(7), r.GetRight() - chk.GetRight() - pxf(14), pxf(17)),
                           pxf(12.2), on ? pal.ink : pal.secondary, on, false);
                drawUiText(g, sub, RectF(chk.GetRight() + pxf(8), r.Y + pxf(25), r.GetRight() - chk.GetRight() - pxf(14), pxf(14)),
                           pxf(10.2), pal.muted, false, false);
                addHit(*this, id, r, 1, viewR);
            };

            // Card 1: Quota Reset Alerts
            y += pxf(4);
            RectF c1(cx, y, cw, pxf(144));
            drawPanel(g, c1, pxf(10), pal.card, pal.border);
            drawUiText(g, L"额度到期重置提醒（5h / 7d）", RectF(c1.X + pxf(14), c1.Y + pxf(10), c1.Width * 0.6f, pxf(19)), pxf(13), pal.ink, true, false);
            drawUiText(g, L"勾选需要接收重置通知的模型", RectF(c1.X + c1.Width * 0.5f, c1.Y + pxf(11), c1.Width * 0.5f - pxf(14), pxf(17)), pxf(11), pal.muted, false, false, true);

            float chGap = pxf(6);
            float ch4W = (c1.Width - pxf(28) - chGap * 3.f) / 4.f;
            float chW = (c1.Width - pxf(28) - pxf(8) * 2.f) / 3.f;
            float chY = c1.Y + pxf(37);
            float chH = pxf(46);
            drawCheckChip(IdNotifyGemReset, RectF(c1.X + pxf(14), chY, ch4W, chH), draft.notifyGeminiReset, L"Gemini", L"5h / 7d 提醒");
            drawCheckChip(IdNotifyClaReset, RectF(c1.X + pxf(14) + ch4W + chGap, chY, ch4W, chH), draft.notifyClaudeReset, L"Claude", L"5h / 7d 提醒");
            drawCheckChip(IdNotifyCdxReset, RectF(c1.X + pxf(14) + (ch4W + chGap) * 2.f, chY, ch4W, chH), draft.notifyCodexReset, L"Codex", L"5h / 7d 提醒");
            drawCheckChip(IdNotifyMmxReset, RectF(c1.X + pxf(14) + (ch4W + chGap) * 3.f, chY, ch4W, chH), draft.notifyMmxReset, L"MiniMax", L"5h / 7d 提醒");

            float optY = c1.Y + pxf(94);
            g.DrawLine(&divPen, c1.X + pxf(14), optY, c1.GetRight() - pxf(14), optY);
            drawUiText(g, L"仅曾消耗过才发重置提醒", RectF(c1.X + pxf(14), optY + pxf(8), c1.Width - pxf(76), pxf(17)), pxf(12.2), pal.ink, false, false);
            drawUiText(g, L"满额空转周期不弹窗打扰；切号时自动静默重建基线。",
                       RectF(c1.X + pxf(14), optY + pxf(26), c1.Width - pxf(76), pxf(15)), pxf(10.8), pal.muted, false, false);
            RectF oSw(c1.GetRight() - pxf(54), optY + pxf(14), pxf(40), pxf(20));
            drawSwitch(g, oSw, draft.notifyOnlyIfUsed, pal.accent, dark);
            addHit(*this, IdNotifyOnlyUsed, oSw, 1, viewR);
            y = c1.GetBottom() + pxf(10);

            // Card 2: Codex Reset Cards
            float ch3Gap = pxf(8);
            RectF c2(cx, y, cw, pxf(92));
            drawPanel(g, c2, pxf(10), pal.card, pal.border);
            drawUiText(g, L"Codex 重置卡提醒", RectF(c2.X + pxf(14), c2.Y + pxf(9), c2.Width * 0.5f, pxf(19)), pxf(12.8), pal.ink, true, false);
            drawUiText(g, L"实时监测新增张数与到期时间", RectF(c2.X + c2.Width * 0.5f, c2.Y + pxf(10), c2.Width * 0.5f - pxf(14), pxf(17)), pxf(10.8), pal.muted, false, false, true);

            float ch2Y = c2.Y + pxf(35);
            drawCheckChip(IdNotifyCardAdd, RectF(c2.X + pxf(14), ch2Y, chW, chH), draft.notifyCardAdded, L"新增到账", L"收到 +N 张立即提醒");
            drawCheckChip(IdNotifyCardTmr, RectF(c2.X + pxf(14) + chW + ch3Gap, ch2Y, chW, chH), draft.notifyCardTomorrow, L"明天到期", L"自然日提前 1 天");
            drawCheckChip(IdNotifyCard1h, RectF(c2.X + pxf(14) + (chW + ch3Gap) * 2.f, ch2Y, chW, chH), draft.notifyCardOneHour, L"1 小时内过期", L"最后 60 分钟提醒");
            y = c2.GetBottom() + pxf(10);
        } else {
            // SUB-TAB 2: 勿扰模式
            drawToggleRow(*this, g, pal, dark, viewR, cx, cw, y, IdNotifyMuteFs, L"全屏应用时暂停通知",
                          L"检测到全屏游戏、视频或演示窗口时自动静默，不弹出打扰。", draft.notifyMuteFullscreen);
            drawToggleRow(*this, g, pal, dark, viewR, cx, cw, y, IdNotifyQuiet, L"夜间勿扰时段",
                          L"在指定整点时间段内静默通知，支持跨午夜时段（如 23:00 至 08:00）。", draft.notifyQuietEnabled);
            if (draft.notifyQuietEnabled) {
                auto fmtHr = [](int h) -> std::wstring {
                    wchar_t b[16]{};
                    swprintf_s(b, L"%02d:00", std::clamp(h, 0, 23));
                    return b;
                };
                RectF qBox(cx, y, cw, pxf(40));
                drawPanel(g, qBox, pxf(7), pal.card, pal.border);
                drawUiText(g, L"静音时段", RectF(qBox.X + pxf(12), qBox.Y, pxf(56), qBox.Height), pxf(11.5), pal.secondary, false, false);
                RectF stBtn(qBox.X + pxf(70), qBox.Y + pxf(7), pxf(64), pxf(26));
                drawPanel(g, stBtn, pxf(5), hoverId == IdNotifyQuietStart ? pal.active : pal.hover, pal.border);
                drawUiText(g, fmtHr(draft.notifyQuietStartHour) + L" ▾", stBtn, pxf(11.5), pal.ink, false, true);
                addHit(*this, IdNotifyQuietStart, stBtn, 2, viewR);

                drawUiText(g, L"至", RectF(stBtn.GetRight() + pxf(6), qBox.Y, pxf(18), qBox.Height), pxf(11.5), pal.muted, false, true);
                RectF edBtn(stBtn.GetRight() + pxf(26), qBox.Y + pxf(7), pxf(64), pxf(26));
                drawPanel(g, edBtn, pxf(5), hoverId == IdNotifyQuietEnd ? pal.active : pal.hover, pal.border);
                drawUiText(g, fmtHr(draft.notifyQuietEndHour) + L" ▾", edBtn, pxf(11.5), pal.ink, false, true);
                addHit(*this, IdNotifyQuietEnd, edBtn, 2, viewR);

                RectF zSw(qBox.GetRight() - pxf(44), qBox.Y + (qBox.Height - pxf(18)) * 0.5f, pxf(34), pxf(18));
                drawSwitch(g, zSw, draft.notifyQuietAllowZero, pal.accent, dark);
                drawUiText(g, L"余额归零（¥0.00）仍提醒",
                           RectF(edBtn.GetRight() + pxf(10), qBox.Y, zSw.X - edBtn.GetRight() - pxf(18), qBox.Height),
                           pxf(11.2), pal.secondary, false, false, true);
                addHit(*this, IdNotifyQuietAllowZero, RectF(edBtn.GetRight() + pxf(10), qBox.Y, qBox.GetRight() - edBtn.GetRight() - pxf(10), qBox.Height), 1, viewR);
                y += pxf(48);
            }
        }
    }


    // =========================================================================
    // PAGE 9: 高级 (Advanced)
    // =========================================================================
    else if (page == SettingsPage::Advanced) {
        drawPageHeader(*this, g, pal, cx, cw, y, L"高级", L"全局手动刷新、配置与程序目录访问、退出与便携卸载。");
        drawActionRow(*this, g, pal, dark, viewR, cx, cw, y, IdAdvRefresh, L"立即刷新全部数据源", L"立刻同步刷新 Antigravity、Codex、MiniMax、DeepSeek 与 MiMo 数据。", L"全部立即刷新");
        drawActionRow(*this, g, pal, dark, viewR, cx, cw, y, IdAdvOpenDir, L"程序所在文件夹", L"在文件资源管理器中定位当前运行程序。", L"打开程序目录");
        drawActionRow(*this, g, pal, dark, viewR, cx, cw, y, IdAdvOpenData, L"配置与历史数据目录", dataDirectory().wstring(), L"打开配置目录");
        drawActionRow(*this, g, pal, dark, viewR, cx, cw, y, IdAdvUninstall, L"便携卸载程序", L"清理开机自启、配置与本程序，保留无关文件及软件本体。", L"卸载程序", true);
        drawActionRow(*this, g, pal, dark, viewR, cx, cw, y, IdAdvExit, L"退出额度工具", L"停止任务栏显示、悬浮卡与全部后台监听。", L"退出工具", true);
        drawUiText(g, L"AGY 与 Codex 复用本机官方登录态；DeepSeek 凭证与 MiMo API Key 均单独加密存于 Windows 凭据管理器。",
                   RectF(cx, y + pxf(6), cw, pxf(24)), pxf(11), pal.muted, false, false);
        y += pxf(34);
    }

}

bool SettingsWindow::handleGeneralClick(int id, POINT menuPt) {
    switch (id) {
        case IdTheme: {
            int cur = draft.themeMode == "dark" ? 0 : (draft.themeMode == "light" ? 1 : 2);
            int c = showChoiceMenu(window, menuPt, {L"深色模式", L"浅色模式", L"跟随系统"}, cur);
            if (c >= 0) {
                draft.themeMode = c == 0 ? "dark" : (c == 1 ? "light" : "system");
                backdrop = configureBackdrop(window, draft.effectiveDark());
                render();
            }
            break;
        }
        case IdCombo: {
            int c = showChoiceMenu(window, menuPt, {L"合并为一条", L"拆分为独立条（可互换）"}, draft.merged ? 0 : 1);
            if (c >= 0) { draft.merged = (c == 0); render(); }
            break;
        }
        case IdStyle: {
            int c = showChoiceMenu(window, menuPt, StyleNames, draft.styleIndex());
            if (c >= 0) { draft.style = StyleIds[c]; render(); }
            break;
        }
        case IdColAgy5h: if (pickColor(draft.agy5hColor)) render(); break;
        case IdColAgy7d: if (pickColor(draft.agy7dColor)) render(); break;
        case IdColCdx5h: if (pickColor(draft.cdx5hColor)) render(); break;
        case IdColCdx7d: if (pickColor(draft.cdx7dColor)) render(); break;
        case IdColMmx5h: if (pickColor(draft.mmx5hColor)) render(); break;
        case IdColMmx7d: if (pickColor(draft.mmx7dColor)) render(); break;
        case IdColReset:
            draft.agy5hColor = "#60A5FA"; draft.agy7dColor = "#A78BFA";
            draft.cdx5hColor = "#EF4444"; draft.cdx7dColor = "#38BDF8";
            draft.mmx5hColor = "#F43F5E"; draft.mmx7dColor = "#FB923C";
            render(); break;
        case IdWarnColor: draft.warnColoring = !draft.warnColoring; render(); break;
        case IdPreviewAnim:
            animPreviewStart = int64_t(GetTickCount64());
            SetTimer(window, 2, 33, nullptr);
            render();
            break;
        case IdShowIcons: draft.showBrandIcons = !draft.showBrandIcons; render(); break;
        case IdLetters: draft.letters = !draft.letters; render(); break;
        case IdShowRemaining: draft.prefMut().remaining = !draft.prefMut().remaining; render(); break;
        case IdShowPercent: draft.prefMut().percent = !draft.prefMut().percent; render(); break;
        case IdAnimate: draft.prefMut().animate = !draft.prefMut().animate; render(); break;
        case IdOrderUpBase + 1: case IdOrderUpBase + 2: case IdOrderUpBase + 3: case IdOrderUpBase + 4: {
            int i = id - IdOrderUpBase;
            draft.sanitizeModuleOrder();
            if (i > 0 && i < 5) std::swap(draft.moduleOrder[size_t(i)], draft.moduleOrder[size_t(i - 1)]);
            render();
            break;
        }
        case IdOrderDownBase + 0: case IdOrderDownBase + 1: case IdOrderDownBase + 2: case IdOrderDownBase + 3: {
            int i = id - IdOrderDownBase;
            draft.sanitizeModuleOrder();
            if (i >= 0 && i < 4) std::swap(draft.moduleOrder[size_t(i)], draft.moduleOrder[size_t(i + 1)]);
            render();
            break;
        }
        case IdOrderReset:
            draft.moduleOrder = {"agy", "cdx", "mmx", "dsh", "mimo"};
            render();
            break;
        case IdAppSubTabBase + 0: case IdAppSubTabBase + 1: case IdAppSubTabBase + 2:
            appearSubTab = id - IdAppSubTabBase;
            scrollY = 0;
            render();
            break;
        case IdPreviewWarnSim:
            previewWarnSim = !previewWarnSim;
            render();
            break;
        case IdStylePillBase + 0: case IdStylePillBase + 1: case IdStylePillBase + 2:
        case IdStylePillBase + 3: case IdStylePillBase + 4: case IdStylePillBase + 5:
        case IdStylePillBase + 6: {
            int si = id - IdStylePillBase;
            if (si >= 0 && si < int(StyleIds.size())) {
                draft.style = StyleIds[size_t(si)];
                render();
            }
            break;
        }

        case IdDisplayMode: {
            int c = showChoiceMenu(window, menuPt, {L"所有屏幕", L"仅主屏幕"}, draft.displayMode == "all" ? 0 : 1);
            if (c >= 0) { draft.displayMode = (c == 0) ? "all" : "primary"; render(); }
            break;
        }
        case IdStartup: startupDraft = !startupDraft; render(); break;
        case IdFlyoutLayout: {
            int c = showChoiceMenu(window, menuPt, {L"2×2 分组并排（推荐）", L"纵向四条列表"}, draft.flyoutGrid ? 0 : 1);
            if (c >= 0) { draft.flyoutGrid = (c == 0); render(); }
            break;
        }
        case IdAvoidIcons: draft.avoidIcons = !draft.avoidIcons; render(); break;
        case IdHideFullscreen: draft.hideFullscreen = !draft.hideFullscreen; render(); break;

        case IdTestToast: app->sendTestToast(); break;
        case IdNotifyMaster: draft.notifyEnabled = !draft.notifyEnabled; render(); break;
        case IdNotifySubTabBase + 0: case IdNotifySubTabBase + 1: case IdNotifySubTabBase + 2:
            if (notifySubTab == 0) syncThresholdEditsToDraft();
            notifySubTab = id - IdNotifySubTabBase;
            scrollY = 0;
            render();
            break;
        case IdNotifyGemReset: draft.notifyGeminiReset = !draft.notifyGeminiReset; render(); break;
        case IdNotifyClaReset: draft.notifyClaudeReset = !draft.notifyClaudeReset; render(); break;
        case IdNotifyCdxReset: draft.notifyCodexReset = !draft.notifyCodexReset; render(); break;
        case IdNotifyMmxReset: draft.notifyMmxReset = !draft.notifyMmxReset; render(); break;
        case IdNotifyOnlyUsed: draft.notifyOnlyIfUsed = !draft.notifyOnlyIfUsed; render(); break;
        case IdNotifyMmx5h:
            syncThresholdEditsToDraft();
            draft.notifyMmxLow5h = !draft.notifyMmxLow5h;
            render();
            break;
        case IdNotifyMmx7d:
            syncThresholdEditsToDraft();
            draft.notifyMmxLow7d = !draft.notifyMmxLow7d;
            render();
            break;
        case IdNotifyMmx5hPresetBase + 0: case IdNotifyMmx5hPresetBase + 1:
        case IdNotifyMmx5hPresetBase + 2: case IdNotifyMmx5hPresetBase + 3: {
            static const int vals[4] = {10, 20, 30, 50};
            draft.notifyMmxLow5hThreshold = vals[id - IdNotifyMmx5hPresetBase];
            loadThresholdEditsFromDraft();
            render();
            break;
        }
        case IdNotifyMmx7dPresetBase + 0: case IdNotifyMmx7dPresetBase + 1:
        case IdNotifyMmx7dPresetBase + 2: case IdNotifyMmx7dPresetBase + 3: {
            static const int vals[4] = {5, 10, 20, 30};
            draft.notifyMmxLow7dThreshold = vals[id - IdNotifyMmx7dPresetBase];
            loadThresholdEditsFromDraft();
            render();
            break;
        }
        case IdNotifyAgy5h:
            syncThresholdEditsToDraft();
            draft.notifyAgyLow5h = !draft.notifyAgyLow5h;
            render();
            break;
        case IdNotifyAgy7d:
            syncThresholdEditsToDraft();
            draft.notifyAgyLow7d = !draft.notifyAgyLow7d;
            render();
            break;
        case IdNotifyCdx5h:
            syncThresholdEditsToDraft();
            draft.notifyCdxLow5h = !draft.notifyCdxLow5h;
            render();
            break;
        case IdNotifyCdx7d:
            syncThresholdEditsToDraft();
            draft.notifyCdxLow7d = !draft.notifyCdxLow7d;
            render();
            break;
        case IdNotifyAgy5hPresetBase + 0: case IdNotifyAgy5hPresetBase + 1:
        case IdNotifyAgy5hPresetBase + 2: case IdNotifyAgy5hPresetBase + 3: {
            static const int vals[4] = {10, 20, 30, 50};
            draft.notifyAgyLow5hThreshold = vals[id - IdNotifyAgy5hPresetBase];
            loadThresholdEditsFromDraft();
            render();
            break;
        }
        case IdNotifyAgy7dPresetBase + 0: case IdNotifyAgy7dPresetBase + 1:
        case IdNotifyAgy7dPresetBase + 2: case IdNotifyAgy7dPresetBase + 3: {
            static const int vals[4] = {5, 10, 20, 30};
            draft.notifyAgyLow7dThreshold = vals[id - IdNotifyAgy7dPresetBase];
            loadThresholdEditsFromDraft();
            render();
            break;
        }
        case IdNotifyCdx5hPresetBase + 0: case IdNotifyCdx5hPresetBase + 1:
        case IdNotifyCdx5hPresetBase + 2: case IdNotifyCdx5hPresetBase + 3: {
            static const int vals[4] = {10, 20, 30, 50};
            draft.notifyCdxLow5hThreshold = vals[id - IdNotifyCdx5hPresetBase];
            loadThresholdEditsFromDraft();
            render();
            break;
        }
        case IdNotifyCdx7dPresetBase + 0: case IdNotifyCdx7dPresetBase + 1:
        case IdNotifyCdx7dPresetBase + 2: case IdNotifyCdx7dPresetBase + 3: {
            static const int vals[4] = {5, 10, 20, 30};
            draft.notifyCdxLow7dThreshold = vals[id - IdNotifyCdx7dPresetBase];
            loadThresholdEditsFromDraft();
            render();
            break;
        }
        case IdNotifyMuteFs: draft.notifyMuteFullscreen = !draft.notifyMuteFullscreen; render(); break;
        case IdNotifyQuiet: draft.notifyQuietEnabled = !draft.notifyQuietEnabled; render(); break;
        case IdNotifyQuietAllowZero: draft.notifyQuietAllowZero = !draft.notifyQuietAllowZero; render(); break;
        case IdNotifyQuietStart: {
            std::vector<std::wstring> hrs;
            for (int h = 0; h < 24; ++h) {
                wchar_t b[16]{}; swprintf_s(b, L"%02d:00", h); hrs.push_back(b);
            }
            int c = showChoiceMenu(window, menuPt, hrs, std::clamp(draft.notifyQuietStartHour, 0, 23));
            if (c >= 0) { draft.notifyQuietStartHour = c; render(); }
            break;
        }
        case IdNotifyQuietEnd: {
            std::vector<std::wstring> hrs;
            for (int h = 0; h < 24; ++h) {
                wchar_t b[16]{}; swprintf_s(b, L"%02d:00", h); hrs.push_back(b);
            }
            int c = showChoiceMenu(window, menuPt, hrs, std::clamp(draft.notifyQuietEndHour, 0, 23));
            if (c >= 0) { draft.notifyQuietEndHour = c; render(); }
            break;
        }
        case IdNotifyCardAdd: draft.notifyCardAdded = !draft.notifyCardAdded; render(); break;
        case IdNotifyCardTmr: draft.notifyCardTomorrow = !draft.notifyCardTomorrow; render(); break;
        case IdNotifyCard1h: draft.notifyCardOneHour = !draft.notifyCardOneHour; render(); break;
        case IdNotifyDshLow:
            syncThresholdEditsToDraft();
            draft.notifyDshLowBalance = !draft.notifyDshLowBalance;
            render();
            break;
        case IdNotifyMimoLow:
            syncThresholdEditsToDraft();
            draft.notifyMimoLowBalance = !draft.notifyMimoLowBalance;
            render();
            break;
        case IdNotifyDshPresetBase + 0: case IdNotifyDshPresetBase + 1:
        case IdNotifyDshPresetBase + 2: case IdNotifyDshPresetBase + 3: {
            static const double vals[4] = {5.0, 10.0, 20.0, 50.0};
            draft.notifyDshLowThreshold = vals[id - IdNotifyDshPresetBase];
            loadThresholdEditsFromDraft();
            render();
            break;
        }
        case IdNotifyMimoPresetBase + 0: case IdNotifyMimoPresetBase + 1:
        case IdNotifyMimoPresetBase + 2: case IdNotifyMimoPresetBase + 3: {
            static const double vals[4] = {5.0, 10.0, 20.0, 50.0};
            draft.notifyMimoLowThreshold = vals[id - IdNotifyMimoPresetBase];
            loadThresholdEditsFromDraft();
            render();
            break;
        }
        case IdAdvRefresh: app->refreshAll(true); break;
        case IdAdvOpenDir: ShellExecuteW(window, L"open", executablePath().parent_path().c_str(), nullptr, nullptr, SW_SHOWNORMAL); break;
        case IdAdvOpenData: ShellExecuteW(window, L"open", dataDirectory().c_str(), nullptr, nullptr, SW_SHOWNORMAL); break;
        case IdAdvUninstall: app->portableUninstall(); break;
        case IdAdvExit: PostQuitMessage(0); break;

        default: return false;
    }
    return true;
}

} // namespace aqb
