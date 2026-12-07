#include "app.hpp"
#include "settings_window.hpp"
#include <windowsx.h>

namespace aqb {

static void regWndClass(const wchar_t *name, WNDPROC proc, UINT style = 0) {
    WNDCLASSEXW c{sizeof(c)};
    c.hInstance = GetModuleHandleW(nullptr);
    c.lpszClassName = name;
    c.lpfnWndProc = proc;
    c.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    c.hIcon = LoadIconW(c.hInstance, MAKEINTRESOURCEW(1));
    c.hIconSm = c.hIcon;
    c.style = style;
    RegisterClassExW(&c);
}

static const char *barKindTag(BarKind k) {
    switch (k) {
        case BarKind::Merged: return "merged";
        case BarKind::Agy: return "agy";
        case BarKind::Codex: return "cdx";
        case BarKind::DeepSeek: return "dsh";
    }
    return "merged";
}

// ============================================================================
// TaskbarOverlay
// ============================================================================

TaskbarOverlay::TaskbarOverlay(Application *a, const MonitorInfoEx &m, BarKind k)
    : app(a), monitor(m), kind(k) {
    regWndClass(L"AIQuotaBar.TaskbarWidget", wndProc);
    host = taskbarWindowForMonitor(m.handle);
    DWORD exStyle = WS_EX_LAYERED | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW | (host ? 0 : WS_EX_TOPMOST);
    DWORD style = host ? WS_CHILD : WS_POPUP;
    window = CreateWindowExW(exStyle, L"AIQuotaBar.TaskbarWidget", L"AI Quota Bar", style,
                             0, 0, 1, 1, host ? host : app->controller, nullptr,
                             GetModuleHandleW(nullptr), this);
    if (!window && host) {
        HWND rejected = host;
        host = nullptr;
        window = CreateWindowExW(WS_EX_LAYERED | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW | WS_EX_TOPMOST,
                                 L"AIQuotaBar.TaskbarWidget", L"AI Quota Bar", WS_POPUP,
                                 0, 0, 1, 1, app->controller, nullptr, GetModuleHandleW(nullptr), this);
        if (window) SetPropW(window, L"AQBRejectedHost", rejected);
    }
    if (!window) throw std::runtime_error("Cannot create taskbar widget window");
    measure(true);
    SetWindowPos(window, host ? HWND_TOP : HWND_TOPMOST, 0, 0, 0, 0,
                 SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_SHOWWINDOW);
    render();
    SetTimer(window, 1, 50, nullptr);
}

TaskbarOverlay::~TaskbarOverlay() {
    dragging = false;
    if (window && GetCapture() == window) ReleaseCapture();
    if (window) DestroyWindow(window);
}

std::string TaskbarOverlay::posKey() const {
    return utf8(monitor.name) + ":" + barKindTag(kind);
}

void TaskbarOverlay::measure(bool resetPos) {
    RECT bar{};
    HWND barHwnd = host ? host : taskbarWindowForMonitor(monitor.handle);
    bool hasBar = barHwnd && GetWindowRect(barHwnd, &bar);
    int availH = hasBar ? (bar.bottom - bar.top) : int(48 * monitor.dpi / 96.0);
    layout = measureBarWidget(kind, app->settings, app->agy, app->cdx, app->dsh, monitor.dpi, availH);

    if (resetPos || !placed) {
        auto it = app->settings.savedPositions.find(posKey());
        if (it != app->settings.savedPositions.end()) {
            x = it->second;
        } else {
            int offset = int(16 * monitor.dpi / 96.0);
            if (kind == BarKind::Codex) offset += int(170 * monitor.dpi / 96.0);
            else if (kind == BarKind::DeepSeek) offset += int(340 * monitor.dpi / 96.0);
            x = monitor.bounds.left + offset;
        }
    }
    x = std::clamp(x, int(monitor.bounds.left),
                   std::max(int(monitor.bounds.left), int(monitor.bounds.right) - layout.width));
    y = hasBar ? (bar.top + (availH - layout.height) / 2) : (monitor.work.bottom - layout.height - 4);
    placed = true;
}

void TaskbarOverlay::place(int targetX, bool hidden, bool animate) {
    hidden = hidden || app->userHiddenAll || (app->settings.hideFullscreen && monitor.handle == app->fullscreenMon);
    x = targetX;
    bool visChanged = (blocked != hidden);
    blocked = hidden;
    if (visChanged && blocked) {
        hover = false;
        ShowWindow(window, SW_HIDE);
        render();
    }
    RECT cur{};
    bool known = GetWindowRect(window, &cur) != FALSE;
    bool sameShape = known && cur.top == y && (cur.right - cur.left) == layout.width &&
                     (cur.bottom - cur.top) == layout.height;
    bool canAnim = !hidden && !dragging && sameShape && IsWindowVisible(window) && motionEnabled();

    if (slideStart >= 0 && slideTarget == x && canAnim) return;
    if ((animate || slideStart >= 0) && canAnim && std::abs(int64_t(cur.left) - x) > 1) {
        slideFrom = visualX = cur.left;
        slideTarget = x;
        slideStart = int64_t(GetTickCount64());
        hover = false;
        SetTimer(window, 3, 16, nullptr);
        return;
    }

    slideStart = -1;
    KillTimer(window, 3);
    visualX = x;
    POINT local{visualX, y};
    if (host) ScreenToClient(host, &local);
    if (!sameShape || cur.left != x) {
        SetWindowPos(window, nullptr, local.x, local.y, layout.width, layout.height, SWP_NOACTIVATE | SWP_NOZORDER);
        render();
    }
    if (visChanged && !blocked) ShowWindow(window, SW_SHOWNOACTIVATE);
}

void TaskbarOverlay::animateSlide(int64_t nowMs) {
    if (slideStart < 0) return;
    bool done = (nowMs - slideStart >= SettleDurationMs) || !motionEnabled();
    visualX = done ? slideTarget : settlePosition(slideFrom, slideTarget, nowMs - slideStart);
    RECT cur{};
    if (GetWindowRect(window, &cur) && cur.left != visualX) {
        POINT local{visualX, y};
        if (host) ScreenToClient(host, &local);
        SetWindowPos(window, nullptr, local.x, local.y, 0, 0, SWP_NOSIZE | SWP_NOACTIVATE | SWP_NOZORDER);
    }
    if (done) {
        slideStart = -1;
        KillTimer(window, 3);
    }
}

void TaskbarOverlay::stopSlide() {
    if (slideStart < 0) return;
    RECT cur{};
    if (GetWindowRect(window, &cur)) x = visualX = cur.left;
    slideStart = -1;
    KillTimer(window, 3);
}

void TaskbarOverlay::beginDrag(POINT pt) {
    for (auto &o : app->overlays)
        if (o->monitor.handle == monitor.handle) o->stopSlide();
    dragging = true;
    dragStart = pt;
    dragOrigin = {x, y};
    peerOrigins.clear();
    for (auto &o : app->overlays) {
        if (o.get() != this && o->monitor.handle == monitor.handle)
            peerOrigins[o.get()] = o->x;
    }
    if (app->flyout) app->flyout->hide();
    SetCapture(window);
    SetWindowPos(window, host ? HWND_TOP : HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
}

void TaskbarOverlay::dragTo(POINT pt) {
    if (!dragging) return;
    x = dragOrigin.x + (pt.x - dragStart.x);
    app->layoutOverlays(this, false);
}

void TaskbarOverlay::finishDrag(bool cancel) {
    if (!dragging) return;
    dragging = false;
    if (GetCapture() == window) ReleaseCapture();
    if (cancel) {
        x = dragOrigin.x;
        for (auto &[peer, ox] : peerOrigins) peer->x = ox;
    }
    app->layoutOverlays(this, true);
    peerOrigins.clear();
    // Persist multi-monitor positions for all widgets on this monitor
    for (auto &o : app->overlays) {
        if (o->monitor.handle == monitor.handle)
            app->settings.savedPositions[o->posKey()] = o->x;
    }
    app->settings.save();
}

void TaskbarOverlay::render() {
    if (!window) return;
    int w = std::max(1, layout.width), h = std::max(1, layout.height);
    if (!surface || surface->width != w || surface->height != h)
        surface = std::make_unique<Surface>(w, h);
    paintBarWidget(*surface, kind, app->settings, app->agy, app->cdx, app->dsh,
                   app->anim, int64_t(GetTickCount64()), monitor.dpi, hover);
    POINT pos{visualX, y};
    if (host) ScreenToClient(host, &pos);
    surface->present(window, pos.x, pos.y, false);
}

void TaskbarOverlay::tick(int64_t nowMs) {
    if (blocked) return;
    POINT pt{};
    GetCursorPos(&pt);
    RECT r{};
    GetWindowRect(window, &r);
    bool inside = PtInRect(&r, pt) != FALSE;
    if (inside != hover && !dragging) {
        hover = inside;
        render();
    }
    if (inside && !dragging && app->flyout) {
        app->flyout->lastInsideAt = GetTickCount64();
        if (!app->flyout->visible || app->flyout->focusedKind != kind ||
            app->flyout->anchorMonitor.handle != monitor.handle) {
            app->flyout->showFor(this);
        }
    }
    if (app->anim.running(nowMs)) render();
}

LRESULT CALLBACK TaskbarOverlay::wndProc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    auto *self = reinterpret_cast<TaskbarOverlay *>(GetWindowLongPtrW(h, GWLP_USERDATA));
    if (msg == WM_NCCREATE) {
        auto *cs = reinterpret_cast<CREATESTRUCTW *>(lp);
        self = static_cast<TaskbarOverlay *>(cs->lpCreateParams);
        SetWindowLongPtrW(h, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
        return TRUE;
    }
    if (!self) return DefWindowProcW(h, msg, wp, lp);

    switch (msg) {
        case WM_MOUSEACTIVATE:
            return MA_NOACTIVATE;
        case WM_SETCURSOR:
            SetCursor(LoadCursorW(nullptr, self->dragging ? IDC_SIZEWE : IDC_HAND));
            return TRUE;
        case WM_LBUTTONDOWN: {
            POINT pt{};
            GetCursorPos(&pt);
            self->beginDrag(pt);
            return 0;
        }
        case WM_MOUSEMOVE: {
            if (self->dragging) {
                POINT pt{};
                GetCursorPos(&pt);
                self->dragTo(pt);
            }
            return 0;
        }
        case WM_LBUTTONUP:
            if (self->dragging) self->finishDrag(false);
            return 0;
        case WM_CAPTURECHANGED:
            if (self->dragging) self->finishDrag(false);
            return 0;
        case WM_RBUTTONUP:
            if (self->app->flyout) self->app->flyout->hide();
            self->app->openSettings(self->monitor.handle);
            return 0;
        case WM_TIMER:
            if (wp == 1) self->tick(int64_t(GetTickCount64()));
            else if (wp == 3) self->animateSlide(int64_t(GetTickCount64()));
            return 0;
        case WM_ERASEBKGND:
            return 1;
    }
    return DefWindowProcW(h, msg, wp, lp);
}

// ============================================================================
// FlyoutController (Non-activating Interactive Win11 Accent Acrylic Popup)
// ============================================================================

FlyoutController::FlyoutController(Application *a) : app(a) {
    regWndClass(L"AIQuotaBar.Flyout", wndProc);
    window = CreateWindowExW(WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW | WS_EX_TOPMOST,
                             L"AIQuotaBar.Flyout", L"AI Quota Details", WS_POPUP,
                             0, 0, 1, 1, app->controller, nullptr, GetModuleHandleW(nullptr), this);
    if (window) SetTimer(window, 1, 80, nullptr);
}

FlyoutController::~FlyoutController() {
    if (window) DestroyWindow(window);
}

void FlyoutController::showFor(TaskbarOverlay *ov) {
    if (!window || !ov) return;
    bool wasVisible = visible;
    focusedKind = ov->kind;
    anchorMonitor = ov->monitor;
    GetWindowRect(ov->window, &anchorRect);
    hoverTarget = 0;
    lastInsideAt = GetTickCount64();
    visible = true;
    refreshLayoutAndPaint(!wasVisible);
    ShowWindow(window, SW_SHOWNOACTIVATE);
}

void FlyoutController::refreshLayoutAndPaint(bool forceBackdrop) {
    if (!window || !visible) return;
    auto metrics = measureFlyout(focusedKind, app->settings, app->agy, app->cdx, app->dsh,
                                 showGuardToast, anchorMonitor.dpi);
    int w = metrics.width, h = metrics.height;
    int margin = int(10 * anchorMonitor.dpi / 96.0);
    int centerX = (anchorRect.left + anchorRect.right) / 2;
    int left = std::clamp(centerX - w / 2, int(anchorMonitor.bounds.left) + margin,
                          std::max(int(anchorMonitor.bounds.left) + margin, int(anchorMonitor.bounds.right) - w - margin));
    int top = anchorRect.top - h - int(10 * anchorMonitor.dpi / 96.0);
    if (top < anchorMonitor.bounds.top + margin)
        top = anchorRect.bottom + int(8 * anchorMonitor.dpi / 96.0);

    bool curDark = app->settings.effectiveDark();
    if (forceBackdrop || !lastBackdropDark || *lastBackdropDark != curDark) {
        backdrop = configureBackdrop(window, curDark);
        lastBackdropDark = curDark;
    }

    RECT curR{};
    if (!GetWindowRect(window, &curR) || curR.left != left || curR.top != top ||
        (curR.right - curR.left) != w || (curR.bottom - curR.top) != h) {
        SetWindowPos(window, HWND_TOPMOST, left, top, w, h, SWP_NOACTIVATE);
    }

    if (!surface || surface->width != w || surface->height != h)
        surface = std::make_unique<Surface>(w, h);
    paintFlyout(*surface, backdrop, focusedKind, app->settings, app->agy, app->cdx, app->dsh,
                showGuardToast, dshScroll, hoverTarget, anchorMonitor.dpi, hits);
    InvalidateRect(window, nullptr, FALSE);
    UpdateWindow(window);
}

void FlyoutController::hide() {
    if (!window || !visible) return;
    visible = false;
    showGuardToast = false;
    hoverTarget = 0;
    ShowWindow(window, SW_HIDE);
}

void FlyoutController::tick() {
    if (!visible) return;
    ULONGLONG now = GetTickCount64();
    if (showGuardToast && now >= guardToastUntil) {
        showGuardToast = false;
        refreshLayoutAndPaint();
    }
    POINT pt{};
    GetCursorPos(&pt);
    RECT fr{};
    GetWindowRect(window, &fr);
    bool inFlyout = PtInRect(&fr, pt) != FALSE;
    bool inAnyOverlay = false;
    for (auto &o : app->overlays) {
        if (!o->blocked && IsWindowVisible(o->window)) {
            RECT r{};
            GetWindowRect(o->window, &r);
            if (PtInRect(&r, pt)) { inAnyOverlay = true; break; }
        }
    }
    if (inFlyout || inAnyOverlay) {
        lastInsideAt = now;
    } else if (now - lastInsideAt >= 1000) {
        hide();
    }
}

void FlyoutController::handleHover(POINT pt) {
    int next = 0;
    if (PtInRect(&hits.chipAgy, pt)) next = 1;
    else if (PtInRect(&hits.chipCdx, pt)) next = 2;
    else if (PtInRect(&hits.chipDsh, pt)) next = 3;
    else if (PtInRect(&hits.mergeSplitBtn, pt)) next = 4;
    else if (PtInRect(&hits.dshDetailBtn, pt)) next = 5;
    else if (PtInRect(&hits.refreshBtn, pt)) next = 6;
    if (next != hoverTarget) {
        hoverTarget = next;
        refreshLayoutAndPaint();
    }
}

void FlyoutController::handleClick(POINT pt) {
    lastInsideAt = GetTickCount64();
    if (PtInRect(&hits.chipAgy, pt)) {
        if (!app->settings.canToggleOff(BarKind::Agy)) {
            showGuardToast = true;
            guardToastUntil = GetTickCount64() + 2600;
            refreshLayoutAndPaint();
            return;
        }
        app->toggleBarFromFlyout(BarKind::Agy);
        return;
    }
    if (PtInRect(&hits.chipCdx, pt)) {
        if (!app->settings.canToggleOff(BarKind::Codex)) {
            showGuardToast = true;
            guardToastUntil = GetTickCount64() + 2600;
            refreshLayoutAndPaint();
            return;
        }
        app->toggleBarFromFlyout(BarKind::Codex);
        return;
    }
    if (PtInRect(&hits.chipDsh, pt)) {
        if (!app->settings.canToggleOff(BarKind::DeepSeek)) {
            showGuardToast = true;
            guardToastUntil = GetTickCount64() + 2600;
            refreshLayoutAndPaint();
            return;
        }
        app->toggleBarFromFlyout(BarKind::DeepSeek);
        return;
    }
    if (PtInRect(&hits.mergeSplitBtn, pt)) {
        if (app->settings.enabledCount() >= 2) app->toggleMergeFromFlyout();
        return;
    }
    if (PtInRect(&hits.dshDetailBtn, pt)) {
        app->toggleDshDetailFromFlyout();
        return;
    }
    if (PtInRect(&hits.refreshBtn, pt)) {
        app->refreshAll(true);
        return;
    }
}

void FlyoutController::handleWheel(int delta, POINT /*pt*/) {
    if (hits.dshMaxScroll <= 0) return;
    int step = int(28 * anchorMonitor.dpi / 96.0);
    dshScroll = std::clamp(dshScroll + (delta < 0 ? step : -step), 0, hits.dshMaxScroll);
    refreshLayoutAndPaint();
}

LRESULT CALLBACK FlyoutController::wndProc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    auto *self = reinterpret_cast<FlyoutController *>(GetWindowLongPtrW(h, GWLP_USERDATA));
    if (msg == WM_NCCREATE) {
        auto *cs = reinterpret_cast<CREATESTRUCTW *>(lp);
        self = static_cast<FlyoutController *>(cs->lpCreateParams);
        SetWindowLongPtrW(h, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
        return TRUE;
    }
    if (!self) return DefWindowProcW(h, msg, wp, lp);

    switch (msg) {
        case WM_MOUSEACTIVATE:
            return MA_NOACTIVATE;
        case WM_SETCURSOR:
            SetCursor(LoadCursorW(nullptr, self->hoverTarget > 0 ? IDC_HAND : IDC_ARROW));
            return TRUE;
        case WM_MOUSEMOVE:
            self->handleHover({GET_X_LPARAM(lp), GET_Y_LPARAM(lp)});
            return 0;
        case WM_LBUTTONDOWN:
            self->handleClick({GET_X_LPARAM(lp), GET_Y_LPARAM(lp)});
            return 0;
        case WM_RBUTTONUP:
            self->hide();
            self->app->openSettings(self->anchorMonitor.handle);
            return 0;
        case WM_MOUSEWHEEL: {
            POINT pt{GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
            ScreenToClient(h, &pt);
            self->handleWheel(GET_WHEEL_DELTA_WPARAM(wp), pt);
            return 0;
        }
        case WM_TIMER:
            if (wp == 1) self->tick();
            return 0;
        case WM_ERASEBKGND:
            return 1;
        case WM_PAINT: {
            PAINTSTRUCT ps{};
            HDC dc = BeginPaint(h, &ps);
            if (self->surface) {
                BitBlt(dc, 0, 0, self->surface->width, self->surface->height, self->surface->dc, 0, 0, SRCCOPY);
            }
            EndPaint(h, &ps);
            return 0;
        }
    }
    return DefWindowProcW(h, msg, wp, lp);
}

// ============================================================================
// Application Controller
// ============================================================================

Application::Application(bool mock) : mockMode(mock) {
    registerAppUserModelId();
    settings = Settings::load();
    history.load();

    regWndClass(L"AIQuotaBar.Controller", controllerProc);
    controller = CreateWindowExW(0, L"AIQuotaBar.Controller", AppName, 0, 0, 0, 0, 0,
                                 nullptr, nullptr, GetModuleHandleW(nullptr), this);
    if (!controller) throw std::runtime_error("Cannot create controller window");

    flyout = std::make_unique<FlyoutController>(this);
    if (mockMode) {
        int64_t now = utcNow();
        agy = makeMockAgyState(now);
        cdx = makeMockCodexState(now);
        dsh.day = beijingDay(now);
        dsh.balances = {{"CNY", int64_t(13.66 * MoneyScale)}};
        dsh.costs = {{"CNY", int64_t(0.35 * MoneyScale)}};
        dsh.hourly["CNY"] = {0,0,0,0,0,0,0,0,0, 2000000, 5000000, 3000000, 9000000, 12000000, 4000000, 6000000, 2000000, 0,0,0,0,0,0,0};
        dsh.models = {
            {"deepseek-v4-pro", {{"CNY", int64_t(0.28 * MoneyScale)}}, 42100, 8400, 12600, 6},
            {"deepseek-flash", {{"CNY", int64_t(0.07 * MoneyScale)}}, 18500, 5200, 4100, 11}
        };
        dsh.balanceAt = dsh.costAt = dsh.tokensAt = now;
        dsh.balanceError.clear(); dsh.costError.clear();
        dsh.available = true;
        history.seedMock(now);
    }
}

Application::~Application() {
    stop();
}

void Application::start() {
    addTrayIcon();
    rebuildOverlays();
    SetTimer(controller, 10, 800, nullptr); // taskbar & fullscreen & tray retry monitor

    if (!mockMode) {
        agyThread = std::thread(&Application::runAgyWorker, this);
        cdxThread = std::thread(&Application::runCodexWorker, this);
        dshThread = std::thread(&Application::runDeepSeekWorker, this);
    }
    uiaThread = std::thread(&Application::runUiaWorker, this);
}

void Application::stop() {
    if (stopping.exchange(true)) return;
    cv.notify_all();
    if (agyThread.joinable()) agyThread.join();
    if (cdxThread.joinable()) cdxThread.join();
    if (dshThread.joinable()) dshThread.join();
    if (uiaThread.joinable()) uiaThread.join();
    history.save(true);
    settingsWin.reset();
    flyout.reset();
    overlays.clear();
    removeTrayIcon();
    if (controller) {
        DestroyWindow(controller);
        controller = nullptr;
    }
}

void Application::rebuildOverlays() {
    if (flyout) flyout->hide();
    overlays.clear();

    bool agyVis = settings.agyEnabled && (!settings.agyFollowApp || agyProcessRunning());
    bool cdxVis = settings.cdxEnabled && (!settings.cdxFollowApp || codexProcessRunning());
    bool dshVis = settings.dshEnabled && (!settings.dshFollowHarness || harnessProcessRunning());
    int visCount = int(agyVis) + int(cdxVis) + int(dshVis);
    if (visCount == 0) return;

    auto mons = selectedMonitors(settings);
    for (auto &m : mons) {
        if (settings.merged || visCount == 1) {
            BarKind k = settings.merged ? BarKind::Merged
                                        : (agyVis ? BarKind::Agy : (cdxVis ? BarKind::Codex : BarKind::DeepSeek));
            overlays.push_back(std::make_unique<TaskbarOverlay>(this, m, k));
        } else {
            if (agyVis) overlays.push_back(std::make_unique<TaskbarOverlay>(this, m, BarKind::Agy));
            if (cdxVis) overlays.push_back(std::make_unique<TaskbarOverlay>(this, m, BarKind::Codex));
            if (dshVis) overlays.push_back(std::make_unique<TaskbarOverlay>(this, m, BarKind::DeepSeek));
        }
    }
    layoutOverlays(nullptr, false);
}

void Application::layoutOverlays(TaskbarOverlay *moving, bool animate) {
    for (auto &o : overlays) {
        o->measure();
        if (o->dragging) moving = o.get();
    }
    for (auto &mon : selectedMonitors(settings)) {
        std::vector<TaskbarOverlay *> grp;
        for (auto &o : overlays) if (o->monitor.handle == mon.handle) grp.push_back(o.get());
        if (grp.empty()) continue;

        RECT bar{};
        HWND host = grp.front()->host;
        bool hasBar = host && GetWindowRect(host, &bar);
        RECT lane{mon.bounds.left, grp.front()->y, mon.bounds.right, grp.front()->y + grp.front()->layout.height};
        if (hasBar) {
            lane.left = std::max(bar.left, mon.bounds.left);
            lane.right = std::min(bar.right, mon.bounds.right);
            lane.top = bar.top;
            lane.bottom = bar.bottom;
        }
        int gap = std::max(4, int(8 * mon.dpi / 96.0));
        lane.left += gap;
        lane.right -= gap;

        std::vector<RECT> occupied;
        bool ready = !host || !settings.avoidIcons;
        if (settings.avoidIcons) {
            for (auto &sp : taskbarSpaces) {
                if (sp.monitor == mon.handle && sp.host == host && hasBar && EqualRect(&sp.bounds, &bar)) {
                    occupied = sp.occupied;
                    ready = true;
                    break;
                }
            }
        }

        if (moving && moving->monitor.handle == mon.handle) {
            auto dragX = freeTaskbarX(lane, moving->layout.width, moving->x, {}, 0);
            if (!dragX) continue;
            if (moving->dragging) {
                // Real-time 50% overlap preview swap with any sibling on same monitor!
                RECT dRect{*dragX, moving->y, *dragX + moving->layout.width, moving->y + moving->layout.height};
                for (auto *peer : grp) {
                    if (peer == moving) continue;
                    int anchor = moving->peerOrigins.count(peer) ? moving->peerOrigins[peer] : peer->x;
                    RECT pRect{anchor, peer->y, anchor + peer->layout.width, peer->y + peer->layout.height};
                    RECT inter{};
                    bool ov = IntersectRect(&inter, &dRect, &pRect) != FALSE;
                    auto area = [](RECT r) { return int64_t(r.right - r.left) * (r.bottom - r.top); };
                    bool swap = ov && area(inter) * 2 >= area(pRect);
                    if (swap) {
                        bool peerLeft = moving->dragOrigin.x < anchor;
                        int targetPeer = peerLeft ? (anchor - peer->layout.width - gap) : (anchor + moving->layout.width + gap);
                        auto slot = freeTaskbarX(lane, peer->layout.width, targetPeer, occupied, gap);
                        peer->place(slot.value_or(anchor), !ready, true);
                    } else {
                        peer->place(anchor, !ready, true);
                    }
                }
                moving->place(*dragX, !ready, false);
            } else {
                // Drop settle: arrange all widgets on this monitor cleanly avoiding native icons & each other
                std::vector<int> widths, desired;
                for (auto *o : grp) { widths.push_back(o->layout.width); desired.push_back(o->x); }
                auto arranged = arrangeTaskbarWidgets(lane, widths, desired, occupied, gap);
                for (size_t i = 0; i < grp.size(); ++i)
                    grp[i]->place(arranged[i].value_or(grp[i]->x), !ready || !arranged[i], animate);
            }
        } else if (!settings.avoidIcons) {
            for (auto *o : grp) o->place(o->x, false, animate);
        } else {
            std::vector<int> widths, desired;
            for (auto *o : grp) { widths.push_back(o->layout.width); desired.push_back(o->x); }
            auto arranged = arrangeTaskbarWidgets(lane, widths, desired, occupied, gap);
            for (size_t i = 0; i < grp.size(); ++i)
                grp[i]->place(arranged[i].value_or(grp[i]->x), !ready || !arranged[i], animate);
        }
    }
}

void Application::checkTaskbars() {
    int64_t nowUtc = utcNow();
    if (lastHeartbeatUtc > 0 && nowUtc - lastHeartbeatUtc >= 600) {
        lastHeartbeatUtc = nowUtc;
        onSystemWake();
    } else {
        lastHeartbeatUtc = nowUtc;
    }

    if (!trayAdded && GetTickCount64() >= trayRetryAt) addTrayIcon();
    HMONITOR fs = settings.hideFullscreen ? foregroundFullscreenMonitor() : nullptr;
    bool fsChanged = (fs != fullscreenMon);
    fullscreenMon = fs;

    for (auto &o : overlays) {
        HWND curHost = taskbarWindowForMonitor(o->monitor.handle);
        if (!IsWindow(o->window) || (o->host != curHost && GetPropW(o->window, L"AQBRejectedHost") != curHost)) {
            rebuildOverlays();
            return;
        }
    }
    if (fsChanged) {
        if (flyout && fs && flyout->anchorMonitor.handle == fs) flyout->hide();
        layoutOverlays();
    }
}

void Application::refreshAll(bool immediate) {
    if (mockMode) return;
    {
        std::lock_guard<std::mutex> lk(mu);
        if (immediate) {
            agyRefreshReq = true;
            cdxRefreshReq = true;
            dshRefreshReq = true;
        }
    }
    cv.notify_all();
}

void Application::applySettings(const Settings &next, bool saveDisk) {
    Settings cleaned = next;
    cleaned.ensureAtLeastOne();
    {
        std::lock_guard<std::mutex> lk(mu);
        settings = cleaned;
        ++generation;
        agyRefreshReq = cdxRefreshReq = dshRefreshReq = true;
    }
    if (saveDisk) settings.save();
    cv.notify_all();
    rebuildOverlays();
    if (flyout && flyout->visible) flyout->refreshLayoutAndPaint();
}

void Application::toggleBarFromFlyout(BarKind kind) {
    Settings next = settings;
    if (!next.canToggleOff(kind)) return;
    if (kind == BarKind::Agy) next.agyEnabled = !next.agyEnabled;
    else if (kind == BarKind::Codex) next.cdxEnabled = !next.cdxEnabled;
    else if (kind == BarKind::DeepSeek) next.dshEnabled = !next.dshEnabled;
    next.ensureAtLeastOne();
    applySettings(next, true);
    if (!overlays.empty() && flyout) flyout->showFor(overlays.front().get());
}

void Application::toggleMergeFromFlyout() {
    if (settings.enabledCount() < 2) return;
    Settings next = settings;
    next.merged = !next.merged;
    applySettings(next, true);
    if (!overlays.empty() && flyout) flyout->showFor(overlays.front().get());
}

void Application::toggleDshDetailFromFlyout() {
    settings.dshDetailOpen = !settings.dshDetailOpen;
    settings.save();
    if (flyout && flyout->visible) {
        flyout->dshScroll = 0;
        flyout->refreshLayoutAndPaint();
    }
}

void Application::openSettings(HMONITOR mon, int page) {
    if (!settingsWin) settingsWin = std::make_unique<SettingsWindow>(this, mon);
    settingsWin->reveal(mon, page);
}

void Application::fireToasts(const std::vector<ToastEvent> &events) {
    if (events.empty()) return;
    bool wasEmpty = toastQueue.empty();
    for (const auto &ev : events) toastQueue.push_back(ev);
    if (wasEmpty) {
        flushToastQueue();
    }
}

void Application::flushToastQueue() {
    if (toastQueue.empty()) {
        KillTimer(controller, 11);
        return;
    }
    ToastEvent ev = std::move(toastQueue.front());
    toastQueue.pop_front();
    sendWin11Toast(controller, 1, ev);
    if (!toastQueue.empty()) {
        SetTimer(controller, 11, 2200, nullptr);
    } else {
        KillTimer(controller, 11);
    }
}

void Application::onSystemWake() {
    notifier.rebaselineOnWake();
    refreshAll(true);
}

void Application::sendTestToast() {
    ToastEvent ev;
    ev.title = L"AI Quota Bar · 通知测试成功";
    ev.body = L"Gemini / Claude / Codex 重置、低额度与重置卡提醒均已就绪";
    sendWin11Toast(controller, 1, ev);
}

void Application::portableUninstall() {
    if (MessageBoxW(settingsWin ? settingsWin->window : nullptr,
                    L"将移除开机自启、本地配置与历史缓存，并退出 AI Quota Bar（不会影响 Antigravity / Codex 本体及其他无关文件）。确定卸载？",
                    L"卸载 AI Quota Bar", MB_OKCANCEL | MB_ICONWARNING) != IDOK)
        return;
    setStartup(false);
    saveDeepSeekCredential("");
    configureAgyStatusLineHook(false);
    auto exe = executablePath().wstring();
    auto dataDir = dataDirectory().wstring();
    std::wstring psCmd = L"-NoProfile -WindowStyle Hidden -Command \"Start-Sleep -Seconds 1; "
                         L"Remove-Item -LiteralPath '" + dataDir + L"' -Recurse -Force -ErrorAction SilentlyContinue; "
                         L"Remove-Item -LiteralPath '" + exe + L"' -Force -ErrorAction SilentlyContinue\"";
    ShellExecuteW(nullptr, L"open", L"powershell.exe", psCmd.c_str(), nullptr, SW_HIDE);
    PostQuitMessage(0);
}

void Application::addTrayIcon() {
    NOTIFYICONDATAW nid{sizeof(nid)};
    nid.hWnd = controller;
    nid.uID = 1;
    nid.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP;
    nid.uCallbackMessage = MsgTray;
    nid.hIcon = LoadIconW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(1));
    wcsncpy_s(nid.szTip, L"AI Quota Bar (AGY · Codex · DeepSeek)", _TRUNCATE);
    if (Shell_NotifyIconW(NIM_ADD, &nid)) {
        nid.uVersion = NOTIFYICON_VERSION_4;
        Shell_NotifyIconW(NIM_SETVERSION, &nid);
        trayAdded = true;
    } else {
        trayRetryAt = GetTickCount64() + 5000;
    }
}

void Application::removeTrayIcon() {
    if (!trayAdded) return;
    NOTIFYICONDATAW nid{sizeof(nid)};
    nid.hWnd = controller;
    nid.uID = 1;
    Shell_NotifyIconW(NIM_DELETE, &nid);
    trayAdded = false;
}

void Application::showTrayMenu() {
    HMENU menu = CreatePopupMenu();
    AppendMenuW(menu, MF_STRING, CmdTraySettings, L"打开设置");
    AppendMenuW(menu, MF_STRING, CmdTrayRefresh, L"全部立即刷新");
    AppendMenuW(menu, MF_STRING, CmdTrayToggleHide, userHiddenAll ? L"显示任务栏组件" : L"暂时隐藏全部组件");
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING, CmdTrayExit, L"退出 AI Quota Bar");
    POINT pt{};
    GetCursorPos(&pt);
    SetForegroundWindow(controller);
    UINT cmd = TrackPopupMenu(menu, TPM_RIGHTBUTTON | TPM_RETURNCMD, pt.x, pt.y, 0, controller, nullptr);
    DestroyMenu(menu);
    if (cmd == CmdTraySettings) openSettings();
    else if (cmd == CmdTrayRefresh) refreshAll(true);
    else if (cmd == CmdTrayToggleHide) {
        userHiddenAll = !userHiddenAll;
        layoutOverlays();
    } else if (cmd == CmdTrayExit) {
        PostQuitMessage(0);
    }
}

// ============================================================================
// Background Workers (AGY, Codex with auth.json mtime hot-switch, DeepSeek, UIA)
// ============================================================================

void Application::runAgyWorker() {
    int64_t lastCreditsAt = 0;
    int backoff = 0;
    while (!stopping) {
        Settings cfg;
        int gen = 0;
        {
            std::lock_guard<std::mutex> lk(mu);
            cfg = settings; gen = generation; agyRefreshReq = false;
        }
        bool shouldRun = cfg.agyEnabled && (!cfg.agyFollowApp || agyProcessRunning());
        if (shouldRun) {
            int64_t now = utcNow();
            bool wantCredits = (now - lastCreditsAt >= 300);
            auto st = readAntigravityQuota(cfg, stopping, wantCredits);
            if (wantCredits && st.error.empty()) lastCreditsAt = now;
            backoff = st.error.empty() ? 0 : std::min(backoff + 1, 4);
            auto *heap = new AgyState(std::move(st));
            if (!PostMessageW(controller, MsgAgyUpdate, 0, reinterpret_cast<LPARAM>(heap))) delete heap;
        }
        int waitSec = shouldRun ? (backoff > 0 ? std::min(300, cfg.agyInterval * (1 << backoff)) : cfg.agyInterval) : 5;
        std::unique_lock<std::mutex> lk(mu);
        cv.wait_for(lk, std::chrono::seconds(waitSec), [&] {
            return stopping.load() || agyRefreshReq || gen != generation;
        });
    }
}

void Application::runCodexWorker() {
    std::unique_ptr<CodexRpcClient> client;
    fs::path activeExe;
    fs::file_time_type lastAuthMod = codexAuthMtime();
    int64_t nextPoll = 0;
    int backoff = 0;

    while (!stopping) {
        Settings cfg;
        int gen = 0;
        bool forced = false;
        {
            std::lock_guard<std::mutex> lk(mu);
            cfg = settings; gen = generation;
            forced = cdxRefreshReq; cdxRefreshReq = false;
        }
        bool shouldRun = cfg.cdxEnabled && (!cfg.cdxFollowApp || codexProcessRunning());
        if (!shouldRun) {
            client.reset();
            std::unique_lock<std::mutex> lk(mu);
            cv.wait_for(lk, std::chrono::seconds(3), [&] {
                return stopping.load() || cdxRefreshReq || gen != generation;
            });
            continue;
        }

        // Instant Codex Account-Switch Watcher (read-only mtime check on ~/.codex/auth.json!)
        auto curAuthMod = codexAuthMtime();
        if (curAuthMod != lastAuthMod) {
            lastAuthMod = curAuthMod;
            client.reset(); // Force clean restart of codex app-server on account switch!
            forced = true;
        }

        int64_t now = utcNow();
        if (forced || now >= nextPoll || !client) {
            auto exe = findCodexBinary(cfg.cdxPath);
            if (exe.empty()) {
                client.reset();
                auto *st = new CodexState();
                st->error = L"未找到 codex.exe（支持自动扫描 Codex 桌面端或手动指定路径）";
                if (!PostMessageW(controller, MsgCodexUpdate, 0, reinterpret_cast<LPARAM>(st))) delete st;
                nextPoll = now + 30;
            } else {
                try {
                    if (!client || activeExe != exe) {
                        client.reset();
                        activeExe = exe;
                        client = std::make_unique<CodexRpcClient>(exe, &stopping, [this](CodexState pushed) {
                            auto *heap = new CodexState(std::move(pushed));
                            if (!PostMessageW(controller, MsgCodexUpdate, 0, reinterpret_cast<LPARAM>(heap))) delete heap;
                        });
                    }
                    auto st = client->readAll();
                    backoff = st.error.empty() ? 0 : std::min(backoff + 1, 4);
                    auto *heap = new CodexState(std::move(st));
                    if (!PostMessageW(controller, MsgCodexUpdate, 0, reinterpret_cast<LPARAM>(heap))) delete heap;
                    nextPoll = utcNow() + (backoff > 0 ? std::min(300, cfg.cdxInterval * (1 << backoff)) : cfg.cdxInterval);
                } catch (...) {
                    client.reset();
                    backoff = std::min(backoff + 1, 4);
                    auto *st = new CodexState();
                    st->error = L"读取 Codex 额度失败，正在重试...";
                    if (!PostMessageW(controller, MsgCodexUpdate, 0, reinterpret_cast<LPARAM>(st))) delete st;
                    nextPoll = utcNow() + std::min(120, 15 * (1 << backoff));
                }
            }
        } else if (client) {
            try { client->pollEvents(); } catch (...) { client.reset(); }
        }

        std::unique_lock<std::mutex> lk(mu);
        cv.wait_for(lk, std::chrono::milliseconds(1000), [&] {
            return stopping.load() || cdxRefreshReq || gen != generation;
        });
    }
}

void Application::runDeepSeekWorker() {
    while (!stopping) {
        Settings cfg;
        int gen = 0;
        {
            std::lock_guard<std::mutex> lk(mu);
            cfg = settings; gen = generation; dshRefreshReq = false;
        }
        bool shouldRun = cfg.dshEnabled && (!cfg.dshFollowHarness || harnessProcessRunning());
        if (shouldRun) {
            auto st = readDeepSeek(deepSeekCredential(), stopping);
            auto *heap = new DeepSeekState(std::move(st));
            if (!PostMessageW(controller, MsgDeepSeekUpdate, 0, reinterpret_cast<LPARAM>(heap))) delete heap;
        }
        int waitSec = shouldRun ? cfg.dshInterval : 5;
        std::unique_lock<std::mutex> lk(mu);
        cv.wait_for(lk, std::chrono::seconds(waitSec), [&] {
            return stopping.load() || dshRefreshReq || gen != generation;
        });
    }
}

void Application::runUiaWorker() {
    HRESULT hr = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    while (!stopping) {
        Settings cfg;
        int gen = 0;
        {
            std::lock_guard<std::mutex> lk(mu);
            cfg = settings; gen = generation;
        }
        if (cfg.avoidIcons) {
            auto *upd = new TaskbarUpdateMsg();
            upd->generation = gen;
            for (auto &m : selectedMonitors(cfg)) {
                if (stopping) break;
                upd->spaces.push_back(readTaskbarSpace(m, stopping));
            }
            if (!stopping && !PostMessageW(controller, MsgTaskbarUpdate, 0, reinterpret_cast<LPARAM>(upd)))
                delete upd;
        }
        std::unique_lock<std::mutex> lk(mu);
        cv.wait_for(lk, std::chrono::milliseconds(1500), [&] {
            return stopping.load() || gen != generation;
        });
    }
    if (SUCCEEDED(hr)) CoUninitialize();
}

LRESULT CALLBACK Application::controllerProc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    auto *self = reinterpret_cast<Application *>(GetWindowLongPtrW(h, GWLP_USERDATA));
    if (msg == WM_NCCREATE) {
        auto *cs = reinterpret_cast<CREATESTRUCTW *>(lp);
        self = static_cast<Application *>(cs->lpCreateParams);
        SetWindowLongPtrW(h, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
        return TRUE;
    }
    if (!self) return DefWindowProcW(h, msg, wp, lp);

    if (msg == self->taskbarCreatedMsg) {
        self->trayAdded = false;
        self->addTrayIcon();
        self->rebuildOverlays();
        return 0;
    }
    switch (msg) {
        case MsgAgyUpdate: {
            std::unique_ptr<AgyState> st(reinterpret_cast<AgyState *>(lp));
            if (st) {
                bool valid = st->error.empty() && (st->gemini5h || st->gemini7d || st->claude5h || st->claude7d);
                if (valid) {
                    bool sameAcc = self->agy.accountKey.empty() || st->accountKey == self->agy.accountKey;
                    if (!st->aiCredits && sameAcc && self->agy.aiCredits)
                        st->aiCredits = self->agy.aiCredits;
                    self->agy = *st;
                } else if (self->agy.updatedAt > 0) {
                    self->agy.error = st->error;
                } else {
                    self->agy = *st;
                }
                self->history.observeAgy(self->agy);
                self->anim.observe(self->agy, self->cdx, self->settings.pref().animate, int64_t(GetTickCount64()));
                self->fireToasts(self->notifier.observeAgy(self->agy, self->settings));
                for (auto &o : self->overlays) o->render();
                if (self->flyout && self->flyout->visible) self->flyout->refreshLayoutAndPaint();
                if (self->settingsWin) self->settingsWin->refreshLiveViews();
            }
            return 0;
        }
        case MsgCodexUpdate: {
            std::unique_ptr<CodexState> st(reinterpret_cast<CodexState *>(lp));
            if (st) {
                bool valid = st->error.empty() && (st->hour || st->week);
                if (valid || self->cdx.updatedAt == 0) {
                    self->cdx = *st;
                } else {
                    self->cdx.error = st->error;
                }
                self->history.observeCodex(self->cdx);
                self->anim.observe(self->agy, self->cdx, self->settings.pref().animate, int64_t(GetTickCount64()));
                self->fireToasts(self->notifier.observeCodex(self->cdx, self->settings));
                for (auto &o : self->overlays) o->render();
                if (self->flyout && self->flyout->visible) self->flyout->refreshLayoutAndPaint();
                if (self->settingsWin) self->settingsWin->refreshLiveViews();
            }
            return 0;
        }
        case MsgDeepSeekUpdate: {
            std::unique_ptr<DeepSeekState> st(reinterpret_cast<DeepSeekState *>(lp));
            if (st) {
                bool valid = st->balanceError.empty() && (!st->balances.empty() || st->balanceAt > 0);
                if (valid || self->dsh.balanceAt == 0) {
                    self->dsh = *st;
                } else {
                    self->dsh.balanceError = st->balanceError;
                }
                self->layoutOverlays();
                for (auto &o : self->overlays) o->render();
                if (self->flyout && self->flyout->visible) self->flyout->refreshLayoutAndPaint();
                if (self->settingsWin) self->settingsWin->refreshLiveViews();
            }
            return 0;
        }
        case MsgTaskbarUpdate: {
            std::unique_ptr<TaskbarUpdateMsg> upd(reinterpret_cast<TaskbarUpdateMsg *>(lp));
            if (upd) {
                self->taskbarSpaces = std::move(upd->spaces);
                self->layoutOverlays();
            }
            return 0;
        }
        case MsgOpenSettings:
            self->openSettings();
            return 0;
        case MsgTray: {
            UINT ev = LOWORD(lp);
            if (ev == WM_LBUTTONUP || ev == NIN_SELECT) self->openSettings();
            else if (ev == WM_RBUTTONUP || ev == WM_CONTEXTMENU) self->showTrayMenu();
            return 0;
        }
        case WM_TIMER:
            if (wp == 10) self->checkTaskbars();
            else if (wp == 11) self->flushToastQueue();
            return 0;
        case WM_POWERBROADCAST:
            if (wp == PBT_APMRESUMEAUTOMATIC || wp == PBT_APMRESUMESUSPEND)
                self->onSystemWake();
            return TRUE;
        case WM_DISPLAYCHANGE:
        case WM_SETTINGCHANGE:
            self->rebuildOverlays();
            if (self->flyout && self->flyout->visible) self->flyout->refreshLayoutAndPaint(true);
            if (self->settingsWin) self->settingsWin->onSystemThemeChanged();
            return 0;
    }
    return DefWindowProcW(h, msg, wp, lp);
}

} // namespace aqb
