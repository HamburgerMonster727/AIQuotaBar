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
constexpr int IdOrderUpBase = 320;    // 320..324
constexpr int IdOrderDownBase = 325;  // 325..329
constexpr int IdOrderReset = 330;
constexpr int IdColMmx5h = 331;
constexpr int IdColMmx7d = 332;
constexpr int IdAppSubTabBase = 335;  // 335..337 (布局与排序 / 样式与配色 / 显示细节)
constexpr int IdPreviewWarnSim = 339;
constexpr int IdStylePillBase = 340;  // 340..346 (7 styles)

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
constexpr int IdNotifyDshLow = 511;
constexpr int IdNotifyMimoLow = 512;
constexpr int IdNotifyAgy5h = 513;
constexpr int IdNotifyAgy7d = 514;
constexpr int IdNotifyCdx5h = 515;
constexpr int IdNotifyCdx7d = 516;
constexpr int IdNotifyMuteFs = 517;
constexpr int IdNotifyQuiet = 518;
constexpr int IdNotifyQuietStart = 519;
constexpr int IdNotifyDshPresetBase = 520;   // 520..523 (5, 10, 20, 50)
constexpr int IdNotifyMimoPresetBase = 525;  // 525..528 (5, 10, 20, 50)
constexpr int IdNotifyAgy5hPresetBase = 530; // 530..533 (10, 20, 30, 50)
constexpr int IdNotifyAgy7dPresetBase = 535; // 535..538 (5, 10, 20, 30)
constexpr int IdNotifyCdx5hPresetBase = 540; // 540..543 (10, 20, 30, 50)
constexpr int IdNotifyCdx7dPresetBase = 545; // 545..548 (5, 10, 20, 30)
constexpr int IdNotifyQuietEnd = 550;
constexpr int IdNotifyQuietAllowZero = 551;
constexpr int IdNotifySubTabBase = 555; // 555..557 (预警阈值 / 重置与重置卡 / 勿扰模式)
constexpr int IdNotifyMmxReset = 560;
constexpr int IdNotifyMmx5h = 561;
constexpr int IdNotifyMmx7d = 562;
constexpr int IdNotifyMmx5hPresetBase = 570; // 570..573
constexpr int IdNotifyMmx7dPresetBase = 575; // 575..578

// Data Statistics (Page 3) IDs
constexpr int IdStatsOverview = 649; // -1: 总览
constexpr int IdStatsPlatBase = 650; // 650..654 (AGY, CDX, DSH, MiMo, MiniMax)
constexpr int IdStatsRange7 = 655;
constexpr int IdStatsRange30 = 656;
constexpr int IdStatsMetricTok = 657;
constexpr int IdStatsMetricPct = 658;
constexpr int IdStatsRefresh = 659;
constexpr int IdStatsOvCost = 690;
constexpr int IdStatsOvTok = 691;
constexpr int IdStatsBarBase = 660;  // 660..689 (up to 30 clickable bars)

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
constexpr int IdAgyShowStats = 712;
constexpr int IdAgyStatsMetric = 713;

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
constexpr int IdCdxShowStats = 810;
constexpr int IdCdxStatsMetric = 811;

// MiniMax (M Plan) IDs
constexpr int IdMmxEnable = 851;
constexpr int IdMmx5h = 852;
constexpr int IdMmx7d = 853;
constexpr int IdMmxShowStats = 855;
constexpr int IdMmxRegion = 856;
constexpr int IdMmxInterval = 857;
constexpr int IdMmxTest = 858;
constexpr int IdMmxClearApi = 859;
constexpr int IdMmxPlan = 863;

// DeepSeek IDs
constexpr int IdDshEnable = 901;
constexpr int IdDshFollow = 902;
constexpr int IdDshIcon = 903;
constexpr int IdDshAcquire = 904;
constexpr int IdDshClearCred = 905;
constexpr int IdDshInterval = 906;

// MiMo IDs
constexpr int IdMimoEnable = 951;
constexpr int IdMimoIcon = 952;
constexpr int IdMimoTest = 953;
constexpr int IdMimoClearCred = 954;
constexpr int IdMimoInterval = 955;

// Advanced IDs
constexpr int IdAdvRefresh = 1001;
constexpr int IdAdvOpenDir = 1002;
constexpr int IdAdvOpenData = 1003;
constexpr int IdAdvUninstall = 1004;
constexpr int IdAdvExit = 1005;

constexpr UINT MsgTokenDone = WM_APP + 50;
constexpr UINT MsgMiMoTestDone = WM_APP + 51;
constexpr UINT MsgMiniMaxTestDone = WM_APP + 52;

const wchar_t *NavLabels[10] = {
    L"外观", L"常规", L"通知", L"数据统计", L"Antigravity", L"Codex", L"MiniMax", L"DeepSeek", L"MiMo", L"高级"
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

    auto makeOpaqueChild = [](HWND ed) {
        if (!ed) return;
        LONG_PTR ex = GetWindowLongPtrW(ed, GWL_EXSTYLE);
        SetWindowLongPtrW(ed, GWL_EXSTYLE, ex | WS_EX_LAYERED);
        SetLayeredWindowAttributes(ed, 0, 255, LWA_ALPHA);
    };

    editFont = CreateFontW(-px(13), 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                           OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                           DEFAULT_PITCH | FF_SWISS, L"Segoe UI");
    tokenEdit = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"",
                                WS_CHILD | ES_AUTOHSCROLL | ES_PASSWORD,
                                0, 0, 100, 26, window, reinterpret_cast<HMENU>(2001),
                                GetModuleHandleW(nullptr), nullptr);
    SendMessageW(tokenEdit, WM_SETFONT, reinterpret_cast<WPARAM>(editFont), TRUE);
    SendMessageW(tokenEdit, EM_SETCUEBANNER, TRUE, reinterpret_cast<LPARAM>(L"粘贴 userToken（留空保留已保存凭证）"));
    makeOpaqueChild(tokenEdit);

    mimoKeyEdit = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"",
                                  WS_CHILD | ES_AUTOHSCROLL | ES_PASSWORD,
                                  0, 0, 100, 26, window, reinterpret_cast<HMENU>(2002),
                                  GetModuleHandleW(nullptr), nullptr);
    SendMessageW(mimoKeyEdit, WM_SETFONT, reinterpret_cast<WPARAM>(editFont), TRUE);
    SendMessageW(mimoKeyEdit, EM_SETCUEBANNER, TRUE, reinterpret_cast<LPARAM>(L"粘贴 MiMo sk-... API Key（留空保留已保存凭证）"));
    makeOpaqueChild(mimoKeyEdit);

    mmxApiKeyEdit = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"",
                                    WS_CHILD | ES_AUTOHSCROLL | ES_PASSWORD,
                                    0, 0, 100, 26, window, reinterpret_cast<HMENU>(2009),
                                    GetModuleHandleW(nullptr), nullptr);
    SendMessageW(mmxApiKeyEdit, WM_SETFONT, reinterpret_cast<WPARAM>(editFont), TRUE);
    SendMessageW(mmxApiKeyEdit, EM_SETCUEBANNER, TRUE, reinterpret_cast<LPARAM>(L"粘贴 M Plan 订阅 Key（sk-cp-...，留空保留已保存凭证）"));
    makeOpaqueChild(mmxApiKeyEdit);

    auto makeNumEdit = [&](int ctrlId, const wchar_t *defTxt) -> HWND {
        HWND ed = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", defTxt,
                                  WS_CHILD | ES_AUTOHSCROLL | ES_CENTER,
                                  0, 0, 56, 24, window, reinterpret_cast<HMENU>(intptr_t(ctrlId)),
                                  GetModuleHandleW(nullptr), nullptr);
        SendMessageW(ed, WM_SETFONT, reinterpret_cast<WPARAM>(editFont), TRUE);
        makeOpaqueChild(ed);
        return ed;
    };
    agy5hThreshEdit = makeNumEdit(2005, L"20");
    agy7dThreshEdit = makeNumEdit(2006, L"10");
    cdx5hThreshEdit = makeNumEdit(2007, L"20");
    cdx7dThreshEdit = makeNumEdit(2008, L"10");
    mmx5hThreshEdit = makeNumEdit(2011, L"20");
    mmx7dThreshEdit = makeNumEdit(2012, L"10");
    dshThreshEdit = makeNumEdit(2003, L"5");
    mimoThreshEdit = makeNumEdit(2004, L"5");

    draft = app->settings;
    loadThresholdEditsFromDraft();
    startupDraft = startupEnabled();
    backdrop = configureBackdrop(window, draft.effectiveDark());
}

SettingsWindow::~SettingsWindow() {
    tokenStop = true;
    mimoTestStop = true;
    mmxTestStop = true;
    if (tokenThread.joinable()) tokenThread.join();
    if (mimoTestThread.joinable()) mimoTestThread.join();
    if (mmxTestThread.joinable()) mmxTestThread.join();
    if (editFont) DeleteObject(editFont);
    if (editBrush) DeleteObject(editBrush);
    if (window) DestroyWindow(window);
}

void SettingsWindow::reveal(HMONITOR mon, int targetPage) {
    draft = app->settings;
    startupDraft = startupEnabled();
    clearDshCred = false;
    clearMimoCred = false;
    clearMmxApiKey = false;
    tokenStatus.clear();
    mimoStatus.clear();
    mmxStatus.clear();
    if (tokenEdit) SetWindowTextW(tokenEdit, L"");
    if (mimoKeyEdit) SetWindowTextW(mimoKeyEdit, L"");
    if (mmxApiKeyEdit) SetWindowTextW(mmxApiKeyEdit, L"");
    loadThresholdEditsFromDraft();
    if (targetPage >= 0 && targetPage < 10) { page = targetPage; scrollY = 0; }
    if (page == 3) {
        app->refreshLocalStatsAsync(true, true);
        if (statsRange == 30 && (statsPlatform == -1 || statsPlatform == 2 || statsPlatform == 3))
            app->requestRemote30Days(statsPlatform == -1 || statsPlatform == 2, statsPlatform == -1 || statsPlatform == 3);
    }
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
    if (page == 2) syncThresholdEditsToDraft();
    page = std::clamp(p, 0, 9);
    scrollY = 0;
    hoverId = 0;
    if (page != 0 && animPreviewStart >= 0) {
        animPreviewStart = -1;
        KillTimer(window, 2);
    }
    if (page == 3) {
        app->refreshLocalStatsAsync(true, true);
        if (statsRange == 30 && (statsPlatform == -1 || statsPlatform == 2 || statsPlatform == 3))
            app->requestRemote30Days(statsPlatform == -1 || statsPlatform == 2, statsPlatform == -1 || statsPlatform == 3);
    }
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

static std::wstring formatEditableAmount(double v) {
    wchar_t buf[32]{};
    if (std::abs(v - std::round(v)) < 0.005) swprintf_s(buf, L"%.0f", std::round(v));
    else swprintf_s(buf, L"%.2f", v);
    return buf;
}

void SettingsWindow::loadThresholdEditsFromDraft() {
    if (agy5hThreshEdit) SetWindowTextW(agy5hThreshEdit, std::to_wstring(draft.notifyAgyLow5hThreshold).c_str());
    if (agy7dThreshEdit) SetWindowTextW(agy7dThreshEdit, std::to_wstring(draft.notifyAgyLow7dThreshold).c_str());
    if (cdx5hThreshEdit) SetWindowTextW(cdx5hThreshEdit, std::to_wstring(draft.notifyCdxLow5hThreshold).c_str());
    if (cdx7dThreshEdit) SetWindowTextW(cdx7dThreshEdit, std::to_wstring(draft.notifyCdxLow7dThreshold).c_str());
    if (mmx5hThreshEdit) SetWindowTextW(mmx5hThreshEdit, std::to_wstring(draft.notifyMmxLow5hThreshold).c_str());
    if (mmx7dThreshEdit) SetWindowTextW(mmx7dThreshEdit, std::to_wstring(draft.notifyMmxLow7dThreshold).c_str());
    if (dshThreshEdit) SetWindowTextW(dshThreshEdit, formatEditableAmount(draft.notifyDshLowThreshold).c_str());
    if (mimoThreshEdit) SetWindowTextW(mimoThreshEdit, formatEditableAmount(draft.notifyMimoLowThreshold).c_str());
}

void SettingsWindow::syncThresholdEditsToDraft() {
    auto readEditDbl = [](HWND ed, double &target) {
        if (!ed) return;
        wchar_t buf[64]{};
        GetWindowTextW(ed, buf, 64);
        std::wstring ws = buf;
        while (!ws.empty() && (ws.front() == L' ' || ws.front() == L'¥' || ws.front() == L'￥')) ws.erase(0, 1);
        if (ws.empty()) return;
        try {
            double v = std::stod(ws);
            if (std::isfinite(v) && v >= 0.01 && v <= 99999.0)
                target = std::round(v * 100.0) / 100.0;
        } catch (...) {}
    };
    auto readEditPct = [](HWND ed, int &target) {
        if (!ed) return;
        wchar_t buf[64]{};
        GetWindowTextW(ed, buf, 64);
        std::wstring ws = buf;
        while (!ws.empty() && ws.front() == L' ') ws.erase(0, 1);
        while (!ws.empty() && (ws.back() == L' ' || ws.back() == L'%')) ws.pop_back();
        if (ws.empty()) return;
        try {
            int v = std::stoi(ws);
            target = std::clamp(v, 1, 99);
        } catch (...) {}
    };
    readEditPct(agy5hThreshEdit, draft.notifyAgyLow5hThreshold);
    readEditPct(agy7dThreshEdit, draft.notifyAgyLow7dThreshold);
    readEditPct(cdx5hThreshEdit, draft.notifyCdxLow5hThreshold);
    readEditPct(cdx7dThreshEdit, draft.notifyCdxLow7dThreshold);
    readEditPct(mmx5hThreshEdit, draft.notifyMmxLow5hThreshold);
    readEditPct(mmx7dThreshEdit, draft.notifyMmxLow7dThreshold);
    readEditDbl(dshThreshEdit, draft.notifyDshLowThreshold);
    readEditDbl(mimoThreshEdit, draft.notifyMimoLowThreshold);
}

void SettingsWindow::syncTokenEditVisibility() {
    RECT cr{}; GetClientRect(window, &cr);
    int sideW = px(188);
    int x = sideW + px(28);
    int w = std::max(px(180), int(cr.right) - sideW - px(28 + 34 + 96 + 10));

    if (tokenEdit) {
        if (page == 7) {
            int y = px(44 + 222) - scrollY;
            bool inView = y >= px(46) && y + px(28) <= int(cr.bottom) - px(60);
            if (inView) SetWindowPos(tokenEdit, nullptr, x, y, w, px(28), SWP_NOZORDER | SWP_SHOWWINDOW | SWP_NOCOPYBITS);
            else ShowWindow(tokenEdit, SW_HIDE);
        } else {
            ShowWindow(tokenEdit, SW_HIDE);
        }
    }
    if (mimoKeyEdit) {
        if (page == 8) {
            int y = px(44 + 168) - scrollY;
            bool inView = y >= px(46) && y + px(28) <= int(cr.bottom) - px(60);
            if (inView) SetWindowPos(mimoKeyEdit, nullptr, x, y, w, px(28), SWP_NOZORDER | SWP_SHOWWINDOW | SWP_NOCOPYBITS);
            else ShowWindow(mimoKeyEdit, SW_HIDE);
        } else {
            ShowWindow(mimoKeyEdit, SW_HIDE);
        }
    }
    auto syncBox = [&](HWND ed, bool want, const RECT &r, int minTop) {
        if (!ed) return;
        bool valid = want && (r.right > r.left) && (r.bottom > r.top) &&
                     r.top >= minTop && r.bottom <= int(cr.bottom) - px(58);
        if (valid) {
            SetWindowPos(ed, nullptr, r.left, r.top, r.right - r.left, r.bottom - r.top,
                         SWP_NOZORDER | SWP_SHOWWINDOW | SWP_NOCOPYBITS);
            InvalidateRect(ed, nullptr, TRUE);
        } else {
            ShowWindow(ed, SW_HIDE);
        }
    };
    syncBox(mmxApiKeyEdit, page == 6, mmxApiKeyRect, px(44));
    bool showThresh = (page == 2 && notifySubTab == 0);
    int nTop = std::max(px(44), notifyBodyTop);
    syncBox(agy5hThreshEdit, showThresh && draft.notifyAgyLow5h, agy5hThreshRect, nTop);
    syncBox(agy7dThreshEdit, showThresh && draft.notifyAgyLow7d, agy7dThreshRect, nTop);
    syncBox(cdx5hThreshEdit, showThresh && draft.notifyCdxLow5h, cdx5hThreshRect, nTop);
    syncBox(cdx7dThreshEdit, showThresh && draft.notifyCdxLow7d, cdx7dThreshRect, nTop);
    syncBox(mmx5hThreshEdit, showThresh && draft.notifyMmxLow5h, mmx5hThreshRect, nTop);
    syncBox(mmx7dThreshEdit, showThresh && draft.notifyMmxLow7d, mmx7dThreshRect, nTop);
    syncBox(dshThreshEdit, showThresh && draft.notifyDshLowBalance, dshThreshRect, nTop);
    syncBox(mimoThreshEdit, showThresh && draft.notifyMimoLowBalance, mimoThreshRect, nTop);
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
    for (int i = 0; i < 10; ++i) {
        RectF r(pxf(12), ny, sideW - pxf(24), pxf(34));
        bool sel = (i == page);
        bool hov = (hoverId == NavBase + i);
        if (sel || hov) fillRound(g, r, pxf(7), sel ? pal.active : pal.hover);
        if (sel) fillRound(g, RectF(r.X + pxf(3), r.Y + pxf(8), pxf(3), r.Height - pxf(16)), pxf(1.5), pal.accent);
        drawUiText(g, NavLabels[i], RectF(r.X + pxf(14), r.Y, r.Width - pxf(18), r.Height),
                   pxf(13.5), sel ? pal.ink : pal.secondary, sel, false);
        hits.push_back({NavBase + i, {LONG(r.X), LONG(r.Y), LONG(r.GetRight()), LONG(r.GetBottom())}, 0});
        ny += pxf(35);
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
    // PAGE 0: 外观 (Appearance: Sticky Top Live Preview + 3 Sub-Tabs)
    // =========================================================================
    if (page == 0) {
        // Pinned fixed top area (does NOT scroll with sub-tab content)
        y = topBarH + pxf(8);
        float headerY = y;
        pageHeader(L"外观", L"上方实时预览常驻固定，切换下方分组调参即刻可见效果。");
        // Theme dropdown top-right
        std::wstring themeLbl = draft.themeMode == "dark" ? L"深色模式" : (draft.themeMode == "light" ? L"浅色模式" : L"跟随系统");
        RectF tr(cx + cw - pxf(116), headerY + pxf(2), pxf(116), pxf(28));
        drawPanel(g, tr, pxf(6), hoverId == IdTheme ? pal.active : pal.hover, pal.border);
        drawUiText(g, themeLbl + L"  ▾", tr, pxf(12), pal.ink, false, true);
        addHit(IdTheme, tr, 2);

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
        addHit(IdPreviewAnim, animBtn, 0);

        RectF warnSimBtn(animBtn.X - pxf(106), footY + pxf(4), pxf(100), pxf(20));
        Color wsFill = previewWarnSim ? Color(dark ? 60 : 220, 245, 158, 11)
                                      : (hoverId == IdPreviewWarnSim ? pal.active : pal.hover);
        Color wsEdge = previewWarnSim ? Color(255, 251, 191, 36) : pal.border;
        Color wsTxt = previewWarnSim ? (dark ? Color(255, 253, 224, 71) : Color(255, 255, 255, 255)) : pal.secondary;
        drawPanel(g, warnSimBtn, pxf(5), wsFill, wsEdge);
        drawUiText(g, L"模拟低额度预警", warnSimBtn, pxf(10.8), wsTxt, previewWarnSim, true);
        addHit(IdPreviewWarnSim, warnSimBtn, 0);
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
            addHit(IdAppSubTabBase + i, sr, 0);
        }
        y += pxf(36);

        // Switch clip to scrollable sub-tab viewport below sticky dock
        float bodyTop = y;
        viewR = RectF(viewR.X, bodyTop, viewR.Width, std::max(1.f, float(H) - footH - bodyTop));
        g.SetClip(viewR);
        y = bodyTop + pxf(2) - float(scrollY);

        if (appearSubTab == 0) {
            // SUB-TAB 0: 布局与排序
            drawDropdownRow(IdCombo, L"任务栏组合形态", L"与悬浮卡「拆分 / 合并」按钮双向同步。",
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
                addHit(IdOrderReset, resetOrdBtn, 0);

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
                    if (canL) addHit(IdOrderUpBase + i, leftBtn, 0);
                    drawPanel(g, rightBtn, pxf(4), canR && hoverId == IdOrderDownBase + i ? pal.active : pal.hover, pal.border);
                    drawUiText(g, L"→", rightBtn, pxf(11), canR ? pal.ink : pal.muted, canR, true);
                    if (canR) addHit(IdOrderDownBase + i, rightBtn, 0);
                }
                y = ordBox.GetBottom() + pxf(8);
            }

            drawSliderRow(IdScaleSlider, L"任务栏显示大小", L"60% – 140% 缩放，过大时自动适配 Win11 任务栏高度。",
                          (draft.scale - 0.6) / 0.8, std::to_wstring(int(std::lround(draft.scale * 100))) + L"%");
            drawSliderRow(IdFlyoutScaleSlider, L"悬浮毛玻璃窗口大小", L"70% – 140% 等比缩放悬浮详情卡（文字、进度条与按钮同步缩放）。",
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
                addHit(IdStylePillBase + i, sr, 0);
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
            addHit(IdColReset, rDef, 0);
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
                addHit(cp.id, cr2, 0);
                cpx += pxf(98);
            }
            y += pxf(36);

            drawToggleRow(IdWarnColor, L"低额度 / 低余额联动预警变色", L"5h / 7d 百分比与 DS / MiMo 余额低于通知预警阈值时变琥珀黄，归零变警告红。", draft.warnColoring);
            drawSliderRow(IdBgOpSlider, L"底色不透明度", L"适用于全部组件，0% 为全透明融入任务栏。",
                          draft.backgroundOpacity / 100.0, std::to_wstring(draft.backgroundOpacity) + L"%");
            drawSliderRow(IdFgOpSlider, L"内容不透明度", L"调节图形与数字透明度，最低 10%。",
                          (draft.iconOpacity - 10) / 90.0, std::to_wstring(draft.iconOpacity) + L"%");
        } else {
            // SUB-TAB 2: 显示细节
            drawToggleRow(IdShowIcons, L"显示官方品牌图标", L"在任务栏各段左侧显示 Antigravity、Codex、DeepSeek、MiMo 官方图标。", draft.showBrandIcons);
            drawToggleRow(IdLetters, L"仪表中间显示 H 和 W", L"双仪表样式中显示 H（5 小时）与 W（每周）。", draft.letters);
            drawToggleRow(IdShowRemaining, L"在图标上展示余量", L"关闭后保持完整纯色图形；按样式分别保存。", draft.pref().remaining);
            drawToggleRow(IdShowPercent, L"显示百分号", L"关闭后仅显示数字，更省任务栏宽度；按样式分别保存。", draft.pref().percent);
            drawToggleRow(IdAnimate, L"启动与额度重置动画", L"图形渐满与数字过渡动画。", draft.pref().animate);
        }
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
    // PAGE 2: 通知 (Sticky Master Toggle + 3 Sub-Tabs)
    // =========================================================================
    else if (page == 2) {
        agy5hThreshRect = agy7dThreshRect = cdx5hThreshRect = cdx7dThreshRect = {};
        mmx5hThreshRect = mmx7dThreshRect = {};
        dshThreshRect = mimoThreshRect = {};

        // Pinned fixed top area (does NOT scroll)
        y = topBarH + pxf(8);
        float hy = y;
        pageHeader(L"通知", L"按「单模型 · 单窗口」独立提醒，自定义阈值同步联动任务栏数字变色。");
        RectF testBtn(cx + cw - pxf(104), hy + pxf(2), pxf(104), pxf(28));
        drawPanel(g, testBtn, pxf(6), hoverId == IdTestToast ? pal.active : pal.hover, pal.border);
        drawUiText(g, L"发送测试通知", testBtn, pxf(12), pal.ink, false, true);
        addHit(IdTestToast, testBtn, 0);

        // Master Windows 11 Notifications Card
        RectF mCard(cx, y, cw, pxf(46));
        drawPanel(g, mCard, pxf(9), pal.card, pal.border);
        drawUiText(g, L"启用 Windows 11 系统通知", RectF(mCard.X + pxf(14), mCard.Y + pxf(6), mCard.Width - pxf(76), pxf(18)), pxf(13), pal.ink, true, false);
        drawUiText(g, L"总开关；关闭后不再向 Win11 通知中心发送任何提醒。",
                   RectF(mCard.X + pxf(14), mCard.Y + pxf(25), mCard.Width - pxf(76), pxf(15)), pxf(11), pal.muted, false, false);
        RectF mSw(mCard.GetRight() - pxf(54), mCard.Y + (mCard.Height - pxf(22)) * 0.5f, pxf(42), pxf(22));
        drawSwitch(g, mSw, draft.notifyEnabled, pal.accent, dark);
        addHit(IdNotifyMaster, mSw, 1);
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
            addHit(IdNotifySubTabBase + i, sr, 0);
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
                addHit(toggleId, RectF(box.X, box.Y, pxf(142), box.Height), 1);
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
                        addHit(presetBaseId + i, pr, 0);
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
                addHit(toggleId, RectF(box.X, box.Y, pxf(142), box.Height), 1);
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
                        addHit(presetBaseId + i, pr, 0);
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
                addHit(id, r, 1);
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
            addHit(IdNotifyOnlyUsed, oSw, 1);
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
            drawToggleRow(IdNotifyMuteFs, L"全屏应用时暂停通知",
                          L"检测到全屏游戏、视频或演示窗口时自动静默，不弹出打扰。", draft.notifyMuteFullscreen);
            drawToggleRow(IdNotifyQuiet, L"夜间勿扰时段",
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
                addHit(IdNotifyQuietStart, stBtn, 2);

                drawUiText(g, L"至", RectF(stBtn.GetRight() + pxf(6), qBox.Y, pxf(18), qBox.Height), pxf(11.5), pal.muted, false, true);
                RectF edBtn(stBtn.GetRight() + pxf(26), qBox.Y + pxf(7), pxf(64), pxf(26));
                drawPanel(g, edBtn, pxf(5), hoverId == IdNotifyQuietEnd ? pal.active : pal.hover, pal.border);
                drawUiText(g, fmtHr(draft.notifyQuietEndHour) + L" ▾", edBtn, pxf(11.5), pal.ink, false, true);
                addHit(IdNotifyQuietEnd, edBtn, 2);

                RectF zSw(qBox.GetRight() - pxf(44), qBox.Y + (qBox.Height - pxf(18)) * 0.5f, pxf(34), pxf(18));
                drawSwitch(g, zSw, draft.notifyQuietAllowZero, pal.accent, dark);
                drawUiText(g, L"余额归零（¥0.00）仍提醒",
                           RectF(edBtn.GetRight() + pxf(10), qBox.Y, zSw.X - edBtn.GetRight() - pxf(18), qBox.Height),
                           pxf(11.2), pal.secondary, false, false, true);
                addHit(IdNotifyQuietAllowZero, RectF(edBtn.GetRight() + pxf(10), qBox.Y, qBox.GetRight() - edBtn.GetRight() - pxf(10), qBox.Height), 1);
                y += pxf(48);
            }
        }
    }

    // =========================================================================
    // PAGE 3: 数据统计 (4-AI 7-Day / 30-Day Usage Statistics Hub)
    // =========================================================================
    else if (page == 3) {
        float hy = y;
        std::wstring subLine;
        if (statsPlatform == -1) {
            subLine = statsOverviewTokenMode
                ? L"汇总 Antigravity 与 Codex 本地会话每日 Token 消耗对比（零网络）。"
                : L"汇总 DeepSeek 与小米 MiMo 每日 API 消费对比及本地总 Token 概览。";
        } else if (statsPlatform == 0) {
            subLine = statsQuotaMode
                ? L"本地采样累计每日周额度消耗（最多保留 35 天，不依赖网络）。"
                : L"离线解析 ~/.gemini/antigravity/brain/*/transcript.jsonl（增量缓存，零网络）。";
        } else if (statsPlatform == 1) {
            subLine = statsQuotaMode
                ? L"自动结合 ~/.codex/sessions 历史 rate_limits 与本地采样还原近 30 日周额度消耗。"
                : L"离线解析 ~/.codex/sessions/**/*.jsonl（增量缓存，零网络）。";
        } else if (statsPlatform == 4) {
            subLine = L"本地采样累计 MiniMax 每日周额度消耗（最多保留 35 天）。";
        } else if (statsPlatform == 2) {
            subLine = statsRange == 30
                ? L"DeepSeek 官方接口按需查询近 30 日账单与模型明细（缓存 5 分钟）。"
                : L"DeepSeek 官方接口近 7 日每日消费与模型明细（北京时间 0 点切日）。";
        } else {
            subLine = statsRange == 30
                ? L"小米 MiMo 官方财务接口按需查询近 30 日账单与模型明细（缓存 5 分钟）。"
                : L"小米 MiMo 官方财务接口近 7 日每日消费与模型明细（零推理 Token 消耗）。";
        }
        pageHeader(L"数据统计", subLine);

        // Top-right controls: [近 7 天 | 近 30 天] + [↻]
        RectF rfBtn(cx + cw - pxf(30), hy + pxf(2), pxf(30), pxf(26));
        drawPanel(g, rfBtn, pxf(6), hoverId == IdStatsRefresh ? pal.active : pal.hover, pal.border);
        drawUiText(g, L"↻", rfBtn, pxf(13), pal.ink, true, true);
        addHit(IdStatsRefresh, rfBtn, 0);

        RectF r30(rfBtn.X - pxf(66), hy + pxf(2), pxf(60), pxf(26));
        RectF r7(r30.X - pxf(58), hy + pxf(2), pxf(56), pxf(26));
        drawPanel(g, r7, pxf(6), statsRange == 7 ? Color(65, 59, 130, 246) : pal.card, statsRange == 7 ? pal.accent : pal.border);
        drawPanel(g, r30, pxf(6), statsRange == 30 ? Color(65, 59, 130, 246) : pal.card, statsRange == 30 ? pal.accent : pal.border);
        drawUiText(g, L"近 7 天", r7, pxf(11), statsRange == 7 ? pal.ink : pal.secondary, statsRange == 7, true);
        drawUiText(g, L"近 30 天", r30, pxf(11), statsRange == 30 ? pal.ink : pal.secondary, statsRange == 30, true);
        addHit(IdStatsRange7, r7, 0);
        addHit(IdStatsRange30, r30, 0);

        // Row 1: Platform tabs (总览 / Antigravity / Codex / MiniMax / DeepSeek / MiMo) + mode toggle
        const wchar_t *pNames[5] = {L"Antigravity", L"Codex", L"DeepSeek", L"MiMo", L"MiniMax"};
        const Color pAcc[5] = {
            dark ? Color(255, 56, 189, 248) : Color(255, 37, 99, 235),
            dark ? Color(255, 52, 211, 153) : Color(255, 5, 150, 105),
            dark ? Color(255, 99, 102, 241) : Color(255, 79, 70, 229),
            dark ? Color(255, 255, 105, 0)  : Color(255, 234, 88, 12),
            dark ? Color(255, 244, 63, 94)  : Color(255, 225, 29, 72)
        };
        float px0 = cx;
        {
            Color ovAcc = dark ? Color(255, 76, 194, 255) : Color(255, 37, 99, 235);
            RectF ovR(px0, y, pxf(56), pxf(26));
            bool sel = (statsPlatform == -1);
            Color fill = sel ? Color(dark ? 66 : 225, ovAcc.GetR(), ovAcc.GetG(), ovAcc.GetB())
                             : (hoverId == IdStatsOverview ? pal.hover : pal.card);
            Color txt = sel ? (dark ? pal.ink : Color(255, 255, 255, 255)) : pal.secondary;
            drawPanel(g, ovR, pxf(6), fill, sel ? ovAcc : pal.border);
            drawUiText(g, L"✦ 总览", ovR, pxf(11.0), txt, sel, true);
            addHit(IdStatsOverview, ovR, 0);
            px0 += ovR.Width + pxf(5);
        }
        static const int kTabOrder[5] = {0, 1, 4, 2, 3};
        for (int ti = 0; ti < 5; ++ti) {
            int i = kTabOrder[ti];
            float pw = pxf(i == 0 ? 78 : (i == 2 ? 68 : (i == 4 ? 64 : 52)));
            RectF pr(px0, y, pw, pxf(26));
            bool sel = (statsPlatform == i);
            Color fill = sel ? Color(dark ? 62 : 225, pAcc[i].GetR(), pAcc[i].GetG(), pAcc[i].GetB())
                             : (hoverId == IdStatsPlatBase + i ? pal.hover : pal.card);
            Color edge = sel ? pAcc[i] : pal.border;
            Color txt = sel ? (dark ? pal.ink : Color(255, 255, 255, 255)) : pal.secondary;
            drawPanel(g, pr, pxf(6), fill, edge);
            drawUiText(g, pNames[i], pr, pxf(11.0), txt, sel, true);
            addHit(IdStatsPlatBase + i, pr, 0);
            px0 += pw + pxf(5);
        }

        if (statsPlatform == 0 || statsPlatform == 1) {
            RectF mPct(cx + cw - pxf(64), y, pxf(64), pxf(26));
            RectF mTok(mPct.X - pxf(70), y, pxf(68), pxf(26));
            Color acc = (statsPlatform == 1 && statsQuotaMode)
                ? (dark ? Color(255, 56, 189, 248) : Color(255, 2, 132, 199))
                : pAcc[statsPlatform];
            Color actFill(dark ? 64 : 225, acc.GetR(), acc.GetG(), acc.GetB());
            Color actTxt = dark ? pal.ink : Color(255, 255, 255, 255);
            drawPanel(g, mTok, pxf(6), !statsQuotaMode ? actFill : pal.card, !statsQuotaMode ? acc : pal.border);
            drawPanel(g, mPct, pxf(6), statsQuotaMode ? actFill : pal.card, statsQuotaMode ? acc : pal.border);
            drawUiText(g, L"Token 用量", mTok, pxf(10.8), !statsQuotaMode ? actTxt : pal.secondary, !statsQuotaMode, true);
            drawUiText(g, L"周额度 %", mPct, pxf(10.8), statsQuotaMode ? actTxt : pal.secondary, statsQuotaMode, true);
            addHit(IdStatsMetricTok, mTok, 0);
            addHit(IdStatsMetricPct, mPct, 0);
        }
        y += pxf(36);

        // Prepare unified N-day bar dataset for currently selected platform & range
        struct StatBarItem {
            std::wstring label;
            double valA = 0.0; // primary (DS / AGY / Gemini)
            double valB = 0.0; // secondary stacked (MiMo / Codex / Claude)
            double total() const { return valA + valB; }
            std::wstring topText;
            std::wstring hoverText;
        };
        std::vector<StatBarItem> bars;
        std::wstring kpiTitle[3], kpiVal[3], kpiSub[3];
        std::wstring statusNotice;
        Color barColA = (statsPlatform >= 0) ? pAcc[statsPlatform]
            : (statsOverviewTokenMode ? (dark ? Color(255, 129, 140, 248) : Color(255, 99, 102, 241))
                                      : (dark ? Color(255, 77, 107, 254) : Color(255, 59, 130, 246)));
        Color barColB = (statsPlatform >= 0)
            ? (dark ? Color(255, 251, 191, 36) : Color(255, 234, 88, 12))
            : (statsOverviewTokenMode ? (dark ? Color(255, 52, 211, 153) : Color(255, 5, 150, 105))
                                      : (dark ? Color(255, 255, 105, 0) : Color(255, 234, 88, 12)));
        Color hiInk = (statsPlatform >= 0) ? barColA : (dark ? Color(255, 76, 194, 255) : Color(255, 37, 99, 235));
        if (statsPlatform == 1 && statsQuotaMode) {
            barColA = dark ? Color(255, 56, 189, 248) : Color(255, 2, 132, 199);
            hiInk = barColA;
        }
        if (dark && statsPlatform == 2) hiInk = Color(255, 165, 180, 252);
        if (dark && statsPlatform == 3) hiInk = Color(255, 253, 186, 116);
        if (dark && statsPlatform == 4) hiInk = Color(255, 253, 164, 175);

        int nDays = (statsRange == 30) ? 30 : 7;
        int startIdx = 30 - nDays;

        // Track overview summary totals for bottom detail card
        int64_t ovSumDs = 0, ovSumMm = 0, ovSumAgyTok = 0, ovSumCdxTok = 0;
        int64_t ovSumAgyCnt = 0, ovSumCdxCnt = 0;

        if (statsPlatform == -1) {
            std::string dsCur = (statsRange == 30 && !app->dsh30.currency.empty()) ? app->dsh30.currency : app->dsh.billingCurrency();
            std::string mmCur = (statsRange == 30 && !app->mimo30.currency.empty()) ? app->mimo30.currency : app->mimo.displayCurrency();
            std::vector<DeepSeekDailyPoint> dsDays;
            std::vector<MiMoDailyPoint> mmDays;
            if (statsRange == 30) {
                if (app->dsh30Busy || app->mimo30Busy) statusNotice = L"正在拉取近 30 日 API 账单数据...";
                dsDays = app->dsh30.days;
                mmDays = app->mimo30.days;
            } else {
                if (auto it = app->dsh.daily7.find(dsCur); it != app->dsh.daily7.end()) dsDays = it->second;
                mmDays = app->mimo.daily7;
            }

            int64_t todayDs = app->dsh.todayCost(dsCur).value_or(0);
            int64_t todayMm = app->mimo.todayCost.value_or(0);

            for (int i = 0; i < nDays; ++i) {
                int offFromEnd = nDays - 1 - i;
                int64_t dC = (int(dsDays.size()) - 1 - offFromEnd >= 0) ? dsDays[size_t(int(dsDays.size()) - 1 - offFromEnd)].consumed : 0;
                int64_t mC = (int(mmDays.size()) - 1 - offFromEnd >= 0) ? mmDays[size_t(int(mmDays.size()) - 1 - offFromEnd)].consumed : 0;
                const auto &aDay = app->agyStats.days30[size_t(startIdx + i)];
                const auto &cDay = app->cdxStats.days30[size_t(startIdx + i)];

                ovSumDs += dC; ovSumMm += mC;
                ovSumAgyTok += aDay.totalTokens; ovSumCdxTok += cDay.totalTokens;
                ovSumAgyCnt += aDay.count; ovSumCdxCnt += cDay.count;

                StatBarItem it;
                it.label = !aDay.label.empty() ? aDay.label
                    : ((int(dsDays.size()) - 1 - offFromEnd >= 0) ? dsDays[size_t(int(dsDays.size()) - 1 - offFromEnd)].label : L"");
                if (!statsOverviewTokenMode) {
                    it.valA = double(dC);
                    it.valB = double(mC);
                    int64_t tot = dC + mC;
                    it.topText = tot > 0 ? moneyLabel(tot, "CNY") : L"";
                    it.hoverText = it.label + L" · 共 " + moneyLabel(tot, "CNY") +
                                   L"（DS " + moneyLabel(dC, dsCur) + L" + MiMo " + moneyLabel(mC, mmCur) + L"）";
                } else {
                    it.valA = double(aDay.totalTokens);
                    it.valB = double(cDay.totalTokens);
                    int64_t tot = aDay.totalTokens + cDay.totalTokens;
                    it.topText = tot > 0 ? formatTokensCompact(tot) : L"";
                    it.hoverText = it.label + L" · 共 " + formatTokensCompact(tot) +
                                   L"（AGY " + formatTokensCompact(aDay.totalTokens) +
                                   L" + Codex " + formatTokensCompact(cDay.totalTokens) + L"）";
                }
                bars.push_back(std::move(it));
            }

            int64_t rangeCost = ovSumDs + ovSumMm;
            int dsPct = rangeCost > 0 ? int(std::lround(double(ovSumDs) * 100.0 / double(rangeCost))) : 0;
            int mmPct = rangeCost > 0 ? (100 - dsPct) : 0;
            int64_t rangeTok = ovSumAgyTok + ovSumCdxTok;
            int agyPct = rangeTok > 0 ? int(std::lround(double(ovSumAgyTok) * 100.0 / double(rangeTok))) : 0;
            int cdxPct = rangeTok > 0 ? (100 - agyPct) : 0;

            kpiTitle[0] = L"今日总花费（DS + MiMo）";
            kpiVal[0] = moneyLabel(todayDs + todayMm, "CNY");
            kpiSub[0] = L"DS " + moneyLabel(todayDs, dsCur) + L" · MiMo " + moneyLabel(todayMm, mmCur);

            kpiTitle[1] = L"近 " + std::to_wstring(nDays) + L" 天总花费";
            kpiVal[1] = moneyLabel(rangeCost, "CNY");
            kpiSub[1] = L"DS " + moneyLabel(ovSumDs, dsCur) + L" (" + std::to_wstring(dsPct) + L"%) · MiMo " +
                        moneyLabel(ovSumMm, mmCur) + L" (" + std::to_wstring(mmPct) + L"%)";

            kpiTitle[2] = L"近 " + std::to_wstring(nDays) + L" 天本地总 Token";
            kpiVal[2] = formatTokensCompact(rangeTok);
            kpiSub[2] = L"AGY " + formatTokensCompact(ovSumAgyTok) + L" (" + std::to_wstring(agyPct) + L"%) · CDX " +
                        formatTokensCompact(ovSumCdxTok) + L" (" + std::to_wstring(cdxPct) + L"%)";
        } else if (statsPlatform == 0 || statsPlatform == 1) {
            const auto &ls = (statsPlatform == 0) ? app->agyStats : app->cdxStats;
            bool isTok = !statsQuotaMode;
            double sumA = 0, sumB = 0, otherSum = 0, peakVal = 0;
            int activeDays = 0, peakIdx = 0;
            int64_t totalCount = 0;
            for (int i = 0; i < nDays; ++i) {
                const auto &b = ls.days30[size_t(startIdx + i)];
                StatBarItem it;
                it.label = b.label;
                if (isTok) {
                    it.valA = double(b.groupATokens);
                    it.valB = double(b.groupBTokens);
                    it.topText = (b.totalTokens > 0) ? formatTokensCompact(b.totalTokens) : L"";
                    otherSum += (b.quota7dA + b.quota7dB);
                } else {
                    it.valA = b.quota7dA;
                    it.valB = b.quota7dB;
                    it.topText = formatQuotaPctCompact(b.quota7dA + b.quota7dB);
                    otherSum += double(b.totalTokens);
                }
                sumA += it.valA; sumB += it.valB; totalCount += b.count;
                if (it.total() > 0.05) ++activeDays;
                if (it.total() > peakVal) { peakVal = it.total(); peakIdx = i; }
                bars.push_back(std::move(it));
            }
            double sumTot = sumA + sumB;
            if (isTok) {
                kpiTitle[0] = L"近 " + std::to_wstring(nDays) + L" 日总 Token";
                kpiVal[0] = formatTokensCompact(int64_t(std::llround(sumTot)));
                kpiSub[0] = statsPlatform == 0
                    ? (L"Gemini " + formatTokensCompact(int64_t(std::llround(sumA))) + L" · Claude " + formatTokensCompact(int64_t(std::llround(sumB))))
                    : (L"共 " + std::to_wstring(totalCount) + L" 次会话");
                kpiTitle[1] = L"日均消耗";
                kpiVal[1] = formatTokensCompact(int64_t(std::llround(sumTot / double(nDays))));
                kpiSub[1] = L"活跃 " + std::to_wstring(activeDays) + L" / " + std::to_wstring(nDays) + L" 天";
                kpiTitle[2] = L"峰值日";
                kpiVal[2] = formatTokensCompact(int64_t(std::llround(peakVal)));
                kpiSub[2] = (peakVal > 0 ? bars[size_t(peakIdx)].label : L"--") + L" · 区间周额度 -" + std::to_wstring(int(std::lround(otherSum))) + L"%";
            } else {
                kpiTitle[0] = L"近 " + std::to_wstring(nDays) + L" 日累计周额度";
                kpiVal[0] = L"-" + std::to_wstring(int(std::lround(sumTot))) + L"%";
                kpiSub[0] = statsPlatform == 0
                    ? (L"Gemini -" + std::to_wstring(int(std::lround(sumA))) + L"% · Claude -" + std::to_wstring(int(std::lround(sumB))) + L"%")
                    : (L"共 " + std::to_wstring(totalCount) + L" 次会话");
                kpiTitle[1] = L"日均消耗";
                wchar_t avgBuf[32]{};
                swprintf_s(avgBuf, L"-%.1f%%", sumTot / double(nDays));
                kpiVal[1] = avgBuf;
                kpiSub[1] = L"活跃 " + std::to_wstring(activeDays) + L" / " + std::to_wstring(nDays) + L" 天";
                kpiTitle[2] = L"峰值日";
                kpiVal[2] = L"-" + std::to_wstring(int(std::lround(peakVal))) + L"%";
                kpiSub[2] = (peakVal > 0.05 ? bars[size_t(peakIdx)].label : L"--") + L" · 同期 Token " + formatTokensCompact(int64_t(std::llround(otherSum)));
            }
        } else if (statsPlatform == 4) {
            // MiniMax 7d or 30d: Weekly Quota% only
            const auto &ls = app->mmxStats;
            double sumVal = 0, otherSum = 0, peakVal = 0;
            int activeDays = 0, peakIdx = 0;
            for (int i = 0; i < nDays; ++i) {
                const auto &b = ls.days30[size_t(startIdx + i)];
                StatBarItem it;
                it.label = b.label;
                it.valA = b.quota7dA;
                it.topText = formatQuotaPctCompact(b.quota7dA);
                sumVal += b.quota7dA;
                otherSum += b.quota5hA;
                if (b.quota7dA > 0.05) ++activeDays;
                if (b.quota7dA > peakVal) { peakVal = b.quota7dA; peakIdx = i; }
                bars.push_back(std::move(it));
            }
            auto fmtDelta = [](double v) -> std::wstring {
                int iv = int(std::lround(v));
                return iv > 0 ? (L"-" + std::to_wstring(iv) + L"%") : L"0%";
            };
            kpiTitle[0] = L"近 " + std::to_wstring(nDays) + L" 日累计周额度";
            kpiVal[0] = fmtDelta(sumVal);
            kpiSub[0] = L"5h 累计 " + fmtDelta(otherSum);
            kpiTitle[1] = L"日均消耗";
            wchar_t avgBuf[32]{};
            double avg = sumVal / double(nDays);
            if (avg > 0.05) swprintf_s(avgBuf, L"-%.1f%%", avg);
            else wcscpy_s(avgBuf, L"0%");
            kpiVal[1] = avgBuf;
            kpiSub[1] = L"活跃 " + std::to_wstring(activeDays) + L" / " + std::to_wstring(nDays) + L" 天";
            kpiTitle[2] = L"峰值日 / 套餐";
            kpiVal[2] = fmtDelta(peakVal);
            std::wstring pLbl = (draft.mmxPlanBadge != "none" && draft.mmxPlanBadge != "auto")
                ? wide(draft.mmxPlanBadge) : app->mmx.planLabel();
            kpiSub[2] = (peakVal > 0.05 ? bars[size_t(peakIdx)].label : L"--") + L" · " + pLbl;
        } else if (statsPlatform == 2) {
            // DeepSeek 7d or 30d
            std::string bcur = (statsRange == 30 && !app->dsh30.currency.empty()) ? app->dsh30.currency : app->dsh.billingCurrency();
            std::vector<DeepSeekDailyPoint> srcDays;
            if (statsRange == 30) {
                if (app->dsh30Busy) statusNotice = L"正在从 DeepSeek 拉取近 30 日账单数据...";
                else if (!app->dsh30.error.empty()) statusNotice = app->dsh30.error;
                srcDays = app->dsh30.days;
            } else {
                if (auto it = app->dsh.daily7.find(bcur); it != app->dsh.daily7.end()) srcDays = it->second;
                if (srcDays.empty() && !app->dsh.balanceError.empty()) statusNotice = app->dsh.balanceError;
            }
            int64_t sumC = 0, peakC = 0;
            int activeDays = 0, peakIdx = 0;
            for (int i = 0; i < int(srcDays.size()); ++i) {
                StatBarItem it;
                it.label = srcDays[size_t(i)].label;
                it.valA = double(srcDays[size_t(i)].consumed);
                it.topText = srcDays[size_t(i)].consumed > 0 ? moneyLabel(srcDays[size_t(i)].consumed, bcur) : L"";
                sumC += srcDays[size_t(i)].consumed;
                if (srcDays[size_t(i)].consumed > 0) ++activeDays;
                if (srcDays[size_t(i)].consumed > peakC) { peakC = srcDays[size_t(i)].consumed; peakIdx = i; }
                bars.push_back(std::move(it));
            }
            int denom = std::max(1, int(bars.size()));
            kpiTitle[0] = L"近 " + std::to_wstring(nDays) + L" 日总消费";
            kpiVal[0] = moneyLabel(sumC, bcur);
            kpiSub[0] = L"活跃 " + std::to_wstring(activeDays) + L" / " + std::to_wstring(denom) + L" 天";
            kpiTitle[1] = L"日均消费";
            kpiVal[1] = moneyLabel(sumC / denom, bcur);
            kpiSub[1] = L"北京时间 0 点切日";
            kpiTitle[2] = L"峰值日 / 当前余额";
            kpiVal[2] = moneyLabel(peakC, bcur);
            kpiSub[2] = (!bars.empty() && peakC > 0 ? bars[size_t(peakIdx)].label : L"--") +
                        L" · 余额 " + moneyLabel(app->dsh.primaryBalance(), app->dsh.currency());
        } else {
            // Xiaomi MiMo 7d or 30d
            std::string cur = (statsRange == 30 && !app->mimo30.currency.empty()) ? app->mimo30.currency : app->mimo.displayCurrency();
            std::vector<MiMoDailyPoint> srcDays;
            if (statsRange == 30) {
                if (app->mimo30Busy) statusNotice = L"正在从小米开放平台拉取近 30 日账单数据...";
                else if (!app->mimo30.error.empty()) statusNotice = app->mimo30.error;
                srcDays = app->mimo30.days;
            } else {
                srcDays = app->mimo.daily7;
                if (srcDays.empty() && !app->mimo.balanceError.empty()) statusNotice = app->mimo.balanceError;
            }
            int64_t sumC = 0, peakC = 0;
            int activeDays = 0, peakIdx = 0;
            for (int i = 0; i < int(srcDays.size()); ++i) {
                StatBarItem it;
                it.label = srcDays[size_t(i)].label;
                it.valA = double(srcDays[size_t(i)].consumed);
                it.topText = srcDays[size_t(i)].consumed > 0 ? moneyLabel(srcDays[size_t(i)].consumed, cur) : L"";
                sumC += srcDays[size_t(i)].consumed;
                if (srcDays[size_t(i)].consumed > 0) ++activeDays;
                if (srcDays[size_t(i)].consumed > peakC) { peakC = srcDays[size_t(i)].consumed; peakIdx = i; }
                bars.push_back(std::move(it));
            }
            int denom = std::max(1, int(bars.size()));
            kpiTitle[0] = L"近 " + std::to_wstring(nDays) + L" 日总消费";
            kpiVal[0] = moneyLabel(sumC, cur);
            kpiSub[0] = L"活跃 " + std::to_wstring(activeDays) + L" / " + std::to_wstring(denom) + L" 天";
            kpiTitle[1] = L"日均消费";
            kpiVal[1] = moneyLabel(sumC / denom, cur);
            kpiSub[1] = L"小米开放平台财务口径";
            kpiTitle[2] = L"峰值日 / 可用余额";
            kpiVal[2] = moneyLabel(peakC, cur);
            kpiSub[2] = (!bars.empty() && peakC > 0 ? bars[size_t(peakIdx)].label : L"--") +
                        L" · 余额 " + moneyLabel(app->mimo.totalAvailable, app->mimo.displayCurrency());
        }

        if (statsSelectedDay >= int(bars.size())) statsSelectedDay = -1;

        // Row 2: 3 KPI Summary Cards
        float kGap = pxf(8);
        float kW = (cw - kGap * 2.f) / 3.f;
        float kH = pxf(62);
        for (int i = 0; i < 3; ++i) {
            RectF kr(cx + float(i) * (kW + kGap), y, kW, kH);
            drawPanel(g, kr, pxf(8), pal.card, pal.border);
            drawUiText(g, kpiTitle[i], RectF(kr.X + pxf(10), kr.Y + pxf(6), kr.Width - pxf(20), pxf(14)), pxf(10.5), pal.muted, false, false);
            drawUiText(g, kpiVal[i], RectF(kr.X + pxf(10), kr.Y + pxf(21), kr.Width - pxf(20), pxf(21)), pxf(16), hiInk, true, false);
            drawUiText(g, kpiSub[i], RectF(kr.X + pxf(10), kr.Y + pxf(43), kr.Width - pxf(20), pxf(14)), pxf(10), pal.secondary, false, false);
        }
        y += kH + pxf(10);

        // Row 3: Interactive 7-day / 30-day Bar Chart Card
        float chartH = pxf(182);
        RectF chartCard(cx, y, cw, chartH);
        drawPanel(g, chartCard, pxf(10), dark ? Color(95, 14, 17, 24) : Color(220, 242, 246, 252), pal.border);
        if (statsPlatform == -1) {
            RectF bCost(chartCard.X + pxf(10), chartCard.Y + pxf(7), pxf(82), pxf(22));
            RectF bTok(bCost.GetRight() + pxf(4), chartCard.Y + pxf(7), pxf(92), pxf(22));
            Color actBg(dark ? 68 : 220, pal.accent.GetR(), pal.accent.GetG(), pal.accent.GetB());
            Color actTxt = dark ? pal.ink : Color(255, 255, 255, 255);
            drawPanel(g, bCost, pxf(5), !statsOverviewTokenMode ? actBg : pal.card, !statsOverviewTokenMode ? pal.accent : pal.border);
            drawPanel(g, bTok, pxf(5), statsOverviewTokenMode ? actBg : pal.card, statsOverviewTokenMode ? pal.accent : pal.border);
            drawUiText(g, L"API 花费对比", bCost, pxf(10.5), !statsOverviewTokenMode ? actTxt : pal.secondary, !statsOverviewTokenMode, true);
            drawUiText(g, L"Token 消耗对比", bTok, pxf(10.5), statsOverviewTokenMode ? actTxt : pal.secondary, statsOverviewTokenMode, true);
            addHit(IdStatsOvCost, bCost, 0);
            addHit(IdStatsOvTok, bTok, 0);

            float lx = bTok.GetRight() + pxf(10);
            float ly = chartCard.Y + pxf(14);
            fillRound(g, RectF(lx, ly, pxf(8), pxf(8)), 2.f, barColA);
            std::wstring legA = statsOverviewTokenMode ? L"AGY" : L"DS";
            std::wstring legB = statsOverviewTokenMode ? L"Codex" : L"MiMo";
            drawUiText(g, legA, RectF(lx + pxf(11), chartCard.Y + pxf(8), pxf(34), pxf(18)), pxf(10.2), pal.secondary, false, false);
            float lx2 = lx + pxf(statsOverviewTokenMode ? 44 : 34);
            fillRound(g, RectF(lx2, ly, pxf(8), pxf(8)), 2.f, barColB);
            drawUiText(g, legB, RectF(lx2 + pxf(11), chartCard.Y + pxf(8), pxf(44), pxf(18)), pxf(10.2), pal.secondary, false, false);
        } else {
            drawUiText(g, std::wstring(pNames[statsPlatform]) + L" · 近 " + std::to_wstring(nDays) + L" 日" +
                          (statsPlatform == 4 ? L"额度消耗" : (statsPlatform < 2 ? (statsQuotaMode ? L"额度消耗" : L" Token 用量") : L"每日消费")),
                       RectF(chartCard.X + pxf(12), chartCard.Y + pxf(8), chartCard.Width * 0.48f, pxf(16)), pxf(11.5), pal.ink, true, false);
        }
        int hovBarIdx = (hoverId >= IdStatsBarBase && hoverId < IdStatsBarBase + int(bars.size()))
            ? (hoverId - IdStatsBarBase) : -1;
        std::wstring rightHint;
        bool hiRight = false;
        if (hovBarIdx >= 0) {
            const auto &hb = bars[size_t(hovBarIdx)];
            rightHint = !hb.hoverText.empty()
                ? (L"悬停：" + hb.hoverText)
                : (L"悬停：" + hb.label + L" · " + (hb.topText.empty() ? L"0" : hb.topText) + L"（点击锁定明细）");
            hiRight = true;
        } else {
            rightHint = nDays == 30 ? L"30 天自动标峰值/选中日 · 悬停查看每日" : L"非 0 柱顶标数值 · 点击柱子看单日";
        }
        drawUiText(g, rightHint,
                   RectF(chartCard.X + chartCard.Width * 0.46f, chartCard.Y + pxf(9), chartCard.Width * 0.54f - pxf(12), pxf(16)),
                   pxf(10.0), hiRight ? hiInk : pal.muted, hiRight, false, true);

        RectF plot(chartCard.X + pxf(14), chartCard.Y + pxf(44), chartCard.Width - pxf(28), chartH - pxf(72));
        if (!statusNotice.empty() && bars.empty()) {
            drawUiText(g, statusNotice, plot, pxf(12), pal.warn, false, true);
        } else if (!bars.empty()) {
            double peak = 0.0001;
            int peakIdx = -1;
            for (int i = 0; i < int(bars.size()); ++i) {
                if (bars[size_t(i)].total() > peak) { peak = bars[size_t(i)].total(); peakIdx = i; }
            }
            int cnt = int(bars.size());
            float gap = (cnt <= 7) ? pxf(14) : pxf(3);
            float bw = std::max(pxf(4), (plot.Width - gap * float(cnt - 1)) / float(cnt));
            Color idleCol = dark ? Color(36, 255, 255, 255) : Color(42, 15, 23, 42);
            Color pastA(dark ? 172 : 178, barColA.GetR(), barColA.GetG(), barColA.GetB());
            Color pastB(dark ? 180 : 188, barColB.GetR(), barColB.GetG(), barColB.GetB());

            for (int i = 0; i < cnt && i < 30; ++i) {
                const auto &b = bars[size_t(i)];
                double tot = b.total();
                bool isToday = (i == cnt - 1);
                bool isSel = (statsSelectedDay == i);
                bool isHov = (hoverId == IdStatsBarBase + i);
                float bx = plot.X + float(i) * (bw + gap);
                RectF hitR(bx - (cnt <= 7 ? pxf(3) : pxf(1)), plot.Y - pxf(14),
                           bw + (cnt <= 7 ? pxf(6) : pxf(2)), plot.Height + pxf(32));
                addHit(IdStatsBarBase + i, hitR, 0);

                if (isSel) {
                    Color sBg(dark ? 42 : 28, barColA.GetR(), barColA.GetG(), barColA.GetB());
                    Color sBd(dark ? 145 : 155, barColA.GetR(), barColA.GetG(), barColA.GetB());
                    drawPanel(g, hitR, pxf(4), sBg, sBd);
                } else if (isHov) {
                    fillRound(g, hitR, pxf(4), pal.hover);
                }

                float bh = (tot > 0.05) ? std::max(pxf(4), plot.Height * float(tot / peak)) : pxf(2.5);
                float by = plot.GetBottom() - bh;
                bool stackedMode = (statsPlatform == 0 || statsPlatform == -1);
                if (tot <= 0.05) {
                    fillRound(g, RectF(bx, by, bw, bh), 2.f, idleCol);
                } else if (stackedMode && b.valB > 0.05 && b.valA > 0.05) {
                    float hB = std::max(pxf(2.5), bh * float(b.valB / tot));
                    float hA = std::max(pxf(2.5), bh - hB);
                    fillRound(g, RectF(bx, plot.GetBottom() - hA, bw, hA), 1.5f, (isToday || isSel || isHov) ? barColA : pastA);
                    fillRound(g, RectF(bx, plot.GetBottom() - hA - hB, bw, hB), 2.5f, (isToday || isSel || isHov) ? barColB : pastB);
                } else if (stackedMode && b.valB > 0.05) {
                    fillRound(g, RectF(bx, by, bw, bh), 2.5f, (isToday || isSel || isHov) ? barColB : pastB);
                } else {
                    fillRound(g, RectF(bx, by, bw, bh), 2.5f, (isToday || isSel || isHov) ? barColA : pastA);
                }

                // Value above bar: all non-zero for 7d; peak/selected/hovered for 30d to prevent overlap
                bool showVal = !b.topText.empty() &&
                               (cnt <= 7 || isSel || isHov || (statsSelectedDay < 0 && i == peakIdx));
                if (showVal) {
                    float lw = std::max(bw + pxf(10), pxf(48));
                    float lx = std::clamp(bx + bw * 0.5f - lw * 0.5f, chartCard.X + pxf(4), chartCard.GetRight() - pxf(4) - lw);
                    drawUiText(g, b.topText, RectF(lx, by - pxf(15), lw, pxf(13)),
                               pxf(9.8), (isToday || isSel || isHov) ? hiInk : pal.secondary, (isToday || isSel || isHov), true);
                }

                // X-axis date labels: all for 7d; every 5 days + today + selected for 30d
                bool showTick = (cnt <= 7) || (i == 0 || i == cnt - 1 || i % 5 == 0 || isSel);
                if (showTick) {
                    float tw = std::max(bw + pxf(8), pxf(36));
                    float tx = std::clamp(bx + bw * 0.5f - tw * 0.5f, chartCard.X + pxf(4), chartCard.GetRight() - pxf(4) - tw);
                    drawUiText(g, b.label, RectF(tx, plot.GetBottom() + pxf(5), tw, pxf(14)),
                               pxf(9.8), (isToday || isSel) ? hiInk : pal.muted, (isToday || isSel), true);
                }
            }
            if (!statusNotice.empty()) {
                drawUiText(g, statusNotice, RectF(chartCard.X + pxf(12), chartCard.Y + pxf(25), chartCard.Width - pxf(24), pxf(15)),
                           pxf(10.5), pal.warn, false, false);
            }
        }
        y += chartH + pxf(10);

        // Row 4: Per-Model Detail Card (Selected Day or Range Summary)
        bool hasDay = (statsSelectedDay >= 0 && statsSelectedDay < int(bars.size()));
        std::wstring dTitle = hasDay
            ? (bars[size_t(statsSelectedDay)].label + L" 当日明细（再点高亮柱恢复区间汇总）")
            : (L"近 " + std::to_wstring(nDays) + L" 天模型汇总（点击上方柱子看单日明细）");

        struct DetailRow {
            std::wstring name;
            std::wstring rightStat;
            std::wstring subLine;
            Color nameCol;
        };
        std::vector<DetailRow> dRows;
        Color claudeInk = dark ? Color(255, 252, 211, 77) : Color(255, 194, 65, 12);

        if (statsPlatform == -1) {
            if (!statsOverviewTokenMode) {
                int64_t dsV = hasDay ? int64_t(std::llround(bars[size_t(statsSelectedDay)].valA)) : ovSumDs;
                int64_t mmV = hasDay ? int64_t(std::llround(bars[size_t(statsSelectedDay)].valB)) : ovSumMm;
                int64_t tot = dsV + mmV;
                int dsP = tot > 0 ? int(std::lround(double(dsV) * 100.0 / double(tot))) : 0;
                int mmP = tot > 0 ? (100 - dsP) : 0;
                dRows.push_back({L"DeepSeek",
                                 moneyLabel(dsV, app->dsh.billingCurrency()) + L"（占 " + std::to_wstring(dsP) + L"%）",
                                 L"当前账户余额 " + moneyLabel(app->dsh.primaryBalance(), app->dsh.currency()), barColA});
                dRows.push_back({L"Xiaomi MiMo",
                                 moneyLabel(mmV, app->mimo.displayCurrency()) + L"（占 " + std::to_wstring(mmP) + L"%）",
                                 L"当前可用余额 " + moneyLabel(app->mimo.totalAvailable, app->mimo.displayCurrency()), barColB});
            } else {
                int64_t agyV = hasDay ? int64_t(std::llround(bars[size_t(statsSelectedDay)].valA)) : ovSumAgyTok;
                int64_t cdxV = hasDay ? int64_t(std::llround(bars[size_t(statsSelectedDay)].valB)) : ovSumCdxTok;
                int64_t tot = agyV + cdxV;
                int agyP = tot > 0 ? int(std::lround(double(agyV) * 100.0 / double(tot))) : 0;
                int cdxP = tot > 0 ? (100 - agyP) : 0;
                int64_t aCnt = hasDay ? app->agyStats.days30[size_t(startIdx + statsSelectedDay)].count : ovSumAgyCnt;
                int64_t cCnt = hasDay ? app->cdxStats.days30[size_t(startIdx + statsSelectedDay)].count : ovSumCdxCnt;
                dRows.push_back({L"Antigravity",
                                 formatTokensCompact(agyV) + L"（占 " + std::to_wstring(agyP) + L"%）",
                                 L"本地对话记录共 " + std::to_wstring(aCnt) + L" 次", barColA});
                dRows.push_back({L"Codex",
                                 formatTokensCompact(cdxV) + L"（占 " + std::to_wstring(cdxP) + L"%）",
                                 L"本地会话记录共 " + std::to_wstring(cCnt) + L" 次", barColB});
            }
        } else if (statsPlatform == 0 || statsPlatform == 1) {
            const auto &ls = (statsPlatform == 0) ? app->agyStats : app->cdxStats;
            auto fmtDelta = [](double v) -> std::wstring {
                int iv = int(std::lround(v));
                return iv > 0 ? (L"-" + std::to_wstring(iv) + L"%") : L"0%";
            };
            if (!statsQuotaMode) {
                const auto &models = hasDay
                    ? ls.days30[size_t(startIdx + statsSelectedDay)].models
                    : (nDays == 30 ? ls.models30 : ls.models7);
                for (const auto &m : models) {
                    DetailRow r;
                    r.name = wide(m.name);
                    r.nameCol = (statsPlatform == 0 && m.isClaudeGroup) ? claudeInk : hiInk;
                    r.rightStat = formatTokensCompact(m.total) + L" · " + std::to_wstring(m.count) + (statsPlatform == 0 ? L" 次请求" : L" 次会话");
                    r.subLine = L"新输入 " + formatTokensCompact(m.freshInput) + L" / 缓存 " +
                                formatTokensCompact(m.cacheRead) + L" / 输出 " + formatTokensCompact(m.output);
                    dRows.push_back(std::move(r));
                }
            } else {
                double g7 = 0, c7 = 0, g5 = 0, c5 = 0;
                int64_t cnt = 0, gemReq = 0, claReq = 0;
                if (hasDay) {
                    const auto &b = ls.days30[size_t(startIdx + statsSelectedDay)];
                    g7 = b.quota7dA; c7 = b.quota7dB; g5 = b.quota5hA; c5 = b.quota5hB; cnt = b.count;
                    for (const auto &m : b.models) { if (m.isClaudeGroup) claReq += m.count; else gemReq += m.count; }
                } else {
                    for (int i = startIdx; i < 30; ++i) {
                        g7 += ls.days30[size_t(i)].quota7dA; c7 += ls.days30[size_t(i)].quota7dB;
                        g5 += ls.days30[size_t(i)].quota5hA; c5 += ls.days30[size_t(i)].quota5hB;
                        cnt += ls.days30[size_t(i)].count;
                    }
                    const auto &ms = (nDays == 30) ? ls.models30 : ls.models7;
                    for (const auto &m : ms) { if (m.isClaudeGroup) claReq += m.count; else gemReq += m.count; }
                }
                if (statsPlatform == 0) {
                    dRows.push_back({L"Gemini 组", L"周额度 " + fmtDelta(g7),
                                     L"5h 累计 " + fmtDelta(g5) + L" · " + std::to_wstring(gemReq) + L" 次请求", hiInk});
                    dRows.push_back({L"Claude / GPT 组", L"周额度 " + fmtDelta(c7),
                                     L"5h 累计 " + fmtDelta(c5) + L" · " + std::to_wstring(claReq) + L" 次请求", claudeInk});
                } else {
                    dRows.push_back({L"Codex", L"周额度 " + fmtDelta(g7),
                                     L"5h 累计 " + fmtDelta(g5) + L" · " + std::to_wstring(cnt) + L" 次会话", hiInk});
                }
            }
        } else if (statsPlatform == 4) {
            const auto &ls = app->mmxStats;
            auto fmtDelta = [](double v) -> std::wstring {
                int iv = int(std::lround(v));
                return iv > 0 ? (L"-" + std::to_wstring(iv) + L"%") : L"0%";
            };
            double q7 = 0, q5 = 0;
            if (hasDay) {
                const auto &b = ls.days30[size_t(startIdx + statsSelectedDay)];
                q7 = b.quota7dA; q5 = b.quota5hA;
            } else {
                for (int i = startIdx; i < 30; ++i) {
                    q7 += ls.days30[size_t(i)].quota7dA;
                    q5 += ls.days30[size_t(i)].quota5hA;
                }
            }
            dRows.push_back({L"MiniMax", L"周额度 " + fmtDelta(q7),
                             L"5h 累计 " + fmtDelta(q5), hiInk});
        } else if (statsPlatform == 2) {
            std::string bcur = (statsRange == 30 && !app->dsh30.currency.empty()) ? app->dsh30.currency : app->dsh.billingCurrency();
            const std::vector<DeepSeekModel> &models = (statsRange == 30)
                ? (hasDay && statsSelectedDay < 30 ? app->dsh30.modelsByDay[size_t(statsSelectedDay)] : app->dsh30.models)
                : (hasDay && statsSelectedDay < 7 ? app->dsh.modelsByDay[size_t(statsSelectedDay)] : app->dsh.models);
            for (const auto &m : models) {
                auto it = m.costs.find(bcur);
                std::optional<int64_t> mc = (it != m.costs.end()) ? std::optional<int64_t>(it->second) : std::nullopt;
                DetailRow r;
                r.name = wide(m.name);
                r.nameCol = hiInk;
                r.rightStat = moneyLabel(mc, bcur) + L" · " + std::to_wstring(m.requests) + L" 次";
                r.subLine = L"缓存命中 " + compactCount(m.hit) + L" / 未命中 " + compactCount(m.miss) + L" · 输出 " + compactCount(m.output);
                dRows.push_back(std::move(r));
            }
        } else {
            std::string cur = (statsRange == 30 && !app->mimo30.currency.empty()) ? app->mimo30.currency : app->mimo.displayCurrency();
            const std::vector<MiMoModelUsage> &models = (statsRange == 30)
                ? (hasDay && statsSelectedDay < 30 ? app->mimo30.modelsByDay[size_t(statsSelectedDay)] : app->mimo30.models)
                : (hasDay && statsSelectedDay < 7 ? app->mimo.modelsByDay[size_t(statsSelectedDay)] : app->mimo.models);
            for (const auto &m : models) {
                std::string mcur = m.currency.empty() ? cur : m.currency;
                DetailRow r;
                r.name = wide(m.name);
                r.nameCol = hiInk;
                r.rightStat = moneyLabel(m.consumed, mcur) + L" · " + std::to_wstring(m.requests) + L" 次";
                r.subLine = (m.resourceType == "plugin")
                    ? L"插件调用"
                    : (L"缓存命中 " + moneyLabel(m.cacheHit, mcur) + L" / 未命中 " + moneyLabel(m.cacheMiss, mcur));
                dRows.push_back(std::move(r));
            }
        }

        float rowH = pxf(40);
        float detailCardH = pxf(34) + (dRows.empty() ? pxf(34) : float(dRows.size()) * rowH + pxf(4));
        RectF detailCard(cx, y, cw, detailCardH);
        drawPanel(g, detailCard, pxf(10), pal.card, pal.border);
        drawUiText(g, dTitle, RectF(detailCard.X + pxf(12), detailCard.Y + pxf(8), detailCard.Width - pxf(24), pxf(16)),
                   pxf(11.5), hasDay ? hiInk : pal.ink, true, false);
        float ry = detailCard.Y + pxf(30);
        if (dRows.empty()) {
            drawUiText(g, hasDay ? L"当日无消耗记录" : L"该区间暂无模型消耗明细",
                       RectF(detailCard.X + pxf(12), ry, detailCard.Width - pxf(24), pxf(26)), pxf(11.5), pal.muted, false, true);
        } else {
            for (const auto &dr : dRows) {
                RectF mr(detailCard.X + pxf(10), ry, detailCard.Width - pxf(20), rowH - pxf(5));
                fillRound(g, mr, pxf(6), dark ? Color(48, 0, 0, 0) : Color(18, 15, 23, 42));
                drawUiText(g, dr.name, RectF(mr.X + pxf(8), mr.Y + pxf(3), mr.Width * 0.56f, pxf(15)), pxf(11.5), dr.nameCol, true, false);
                drawUiText(g, dr.rightStat, RectF(mr.X + mr.Width * 0.52f, mr.Y + pxf(3), mr.Width * 0.48f - pxf(8), pxf(15)),
                           pxf(11), pal.ink, false, false, true);
                drawUiText(g, dr.subLine, RectF(mr.X + pxf(8), mr.Y + pxf(19), mr.Width - pxf(16), pxf(14)), pxf(10.2), pal.muted, false, false);
                ry += rowH;
            }
        }
        y += detailCardH + pxf(12);
    }

    // =========================================================================
    // PAGE 4: Antigravity (AGY) — Compact Card Layout (0-scroll)
    // =========================================================================
    else if (page == 4) {
        pageHeader(L"Antigravity (AGY)", L"任务栏精简显示 Gemini 5h/7d，悬浮卡展示 Gemini + Claude 四条额度、AI Credits 与 7 日统计。");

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
            addHit(id, r, 1);
        };

        auto drawInlineDrop = [&](int id, float x0, float y0, float w0, const std::wstring &lbl, const std::wstring &val) {
            drawUiText(g, lbl, RectF(x0, y0, pxf(54), pxf(24)), pxf(11.2), pal.muted, false, false);
            RectF br(x0 + pxf(56), y0, std::max(pxf(60), w0 - pxf(56)), pxf(24));
            drawPanel(g, br, pxf(5), hoverId == id ? pal.active : pal.hover, pal.border);
            drawUiText(g, val, RectF(br.X + pxf(8), br.Y, br.Width - pxf(20), br.Height), pxf(11.2), pal.ink, false, false);
            drawUiText(g, L"▾", RectF(br.GetRight() - pxf(16), br.Y, pxf(12), br.Height), pxf(10), pal.secondary, false, true);
            addHit(id, br, 2);
        };

        // Top Enable Card
        RectF enCard(cx, y, cw, pxf(48));
        drawPanel(g, enCard, pxf(10), pal.card, pal.border);
        drawUiText(g, L"启用 Antigravity 额度监控", RectF(enCard.X + pxf(14), enCard.Y + pxf(6), enCard.Width - pxf(76), pxf(18)), pxf(13), pal.ink, true, false);
        drawUiText(g, L"与悬浮卡顶部 AGY 开关同步（四项不可全关）。", RectF(enCard.X + pxf(14), enCard.Y + pxf(26), enCard.Width - pxf(76), pxf(15)), pxf(11), pal.muted, false, false);
        RectF enSw(enCard.GetRight() - pxf(54), enCard.Y + (enCard.Height - pxf(22)) * 0.5f, pxf(42), pxf(22));
        drawSwitch(g, enSw, draft.agyEnabled, pal.accent, dark);
        addHit(IdAgyEnable, enSw, 1);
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
        addHit(IdAgyBrowse, brwBtn, 0);
        drawPanel(g, instBtn, pxf(5), hoverId == IdAgyInstall ? pal.active : pal.hover, pal.border);
        drawUiText(g, L"一键安装 agy", instBtn, pxf(11.2), pal.ink, false, true);
        addHit(IdAgyInstall, instBtn, 0);

        float rY = pY + pxf(39);
        g.DrawLine(&divPen, cliCard.X + pxf(14), rY, cliCard.GetRight() - pxf(14), rY);
        drawInlineDrop(IdAgyInterval, cliCard.X + pxf(14), rY + pxf(9), pxf(166), L"刷新间隔", std::to_wstring(draft.agyInterval) + L" 秒");
        RectF slSw(cliCard.GetRight() - pxf(52), rY + pxf(12), pxf(38), pxf(19));
        drawSwitch(g, slSw, draft.agyUseStatusLine, pal.accent, dark);
        drawUiText(g, L"agy StatusLine 实时联动", RectF(cliCard.X + pxf(200), rY + pxf(9), slSw.X - cliCard.X - pxf(208), pxf(24)),
                   pxf(11.5), pal.secondary, false, false, true);
        addHit(IdAgyStatusLine, RectF(cliCard.X + pxf(200), rY + pxf(6), cliCard.GetRight() - cliCard.X - pxf(200), pxf(30)), 1);
        y = cliCard.GetBottom() + pxf(10);
    }

    // =========================================================================
    // PAGE 5: Codex (CDX) — Compact Card Layout (0-scroll)
    // =========================================================================
    else if (page == 5) {
        pageHeader(L"Codex (CDX)", L"自动复用本机 Codex 桌面端自带的 codex.exe，支持切号热同步、重置卡监控与 7 日统计。");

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
            addHit(id, r, 1);
        };

        auto drawInlineDrop = [&](int id, float x0, float y0, float w0, const std::wstring &lbl, const std::wstring &val) {
            drawUiText(g, lbl, RectF(x0, y0, pxf(54), pxf(24)), pxf(11.2), pal.muted, false, false);
            RectF br(x0 + pxf(56), y0, std::max(pxf(60), w0 - pxf(56)), pxf(24));
            drawPanel(g, br, pxf(5), hoverId == id ? pal.active : pal.hover, pal.border);
            drawUiText(g, val, RectF(br.X + pxf(8), br.Y, br.Width - pxf(20), br.Height), pxf(11.2), pal.ink, false, false);
            drawUiText(g, L"▾", RectF(br.GetRight() - pxf(16), br.Y, pxf(12), br.Height), pxf(10), pal.secondary, false, true);
            addHit(id, br, 2);
        };

        // Top Enable Card
        RectF enCard(cx, y, cw, pxf(48));
        drawPanel(g, enCard, pxf(10), pal.card, pal.border);
        drawUiText(g, L"启用 Codex 额度监控", RectF(enCard.X + pxf(14), enCard.Y + pxf(6), enCard.Width - pxf(76), pxf(18)), pxf(13), pal.ink, true, false);
        drawUiText(g, L"与悬浮卡顶部 CDX 开关同步（关闭后停用后台进程）。", RectF(enCard.X + pxf(14), enCard.Y + pxf(26), enCard.Width - pxf(76), pxf(15)), pxf(11), pal.muted, false, false);
        RectF enSw(enCard.GetRight() - pxf(54), enCard.Y + (enCard.Height - pxf(22)) * 0.5f, pxf(42), pxf(22));
        drawSwitch(g, enSw, draft.cdxEnabled, pal.accent, dark);
        addHit(IdCdxEnable, enSw, 1);
        y = enCard.GetBottom() + pxf(10);

        // Card 1: Display Content (2x2 Check-Chips + Auto Plan Button + Compact Dropdown Row)
        RectF dispCard(cx, y, cw, pxf(176));
        drawPanel(g, dispCard, pxf(10), pal.card, pal.border);
        drawUiText(g, L"显示内容", RectF(dispCard.X + pxf(14), dispCard.Y + pxf(9), dispCard.Width * 0.4f, pxf(18)), pxf(12.5), pal.ink, true, false);
        RectF planBtn(dispCard.GetRight() - pxf(112), dispCard.Y + pxf(7), pxf(98), pxf(21));
        drawPanel(g, planBtn, pxf(5), hoverId == IdCdxPlanDef ? pal.active : pal.hover, pal.border);
        drawUiText(g, L"按套餐自动选择", planBtn, pxf(10.8), pal.secondary, false, true);
        addHit(IdCdxPlanDef, planBtn, 0);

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
        addHit(IdCdxBrowse, brwBtn, 0);

        float rY = pY + pxf(39);
        g.DrawLine(&divPen, cliCard.X + pxf(14), rY, cliCard.GetRight() - pxf(14), rY);
        drawInlineDrop(IdCdxInterval, cliCard.X + pxf(14), rY + pxf(9), pxf(166), L"刷新间隔", std::to_wstring(draft.cdxInterval) + L" 秒");
        y = cliCard.GetBottom() + pxf(10);
    }

    // =========================================================================
    // PAGE 6: MiniMax (M Plan) — Compact Card Layout (0-scroll)
    // =========================================================================
    else if (page == 6) {
        mmxApiKeyRect = {};
        pageHeader(L"MiniMax", L"支持国内站 / 国际站实时 5h 与 7d 额度与本地 7 日消耗统计。");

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
            addHit(id, r, 1);
        };

        auto drawInlineDrop = [&](int id, float x0, float y0, float w0, const std::wstring &lbl, const std::wstring &val) {
            drawUiText(g, lbl, RectF(x0, y0, pxf(54), pxf(24)), pxf(11.2), pal.muted, false, false);
            RectF br(x0 + pxf(56), y0, std::max(pxf(60), w0 - pxf(56)), pxf(24));
            drawPanel(g, br, pxf(5), hoverId == id ? pal.active : pal.hover, pal.border);
            drawUiText(g, val, RectF(br.X + pxf(8), br.Y, br.Width - pxf(20), br.Height), pxf(11.2), pal.ink, false, false);
            drawUiText(g, L"▾", RectF(br.GetRight() - pxf(16), br.Y, pxf(12), br.Height), pxf(10), pal.secondary, false, true);
            addHit(id, br, 2);
        };

        // Top Enable Card
        RectF enCard(cx, y, cw, pxf(46));
        drawPanel(g, enCard, pxf(10), pal.card, pal.border);
        drawUiText(g, L"启用 MiniMax 监控", RectF(enCard.X + pxf(14), enCard.Y + pxf(5), enCard.Width - pxf(76), pxf(18)), pxf(13), pal.ink, true, false);
        drawUiText(g, L"与悬浮卡顶部 MMX 开关同步；关闭后完全停止后台请求。", RectF(enCard.X + pxf(14), enCard.Y + pxf(24), enCard.Width - pxf(76), pxf(15)), pxf(11), pal.muted, false, false);
        RectF enSw(enCard.GetRight() - pxf(54), enCard.Y + (enCard.Height - pxf(22)) * 0.5f, pxf(42), pxf(22));
        drawSwitch(g, enSw, draft.mmxEnabled, pal.accent, dark);
        addHit(IdMmxEnable, enSw, 1);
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
        addHit(IdMmxTest, testBtn, 0);

        float r1Y = credCard.Y + pxf(36);
        drawUiText(g, L"订阅 API Key（sk-cp-...，用于实时 5h / 7d 额度，官方长期有效）",
                   RectF(credCard.X + pxf(14), r1Y, credCard.Width - pxf(28), pxf(15)), pxf(11), pal.secondary, false, false);
        float ed1Y = r1Y + pxf(18);
        float btnW = pxf(74);
        mmxApiKeyRect = {LONG(credCard.X + pxf(14)), LONG(ed1Y), LONG(credCard.GetRight() - pxf(14) - btnW - pxf(8)), LONG(ed1Y + pxf(26))};
        RectF clrApi(credCard.GetRight() - pxf(14) - btnW, ed1Y, btnW, pxf(26));
        drawPanel(g, clrApi, pxf(5), hoverId == IdMmxClearApi ? pal.active : pal.hover, pal.border);
        drawUiText(g, clearMmxApiKey ? L"将清除" : L"清除 Key", clrApi, pxf(11), clearMmxApiKey ? pal.warn : pal.ink, false, true);
        addHit(IdMmxClearApi, clrApi, 0);
        y = credCard.GetBottom() + pxf(10);
    }

    // =========================================================================
    // PAGE 7: DeepSeek (DSH)
    // =========================================================================
    else if (page == 7) {
        pageHeader(L"DeepSeek (DSH)", L"显示账户余额、北京时间当日消费、近 7 日柱图及新版模型（deepseek-v4-pro / flash）明细。");
        drawToggleRow(IdDshEnable, L"启用 DeepSeek (DSH) 监控", L"与悬浮卡顶部 DSH 开关同步，支持合体或独立拖动。", draft.dshEnabled);
        drawDropdownRow(IdDshFollow, L"显示时机", L"默认始终常驻，也可仅随 Harness 运行显示。",
                        draft.dshFollowHarness ? L"仅随 Harness 运行显示" : L"始终常驻显示");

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
    // PAGE 8: MiMo
    // =========================================================================
    else if (page == 8) {
        pageHeader(L"MiMo", L"通过小米开放平台官方财务接口实时展示可用余额、今日消费、近 7 日柱图及模型明细。");
        drawToggleRow(IdMimoEnable, L"启用 MiMo 余额监控", L"与悬浮卡顶部 MiMo 开关同步；关闭后完全停止后台请求（0 唤醒）。", draft.mimoEnabled);

        std::wstring mState = !mimoStatus.empty() ? mimoStatus
                              : (mimoCredential().empty() ? L"当前未保存 API Key；请在下方输入 sk-... 并点击保存测试"
                                                          : L"已安全保存于 Windows 凭据管理器（输入框留空即保留）");
        drawActionRow(IdMimoTest, L"MiMo 开放平台 API Key（sk-...）", mState, mimoTestBusy ? L"正在测试..." : L"保存并测试");
        // Space reserved for native password EDIT box + Clear button on the right
        RectF clrMimo(cx + cw - pxf(96), y + pxf(2), pxf(96), pxf(28));
        drawPanel(g, clrMimo, pxf(6), hoverId == IdMimoClearCred ? pal.active : pal.hover, pal.border);
        drawUiText(g, clearMimoCred ? L"将清除 Key" : L"清除 Key", clrMimo, pxf(12), clearMimoCred ? pal.warn : pal.ink, false, true);
        addHit(IdMimoClearCred, clrMimo, 0);
        y += pxf(42);

        drawDropdownRow(IdMimoInterval, L"MiMo 刷新间隔", L"仅调用官方财务查询接口（零推理 Token 消耗），按 UTC 自然日聚合当日消费。", std::to_wstring(draft.mimoInterval / 60) + L" 分钟");
    }

    // =========================================================================
    // PAGE 9: 高级 (Advanced)
    // =========================================================================
    else if (page == 9) {
        pageHeader(L"高级", L"全局手动刷新、配置与程序目录访问、退出与便携卸载。");
        drawActionRow(IdAdvRefresh, L"立即刷新全部数据源", L"立刻同步刷新 Antigravity、Codex、MiniMax、DeepSeek 与 MiMo 数据。", L"全部立即刷新");
        drawActionRow(IdAdvOpenDir, L"程序所在文件夹", L"在文件资源管理器中定位当前运行程序。", L"打开程序目录");
        drawActionRow(IdAdvOpenData, L"配置与历史数据目录", dataDirectory().wstring(), L"打开配置目录");
        drawActionRow(IdAdvUninstall, L"便携卸载程序", L"清理开机自启、配置与本程序，保留无关文件及软件本体。", L"卸载程序", true);
        drawActionRow(IdAdvExit, L"退出额度工具", L"停止任务栏显示、悬浮卡与全部后台监听。", L"退出工具", true);
        drawUiText(g, L"AGY 与 Codex 复用本机官方登录态；DeepSeek 凭证与 MiMo API Key 均单独加密存于 Windows 凭据管理器。",
                   RectF(cx, y + pxf(6), cw, pxf(24)), pxf(11), pal.muted, false, false);
        y += pxf(34);
    }

    float contentTotalH = (y + float(scrollY)) - ((page == 0 || page == 2) ? viewR.Y : (topBarH + pxf(8)));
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
    if (next != hoverId) {
        hoverId = next;
        render();
    }
}

void SettingsWindow::handleWheel(int delta) {
    if (maxScroll <= 0) return;
    scrollY = std::clamp(scrollY + (delta < 0 ? px(44) : -px(44)), 0, maxScroll);
    render();
}

bool SettingsWindow::saveDraft() {
    syncThresholdEditsToDraft();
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
    if (mimoKeyEdit) {
        wchar_t buf[4096]{};
        GetWindowTextW(mimoKeyEdit, buf, 4096);
        auto entered = normalizeMiMoCredential(utf8(buf));
        if (clearMimoCred) {
            saveMiMoCredential("");
        } else if (!entered.empty()) {
            saveMiMoCredential(entered);
            draft.mimoEnabled = true;
        }
    }
    if (mmxApiKeyEdit) {
        wchar_t buf[4096]{};
        GetWindowTextW(mmxApiKeyEdit, buf, 4096);
        auto entered = normalizeMiniMaxCredential(utf8(buf));
        if (clearMmxApiKey) {
            saveMiniMaxApiKey("");
        } else if (!entered.empty()) {
            saveMiniMaxApiKey(entered);
            draft.mmxEnabled = true;
        }
    }
    app->applySettings(draft, true);
    animPreviewStart = -1;
    KillTimer(window, 2);
    ShowWindow(window, SW_HIDE);
    return true;
}

void SettingsWindow::startMiMoKeyTest() {
    if (mimoTestBusy) return;
    std::string candidate;
    if (mimoKeyEdit) {
        wchar_t buf[4096]{};
        GetWindowTextW(mimoKeyEdit, buf, 4096);
        candidate = normalizeMiMoCredential(utf8(buf));
    }
    if (candidate.empty()) candidate = mimoCredential();
    if (candidate.empty()) {
        mimoStatus = L"请先在下方输入框粘贴 sk-... API Key";
        render();
        return;
    }
    mimoTestBusy = true;
    mimoTestStop = false;
    mimoStatus = L"正在连接 api.xiaomimimo.com 验证余额...";
    render();
    if (mimoTestThread.joinable()) mimoTestThread.join();
    HWND hwnd = window;
    mimoTestThread = std::thread([this, hwnd, candidate]() {
        auto st = readMiMo(candidate, mimoTestStop);
        auto *res = new std::pair<std::string, MiMoState>(candidate, std::move(st));
        if (!PostMessageW(hwnd, MsgMiMoTestDone, 0, reinterpret_cast<LPARAM>(res))) delete res;
    });
}

struct MiniMaxTestResult {
    std::string apiKey;
    MiniMaxState state;
};

void SettingsWindow::startMiniMaxTest() {
    if (mmxTestBusy) return;
    std::string candKey;
    if (mmxApiKeyEdit) {
        wchar_t buf[4096]{};
        GetWindowTextW(mmxApiKeyEdit, buf, 4096);
        candKey = normalizeMiniMaxCredential(utf8(buf));
    }
    if (candKey.empty() && !clearMmxApiKey) candKey = minimaxApiKey();
    if (candKey.empty()) {
        mmxStatus = L"请先在下方输入框粘贴 M Plan 订阅 Key";
        render();
        return;
    }
    mmxTestBusy = true;
    mmxTestStop = false;
    std::string reg = draft.mmxRegion;
    mmxStatus = (reg == "global") ? L"正在连接 api.minimax.io 验证额度..." : L"正在连接 api.minimaxi.com 验证额度...";
    render();
    if (mmxTestThread.joinable()) mmxTestThread.join();
    HWND hwnd = window;
    mmxTestThread = std::thread([this, hwnd, candKey, reg]() {
        auto st = readMiniMax(candKey, reg, mmxTestStop);
        auto *res = new MiniMaxTestResult{candKey, std::move(st)};
        if (!PostMessageW(hwnd, MsgMiniMaxTestDone, 0, reinterpret_cast<LPARAM>(res))) delete res;
    });
}

void SettingsWindow::handleClick(POINT pt) {
    HitItem *hit = nullptr;
    for (auto &h : hits) if (PtInRect(&h.rect, pt)) { hit = &h; break; }
    if (!hit) return;

    int id = hit->id;
    POINT menuPt{hit->rect.left, hit->rect.bottom + 2};
    ClientToScreen(window, &menuPt);

    if (id >= NavBase && id < NavBase + 10) { selectPage(id - NavBase); return; }
    if (id >= IdStatsBarBase && id < IdStatsBarBase + 30) {
        int idx = id - IdStatsBarBase;
        statsSelectedDay = (statsSelectedDay == idx) ? -1 : idx;
        render();
        return;
    }
    if (id == IdStatsOverview) {
        statsPlatform = -1;
        statsSelectedDay = -1;
        app->refreshLocalStatsAsync(true, true);
        if (statsRange == 30) app->requestRemote30Days(true, true);
        render();
        return;
    }
    if (id >= IdStatsPlatBase && id < IdStatsPlatBase + 5) {
        statsPlatform = id - IdStatsPlatBase;
        statsSelectedDay = -1;
        if (statsPlatform == 0 || statsPlatform == 1)
            app->refreshLocalStatsAsync(statsPlatform == 0, statsPlatform == 1);
        else if (statsPlatform == 2 || statsPlatform == 3) {
            if (statsRange == 30) app->requestRemote30Days(statsPlatform == 2, statsPlatform == 3);
        }
        render();
        return;
    }
    if (id == BtnCancel) {
        animPreviewStart = -1;
        KillTimer(window, 2);
        ShowWindow(window, SW_HIDE);
        return;
    }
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

        case IdStatsRange7:
            statsRange = 7; statsSelectedDay = -1; render(); break;
        case IdStatsRange30:
            statsRange = 30; statsSelectedDay = -1;
            if (statsPlatform == -1) {
                app->refreshLocalStatsAsync(true, true);
                app->requestRemote30Days(true, true);
            } else if (statsPlatform == 0 || statsPlatform == 1)
                app->refreshLocalStatsAsync(statsPlatform == 0, statsPlatform == 1);
            else
                app->requestRemote30Days(statsPlatform == 2, statsPlatform == 3);
            render(); break;
        case IdStatsOvCost:
            statsOverviewTokenMode = false; statsSelectedDay = -1; render(); break;
        case IdStatsOvTok:
            statsOverviewTokenMode = true; statsSelectedDay = -1; render(); break;
        case IdStatsMetricTok:
            statsQuotaMode = false; render(); break;
        case IdStatsMetricPct:
            statsQuotaMode = true; render(); break;
        case IdStatsRefresh:
            if (statsPlatform == -1) {
                app->refreshLocalStatsAsync(true, true);
                if (statsRange == 30) app->requestRemote30Days(true, true, true);
                else app->refreshAll(true);
            } else if (statsPlatform == 0 || statsPlatform == 1)
                app->refreshLocalStatsAsync(true, true);
            else if (statsRange == 30)
                app->requestRemote30Days(statsPlatform == 2, statsPlatform == 3, true);
            else
                app->refreshAll(true);
            render(); break;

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
            if (wp == 2) {
                if (self->animPreviewStart < 0 || self->page != 0 ||
                    int64_t(GetTickCount64()) - self->animPreviewStart > 700) {
                    self->animPreviewStart = -1;
                    KillTimer(h, 2);
                }
                if (self->page == 0) self->render();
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
        case MsgMiMoTestDone: {
            std::unique_ptr<std::pair<std::string, MiMoState>> res(
                reinterpret_cast<std::pair<std::string, MiMoState> *>(lp));
            self->mimoTestBusy = false;
            if (res && res->second.balanceError.empty()) {
                try {
                    saveMiMoCredential(res->first);
                    self->clearMimoCred = false;
                    self->draft.mimoEnabled = true;
                    if (self->mimoKeyEdit) SetWindowTextW(self->mimoKeyEdit, L"");
                    auto cur = res->second.displayCurrency();
                    self->mimoStatus = L"连接成功并已保存！可用余额 " + moneyLabel(res->second.totalAvailable, cur) +
                                       L" · 今日 " + moneyLabel(res->second.todayCost, cur);
                    self->app->applySettings(self->draft, true);
                } catch (...) {
                    self->mimoStatus = L"凭据管理器写入失败";
                }
            } else if (res) {
                self->mimoStatus = res->second.balanceError;
            }
            self->render();
            return 0;
        }
        case MsgMiniMaxTestDone: {
            std::unique_ptr<MiniMaxTestResult> res(reinterpret_cast<MiniMaxTestResult *>(lp));
            self->mmxTestBusy = false;
            if (res && res->state.error.empty() && (res->state.hour || res->state.week)) {
                try {
                    if (!res->apiKey.empty()) saveMiniMaxApiKey(res->apiKey);
                    self->clearMmxApiKey = false;
                    self->draft.mmxEnabled = true;
                    if (self->mmxApiKeyEdit) SetWindowTextW(self->mmxApiKeyEdit, L"");
                    std::wstring msg = L"连接成功！";
                    if (res->state.hour) msg += L"5h " + numberLabel(res->state.hour, true) + L" · ";
                    if (res->state.week) msg += L"7d " + numberLabel(res->state.week, true);
                    self->mmxStatus = msg;
                    self->app->applySettings(self->draft, true);
                } catch (...) {
                    self->mmxStatus = L"凭据管理器写入失败";
                }
            } else if (res) {
                self->mmxStatus = res->state.error.empty() ? L"连接失败，请检查 API Key 与站点选择" : res->state.error;
            }
            self->render();
            return 0;
        }
        case WM_CTLCOLOREDIT: {
            HDC dc = reinterpret_cast<HDC>(wp);
            bool dark = self->draft.effectiveDark();
            SetTextColor(dc, dark ? RGB(240, 242, 248) : RGB(15, 23, 42));
            SetBkColor(dc, dark ? RGB(28, 30, 38) : RGB(255, 255, 255));
            if (self->editBrush) DeleteObject(self->editBrush);
            self->editBrush = CreateSolidBrush(dark ? RGB(28, 30, 38) : RGB(255, 255, 255));
            return reinterpret_cast<LRESULT>(self->editBrush);
        }
        case WM_CLOSE:
            self->animPreviewStart = -1;
            KillTimer(h, 2);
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
