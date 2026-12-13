#include "settings_internal.hpp"
#include <windowsx.h>
#include <commdlg.h>

namespace aqb {

namespace settings_ui {

void readEditText(HWND edit, std::wstring &out) {
    out.clear();
    if (!edit || !IsWindow(edit)) return;
    wchar_t buf[4096]{};
    GetWindowTextW(edit, buf, 4096);
    out.assign(buf);
    SecureZeroMemory(buf, sizeof(buf)); // never leave plaintext keys on the stack
}

std::string readEditTextUtf8(HWND edit) {
    std::wstring ws;
    readEditText(edit, ws);
    std::string s = utf8(ws);
    if (!ws.empty()) SecureZeroMemory(ws.data(), ws.size() * sizeof(wchar_t));
    return s;
}

void addHit(SettingsWindow &sw, int id, RectF r, int type, const RectF &viewR) {
    if (r.GetBottom() >= viewR.Y && r.Y <= viewR.GetBottom())
        sw.hits.push_back({id, {LONG(r.X), LONG(r.Y), LONG(r.GetRight()), LONG(r.GetBottom())}, type});
}

void drawSwitch(Graphics &g, RectF r, bool on, Color accent, bool dark) {
    Color track = on ? accent : (dark ? Color(55, 255, 255, 255) : Color(48, 15, 23, 42));
    fillRound(g, r, r.Height * 0.5f, track);
    float pad = r.Height * 0.14f;
    float d = r.Height - pad * 2.f;
    float tx = on ? (r.GetRight() - pad - d) : (r.X + pad);
    SolidBrush thumb(Color(255, 255, 255, 255));
    g.FillEllipse(&thumb, tx, r.Y + pad, d, d);
}

void drawSliderCtrl(Graphics &g, RectF r, double frac, Color accent, bool dark) {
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

void drawRowTitle(const SettingsWindow &sw, Graphics &g, const GlassPalette &pal, float cx, float y, float cw,
                  const std::wstring &t, const std::wstring &sub) {
    drawUiText(g, t, RectF(cx, y, cw * 0.62f, sw.pxf(20)), sw.pxf(13.5), pal.ink, false, false);
    if (!sub.empty())
        drawUiText(g, sub, RectF(cx, y + sw.pxf(21), cw * 0.64f, sw.pxf(16)), sw.pxf(11), pal.muted, false, false);
}

void drawToggleRow(SettingsWindow &sw, Graphics &g, const GlassPalette &pal, bool dark, const RectF &viewR,
                   float cx, float cw, float &y, int id, const std::wstring &t, const std::wstring &sub, bool on) {
    Pen divPen(pal.border, 1.f);
    g.DrawLine(&divPen, cx, y, cx + cw, y);
    y += sw.pxf(10);
    drawRowTitle(sw, g, pal, cx, y, cw, t, sub);
    RectF swR(cx + cw - sw.pxf(42), y + sw.pxf(7), sw.pxf(42), sw.pxf(22));
    drawSwitch(g, swR, on, pal.accent, dark);
    addHit(sw, id, swR, 1, viewR);
    y += sw.pxf(44);
}

void drawDropdownRow(SettingsWindow &sw, Graphics &g, const GlassPalette &pal, const RectF &viewR,
                     float cx, float cw, float &y, int id, const std::wstring &t, const std::wstring &sub, const std::wstring &val) {
    Pen divPen(pal.border, 1.f);
    g.DrawLine(&divPen, cx, y, cx + cw, y);
    y += sw.pxf(10);
    drawRowTitle(sw, g, pal, cx, y, cw, t, sub);
    float bw = sw.pxf(186);
    RectF br(cx + cw - bw, y + sw.pxf(4), bw, sw.pxf(28));
    drawPanel(g, br, sw.pxf(6), sw.hoverId == id ? pal.active : pal.hover, pal.border);
    drawUiText(g, val, RectF(br.X + sw.pxf(10), br.Y, br.Width - sw.pxf(28), br.Height), sw.pxf(12), pal.ink, false, false);
    drawUiText(g, L"▾", RectF(br.GetRight() - sw.pxf(22), br.Y, sw.pxf(16), br.Height), sw.pxf(11), pal.secondary, false, true);
    addHit(sw, id, br, 2, viewR);
    y += sw.pxf(44);
}

void drawActionRow(SettingsWindow &sw, Graphics &g, const GlassPalette &pal, bool dark, const RectF &viewR,
                   float cx, float cw, float &y, int id, const std::wstring &t, const std::wstring &sub,
                   const std::wstring &btnTxt, bool danger) {
    Pen divPen(pal.border, 1.f);
    g.DrawLine(&divPen, cx, y, cx + cw, y);
    y += sw.pxf(10);
    drawRowTitle(sw, g, pal, cx, y, cw, t, sub);
    float bw = sw.pxf(116);
    RectF br(cx + cw - bw, y + sw.pxf(4), bw, sw.pxf(28));
    Color fill = danger ? (dark ? Color(48, 239, 68, 68) : Color(32, 220, 38, 38)) : (sw.hoverId == id ? pal.active : pal.hover);
    Color edge = danger ? (dark ? Color(120, 248, 113, 113) : Color(125, 220, 38, 38)) : pal.border;
    drawPanel(g, br, sw.pxf(6), fill, edge);
    drawUiText(g, btnTxt, br, sw.pxf(12), danger ? (dark ? Color(255, 252, 165, 165) : Color(255, 185, 28, 28)) : pal.ink, false, true);
    addHit(sw, id, br, 0, viewR);
    y += sw.pxf(44);
}

void drawSliderRow(SettingsWindow &sw, Graphics &g, const GlassPalette &pal, bool dark, const RectF &viewR,
                   float cx, float cw, float &y, int id, const std::wstring &t, const std::wstring &sub,
                   double frac, const std::wstring &valTxt) {
    Pen divPen(pal.border, 1.f);
    g.DrawLine(&divPen, cx, y, cx + cw, y);
    y += sw.pxf(10);
    drawRowTitle(sw, g, pal, cx, y, cw, t, sub);
    RectF sr(cx + cw - sw.pxf(192), y + sw.pxf(8), sw.pxf(142), sw.pxf(20));
    drawSliderCtrl(g, sr, frac, pal.accent, dark);
    addHit(sw, id, sr, 3, viewR);
    drawUiText(g, valTxt, RectF(sr.GetRight() + sw.pxf(6), y + sw.pxf(8), sw.pxf(44), sw.pxf(20)), sw.pxf(11.5), pal.secondary, false, false, true);
    y += sw.pxf(44);
}

void drawPageHeader(const SettingsWindow &sw, Graphics &g, const GlassPalette &pal,
                    float cx, float cw, float &y, const std::wstring &title, const std::wstring &desc) {
    drawUiText(g, title, RectF(cx, y, cw * 0.65f, sw.pxf(28)), sw.pxf(21), pal.ink, true, false);
    drawUiText(g, desc, RectF(cx, y + sw.pxf(30), cw, sw.pxf(18)), sw.pxf(11.5), pal.muted, false, false);
    y += sw.pxf(56);
}

int showChoiceMenu(HWND owner, POINT screenPt, const std::vector<std::wstring> &items, int current) {
    HMENU m = CreatePopupMenu();
    for (size_t i = 0; i < items.size(); ++i)
        AppendMenuW(m, MF_STRING | (int(i) == current ? MF_CHECKED : 0), i + 1, items[i].c_str());
    UINT cmd = TrackPopupMenu(m, TPM_LEFTALIGN | TPM_TOPALIGN | TPM_RETURNCMD, screenPt.x, screenPt.y, 0, owner, nullptr);
    DestroyMenu(m);
    return cmd ? int(cmd - 1) : -1;
}

} // namespace settings_ui

using namespace settings_ui;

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

void SettingsWindow::stopAsyncTests() {
    tokenStop = true;
    if (tokenThread.joinable()) tokenThread.join();
    mimoTestStop = true;
    if (mimoTestThread.joinable()) mimoTestThread.join();
    mmxTestStop = true;
    if (mmxTestThread.joinable()) mmxTestThread.join();
    tokenBusy = false;
    mimoTestBusy = false;
    mmxTestBusy = false;
}

SettingsWindow::~SettingsWindow() {
    stopAsyncTests();
    if (editFont) DeleteObject(editFont);
    if (editBrush) DeleteObject(editBrush);
    if (window) DestroyWindow(window);
    window = nullptr;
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
    if (targetPage >= 0 && targetPage < 10) {
        page = static_cast<SettingsPage>(targetPage);
        scrollY = 0;
    }
    if (page == SettingsPage::Stats) {
        app->refreshLocalStatsAsync(true, true);
        bool wantDs = (statsScope == StatsScope::Overview || statsScope == StatsScope::DeepSeek);
        bool wantMm = (statsScope == StatsScope::Overview || statsScope == StatsScope::MiMo);
        if (statsRange == 30 && (wantDs || wantMm))
            app->requestRemote30Days(wantDs, wantMm);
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

void SettingsWindow::selectPage(SettingsPage p) {
    if (page == SettingsPage::Notifications) syncThresholdEditsToDraft();
    page = p;
    scrollY = 0;
    hoverId = 0;
    if (page != SettingsPage::Appearance && animPreviewStart >= 0) {
        animPreviewStart = -1;
        KillTimer(window, 2);
    }
    if (page == SettingsPage::Stats) {
        app->refreshLocalStatsAsync(true, true);
        bool wantDs = (statsScope == StatsScope::Overview || statsScope == StatsScope::DeepSeek);
        bool wantMm = (statsScope == StatsScope::Overview || statsScope == StatsScope::MiMo);
        if (statsRange == 30 && (wantDs || wantMm))
            app->requestRemote30Days(wantDs, wantMm);
    }
    syncTokenEditVisibility();
    render();
}

void SettingsWindow::refreshLiveViews() {
    if (!window || !IsWindowVisible(window)) return;
    if (page == SettingsPage::Stats || page == SettingsPage::Appearance) render();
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

SettingsWindow::PageLayout SettingsWindow::layoutPage(int /*W*/, int /*H*/) {
    PageLayout lo;
    lo.notifyBodyTop = notifyBodyTop;
    lo.mmxApiKeyRect = mmxApiKeyRect;
    lo.agy5hThreshRect = agy5hThreshRect;
    lo.agy7dThreshRect = agy7dThreshRect;
    lo.cdx5hThreshRect = cdx5hThreshRect;
    lo.cdx7dThreshRect = cdx7dThreshRect;
    lo.mmx5hThreshRect = mmx5hThreshRect;
    lo.mmx7dThreshRect = mmx7dThreshRect;
    lo.dshThreshRect = dshThreshRect;
    lo.mimoThreshRect = mimoThreshRect;
    return lo;
}

void SettingsWindow::syncTokenEditVisibility() {
    RECT cr{}; GetClientRect(window, &cr);
    PageLayout lo = layoutPage(int(cr.right - cr.left), int(cr.bottom - cr.top));
    int sideW = px(188);
    int x = sideW + px(28);
    int w = std::max(px(180), int(cr.right) - sideW - px(28 + 34 + 96 + 10));

    if (tokenEdit) {
        if (page == SettingsPage::DeepSeek) {
            int y = px(44 + 222) - scrollY;
            bool inView = y >= px(46) && y + px(28) <= int(cr.bottom) - px(60);
            if (inView) SetWindowPos(tokenEdit, nullptr, x, y, w, px(28), SWP_NOZORDER | SWP_SHOWWINDOW | SWP_NOCOPYBITS);
            else ShowWindow(tokenEdit, SW_HIDE);
        } else {
            ShowWindow(tokenEdit, SW_HIDE);
        }
    }
    if (mimoKeyEdit) {
        if (page == SettingsPage::MiMo) {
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
    syncBox(mmxApiKeyEdit, page == SettingsPage::MiniMax, lo.mmxApiKeyRect, px(44));
    bool showThresh = (page == SettingsPage::Notifications && notifySubTab == 0);
    int nTop = std::max(px(44), lo.notifyBodyTop);
    syncBox(agy5hThreshEdit, showThresh && draft.notifyAgyLow5h, lo.agy5hThreshRect, nTop);
    syncBox(agy7dThreshEdit, showThresh && draft.notifyAgyLow7d, lo.agy7dThreshRect, nTop);
    syncBox(cdx5hThreshEdit, showThresh && draft.notifyCdxLow5h, lo.cdx5hThreshRect, nTop);
    syncBox(cdx7dThreshEdit, showThresh && draft.notifyCdxLow7d, lo.cdx7dThreshRect, nTop);
    syncBox(mmx5hThreshEdit, showThresh && draft.notifyMmxLow5h, lo.mmx5hThreshRect, nTop);
    syncBox(mmx7dThreshEdit, showThresh && draft.notifyMmxLow7d, lo.mmx7dThreshRect, nTop);
    syncBox(dshThreshEdit, showThresh && draft.notifyDshLowBalance, lo.dshThreshRect, nTop);
    syncBox(mimoThreshEdit, showThresh && draft.notifyMimoLowBalance, lo.mimoThreshRect, nTop);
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
        bool sel = (i == static_cast<int>(page));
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

    if (page == SettingsPage::Appearance || page == SettingsPage::General ||
        page == SettingsPage::Notifications || page == SettingsPage::Advanced) {
        renderGeneralPage(g, cx, cw, y, viewR, W, H);
    } else if (page == SettingsPage::Stats) {
        renderStatsPage(g, cx, cw, y, viewR);
    } else {
        renderProvidersPage(g, cx, cw, y, viewR);
    }

    float contentTotalH = (y + float(scrollY)) -
        ((page == SettingsPage::Appearance || page == SettingsPage::Notifications) ? viewR.Y : (topBarH + pxf(8)));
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
        auto entered = normalizeDeepSeekCredential(readEditTextUtf8(tokenEdit));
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
        auto entered = normalizeMiMoCredential(readEditTextUtf8(mimoKeyEdit));
        if (clearMimoCred) {
            saveMiMoCredential("");
        } else if (!entered.empty()) {
            saveMiMoCredential(entered);
            draft.mimoEnabled = true;
        }
    }
    if (mmxApiKeyEdit) {
        auto entered = normalizeMiniMaxCredential(readEditTextUtf8(mmxApiKeyEdit));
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

void SettingsWindow::handleClick(POINT pt) {
    HitItem *hit = nullptr;
    for (auto &h : hits) if (PtInRect(&h.rect, pt)) { hit = &h; break; }
    if (!hit) return;

    int id = hit->id;
    POINT menuPt{hit->rect.left, hit->rect.bottom + 2};
    ClientToScreen(window, &menuPt);

    if (id >= NavBase && id < NavBase + 10) { selectPage(id - NavBase); return; }
    if (id == BtnCancel) {
        animPreviewStart = -1;
        KillTimer(window, 2);
        ShowWindow(window, SW_HIDE);
        return;
    }
    if (id == BtnSave) { saveDraft(); return; }
    if (hit->type == 3) { activeSlider = id; SetCapture(window); handleSliderMove(pt); return; }

    if (handleStatsClick(id)) return;
    if (handleGeneralClick(id, menuPt)) return;
    handleProvidersClick(id, menuPt);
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
                if (self->animPreviewStart < 0 || self->page != SettingsPage::Appearance ||
                    int64_t(GetTickCount64()) - self->animPreviewStart > 700) {
                    self->animPreviewStart = -1;
                    KillTimer(h, 2);
                }
                if (self->page == SettingsPage::Appearance) self->render();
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
            self->stopAsyncTests();
            self->animPreviewStart = -1;
            KillTimer(h, 2);
            ShowWindow(h, SW_HIDE);
            return 0;
        case WM_DESTROY:
            self->stopAsyncTests();
            KillTimer(h, 2);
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
