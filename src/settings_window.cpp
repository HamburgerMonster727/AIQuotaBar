#include "settings_window.hpp"
#include <windowsx.h>
#include <commdlg.h>

namespace aqb {

namespace {
constexpr int NavBase = 100; // 100..107
constexpr int BtnCancel = 200;
constexpr int BtnSave = 201;

// Appearance IDs
constexpr int IdTheme = 301;
constexpr int IdCombo = 302;
constexpr int IdStyle = 303;
constexpr int IdScaleSlider = 304;
constexpr int IdFlyoutScaleSlider = 319;
constexpr int IdColAgy5h = 305;
constexpr int IdColAgy7d = 306;
constexpr int IdColCdx5h = 307;
constexpr int IdColCdx7d = 308;
constexpr int IdColReset = 309;
constexpr int IdWarnColor = 310;
constexpr int IdBgOpSlider = 311;
constexpr int IdFgOpSlider = 312;
constexpr int IdPreviewAnim = 313;
constexpr int IdShowIcons = 314;
constexpr int IdLetters = 315;
constexpr int IdShowRemaining = 316;
constexpr int IdShowPercent = 317;
constexpr int IdAnimate = 318;

// General IDs
constexpr int IdDisplayMode = 401;
constexpr int IdStartup = 402;
constexpr int IdFlyoutLayout = 403;
constexpr int IdAvoidIcons = 404;
constexpr int IdHideFullscreen = 405;

// Notification IDs
constexpr int IdTestToast = 500;
constexpr int IdNotifyMaster = 501;
constexpr int IdNotifyGemReset = 502;
constexpr int IdNotifyClaReset = 503;
constexpr int IdNotifyCdxReset = 504;
constexpr int IdNotifyOnlyUsed = 505;
constexpr int IdNotifyLow5h = 506;
constexpr int IdNotifyLow7d = 507;
constexpr int IdNotifyCardAdd = 508;
constexpr int IdNotifyCardTmr = 509;
constexpr int IdNotifyCard1h = 510;

// Trends IDs
constexpr int IdTrendAll = 600;
constexpr int IdTrendGem = 601;
constexpr int IdTrendCla = 602;
constexpr int IdTrendCdx = 603;
constexpr int IdTrendDsh = 604;
constexpr int IdTrendWin5h = 605;
constexpr int IdTrendWin7d = 606;
constexpr int IdTrendRef = 607;
constexpr int IdTrendClear = 608;

// AGY IDs
constexpr int IdAgyEnable = 701;
constexpr int IdAgyFollow = 702;
constexpr int IdAgy5h = 703;
constexpr int IdAgy7d = 704;
constexpr int IdAgyCredits = 705;
constexpr int IdAgyBrowse = 706;
constexpr int IdAgyClearPath = 707;
constexpr int IdAgyInstall = 708;
constexpr int IdAgyStatusLine = 709;
constexpr int IdAgyInterval = 710;
constexpr int IdAgyPlan = 711;

// Codex IDs
constexpr int IdCdxEnable = 801;
constexpr int IdCdxFollow = 802;
constexpr int IdCdx5h = 803;
constexpr int IdCdx7d = 804;
constexpr int IdCdxPlanDef = 805;
constexpr int IdCdxResetCards = 806;
constexpr int IdCdxBrowse = 807;
constexpr int IdCdxClearPath = 808;
constexpr int IdCdxInterval = 809;

// DeepSeek IDs
constexpr int IdDshEnable = 901;
constexpr int IdDshFollow = 902;
constexpr int IdDshIcon = 903;
constexpr int IdDshAcquire = 904;
constexpr int IdDshClearCred = 905;
constexpr int IdDshInterval = 906;

// Advanced IDs
constexpr int IdAdvRefresh = 1001;
constexpr int IdAdvOpenDir = 1002;
constexpr int IdAdvOpenData = 1003;
constexpr int IdAdvUninstall = 1004;
constexpr int IdAdvExit = 1005;

constexpr UINT MsgTokenDone = WM_APP + 50;

const wchar_t *NavLabels[8] = {
    L"外观", L"常规", L"通知", L"趋势图表", L"Antigravity", L"Codex", L"DeepSeek", L"高级"
};
} // namespace

SettingsWindow::SettingsWindow(Application *owner, HMONITOR mon) : app(owner) {
    WNDCLASSEXW c{sizeof(c)};
    c.hInstance = GetModuleHandleW(nullptr);
    c.lpszClassName = L"AIQuotaBar.Settings";
    c.lpfnWndProc = wndProc;
    c.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    c.hIcon = LoadIconW(c.hInstance, MAKEINTRESOURCEW(1));
    c.hIconSm = c.hIcon;
    RegisterClassExW(&c);

    auto mons = enumerateMonitors();
    monitor = mons.empty() ? MonitorInfoEx{} : mons.front();
    for (auto &m : mons) if (m.handle == mon) { monitor = m; break; }
    dpi = monitor.dpi;

    int w = px(860), h = px(600);
    int left = monitor.work.left + (monitor.work.right - monitor.work.left - w) / 2;
    int top = monitor.work.top + (monitor.work.bottom - monitor.work.top - h) / 2;

    window = CreateWindowExW(WS_EX_APPWINDOW, L"AIQuotaBar.Settings", L"AI Quota Bar 设置",
                             WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
                             left, top, w, h, nullptr, nullptr, GetModuleHandleW(nullptr), this);
    if (!window) throw std::runtime_error("Cannot create settings window");

    editFont = CreateFontW(-px(13), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                           OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                           DEFAULT_PITCH | FF_SWISS, L"Segoe UI");
    tokenEdit = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"",
                                WS_CHILD | ES_AUTOHSCROLL | ES_PASSWORD,
                                0, 0, 100, 26, window, reinterpret_cast<HMENU>(2001),
                                GetModuleHandleW(nullptr), nullptr);
    SendMessageW(tokenEdit, WM_SETFONT, reinterpret_cast<WPARAM>(editFont), TRUE);
    SendMessageW(tokenEdit, EM_SETCUEBANNER, TRUE, reinterpret_cast<LPARAM>(L"粘贴 userToken（留空保留已保存凭证）"));

    draft = app->settings;
    startupDraft = startupEnabled();
    backdrop = configureBackdrop(window, draft.effectiveDark());
    SetTimer(window, 2, 33, nullptr);
}

SettingsWindow::~SettingsWindow() {
    tokenStop = true;
    if (tokenThread.joinable()) tokenThread.join();
    if (editFont) DeleteObject(editFont);
    if (editBrush) DeleteObject(editBrush);
    if (window) DestroyWindow(window);
}

void SettingsWindow::reveal(HMONITOR mon, int targetPage) {
    draft = app->settings;
    startupDraft = startupEnabled();
    clearDshCred = false;
    tokenStatus.clear();
    if (tokenEdit) SetWindowTextW(tokenEdit, L"");
    if (targetPage >= 0 && targetPage < 8) { page = targetPage; scrollY = 0; }
    if (mon) {
        for (auto &m : enumerateMonitors()) if (m.handle == mon) { monitor = m; dpi = m.dpi; break; }
    }
    backdrop = configureBackdrop(window, draft.effectiveDark());
    syncTokenEditVisibility();
    render();
    ShowWindow(window, SW_SHOWNORMAL);
    SetForegroundWindow(window);
}

void SettingsWindow::selectPage(int p) {
    page = std::clamp(p, 0, 7);
    scrollY = 0;
    hoverId = 0;
    trendHoverX = -1;
    syncTokenEditVisibility();
    render();
}

void SettingsWindow::refreshLiveViews() {
    if (!window || !IsWindowVisible(window)) return;
    if (page == 3 || page == 0) render();
}

void SettingsWindow::onSystemThemeChanged() {
    if (!window || !IsWindowVisible(window)) return;
    if (draft.themeMode == "system") {
        backdrop = configureBackdrop(window, draft.effectiveDark());
        render();
    }
}

void SettingsWindow::syncTokenEditVisibility() {
    if (!tokenEdit) return;
    if (page == 6) {
        RECT cr{}; GetClientRect(window, &cr);
        int sideW = px(188);
        int x = sideW + px(28);
        int w = std::max(px(180), int(cr.right) - sideW - px(28 + 116));
        int y = px(44 + 276) - scrollY;
        bool inView = y >= px(46) && y + px(28) <= int(cr.bottom) - px(60);
        if (inView) {
            SetWindowPos(tokenEdit, nullptr, x, y, w, px(28), SWP_NOZORDER | SWP_SHOWWINDOW);
        } else {
            ShowWindow(tokenEdit, SW_HIDE);
        }
    } else {
        ShowWindow(tokenEdit, SW_HIDE);
    }
}

static void drawSwitch(Graphics &g, RectF r, bool on, Color accent, bool dark) {
    Color track = on ? accent : (dark ? Color(55, 255, 255, 255) : Color(48, 15, 23, 42));
    fillRound(g, r, r.Height * 0.5f, track);
    float pad = r.Height * 0.14f;
    float d = r.Height - pad * 2.f;
    float tx = on ? (r.GetRight() - pad - d) : (r.X + pad);
    SolidBrush thumb(Color(255, 255, 255, 255));
    g.FillEllipse(&thumb, tx, r.Y + pad, d, d);
}

static void drawSliderCtrl(Graphics &g, RectF r, double frac, Color accent, bool dark) {
    frac = std::clamp(frac, 0.0, 1.0);
    float cy = r.Y + r.Height * 0.5f;
    float th = 4.f;
    Color track = dark ? Color(48, 255, 255, 255) : Color(42, 15, 23, 42);
    fillRound(g, RectF(r.X, cy - th * 0.5f, r.Width, th), th * 0.5f, track);
    float fw = std::max(th, r.Width * float(frac));
    fillRound(g, RectF(r.X, cy - th * 0.5f, fw, th), th * 0.5f, accent);
    float kd = 14.f;
    float kx = r.X + r.Width * float(frac) - kd * 0.5f;
    SolidBrush knob(Color(255, 255, 255, 255));
    Pen rim(accent, 1.5f);
    g.FillEllipse(&knob, kx, cy - kd * 0.5f, kd, kd);
    g.DrawEllipse(&rim, kx, cy - kd * 0.5f, kd, kd);
}

void SettingsWindow::render() {
    if (!window) return;
    RECT cr{};
    GetClientRect(window, &cr);
    int W = std::max(1, int(cr.right - cr.left));
    int H = std::max(1, int(cr.bottom - cr.top));

    bool dark = draft.effectiveDark();
    const auto &pal = glassPalette(dark);
    hits.clear();
    if (!canvas || canvas->width != W || canvas->height != H)
        canvas = std::make_unique<Surface>(W, H);
    Graphics g(canvas->bitmap.get());
    paintBackdrop(g, pal, backdrop);
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);

    float sideW = pxf(188);
    float topBarH = pxf(36);
    float footH = pxf(56);

    // Left sidebar translucent tint
    {
        SolidBrush sb(dark ? Color(76, 16, 18, 24) : Color(150, 236, 241, 248));
        g.FillRectangle(&sb, 0.f, 0.f, sideW, float(H));
        Pen sp(pal.border, 1.f);
        g.DrawLine(&sp, sideW, 0.f, sideW, float(H));
    }

    // Sidebar heading & nav items
    drawUiText(g, L"设置", RectF(pxf(20), topBarH + pxf(4), sideW - pxf(30), pxf(30)), pxf(20), pal.ink, true, false);
    float ny = topBarH + pxf(44);
    for (int i = 0; i < 8; ++i) {
        RectF r(pxf(12), ny, sideW - pxf(24), pxf(34));
        bool sel = (i == page);
        bool hov = (hoverId == NavBase + i);
        if (sel || hov) fillRound(g, r, pxf(7), sel ? pal.active : pal.hover);
        if (sel) fillRound(g, RectF(r.X + pxf(3), r.Y + pxf(8), pxf(3), r.Height - pxf(16)), pxf(1.5), pal.accent);
        drawUiText(g, NavLabels[i], RectF(r.X + pxf(14), r.Y, r.Width - pxf(18), r.Height),
                   pxf(13.5), sel ? pal.ink : pal.secondary, sel, false);
        hits.push_back({NavBase + i, {LONG(r.X), LONG(r.Y), LONG(r.GetRight()), LONG(r.GetBottom())}, 0});
        ny += pxf(38);
    }

    // Sidebar version footer
    drawUiText(g, L"AI Quota Bar", RectF(pxf(18), float(H) - pxf(44), sideW - pxf(28), pxf(18)), pxf(11.5), pal.muted, false, false);
    drawUiText(g, std::wstring(L"v") + AppVersion + L" · Win11 Native",
               RectF(pxf(18), float(H) - pxf(26), sideW - pxf(28), pxf(16)), pxf(10.5), pal.muted, false, false);

    // Right content viewport clip
    RectF viewR(sideW + 1.f, topBarH, float(W) - sideW - 1.f, float(H) - topBarH - footH);
    auto savedClip = g.Save();
    g.SetClip(viewR);

    float cx = sideW + pxf(28);
    float cw = float(W) - sideW - pxf(62);
    float y = topBarH + pxf(8) - float(scrollY);
    Pen divPen(pal.border, 1.f);

    auto addHit = [&](int id, RectF r, int type) {
        if (r.GetBottom() >= viewR.Y && r.Y <= viewR.GetBottom())
            hits.push_back({id, {LONG(r.X), LONG(r.Y), LONG(r.GetRight()), LONG(r.GetBottom())}, type});
    };

    auto rowTitle = [&](const std::wstring &t, const std::wstring &sub) {
        drawUiText(g, t, RectF(cx, y, cw * 0.62f, pxf(20)), pxf(13.5), pal.ink, false, false);
        if (!sub.empty())
            drawUiText(g, sub, RectF(cx, y + pxf(21), cw * 0.64f, pxf(16)), pxf(11), pal.muted, false, false);
    };

    auto drawToggleRow = [&](int id, const std::wstring &t, const std::wstring &sub, bool on) {
        g.DrawLine(&divPen, cx, y, cx + cw, y);
        y += pxf(10);
        rowTitle(t, sub);
        RectF sw(cx + cw - pxf(42), y + pxf(7), pxf(42), pxf(22));
        drawSwitch(g, sw, on, pal.accent, dark);
        addHit(id, sw, 1);
        y += pxf(44);
    };

    auto drawDropdownRow = [&](int id, const std::wstring &t, const std::wstring &sub, const std::wstring &val) {
        g.DrawLine(&divPen, cx, y, cx + cw, y);
        y += pxf(10);
        rowTitle(t, sub);
        float bw = pxf(186);
        RectF br(cx + cw - bw, y + pxf(4), bw, pxf(28));
        drawPanel(g, br, pxf(6), hoverId == id ? pal.active : pal.hover, pal.border);
        drawUiText(g, val, RectF(br.X + pxf(10), br.Y, br.Width - pxf(28), br.Height), pxf(12), pal.ink, false, false);
        drawUiText(g, L"▾", RectF(br.GetRight() - pxf(22), br.Y, pxf(16), br.Height), pxf(11), pal.secondary, false, true);
        addHit(id, br, 2);
        y += pxf(44);
    };

    auto drawActionRow = [&](int id, const std::wstring &t, const std::wstring &sub, const std::wstring &btnTxt, bool danger = false) {
        g.DrawLine(&divPen, cx, y, cx + cw, y);
        y += pxf(10);
        rowTitle(t, sub);
        float bw = pxf(116);
        RectF br(cx + cw - bw, y + pxf(4), bw, pxf(28));
        Color fill = danger ? (dark ? Color(48, 239, 68, 68) : Color(32, 220, 38, 38)) : (hoverId == id ? pal.active : pal.hover);
        Color edge = danger ? (dark ? Color(120, 248, 113, 113) : Color(125, 220, 38, 38)) : pal.border;
        drawPanel(g, br, pxf(6), fill, edge);
        drawUiText(g, btnTxt, br, pxf(12), danger ? (dark ? Color(255, 252, 165, 165) : Color(255, 185, 28, 28)) : pal.ink, false, true);
        addHit(id, br, 0);
        y += pxf(44);
    };

    auto drawSliderRow = [&](int id, const std::wstring &t, const std::wstring &sub, double frac, const std::wstring &valTxt) {
        g.DrawLine(&divPen, cx, y, cx + cw, y);
        y += pxf(10);
        rowTitle(t, sub);
        RectF sr(cx + cw - pxf(192), y + pxf(8), pxf(142), pxf(20));
        drawSliderCtrl(g, sr, frac, pal.accent, dark);
        addHit(id, sr, 3);
        drawUiText(g, valTxt, RectF(sr.GetRight() + pxf(6), y + pxf(8), pxf(44), pxf(20)), pxf(11.5), pal.secondary, false, false, true);
        y += pxf(44);
    };

    auto pageHeader = [&](const std::wstring &title, const std::wstring &desc) {
        drawUiText(g, title, RectF(cx, y, cw * 0.65f, pxf(28)), pxf(21), pal.ink, true, false);
        drawUiText(g, desc, RectF(cx, y + pxf(30), cw, pxf(18)), pxf(11.5), pal.muted, false, false);
        y += pxf(56);
    };

    // =========================================================================
    // PAGE 0: 外观 (Appearance)
    // =========================================================================
    if (page == 0) {
        float headerY = y;
        pageHeader(L"外观", L"调整 Win11 任务栏三合一组件的显示样式、配色、缩放与毛玻璃透明度。");
        // Theme dropdown top-right
        std::wstring themeLbl = draft.themeMode == "dark" ? L"深色模式" : (draft.themeMode == "light" ? L"浅色模式" : L"跟随系统");
        RectF tr(cx + cw - pxf(116), headerY + pxf(2), pxf(116), pxf(28));
        drawPanel(g, tr, pxf(6), hoverId == IdTheme ? pal.active : pal.hover, pal.border);
        drawUiText(g, themeLbl + L"  ▾", tr, pxf(12), pal.ink, false, true);
        addHit(IdTheme, tr, 2);

        drawDropdownRow(IdCombo, L"任务栏组合形态", L"与悬浮卡「拆分 / 合并」按钮双向同步。",
                        draft.merged ? L"合体一条（AGY | CDX | DSH）" : L"拆分为独立条（可互换）");
        drawDropdownRow(IdStyle, L"任务栏额度样式", L"共 7 种原生样式，同时作用于 AGY 与 CDX。", StyleNames[draft.styleIndex()]);
        drawSliderRow(IdScaleSlider, L"任务栏显示大小", L"60% – 140% 缩放，过大时自动适配 Win11 任务栏高度。",
                      (draft.scale - 0.6) / 0.8, std::to_wstring(int(std::lround(draft.scale * 100))) + L"%");
        drawSliderRow(IdFlyoutScaleSlider, L"悬浮毛玻璃窗口大小", L"70% – 140% 等比缩放悬浮详情卡（文字、进度条与按钮同步缩放）。",
                      (draft.flyoutScale - 0.7) / 0.7, std::to_wstring(int(std::lround(draft.flyoutScale * 100))) + L"%");

        // 4 Color Pickers + Default
        g.DrawLine(&divPen, cx, y, cx + cw, y);
        y += pxf(10);
        drawUiText(g, L"进度条独立配色", RectF(cx, y, cw * 0.5f, pxf(20)), pxf(13.5), pal.ink, false, false);
        RectF rDef(cx + cw - pxf(78), y, pxf(78), pxf(24));
        drawPanel(g, rDef, pxf(5), hoverId == IdColReset ? pal.active : pal.hover, pal.border);
        drawUiText(g, L"默认颜色", rDef, pxf(11.5), pal.ink, false, true);
        addHit(IdColReset, rDef, 0);
        y += pxf(30);
        struct CP { int id; const wchar_t *name; std::string hex; } cps[4] = {
            {IdColAgy5h, L"AGY 5h", draft.agy5hColor}, {IdColAgy7d, L"AGY 7d", draft.agy7dColor},
            {IdColCdx5h, L"CDX 5h", draft.cdx5hColor}, {IdColCdx7d, L"CDX 7d", draft.cdx7dColor}
        };
        float cpx = cx;
        for (auto &cp : cps) {
            RectF cr2(cpx, y, pxf(92), pxf(26));
            drawPanel(g, cr2, pxf(6), hoverId == cp.id ? pal.active : pal.card, pal.border);
            SolidBrush dot(parseColor(cp.hex, pal.accent));
            g.FillEllipse(&dot, cr2.X + pxf(8), cr2.Y + pxf(7), pxf(12), pxf(12));
            drawUiText(g, cp.name, RectF(cr2.X + pxf(25), cr2.Y, cr2.Width - pxf(29), cr2.Height), pxf(11.5), pal.ink, false, false);
            addHit(cp.id, cr2, 0);
            cpx += pxf(98);
        }
        y += pxf(38);

        drawToggleRow(IdWarnColor, L"低额度自动预警变色", L"5h ≤ 20% 自动切橙色，5h/7d ≤ 10% 切警示红。", draft.warnColoring);
        drawSliderRow(IdBgOpSlider, L"底色不透明度", L"适用于全部组件，0% 为全透明融入任务栏。",
                      draft.backgroundOpacity / 100.0, std::to_wstring(draft.backgroundOpacity) + L"%");
        drawSliderRow(IdFgOpSlider, L"内容不透明度", L"调节图形与数字透明度，最低 10%。",
                      (draft.iconOpacity - 10) / 90.0, std::to_wstring(draft.iconOpacity) + L"%");

        // Live 3-in-1 / Split Preview Box
        RectF prevBox(cx, y, cw, pxf(68));
        drawPanel(g, prevBox, pxf(10), dark ? Color(175, 16, 19, 26) : Color(220, 232, 238, 246), pal.border);
        {
            AgyState mockA = makeMockAgyState();
            CodexState mockC = makeMockCodexState();
            DeepSeekState mockD;
            mockD.day = beijingDay(utcNow());
            mockD.balances = {{"CNY", int64_t(13.66 * MoneyScale)}};
            mockD.costs = {{"CNY", 0}};
            mockD.balanceAt = mockD.costAt = utcNow();
            SlotAnim pAnim;
            if (animPreviewStart >= 0) pAnim.restartAll(animPreviewStart);
            int64_t nowMs = int64_t(GetTickCount64());
            auto ml = measureBarWidget(BarKind::Merged, draft, mockA, mockC, mockD, dpi, px(44));
            Surface ps(ml.width, ml.height);
            paintBarWidget(ps, BarKind::Merged, draft, mockA, mockC, mockD, pAnim, nowMs, dpi, false, true);
            float drawW = std::min(float(ml.width), prevBox.Width - pxf(20));
            float drawH = float(ml.height) * (drawW / float(ml.width));
            g.DrawImage(ps.bitmap.get(), RectF(prevBox.X + (prevBox.Width - drawW) * 0.5f,
                                               prevBox.Y + (prevBox.Height - drawH) * 0.5f, drawW, drawH));
        }
        y += pxf(74);
        drawUiText(g, L"预览使用模拟数据（AGY 86%/92% · CDX 100%/91% · DSH ¥13.66）",
                   RectF(cx, y, cw - pxf(96), pxf(22)), pxf(11), pal.muted, false, false);
        RectF animBtn(cx + cw - pxf(86), y - pxf(2), pxf(86), pxf(24));
        drawPanel(g, animBtn, pxf(5), hoverId == IdPreviewAnim ? pal.active : pal.hover, pal.border);
        drawUiText(g, L"预览动画", animBtn, pxf(11.5), pal.ink, false, true);
        addHit(IdPreviewAnim, animBtn, 0);
        y += pxf(32);

        drawToggleRow(IdShowIcons, L"显示官方品牌图标", L"在任务栏各段左侧显示 Antigravity、Codex、DeepSeek 官方透明图标。", draft.showBrandIcons);
        drawToggleRow(IdLetters, L"仪表中间显示 H 和 W", L"双仪表样式中显示 H（5 小时）与 W（每周）。", draft.letters);
        drawToggleRow(IdShowRemaining, L"在图标上展示余量", L"关闭后保持完整纯色图形；按样式分别保存。", draft.pref().remaining);
        drawToggleRow(IdShowPercent, L"显示百分号", L"关闭后仅显示数字，更省任务栏宽度；按样式分别保存。", draft.pref().percent);
        drawToggleRow(IdAnimate, L"启动与额度重置动画", L"图形渐满与数字过渡动画。", draft.pref().animate);
    }

    // =========================================================================
    // PAGE 1: 常规 (General)
    // =========================================================================
    else if (page == 1) {
        pageHeader(L"常规", L"管理显示屏幕、开机自启、悬浮卡排版与任务栏图标避让。");
        std::wstring dispTxt = draft.displayMode == "all" ? L"所有屏幕" : L"仅主屏幕";
        drawDropdownRow(IdDisplayMode, L"显示屏幕", L"选择任务栏组件出现的显示器（支持多屏独立记忆落位）。", dispTxt);
        drawToggleRow(IdStartup, L"随 Windows 登录启动", L"写入当前用户启动项，免管理员权限，开机自动监听。", startupDraft);
        drawDropdownRow(IdFlyoutLayout, L"悬浮卡内部排版", L"Antigravity 四条额度在悬浮毛玻璃卡中的展示方式。",
                        draft.flyoutGrid ? L"2×2 分组并排（推荐）" : L"纵向四条列表");
        drawToggleRow(IdAvoidIcons, L"图标自动避让", L"通过 Win11 UI Automation 自动避开任务栏原生图标，空间不足暂时隐藏。", draft.avoidIcons);
        drawToggleRow(IdHideFullscreen, L"全屏应用自动隐藏", L"全屏游戏、视频或演示时自动隐藏所在屏幕组件，退出后恢复。", draft.hideFullscreen);
    }

    // =========================================================================
    // PAGE 2: 通知 (Notifications - EVERY notification type toggleable!)
    // =========================================================================
    else if (page == 2) {
        float hy = y;
        pageHeader(L"通知", L"所有重置、低额度预警与重置卡提醒均严格按「单模型 · 单窗口」独立发送，绝不混写数据。");
        RectF testBtn(cx + cw - pxf(104), hy + pxf(2), pxf(104), pxf(28));
        drawPanel(g, testBtn, pxf(6), hoverId == IdTestToast ? pal.active : pal.hover, pal.border);
        drawUiText(g, L"发送测试通知", testBtn, pxf(12), pal.ink, false, true);
        addHit(IdTestToast, testBtn, 0);

        drawToggleRow(IdNotifyMaster, L"启用 Windows 11 系统通知", L"总开关；关闭后不再向 Win11 通知中心发送任何提醒。", draft.notifyEnabled);
        drawToggleRow(IdNotifyGemReset, L"Gemini 5h / 7d 到期重置提醒", L"Gemini 5 小时与每周额度分别独立发送重置通知。", draft.notifyGeminiReset);
        drawToggleRow(IdNotifyClaReset, L"Claude 5h / 7d 到期重置提醒", L"Claude 5 小时与每周额度分别独立发送重置通知。", draft.notifyClaudeReset);
        drawToggleRow(IdNotifyCdxReset, L"Codex 5h / 7d 到期重置提醒", L"Codex 5 小时与每周额度分别独立发送重置通知。", draft.notifyCodexReset);
        drawToggleRow(IdNotifyOnlyUsed, L"仅曾消耗过才发重置提醒", L"满额空转周期不弹窗打扰；切号时自动静默重建基线。", draft.notifyOnlyIfUsed);
        drawToggleRow(IdNotifyLow5h, L"5 小时额度剩余 ≤ 20% 预警", L"Gemini / Claude / Codex 各自独立触发，每周期仅弹 1 次。", draft.notifyLow5h);
        drawToggleRow(IdNotifyLow7d, L"每周额度剩余 ≤ 10% 耗尽预警", L"Gemini / Claude / Codex 各自独立触发，每周期仅弹 1 次。", draft.notifyLow7d);
        drawToggleRow(IdNotifyCardAdd, L"Codex 重置卡新增提醒", L"实时监测可用张数，发现新增时立即弹出 +N 张提醒。", draft.notifyCardAdded);
        drawToggleRow(IdNotifyCardTmr, L"Codex 重置卡明天到期提醒", L"按本地自然日历差 1 天判定，无需精确到 24 小时。", draft.notifyCardTomorrow);
        drawToggleRow(IdNotifyCard1h, L"Codex 重置卡 1 小时内过期紧急提醒", L"距离最近到期时间不足 60 分钟时发最终提醒。", draft.notifyCardOneHour);
    }

    // =========================================================================
    // PAGE 3: 趋势图表 (Multi-AI Remaining Quota Line Charts)
    // =========================================================================
    else if (page == 3) {
        float hy = y;
        pageHeader(L"趋势图表", L"实时记录并绘制 Gemini、Claude、Codex 剩余额度折线图与 DeepSeek 当日每小时消耗。");
        RectF clrBtn(cx + cw - pxf(84), hy + pxf(2), pxf(84), pxf(26));
        drawPanel(g, clrBtn, pxf(6), hoverId == IdTrendClear ? pal.active : pal.hover, pal.border);
        drawUiText(g, L"清空历史", clrBtn, pxf(11.5), pal.ink, false, true);
        addHit(IdTrendClear, clrBtn, 0);

        // Series pills + Window toggle + Reference line toggle
        const wchar_t *sNames[5] = {L"全部对比", L"Gemini", L"Claude", L"Codex", L"DeepSeek"};
        float px0 = cx;
        for (int i = 0; i < 5; ++i) {
            float pw = pxf(i == 0 || i == 4 ? 72 : 60);
            RectF pr(px0, y, pw, pxf(26));
            bool sel = (trendSeries == i);
            drawPanel(g, pr, pxf(6), sel ? Color(65, 59, 130, 246) : pal.card, sel ? pal.accent : pal.border);
            drawUiText(g, sNames[i], pr, pxf(11.5), sel ? pal.ink : pal.secondary, sel, true);
            addHit(IdTrendAll + i, pr, 0);
            px0 += pw + pxf(6);
        }

        if (trendSeries != 4) {
            RectF w5(cx + cw - pxf(206), y, pxf(56), pxf(26));
            RectF w7(cx + cw - pxf(148), y, pxf(62), pxf(26));
            RectF rf(cx + cw - pxf(80), y, pxf(80), pxf(26));
            drawPanel(g, w5, pxf(5), !trendWeekly ? pal.active : pal.card, pal.border);
            drawPanel(g, w7, pxf(5), trendWeekly ? pal.active : pal.card, pal.border);
            drawPanel(g, rf, pxf(5), trendRefLine ? Color(48, 96, 165, 250) : pal.card, trendRefLine ? pal.accent : pal.border);
            drawUiText(g, L"5 小时", w5, pxf(11), !trendWeekly ? pal.ink : pal.muted, !trendWeekly, true);
            drawUiText(g, L"每周 7d", w7, pxf(11), trendWeekly ? pal.ink : pal.muted, trendWeekly, true);
            drawUiText(g, L"均匀参考线", rf, pxf(11), trendRefLine ? pal.ink : pal.muted, false, true);
            addHit(IdTrendWin5h, w5, 0);
            addHit(IdTrendWin7d, w7, 0);
            addHit(IdTrendRef, rf, 0);
        }
        y += pxf(38);

        // Chart container card
        RectF chartCard(cx, y, cw, pxf(285));
        drawPanel(g, chartCard, pxf(10), dark ? Color(95, 14, 17, 24) : Color(220, 242, 246, 252), pal.border);
        RectF plot(chartCard.X + pxf(44), chartCard.Y + pxf(20), chartCard.Width - pxf(64), chartCard.Height - pxf(76));
        trendPlotRect = {LONG(plot.X), LONG(plot.Y), LONG(plot.GetRight()), LONG(plot.GetBottom())};

        if (trendSeries == 4) {
            // DeepSeek 24h Spend Bar Chart + Model List Summary
            auto bcur = app->dsh.billingCurrency();
            std::array<int64_t, 24> hrs{};
            if (auto it = app->dsh.hourly.find(bcur); it != app->dsh.hourly.end()) hrs = it->second;
            int64_t peak = 1;
            for (auto v : hrs) peak = std::max(peak, v);
            float bw = (plot.Width - 23.f * pxf(4)) / 24.f;
            for (int i = 0; i < 24; ++i) {
                float bh = std::max(pxf(3), plot.Height * float(double(hrs[i]) / double(peak)));
                Color bc = hrs[i] > 0 ? Color(220, 56, 189, 248) : Color(36, 255, 255, 255);
                fillRound(g, RectF(plot.X + i * (bw + pxf(4)), plot.GetBottom() - bh, bw, bh), 2.f, bc);
                if (i % 6 == 0 || i == 23)
                    drawUiText(g, std::to_wstring(i) + L"h", RectF(plot.X + i * (bw + pxf(4)) - pxf(8), plot.GetBottom() + pxf(4), pxf(26), pxf(14)),
                               pxf(10.5), pal.muted, false, true);
            }
            std::wstring foot = L"DeepSeek 余额 " + moneyLabel(app->dsh.primaryBalance(), app->dsh.currency()) +
                                L"  ·  今日累计 " + moneyLabel(app->dsh.todayCost(bcur), bcur) +
                                L"  ·  峰值/h " + moneyLabel(peak > 1 ? std::optional<int64_t>(peak) : std::nullopt, bcur);
            drawUiText(g, foot, RectF(chartCard.X + pxf(14), chartCard.GetBottom() - pxf(28), chartCard.Width - pxf(28), pxf(18)),
                       pxf(11.5), pal.secondary, false, false);
        } else {
            // Multi-AI Smooth Line Chart (Gemini / Claude / Codex)
            Pen gridPen(Color(24, 255, 255, 255), 1.f);
            for (int pct : {0, 25, 50, 75, 100}) {
                float gy = plot.Y + plot.Height * float(1.0 - pct / 100.0);
                g.DrawLine(&gridPen, plot.X, gy, plot.GetRight(), gy);
                drawUiText(g, std::to_wstring(pct) + L"%", RectF(chartCard.X + pxf(4), gy - pxf(8), pxf(36), pxf(16)),
                           pxf(10.5), pal.muted, false, false, true);
            }
            // Warning dashed threshold line (20% for 5h, 10% for 7d)
            int warnPct = trendWeekly ? 10 : 20;
            float wy = plot.Y + plot.Height * float(1.0 - warnPct / 100.0);
            Pen warnPen(trendWeekly ? Color(140, 248, 113, 113) : Color(140, 251, 191, 36), 1.f);
            warnPen.SetDashStyle(DashStyleDash);
            g.DrawLine(&warnPen, plot.X, wy, plot.GetRight(), wy);
            drawUiText(g, trendWeekly ? L"10% 耗尽预警" : L"20% 低额度预警",
                       RectF(plot.GetRight() - pxf(96), wy - pxf(15), pxf(94), pxf(14)),
                       pxf(10), trendWeekly ? pal.danger : pal.warn, false, false, true);

            // Uniform burn reference dashed line (100% -> 0%)
            if (trendRefLine) {
                Pen refPen(dark ? Color(75, 255, 255, 255) : Color(85, 15, 23, 42), 1.2f);
                refPen.SetDashStyle(DashStyleDash);
                g.DrawLine(&refPen, plot.X, plot.Y, plot.GetRight(), plot.GetBottom());
            }

            struct LineDef { std::string id; std::wstring name; Color col; };
            std::string suf = trendWeekly ? "_7d" : "_5h";
            std::vector<LineDef> lines;
            if (trendSeries == 0 || trendSeries == 1) lines.push_back({"gemini" + suf, L"Gemini", dark ? Color(255, 96, 165, 250) : Color(255, 37, 99, 235)});
            if (trendSeries == 0 || trendSeries == 2) lines.push_back({"claude" + suf, L"Claude", dark ? Color(255, 251, 191, 36) : Color(255, 217, 119, 6)});
            if (trendSeries == 0 || trendSeries == 3) lines.push_back({"codex" + suf, L"Codex", dark ? Color(255, 52, 211, 153) : Color(255, 5, 150, 105)});

            int64_t now = utcNow();
            int64_t spanSec = int64_t(trendWeekly ? 10080 : 300) * 60;
            int64_t tEnd = now + spanSec / 3;
            int64_t tStart = tEnd - spanSec;
            for (auto &ld : lines) {
                if (auto *hs = app->history.find(ld.id); hs && hs->resetsAt > 0) {
                    tEnd = hs->resetsAt;
                    tStart = tEnd - int64_t(hs->windowMins > 0 ? hs->windowMins : (trendWeekly ? 10080 : 300)) * 60;
                    break;
                }
            }

            drawUiText(g, formatLocalTime(tStart, trendWeekly), RectF(plot.X, plot.GetBottom() + pxf(5), pxf(80), pxf(15)), pxf(10.5), pal.muted, false, false);
            drawUiText(g, L"重置 " + formatLocalTime(tEnd, trendWeekly), RectF(plot.GetRight() - pxf(105), plot.GetBottom() + pxf(5), pxf(105), pxf(15)), pxf(10.5), pal.muted, false, false, true);

            std::wstring hoverInfo;
            int64_t hoverT = 0;
            if (trendHoverX >= int(plot.X) && trendHoverX <= int(plot.GetRight())) {
                double frac = double(trendHoverX - plot.X) / std::max(1.0, double(plot.Width));
                hoverT = tStart + int64_t(frac * double(tEnd - tStart));
                Pen crossPen(dark ? Color(95, 255, 255, 255) : Color(115, 15, 23, 42), 1.f);
                crossPen.SetDashStyle(DashStyleDot);
                g.DrawLine(&crossPen, float(trendHoverX), plot.Y, float(trendHoverX), plot.GetBottom());
                hoverInfo = L"时间 " + formatLocalTime(hoverT, trendWeekly) + L"  ";
            }

            bool anyPoints = false;
            for (auto &ld : lines) {
                auto *hs = app->history.find(ld.id);
                if (!hs || hs->points.empty()) continue;
                anyPoints = true;
                std::vector<PointF> pts;
                for (auto &pt : hs->points) {
                    double xf = std::clamp(double(pt.t - tStart) / std::max<double>(60.0, double(tEnd - tStart)), 0.0, 1.0);
                    double yf = std::clamp(1.0 - pt.remaining / 100.0, 0.0, 1.0);
                    pts.emplace_back(plot.X + float(xf) * plot.Width, plot.Y + float(yf) * plot.Height);
                }
                if (pts.size() >= 2) {
                    Pen lp(ld.col, 2.4f);
                    lp.SetStartCap(LineCapRound); lp.SetEndCap(LineCapRound); lp.SetLineJoin(LineJoinRound);
                    g.DrawCurve(&lp, pts.data(), int(pts.size()), 0.25f);
                }
                SolidBrush dot(ld.col);
                auto &last = pts.back();
                g.FillEllipse(&dot, last.X - 3.5f, last.Y - 3.5f, 7.f, 7.f);

                if (hoverT > 0) {
                    // Find nearest sampled point
                    const HistoryPoint *nearest = &hs->points.front();
                    for (auto &pt : hs->points)
                        if (std::abs(pt.t - hoverT) < std::abs(nearest->t - hoverT)) nearest = &pt;
                    hoverInfo += ld.name + L" " + std::to_wstring(int(std::lround(nearest->remaining))) + L"%   ";
                }
            }

            if (!anyPoints) {
                drawUiText(g, L"正在积累本周期采样数据，刷新后将自动绘制折线图...", plot, pxf(12), pal.muted, false, true);
            }

            // Legend / Hover Readout Footer
            std::wstring leg;
            if (!hoverInfo.empty()) {
                leg = hoverInfo;
            } else {
                leg = L"● Gemini(蓝)   ● Claude(琥珀)   ● Codex(翠绿)   ·  移动鼠标至图上查看精确采样点";
            }
            drawUiText(g, leg, RectF(chartCard.X + pxf(14), chartCard.GetBottom() - pxf(28), chartCard.Width - pxf(28), pxf(18)),
                       pxf(11), pal.secondary, false, false);
        }
        y += pxf(296);
    }

    // =========================================================================
    // PAGE 4: Antigravity (AGY)
    // =========================================================================
    else if (page == 4) {
        pageHeader(L"Antigravity (AGY)", L"任务栏精简显示 Gemini 5h/7d，悬浮卡完整展示 Gemini + Claude 四条额度与 AI Credits。");
        drawToggleRow(IdAgyEnable, L"启用 Antigravity 额度监控", L"与悬浮卡顶部 AGY 开关同步（三项不可全关）。", draft.agyEnabled);
        drawDropdownRow(IdAgyFollow, L"显示时机", L"可始终常驻，或仅在 Antigravity 桌面端运行时显现。",
                        draft.agyFollowApp ? L"跟随 Antigravity 运行" : L"始终常驻显示");
        drawToggleRow(IdAgy5h, L"任务栏显示 Gemini 5 小时额度", L"控制任务栏主条上的 5h 槽位。", draft.agyShow5h);
        drawToggleRow(IdAgy7d, L"任务栏显示 Gemini 每周额度", L"控制任务栏主条上的 7d 槽位。", draft.agyShow7d);
        drawToggleRow(IdAgyCredits, L"悬浮卡显示 AI Credits 余额", L"开启后在 Antigravity 悬浮卡右上角展示实时 AI Credits 余额。", draft.agyShowCredits);
        std::wstring planVal = draft.agyPlanBadge == "auto" ? L"自动检测"
                             : (draft.agyPlanBadge == "none" ? L"隐藏徽章" : wide(draft.agyPlanBadge));
        drawDropdownRow(IdAgyPlan, L"订阅计划徽章", L"因 agy CLI 暂不返回订阅档位，可手动指定 Plus / Pro / Ultra 显示。", planVal);

        auto detected = findAgyBinary(draft.agyPath);
        std::wstring pathSub = detected.empty() ? L"未检测到 agy.exe，点击右侧一键安装官方组件"
                                                : L"当前使用：" + detected.wstring();
        drawActionRow(IdAgyBrowse, L"Antigravity CLI (agy) 路径", pathSub, L"浏览...");
        drawActionRow(IdAgyInstall, L"一键安装官方 agy 组件", L"安装后自动复用 Antigravity 桌面端登录态，无需用命令行。", L"安装官方 agy");
        drawToggleRow(IdAgyStatusLine, L"启用 agy StatusLine 亚秒级实时联动", L"CLI 活跃时通过官方 statusLine 钩子秒级同步至任务栏。", draft.agyUseStatusLine);
        drawDropdownRow(IdAgyInterval, L"自动刷新间隔", L"保存后立即生效。", std::to_wstring(draft.agyInterval) + L" 秒");
    }

    // =========================================================================
    // PAGE 5: Codex (CDX)
    // =========================================================================
    else if (page == 5) {
        pageHeader(L"Codex (CDX)", L"自动复用本机 Codex 桌面端自带的 codex.exe，支持切号热同步与重置卡监控。");
        drawToggleRow(IdCdxEnable, L"启用 Codex 额度监控", L"与悬浮卡顶部 CDX 开关同步（关闭后停用后台进程）。", draft.cdxEnabled);
        drawDropdownRow(IdCdxFollow, L"显示时机", L"默认始终常驻，也可跟随 ChatGPT / Codex 桌面进程启停。",
                        draft.cdxFollowApp ? L"跟随 ChatGPT / Codex 运行" : L"始终常驻显示");
        drawToggleRow(IdCdx5h, L"任务栏显示 5 小时额度", L"Plus 默认显示，Pro 系列默认隐藏，可手动覆盖。", draft.cdxHourVisible(app->cdx));
        drawToggleRow(IdCdx7d, L"任务栏显示每周额度", L"与 5 小时额度可独立开关。", draft.cdxWeekVisible(app->cdx));
        drawActionRow(IdCdxPlanDef, L"按套餐自动选择", L"恢复 Plus 两项、Pro 系列仅周额度默认。", L"恢复套餐默认");
        drawToggleRow(IdCdxResetCards, L"悬浮卡显示重置卡与最近过期时间", L"0 张时自动隐藏；旧版 CLI 无过期字段时自动仅显示张数。", draft.cdxShowResetCards);
        auto detectedC = findCodexBinary(draft.cdxPath);
        std::wstring cSub = detectedC.empty() ? L"未检测到 codex.exe，请手动指定" : L"当前使用：" + detectedC.wstring();
        drawActionRow(IdCdxBrowse, L"Codex CLI 路径", cSub, L"浏览...");
        drawDropdownRow(IdCdxInterval, L"自动刷新间隔", L"同时监听 account/rateLimits/updated 实时事件。", std::to_wstring(draft.cdxInterval) + L" 秒");
    }

    // =========================================================================
    // PAGE 6: DeepSeek (DSH)
    // =========================================================================
    else if (page == 6) {
        pageHeader(L"DeepSeek (DSH)", L"显示账户余额、北京时间当日消费、每小时柱图及新版模型（deepseek-v4-pro / flash）明细。");
        drawToggleRow(IdDshEnable, L"启用 DeepSeek (DSH) 监控", L"与悬浮卡顶部 DSH 开关同步，支持合体或独立拖动。", draft.dshEnabled);
        drawDropdownRow(IdDshFollow, L"显示时机", L"默认始终常驻，也可仅随 Harness 运行显示。",
                        draft.dshFollowHarness ? L"仅随 Harness 运行显示" : L"始终常驻显示");
        drawToggleRow(IdDshIcon, L"显示 DeepSeek 鲸鱼图标", L"关闭仅隐藏图标，保留余额与今日消费文本。", draft.dshShowIcon);

        std::wstring credState = !tokenStatus.empty() ? tokenStatus
                                 : (deepSeekCredential().empty() ? L"当前未保存凭证；可点击右侧从 Edge/Chrome 一键获取"
                                                                 : L"已安全保存于 Windows 凭据管理器（输入框留空即保留）");
        drawActionRow(IdDshAcquire, L"平台登录凭证（userToken）", credState, tokenBusy ? L"正在获取..." : L"一键获取凭证");
        // Space reserved for native password EDIT box + Clear button on the right
        RectF clrCred(cx + cw - pxf(96), y + pxf(2), pxf(96), pxf(28));
        drawPanel(g, clrCred, pxf(6), hoverId == IdDshClearCred ? pal.active : pal.hover, pal.border);
        drawUiText(g, clearDshCred ? L"将清除凭证" : L"清除凭证", clrCred, pxf(12), clearDshCred ? pal.warn : pal.ink, false, true);
        addHit(IdDshClearCred, clrCred, 0);
        y += pxf(42);

        drawDropdownRow(IdDshInterval, L"DeepSeek 刷新间隔", L"账单按北京时间（UTC+8）零点切日。", std::to_wstring(draft.dshInterval / 60) + L" 分钟");
    }

    // =========================================================================
    // PAGE 7: 高级 (Advanced)
    // =========================================================================
    else if (page == 7) {
        pageHeader(L"高级", L"全局手动刷新、配置与程序目录访问、退出与便携卸载。");
        drawActionRow(IdAdvRefresh, L"立即刷新全部数据源", L"立刻同步刷新 Antigravity、Codex 与 DeepSeek 额度。", L"全部立即刷新");
        drawActionRow(IdAdvOpenDir, L"程序所在文件夹", L"在文件资源管理器中定位当前运行程序。", L"打开程序目录");
        drawActionRow(IdAdvOpenData, L"配置与历史数据目录", dataDirectory().wstring(), L"打开配置目录");
        drawActionRow(IdAdvUninstall, L"便携卸载程序", L"清理开机自启、配置与本程序，保留无关文件及软件本体。", L"卸载程序", true);
        drawActionRow(IdAdvExit, L"退出额度工具", L"停止任务栏显示、悬浮卡与全部后台监听。", L"退出工具", true);
        drawUiText(g, L"AGY 与 Codex 复用本机官方登录态，不保存任何账号密码；DeepSeek 凭证单独存于 Windows 凭据管理器。",
                   RectF(cx, y + pxf(6), cw, pxf(24)), pxf(11), pal.muted, false, false);
        y += pxf(34);
    }

    float contentTotalH = (y + float(scrollY)) - (topBarH + pxf(8));
    maxScroll = std::max(0, int(std::ceil(contentTotalH - viewR.Height + pxf(16))));
    scrollY = std::clamp(scrollY, 0, maxScroll);

    g.Restore(savedClip);

    // Slim custom scrollbar
    if (maxScroll > 0) {
        float sbH = viewR.Height - pxf(16);
        float thumbH = std::max(pxf(30), sbH * (viewR.Height / (viewR.Height + float(maxScroll))));
        float thumbY = viewR.Y + pxf(8) + (sbH - thumbH) * (float(scrollY) / float(maxScroll));
        fillRound(g, RectF(float(W) - pxf(10), thumbY, pxf(5), thumbH), pxf(2.5), pal.thumb);
    }

    // Bottom footer bar (Cancel / Save)
    {
        Pen fp(pal.border, 1.f);
        g.DrawLine(&fp, sideW, float(H) - footH, float(W), float(H) - footH);
        RectF rSave(float(W) - pxf(24 + 92), float(H) - footH + pxf(13), pxf(92), pxf(30));
        RectF rCancel(rSave.X - pxf(10 + 78), rSave.Y, pxf(78), pxf(30));
        drawPanel(g, rCancel, pxf(6), hoverId == BtnCancel ? pal.active : pal.hover, pal.border);
        drawUiText(g, L"取消", rCancel, pxf(12.5), pal.ink, false, true);
        fillRound(g, rSave, pxf(6), hoverId == BtnSave ? Color(255, 59, 130, 246) : Color(255, 37, 99, 235));
        drawUiText(g, L"保存更改", rSave, pxf(12.5), Color(255, 255, 255, 255), true, true);
        hits.push_back({BtnCancel, {LONG(rCancel.X), LONG(rCancel.Y), LONG(rCancel.GetRight()), LONG(rCancel.GetBottom())}, 0});
        hits.push_back({BtnSave, {LONG(rSave.X), LONG(rSave.Y), LONG(rSave.GetRight()), LONG(rSave.GetBottom())}, 0});
    }

    syncTokenEditVisibility();
    InvalidateRect(window, nullptr, FALSE);
}

static int showChoiceMenu(HWND owner, POINT screenPt, const std::vector<std::wstring> &items, int current) {
    HMENU m = CreatePopupMenu();
    for (size_t i = 0; i < items.size(); ++i)
        AppendMenuW(m, MF_STRING | (int(i) == current ? MF_CHECKED : 0), i + 1, items[i].c_str());
    UINT cmd = TrackPopupMenu(m, TPM_LEFTALIGN | TPM_TOPALIGN | TPM_RETURNCMD, screenPt.x, screenPt.y, 0, owner, nullptr);
    DestroyMenu(m);
    return cmd ? int(cmd - 1) : -1;
}

bool SettingsWindow::pickColor(std::string &hexTarget) {
    static COLORREF custom[16]{};
    Color cur = parseColor(hexTarget, Color(255, 96, 165, 250));
    CHOOSECOLORW cc{sizeof(cc)};
    cc.hwndOwner = window;
    cc.rgbResult = RGB(cur.GetR(), cur.GetG(), cur.GetB());
    cc.lpCustColors = custom;
    cc.Flags = CC_FULLOPEN | CC_RGBINIT;
    if (!ChooseColorW(&cc)) return false;
    hexTarget = hexColor(Color(255, GetRValue(cc.rgbResult), GetGValue(cc.rgbResult), GetBValue(cc.rgbResult)));
    return true;
}

bool SettingsWindow::browseExe(std::wstring &target, const wchar_t *title) {
    wchar_t buf[MAX_PATH]{};
    wcsncpy_s(buf, target.c_str(), _TRUNCATE);
    OPENFILENAMEW ofn{sizeof(ofn)};
    ofn.hwndOwner = window;
    ofn.lpstrFilter = L"可执行文件 (*.exe)\0*.exe\0所有文件 (*.*)\0*.*\0";
    ofn.lpstrFile = buf;
    ofn.nMaxFile = MAX_PATH;
    ofn.lpstrTitle = title;
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST;
    if (!GetOpenFileNameW(&ofn)) return false;
    target = buf;
    return true;
}

void SettingsWindow::startBrowserTokenFetch() {
    if (tokenBusy) return;
    tokenStop = false;
    tokenBusy = true;
    tokenStatus = L"正在读取 Edge / Chrome DeepSeek 登录凭证...";
    render();
    if (tokenThread.joinable()) tokenThread.join();
    HWND hwnd = window;
    tokenThread = std::thread([this, hwnd]() {
        auto *res = new BrowserTokenResult(acquireDefaultBrowserDeepSeekToken(hwnd, tokenStop));
        if (!PostMessageW(hwnd, MsgTokenDone, 0, reinterpret_cast<LPARAM>(res))) delete res;
    });
}

void SettingsWindow::handleSliderMove(POINT pt) {
    for (auto &h : hits) {
        if (h.id == activeSlider) {
            double frac = std::clamp(double(pt.x - h.rect.left) / std::max(1.0, double(h.rect.right - h.rect.left)), 0.0, 1.0);
            if (activeSlider == IdScaleSlider) draft.scale = std::round((0.6 + frac * 0.8) * 20.0) / 20.0;
            else if (activeSlider == IdFlyoutScaleSlider) draft.flyoutScale = std::round((0.7 + frac * 0.7) * 20.0) / 20.0;
            else if (activeSlider == IdBgOpSlider) draft.backgroundOpacity = int(std::lround(frac * 100.0));
            else if (activeSlider == IdFgOpSlider) draft.iconOpacity = int(std::lround(10.0 + frac * 90.0));
            render();
            return;
        }
    }
}

void SettingsWindow::handleHover(POINT pt) {
    int next = 0;
    for (auto &h : hits) if (PtInRect(&h.rect, pt)) { next = h.id; break; }
    bool needRedraw = (next != hoverId);
    hoverId = next;
    if (page == 3) {
        int nextX = PtInRect(&trendPlotRect, pt) ? pt.x : -1;
        if (nextX != trendHoverX) { trendHoverX = nextX; needRedraw = true; }
    }
    if (needRedraw) render();
}

void SettingsWindow::handleWheel(int delta) {
    if (maxScroll <= 0) return;
    scrollY = std::clamp(scrollY + (delta < 0 ? px(44) : -px(44)), 0, maxScroll);
    render();
}

bool SettingsWindow::saveDraft() {
    setStartup(startupDraft);
    configureAgyStatusLineHook(draft.agyUseStatusLine);
    if (tokenEdit) {
        wchar_t buf[4096]{};
        GetWindowTextW(tokenEdit, buf, 4096);
        auto entered = normalizeDeepSeekCredential(utf8(buf));
        if (clearDshCred) {
            saveDeepSeekCredential("");
        } else if (!entered.empty()) {
            if (!validDeepSeekCredential(entered)) {
                MessageBoxW(window, L"DeepSeek 凭证格式无效（请粘贴网页 Local Storage 中的 userToken，不要填 sk- API Key）。",
                            L"提示", MB_OK | MB_ICONWARNING);
                return false;
            }
            saveDeepSeekCredential(entered);
        }
    }
    app->applySettings(draft, true);
    ShowWindow(window, SW_HIDE);
    return true;
}

void SettingsWindow::handleClick(POINT pt) {
    HitItem *hit = nullptr;
    for (auto &h : hits) if (PtInRect(&h.rect, pt)) { hit = &h; break; }
    if (!hit) return;

    int id = hit->id;
    POINT menuPt{hit->rect.left, hit->rect.bottom + 2};
    ClientToScreen(window, &menuPt);

    if (id >= NavBase && id < NavBase + 8) { selectPage(id - NavBase); return; }
    if (id == BtnCancel) { ShowWindow(window, SW_HIDE); return; }
    if (id == BtnSave) { saveDraft(); return; }
    if (hit->type == 3) { activeSlider = id; SetCapture(window); handleSliderMove(pt); return; }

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
            int c = showChoiceMenu(window, menuPt, {L"合体一条（AGY | CDX | DSH）", L"拆分为独立条（可互换）"}, draft.merged ? 0 : 1);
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
        case IdColReset:
            draft.agy5hColor = "#60A5FA"; draft.agy7dColor = "#A78BFA";
            draft.cdx5hColor = "#EF4444"; draft.cdx7dColor = "#38BDF8";
            render(); break;
        case IdWarnColor: draft.warnColoring = !draft.warnColoring; render(); break;
        case IdPreviewAnim: animPreviewStart = int64_t(GetTickCount64()); render(); break;
        case IdShowIcons: draft.showBrandIcons = !draft.showBrandIcons; render(); break;
        case IdLetters: draft.letters = !draft.letters; render(); break;
        case IdShowRemaining: draft.prefMut().remaining = !draft.prefMut().remaining; render(); break;
        case IdShowPercent: draft.prefMut().percent = !draft.prefMut().percent; render(); break;
        case IdAnimate: draft.prefMut().animate = !draft.prefMut().animate; render(); break;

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
        case IdNotifyGemReset: draft.notifyGeminiReset = !draft.notifyGeminiReset; render(); break;
        case IdNotifyClaReset: draft.notifyClaudeReset = !draft.notifyClaudeReset; render(); break;
        case IdNotifyCdxReset: draft.notifyCodexReset = !draft.notifyCodexReset; render(); break;
        case IdNotifyOnlyUsed: draft.notifyOnlyIfUsed = !draft.notifyOnlyIfUsed; render(); break;
        case IdNotifyLow5h: draft.notifyLow5h = !draft.notifyLow5h; render(); break;
        case IdNotifyLow7d: draft.notifyLow7d = !draft.notifyLow7d; render(); break;
        case IdNotifyCardAdd: draft.notifyCardAdded = !draft.notifyCardAdded; render(); break;
        case IdNotifyCardTmr: draft.notifyCardTomorrow = !draft.notifyCardTomorrow; render(); break;
        case IdNotifyCard1h: draft.notifyCardOneHour = !draft.notifyCardOneHour; render(); break;

        case IdTrendAll: case IdTrendGem: case IdTrendCla: case IdTrendCdx: case IdTrendDsh:
            trendSeries = id - IdTrendAll; render(); break;
        case IdTrendWin5h: trendWeekly = false; render(); break;
        case IdTrendWin7d: trendWeekly = true; render(); break;
        case IdTrendRef: trendRefLine = !trendRefLine; render(); break;
        case IdTrendClear: app->history.clear(); render(); break;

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

        case IdAdvRefresh: app->refreshAll(true); break;
        case IdAdvOpenDir: ShellExecuteW(window, L"open", executablePath().parent_path().c_str(), nullptr, nullptr, SW_SHOWNORMAL); break;
        case IdAdvOpenData: ShellExecuteW(window, L"open", dataDirectory().c_str(), nullptr, nullptr, SW_SHOWNORMAL); break;
        case IdAdvUninstall: app->portableUninstall(); break;
        case IdAdvExit: PostQuitMessage(0); break;
    }
}

LRESULT CALLBACK SettingsWindow::wndProc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    auto *self = reinterpret_cast<SettingsWindow *>(GetWindowLongPtrW(h, GWLP_USERDATA));
    if (msg == WM_NCCREATE) {
        auto *cs = reinterpret_cast<CREATESTRUCTW *>(lp);
        self = static_cast<SettingsWindow *>(cs->lpCreateParams);
        SetWindowLongPtrW(h, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
        return TRUE;
    }
    if (!self) return DefWindowProcW(h, msg, wp, lp);

    LRESULT dwmRes = 0;
    if (DwmDefWindowProc(h, msg, wp, lp, &dwmRes)) return dwmRes;

    switch (msg) {
        case WM_NCCALCSIZE:
            if (wp) {
                auto *p = reinterpret_cast<NCCALCSIZE_PARAMS *>(lp);
                int fx = GetSystemMetrics(SM_CXSIZEFRAME) + GetSystemMetrics(SM_CXPADDEDBORDER);
                int fy = GetSystemMetrics(SM_CYSIZEFRAME) + GetSystemMetrics(SM_CXPADDEDBORDER);
                p->rgrc[0].left += fx;
                p->rgrc[0].right -= fx;
                p->rgrc[0].bottom -= fy;
                return 0;
            }
            break;
        case WM_GETMINMAXINFO: {
            auto *mmi = reinterpret_cast<MINMAXINFO *>(lp);
            mmi->ptMinTrackSize.x = self->px(680);
            mmi->ptMinTrackSize.y = self->px(460);
            return 0;
        }
        case WM_NCHITTEST: {
            POINT pt{GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
            RECT wr{}; GetWindowRect(h, &wr);
            int b = self->px(8);
            bool left = pt.x < wr.left + b;
            bool right = pt.x >= wr.right - b;
            bool top = pt.y < wr.top + b;
            bool bottom = pt.y >= wr.bottom - b;
            if (!IsZoomed(h)) {
                if (top && left) return HTTOPLEFT;
                if (top && right) return HTTOPRIGHT;
                if (bottom && left) return HTBOTTOMLEFT;
                if (bottom && right) return HTBOTTOMRIGHT;
                if (left) return HTLEFT;
                if (right) return HTRIGHT;
                if (top) return HTTOP;
                if (bottom) return HTBOTTOM;
            }
            if (pt.y < wr.top + self->px(36) && pt.x < wr.right - self->px(140)) return HTCAPTION;
            return HTCLIENT;
        }
        case WM_SIZE:
            self->render();
            return 0;
        case WM_DPICHANGED: {
            self->dpi = HIWORD(wp);
            if (auto *sug = reinterpret_cast<const RECT *>(lp)) {
                SetWindowPos(h, nullptr, sug->left, sug->top,
                             sug->right - sug->left, sug->bottom - sug->top,
                             SWP_NOZORDER | SWP_NOACTIVATE);
            }
            self->render();
            return 0;
        }
        case WM_SETCURSOR:
            if (LOWORD(lp) == HTCLIENT) {
                SetCursor(LoadCursorW(nullptr, self->hoverId > 0 ? IDC_HAND : IDC_ARROW));
                return TRUE;
            }
            break;
        case WM_MOUSEMOVE:
            if (self->activeSlider) self->handleSliderMove({GET_X_LPARAM(lp), GET_Y_LPARAM(lp)});
            else self->handleHover({GET_X_LPARAM(lp), GET_Y_LPARAM(lp)});
            return 0;
        case WM_LBUTTONDOWN:
            self->handleClick({GET_X_LPARAM(lp), GET_Y_LPARAM(lp)});
            return 0;
        case WM_LBUTTONUP:
            if (self->activeSlider) { self->activeSlider = 0; ReleaseCapture(); }
            return 0;
        case WM_MOUSEWHEEL:
            self->handleWheel(GET_WHEEL_DELTA_WPARAM(wp));
            return 0;
        case WM_TIMER:
            if (wp == 2 && self->animPreviewStart >= 0 && self->page == 0) {
                if (int64_t(GetTickCount64()) - self->animPreviewStart > 700) self->animPreviewStart = -1;
                self->render();
            }
            return 0;
        case MsgTokenDone: {
            std::unique_ptr<BrowserTokenResult> res(reinterpret_cast<BrowserTokenResult *>(lp));
            self->tokenBusy = false;
            if (res && res->error.empty() && !res->token.empty()) {
                try {
                    saveDeepSeekCredential(res->token);
                    self->clearDshCred = false;
                    self->tokenStatus = L"获取成功并已安全保存！正在刷新余额...";
                    self->app->refreshAll(true);
                } catch (...) {
                    self->tokenStatus = L"凭据管理器写入失败，请手动粘贴";
                }
            } else if (res) {
                self->tokenStatus = res->error;
            }
            self->render();
            return 0;
        }
        case WM_CTLCOLOREDIT: {
            HDC dc = reinterpret_cast<HDC>(wp);
            bool dark = self->draft.effectiveDark();
            SetTextColor(dc, dark ? RGB(240, 242, 248) : RGB(24, 27, 34));
            SetBkColor(dc, dark ? RGB(28, 30, 38) : RGB(255, 255, 255));
            if (self->editBrush) DeleteObject(self->editBrush);
            self->editBrush = CreateSolidBrush(dark ? RGB(28, 30, 38) : RGB(255, 255, 255));
            return reinterpret_cast<LRESULT>(self->editBrush);
        }
        case WM_CLOSE:
            ShowWindow(h, SW_HIDE);
            return 0;
        case WM_ERASEBKGND:
            return 1;
        case WM_PAINT: {
            PAINTSTRUCT ps{};
            HDC dc = BeginPaint(h, &ps);
            if (self->canvas)
                BitBlt(dc, 0, 0, self->canvas->width, self->canvas->height, self->canvas->dc, 0, 0, SRCCOPY);
            EndPaint(h, &ps);
            return 0;
        }
    }
    return DefWindowProcW(h, msg, wp, lp);
}

} // namespace aqb
