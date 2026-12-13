#include "app.hpp"
#include "settings_window.hpp"
#include <windowsx.h>
#include <wtsapi32.h>

namespace {
using FnNotifyIpInterfaceChange = ULONG(WINAPI *)(USHORT, void (WINAPI *)(PVOID, PVOID, ULONG), PVOID, BOOLEAN, HANDLE *);
using FnCancelMibChangeNotify2 = ULONG(WINAPI *)(HANDLE);
} // namespace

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
        case BarKind::MiniMax: return "mmx";
        case BarKind::DeepSeek: return "dsh";
        case BarKind::MiMo: return "mimo";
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
    ensureAnimTimer();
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
    layout = measureBarWidget(kind, app->settings, app->agy, app->cdx, app->mmx, app->dsh, app->mimo, monitor.dpi, availH);

    if (resetPos || !placed) {
        auto it = app->settings.savedPositions.find(posKey());
        if (it != app->settings.savedPositions.end()) {
            x = it->second;
        } else {
            int offset = int(16 * monitor.dpi / 96.0);
            if (kind == BarKind::Codex) offset += int(170 * monitor.dpi / 96.0);
            else if (kind == BarKind::MiniMax) offset += int(340 * monitor.dpi / 96.0);
            else if (kind == BarKind::DeepSeek) offset += int(510 * monitor.dpi / 96.0);
            else if (kind == BarKind::MiMo) offset += int(650 * monitor.dpi / 96.0);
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
    paintBarWidget(*surface, kind, app->settings, app->agy, app->cdx, app->mmx, app->dsh, app->mimo,
                   app->anim, int64_t(GetTickCount64()), monitor.dpi, hover);
    POINT pos{visualX, y};
    if (host) ScreenToClient(host, &pos);
    surface->present(window, pos.x, pos.y, false);
}

void TaskbarOverlay::ensureAnimTimer() {
    if (!window || blocked) return;
    if (app->anim.running(int64_t(GetTickCount64()))) {
        if (!animTimerOn) {
            SetTimer(window, 1, 50, nullptr);
            animTimerOn = true;
        }
    }
}

void TaskbarOverlay::tick(int64_t nowMs) {
    if (blocked || !app->anim.running(nowMs)) {
        if (animTimerOn) {
            KillTimer(window, 1);
            animTimerOn = false;
        }
        return;
    }
    render();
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
            } else if (!self->blocked) {
                if (!self->mouseTracked) {
                    TRACKMOUSEEVENT tme{sizeof(tme), TME_LEAVE, h, 0};
                    if (TrackMouseEvent(&tme)) self->mouseTracked = true;
                }
                if (!self->hover) {
                    self->hover = true;
                    self->render();
                }
                if (self->app->flyout) {
                    self->app->flyout->lastInsideAt = GetTickCount64();
                    if (!self->app->flyout->visible || self->app->flyout->focusedKind != self->kind ||
                        self->app->flyout->anchorMonitor.handle != self->monitor.handle) {
                        self->app->flyout->showFor(self);
                    }
                }
            }
            return 0;
        }
        case WM_MOUSELEAVE:
            self->mouseTracked = false;
            if (self->hover && !self->dragging) {
                self->hover = false;
                self->render();
            }
            return 0;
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
    SetTimer(window, 1, 80, nullptr);
    refreshLayoutAndPaint(!wasVisible);
    ShowWindow(window, SW_SHOWNOACTIVATE);
}

void FlyoutController::refreshLayoutAndPaint(bool forceBackdrop) {
    if (!window || !visible) return;
    FlyoutViewState vs{showGuardToast, agyScroll, cdxScroll, mmxScroll, dshScroll, mimoScroll,
                       agySelectedDay, cdxSelectedDay, mmxSelectedDay, dshSelectedDay, mimoSelectedDay, hoverTarget};
    int margin = int(10 * anchorMonitor.dpi / 96.0);
    int maxWorkH = std::max(int(260 * anchorMonitor.dpi / 96.0),
                            int(anchorMonitor.work.bottom - anchorMonitor.work.top) - margin * 2);
    auto metrics = measureFlyout(focusedKind, app->settings, app->agy, app->cdx, app->mmx, app->dsh, app->mimo,
                                 app->agyStats, app->cdxStats, app->mmxStats, vs, anchorMonitor.dpi, maxWorkH);
    int w = metrics.width, h = metrics.height;
    int centerX = (anchorRect.left + anchorRect.right) / 2;
    int left = std::clamp(centerX - w / 2, int(anchorMonitor.bounds.left) + margin,
                          std::max(int(anchorMonitor.bounds.left) + margin, int(anchorMonitor.bounds.right) - w - margin));
    int top = anchorRect.top - h - margin;
    if (top < anchorMonitor.bounds.top + margin)
        top = std::max(int(anchorMonitor.bounds.top) + margin, int(anchorMonitor.work.bottom) - h - margin);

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
    paintFlyout(*surface, backdrop, focusedKind, app->settings, app->agy, app->cdx, app->mmx, app->dsh, app->mimo,
                app->agyStats, app->cdxStats, app->mmxStats, vs, anchorMonitor.dpi, hits);
    InvalidateRect(window, nullptr, FALSE);
    UpdateWindow(window);
}

void FlyoutController::hide() {
    if (!window || !visible) return;
    KillTimer(window, 1);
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
    else if (PtInRect(&hits.chipMmx, pt)) next = 9;
    else if (PtInRect(&hits.chipDsh, pt)) next = 3;
    else if (PtInRect(&hits.chipMimo, pt)) next = 7;
    else if (PtInRect(&hits.mergeSplitBtn, pt)) next = 4;
    else if (PtInRect(&hits.dshDetailBtn, pt)) next = 5;
    else if (PtInRect(&hits.mimoDetailBtn, pt)) next = 8;
    else if (PtInRect(&hits.refreshBtn, pt)) next = 6;
    else if (PtInRect(&hits.agyDetailBtn, pt)) next = 30;
    else if (PtInRect(&hits.agyMetricTokBtn, pt)) next = 31;
    else if (PtInRect(&hits.agyMetricPctBtn, pt)) next = 32;
    else if (PtInRect(&hits.cdxDetailBtn, pt)) next = 50;
    else if (PtInRect(&hits.cdxMetricTokBtn, pt)) next = 51;
    else if (PtInRect(&hits.cdxMetricPctBtn, pt)) next = 52;
    else if (PtInRect(&hits.mmxDetailBtn, pt)) next = 70;
    else {
        for (int i = 0; i < 7; ++i) {
            if (PtInRect(&hits.agyBars[size_t(i)], pt)) { next = 40 + i; break; }
            if (PtInRect(&hits.cdxBars[size_t(i)], pt)) { next = 60 + i; break; }
            if (PtInRect(&hits.mmxBars[size_t(i)], pt)) { next = 80 + i; break; }
            if (PtInRect(&hits.dshBars[size_t(i)], pt)) { next = 10 + i; break; }
            if (PtInRect(&hits.mimoBars[size_t(i)], pt)) { next = 20 + i; break; }
        }
    }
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
    if (PtInRect(&hits.chipMmx, pt)) {
        if (!app->settings.canToggleOff(BarKind::MiniMax)) {
            showGuardToast = true;
            guardToastUntil = GetTickCount64() + 2600;
            refreshLayoutAndPaint();
            return;
        }
        app->toggleBarFromFlyout(BarKind::MiniMax);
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
    if (PtInRect(&hits.chipMimo, pt)) {
        if (!app->settings.canToggleOff(BarKind::MiMo)) {
            showGuardToast = true;
            guardToastUntil = GetTickCount64() + 2600;
            refreshLayoutAndPaint();
            return;
        }
        app->toggleBarFromFlyout(BarKind::MiMo);
        return;
    }
    if (PtInRect(&hits.mergeSplitBtn, pt)) {
        if (app->settings.enabledCount() >= 2) app->toggleMergeFromFlyout();
        return;
    }
    if (PtInRect(&hits.agyDetailBtn, pt)) {
        app->toggleAgyDetailFromFlyout();
        return;
    }
    if (PtInRect(&hits.agyMetricTokBtn, pt)) {
        app->setAgyStatsMetricFromFlyout("tokens");
        return;
    }
    if (PtInRect(&hits.agyMetricPctBtn, pt)) {
        app->setAgyStatsMetricFromFlyout("pct");
        return;
    }
    if (PtInRect(&hits.cdxDetailBtn, pt)) {
        app->toggleCdxDetailFromFlyout();
        return;
    }
    if (PtInRect(&hits.cdxMetricTokBtn, pt)) {
        app->setCdxStatsMetricFromFlyout("tokens");
        return;
    }
    if (PtInRect(&hits.cdxMetricPctBtn, pt)) {
        app->setCdxStatsMetricFromFlyout("pct");
        return;
    }
    if (PtInRect(&hits.mmxDetailBtn, pt)) {
        app->toggleMmxDetailFromFlyout();
        return;
    }
    if (PtInRect(&hits.dshDetailBtn, pt)) {
        app->toggleDshDetailFromFlyout();
        return;
    }
    if (PtInRect(&hits.mimoDetailBtn, pt)) {
        app->toggleMiMoDetailFromFlyout();
        return;
    }
    for (int i = 0; i < 7; ++i) {
        if (PtInRect(&hits.agyBars[size_t(i)], pt)) {
            agySelectedDay = (agySelectedDay == i) ? -1 : i;
            agyScroll = 0;
            if (agySelectedDay >= 0) {
                if (focusedKind == BarKind::Merged) app->collapseOtherFlyoutDetails(BarKind::Agy);
                if (!app->settings.agyDetailOpen) {
                    app->settings.agyDetailOpen = true;
                    app->settings.save();
                }
            }
            refreshLayoutAndPaint();
            return;
        }
        if (PtInRect(&hits.cdxBars[size_t(i)], pt)) {
            cdxSelectedDay = (cdxSelectedDay == i) ? -1 : i;
            cdxScroll = 0;
            if (cdxSelectedDay >= 0) {
                if (focusedKind == BarKind::Merged) app->collapseOtherFlyoutDetails(BarKind::Codex);
                if (!app->settings.cdxDetailOpen) {
                    app->settings.cdxDetailOpen = true;
                    app->settings.save();
                }
            }
            refreshLayoutAndPaint();
            return;
        }
        if (PtInRect(&hits.mmxBars[size_t(i)], pt)) {
            mmxSelectedDay = (mmxSelectedDay == i) ? -1 : i;
            mmxScroll = 0;
            if (mmxSelectedDay >= 0) {
                if (focusedKind == BarKind::Merged) app->collapseOtherFlyoutDetails(BarKind::MiniMax);
                if (!app->settings.mmxDetailOpen) {
                    app->settings.mmxDetailOpen = true;
                    app->settings.save();
                }
            }
            refreshLayoutAndPaint();
            return;
        }
        if (PtInRect(&hits.dshBars[size_t(i)], pt)) {
            dshSelectedDay = (dshSelectedDay == i) ? -1 : i;
            dshScroll = 0;
            if (dshSelectedDay >= 0) {
                if (focusedKind == BarKind::Merged) app->collapseOtherFlyoutDetails(BarKind::DeepSeek);
                if (!app->settings.dshDetailOpen) {
                    app->settings.dshDetailOpen = true;
                    app->settings.save();
                }
            }
            refreshLayoutAndPaint();
            return;
        }
        if (PtInRect(&hits.mimoBars[size_t(i)], pt)) {
            mimoSelectedDay = (mimoSelectedDay == i) ? -1 : i;
            mimoScroll = 0;
            if (mimoSelectedDay >= 0) {
                if (focusedKind == BarKind::Merged) app->collapseOtherFlyoutDetails(BarKind::MiMo);
                if (!app->settings.mimoDetailOpen) {
                    app->settings.mimoDetailOpen = true;
                    app->settings.save();
                }
            }
            refreshLayoutAndPaint();
            return;
        }
    }
    if (PtInRect(&hits.refreshBtn, pt)) {
        app->refreshAll(true);
        return;
    }
}

void FlyoutController::handleWheel(int delta, POINT pt) {
    int step = int(28 * anchorMonitor.dpi / 96.0);
    if (hits.agyMaxScroll > 0 && PtInRect(&hits.agyScrollArea, pt)) {
        agyScroll = std::clamp(agyScroll + (delta < 0 ? step : -step), 0, hits.agyMaxScroll);
        refreshLayoutAndPaint();
        return;
    }
    if (hits.cdxMaxScroll > 0 && PtInRect(&hits.cdxScrollArea, pt)) {
        cdxScroll = std::clamp(cdxScroll + (delta < 0 ? step : -step), 0, hits.cdxMaxScroll);
        refreshLayoutAndPaint();
        return;
    }
    if (hits.mmxMaxScroll > 0 && PtInRect(&hits.mmxScrollArea, pt)) {
        mmxScroll = std::clamp(mmxScroll + (delta < 0 ? step : -step), 0, hits.mmxMaxScroll);
        refreshLayoutAndPaint();
        return;
    }
    if (hits.mimoMaxScroll > 0 && PtInRect(&hits.mimoScrollArea, pt)) {
        mimoScroll = std::clamp(mimoScroll + (delta < 0 ? step : -step), 0, hits.mimoMaxScroll);
        refreshLayoutAndPaint();
        return;
    }
    if (hits.dshMaxScroll > 0 && PtInRect(&hits.dshScrollArea, pt)) {
        dshScroll = std::clamp(dshScroll + (delta < 0 ? step : -step), 0, hits.dshMaxScroll);
        refreshLayoutAndPaint();
        return;
    }
    if (hits.dshMaxScroll > 0) {
        dshScroll = std::clamp(dshScroll + (delta < 0 ? step : -step), 0, hits.dshMaxScroll);
        refreshLayoutAndPaint();
    } else if (hits.mimoMaxScroll > 0) {
        mimoScroll = std::clamp(mimoScroll + (delta < 0 ? step : -step), 0, hits.mimoMaxScroll);
        refreshLayoutAndPaint();
    } else if (hits.agyMaxScroll > 0) {
        agyScroll = std::clamp(agyScroll + (delta < 0 ? step : -step), 0, hits.agyMaxScroll);
        refreshLayoutAndPaint();
    } else if (hits.cdxMaxScroll > 0) {
        cdxScroll = std::clamp(cdxScroll + (delta < 0 ? step : -step), 0, hits.cdxMaxScroll);
        refreshLayoutAndPaint();
    }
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
    usageTracker.load();

    regWndClass(L"AIQuotaBar.Controller", controllerProc);
    controller = CreateWindowExW(0, L"AIQuotaBar.Controller", AppName, 0, 0, 0, 0, 0,
                                 nullptr, nullptr, GetModuleHandleW(nullptr), this);
    if (!controller) throw std::runtime_error("Cannot create controller window");

    flyout = std::make_unique<FlyoutController>(this);
    if (mockMode) {
        int64_t now = utcNow();
        agy = makeMockAgyState(now);
        cdx = makeMockCodexState(now);
        mmx = makeMockMiniMaxState(now);
        agyStats = LocalUsageTracker::makeMockAgyStats(now);
        cdxStats = LocalUsageTracker::makeMockCodexStats(now);
        mmxStats = LocalUsageTracker::makeMockMiniMaxStats(now);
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
        mimo = makeMockMiMoState(now);
        history.seedMock(now);
    } else {
        int64_t now = utcNow();
        if (settings.agyEnabled && settings.agyShowStats) agyStats = usageTracker.scanAgy(now);
        if (settings.cdxEnabled && settings.cdxShowStats) cdxStats = usageTracker.scanCodex(now);
        mmxStats = usageTracker.buildMiniMaxStats(now);
    }
}

Application::~Application() {
    stop();
}

void Application::start() {
    if (!mockMode) {
        // Ensure antigravity-cli/settings.json matches current statusLine preference and cleans any legacy .cmd hook
        configureAgyStatusLineHook(settings.agyUseStatusLine);
    }
    addTrayIcon();
    rebuildOverlays();
    SetTimer(controller, 10, 800, nullptr); // taskbar & fullscreen & tray retry monitor

    if (!mockMode) {
        if (WTSRegisterSessionNotification(controller, NOTIFY_FOR_THIS_SESSION))
            wtsRegistered = true;
        if (HMODULE iph = LoadLibraryW(L"iphlpapi.dll")) {
            if (auto fn = reinterpret_cast<FnNotifyIpInterfaceChange>(GetProcAddress(iph, "NotifyIpInterfaceChange"))) {
                auto onNet = [](PVOID ctx, PVOID, ULONG) WINAPI {
                    auto *a = static_cast<Application *>(ctx);
                    if (a && !a->stopping && a->controller)
                        PostMessageW(a->controller, MsgNetChanged, 0, 0);
                };
                fn(0 /* AF_UNSPEC */, onNet, this, FALSE, &netNotifyHandle);
            }
        }

        agyThread = std::thread(&Application::runAgyWorker, this);
        cdxThread = std::thread(&Application::runCodexWorker, this);
        mmxThread = std::thread(&Application::runMiniMaxWorker, this);
        dshThread = std::thread(&Application::runDeepSeekWorker, this);
        mimoThread = std::thread(&Application::runMiMoWorker, this);
    }
    uiaThread = std::thread(&Application::runUiaWorker, this);
}

void Application::stop() {
    if (stopping.exchange(true)) return;
    stats30Stop = true;
    cv.notify_all();
    if (stats30Thread.joinable()) stats30Thread.join();
    if (localStatsThread.joinable()) localStatsThread.join();
    if (agyThread.joinable()) agyThread.join();
    if (cdxThread.joinable()) cdxThread.join();
    if (mmxThread.joinable()) mmxThread.join();
    if (dshThread.joinable()) dshThread.join();
    if (mimoThread.joinable()) mimoThread.join();
    if (uiaThread.joinable()) uiaThread.join();
    history.save(true);
    usageTracker.save(true);
    settingsWin.reset();
    flyout.reset();
    overlays.clear();
    removeTrayIcon();
    if (netNotifyHandle) {
        if (HMODULE iph = GetModuleHandleW(L"iphlpapi.dll")) {
            if (auto fn = reinterpret_cast<FnCancelMibChangeNotify2>(GetProcAddress(iph, "CancelMibChangeNotify2")))
                fn(netNotifyHandle);
        }
        netNotifyHandle = nullptr;
    }
    if (wtsRegistered && controller) {
        WTSUnRegisterSessionNotification(controller);
        wtsRegistered = false;
    }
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
    bool mmxVis = settings.mmxEnabled;
    bool dshVis = settings.dshEnabled && (!settings.dshFollowHarness || harnessProcessRunning());
    bool mimoVis = settings.mimoEnabled;
    int visCount = int(agyVis) + int(cdxVis) + int(mmxVis) + int(dshVis) + int(mimoVis);
    if (visCount == 0) return;

    auto mons = selectedMonitors(settings);
    for (auto &m : mons) {
        if (settings.merged || visCount == 1) {
            BarKind k = settings.merged ? BarKind::Merged
                                        : (agyVis ? BarKind::Agy : (cdxVis ? BarKind::Codex : (mmxVis ? BarKind::MiniMax : (dshVis ? BarKind::DeepSeek : BarKind::MiMo))));
            overlays.push_back(std::make_unique<TaskbarOverlay>(this, m, k));
        } else {
            if (agyVis) overlays.push_back(std::make_unique<TaskbarOverlay>(this, m, BarKind::Agy));
            if (cdxVis) overlays.push_back(std::make_unique<TaskbarOverlay>(this, m, BarKind::Codex));
            if (mmxVis) overlays.push_back(std::make_unique<TaskbarOverlay>(this, m, BarKind::MiniMax));
            if (dshVis) overlays.push_back(std::make_unique<TaskbarOverlay>(this, m, BarKind::DeepSeek));
            if (mimoVis) overlays.push_back(std::make_unique<TaskbarOverlay>(this, m, BarKind::MiMo));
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
            mmxRefreshReq = true;
            dshRefreshReq = true;
            mimoRefreshReq = true;
        }
    }
    cv.notify_all();
}

void Application::applySettings(const Settings &next, bool saveDisk) {
    Settings cleaned = next;
    cleaned.ensureAtLeastOne();
    bool turnOnAgyStats = cleaned.agyShowStats && (!settings.agyShowStats || agyStats.scannedAt == 0);
    bool turnOnCdxStats = cleaned.cdxShowStats && (!settings.cdxShowStats || cdxStats.scannedAt == 0);
    {
        std::lock_guard<std::mutex> lk(mu);
        settings = cleaned;
        ++generation;
        agyRefreshReq = cdxRefreshReq = mmxRefreshReq = dshRefreshReq = mimoRefreshReq = true;
    }
    if (saveDisk) settings.save();
    if (!settings.agyShowStats && flyout) flyout->agySelectedDay = -1;
    if (!settings.cdxShowStats && flyout) flyout->cdxSelectedDay = -1;
    if (!settings.mmxShowStats && flyout) flyout->mmxSelectedDay = -1;
    if (!mockMode && (turnOnAgyStats || turnOnCdxStats)) {
        refreshLocalStatsAsync(turnOnAgyStats, turnOnCdxStats);
    }
    fireToasts(notifier.observeDeepSeek(dsh, settings));
    fireToasts(notifier.observeMiMo(mimo, settings));
    updateTrayTooltip();
    cv.notify_all();
    rebuildOverlays();
    if (flyout && flyout->visible) flyout->refreshLayoutAndPaint();
}

void Application::toggleBarFromFlyout(BarKind kind) {
    Settings next = settings;
    if (!next.canToggleOff(kind)) return;
    if (kind == BarKind::Agy) next.agyEnabled = !next.agyEnabled;
    else if (kind == BarKind::Codex) next.cdxEnabled = !next.cdxEnabled;
    else if (kind == BarKind::MiniMax) next.mmxEnabled = !next.mmxEnabled;
    else if (kind == BarKind::DeepSeek) next.dshEnabled = !next.dshEnabled;
    else if (kind == BarKind::MiMo) next.mimoEnabled = !next.mimoEnabled;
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

void Application::collapseOtherFlyoutDetails(BarKind keep) {
    if (keep != BarKind::Agy) {
        settings.agyDetailOpen = false;
        if (flyout) { flyout->agySelectedDay = -1; flyout->agyScroll = 0; }
    }
    if (keep != BarKind::Codex) {
        settings.cdxDetailOpen = false;
        if (flyout) { flyout->cdxSelectedDay = -1; flyout->cdxScroll = 0; }
    }
    if (keep != BarKind::MiniMax) {
        settings.mmxDetailOpen = false;
        if (flyout) { flyout->mmxSelectedDay = -1; flyout->mmxScroll = 0; }
    }
    if (keep != BarKind::DeepSeek) {
        settings.dshDetailOpen = false;
        if (flyout) { flyout->dshSelectedDay = -1; flyout->dshScroll = 0; }
    }
    if (keep != BarKind::MiMo) {
        settings.mimoDetailOpen = false;
        if (flyout) { flyout->mimoSelectedDay = -1; flyout->mimoScroll = 0; }
    }
}

void Application::toggleAgyDetailFromFlyout() {
    bool opening = !settings.agyDetailOpen;
    if (opening && flyout && flyout->focusedKind == BarKind::Merged) collapseOtherFlyoutDetails(BarKind::Agy);
    settings.agyDetailOpen = opening;
    settings.save();
    if (flyout && flyout->visible) {
        flyout->agyScroll = 0;
        if (!settings.agyDetailOpen) flyout->agySelectedDay = -1;
        flyout->refreshLayoutAndPaint();
    }
}

void Application::toggleCdxDetailFromFlyout() {
    bool opening = !settings.cdxDetailOpen;
    if (opening && flyout && flyout->focusedKind == BarKind::Merged) collapseOtherFlyoutDetails(BarKind::Codex);
    settings.cdxDetailOpen = opening;
    settings.save();
    if (flyout && flyout->visible) {
        flyout->cdxScroll = 0;
        if (!settings.cdxDetailOpen) flyout->cdxSelectedDay = -1;
        flyout->refreshLayoutAndPaint();
    }
}

void Application::toggleMmxDetailFromFlyout() {
    bool opening = !settings.mmxDetailOpen;
    if (opening && flyout && flyout->focusedKind == BarKind::Merged) collapseOtherFlyoutDetails(BarKind::MiniMax);
    settings.mmxDetailOpen = opening;
    settings.save();
    if (flyout && flyout->visible) {
        flyout->mmxScroll = 0;
        if (!settings.mmxDetailOpen) flyout->mmxSelectedDay = -1;
        flyout->refreshLayoutAndPaint();
    }
}

void Application::setAgyStatsMetricFromFlyout(const std::string &metric) {
    std::string next = (metric == "pct") ? "pct" : "tokens";
    if (settings.agyStatsMetric == next) return;
    settings.agyStatsMetric = next;
    settings.save();
    if (flyout && flyout->visible) {
        flyout->agyScroll = 0;
        flyout->refreshLayoutAndPaint();
    }
    if (settingsWin) {
        settingsWin->draft.agyStatsMetric = next;
        settingsWin->refreshLiveViews();
    }
}

void Application::setCdxStatsMetricFromFlyout(const std::string &metric) {
    std::string next = (metric == "pct") ? "pct" : "tokens";
    if (settings.cdxStatsMetric == next) return;
    settings.cdxStatsMetric = next;
    settings.save();
    if (flyout && flyout->visible) {
        flyout->cdxScroll = 0;
        flyout->refreshLayoutAndPaint();
    }
    if (settingsWin) {
        settingsWin->draft.cdxStatsMetric = next;
        settingsWin->refreshLiveViews();
    }
}

struct LocalStatsUpdateMsg {
    std::optional<LocalPlatformStats> agy;
    std::optional<LocalPlatformStats> cdx;
};

void Application::refreshLocalStatsAsync(bool wantAgy, bool wantCdx) {
    if (mockMode || (!wantAgy && !wantCdx)) return;
    if (localStatsBusy.exchange(true)) return;
    if (localStatsThread.joinable()) localStatsThread.join();
    localStatsThread = std::thread([this, wantAgy, wantCdx]() {
        auto *msg = new LocalStatsUpdateMsg();
        int64_t now = utcNow();
        if (wantAgy && !stopping) msg->agy = usageTracker.scanAgy(now);
        if (wantCdx && !stopping) msg->cdx = usageTracker.scanCodex(now);
        localStatsBusy = false;
        if (stopping || !PostMessageW(controller, MsgLocalStatsUpdate, 0, reinterpret_cast<LPARAM>(msg))) {
            delete msg;
        }
    });
}

struct Stats30UpdateMsg {
    bool hasDsh = false;
    DeepSeek30Data dsh;
    bool hasMimo = false;
    MiMo30Data mimo;
};

void Application::requestRemote30Days(bool wantDsh, bool wantMimo, bool force) {
    if (mockMode) return;
    int64_t now = utcNow();
    bool dshStaleDay = (dsh30.fetchedAt > 0 && beijingDay(now) != beijingDay(dsh30.fetchedAt));
    bool mimoStaleDay = (mimo30.fetchedAt > 0 && utcDateString(now) != utcDateString(mimo30.fetchedAt));
    bool needDsh = wantDsh && !dsh30Busy && (force || dsh30.fetchedAt == 0 || dshStaleDay || (now - dsh30.fetchedAt) >= 300);
    bool needMimo = wantMimo && !mimo30Busy && (force || mimo30.fetchedAt == 0 || mimoStaleDay || (now - mimo30.fetchedAt) >= 300);
    if (!needDsh && !needMimo) return;

    stats30Stop = true;
    if (stats30Thread.joinable()) stats30Thread.join();
    stats30Stop = false;
    if (needDsh) dsh30Busy = true;
    if (needMimo) mimo30Busy = true;
    if (settingsWin) settingsWin->refreshLiveViews();

    stats30Thread = std::thread([this, needDsh, needMimo]() {
        auto *msg = new Stats30UpdateMsg();
        if (needDsh && !stats30Stop) {
            msg->hasDsh = true;
            msg->dsh = readDeepSeek30Days(deepSeekCredential(), stats30Stop);
        }
        if (needMimo && !stats30Stop) {
            msg->hasMimo = true;
            msg->mimo = readMiMo30Days(mimoCredential(), stats30Stop);
        }
        if (stopping || stats30Stop || !PostMessageW(controller, MsgStats30Update, 0, reinterpret_cast<LPARAM>(msg))) {
            delete msg;
        }
    });
}

void Application::toggleDshDetailFromFlyout() {
    bool opening = !settings.dshDetailOpen;
    if (opening && flyout && flyout->focusedKind == BarKind::Merged) collapseOtherFlyoutDetails(BarKind::DeepSeek);
    settings.dshDetailOpen = opening;
    settings.save();
    if (flyout && flyout->visible) {
        flyout->dshScroll = 0;
        if (!settings.dshDetailOpen) flyout->dshSelectedDay = -1;
        flyout->refreshLayoutAndPaint();
    }
}

void Application::toggleMiMoDetailFromFlyout() {
    bool opening = !settings.mimoDetailOpen;
    if (opening && flyout && flyout->focusedKind == BarKind::Merged) collapseOtherFlyoutDetails(BarKind::MiMo);
    settings.mimoDetailOpen = opening;
    settings.save();
    if (flyout && flyout->visible) {
        flyout->mimoScroll = 0;
        if (!settings.mimoDetailOpen) flyout->mimoSelectedDay = -1;
        flyout->refreshLayoutAndPaint();
    }
}

void Application::openSettings(HMONITOR mon, int page) {
    if (!settingsWin) settingsWin = std::make_unique<SettingsWindow>(this, mon);
    settingsWin->reveal(mon, page);
}

void Application::fireToasts(const std::vector<ToastEvent> &events) {
    if (events.empty()) return;
    bool isFs = settings.notifyMuteFullscreen && (fullscreenMon != nullptr || foregroundFullscreenMonitor() != nullptr);
    bool wasEmpty = toastQueue.empty();
    for (const auto &ev : events) {
        bool isZero = (ev.tag == "dsh_balance_zero" || ev.tag == "mimo_balance_zero");
        if (isNotificationMuted(settings, isFs, isZero)) continue;
        toastQueue.push_back(ev);
    }
    if (wasEmpty && !toastQueue.empty()) {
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
    scheduleDeferredRefresh(2000, true);
}

void Application::scheduleDeferredRefresh(int delayMs, bool rebaseline) {
    if (mockMode || stopping || !controller) return;
    if (rebaseline) notifier.rebaselineOnWake();
    SetTimer(controller, 12, UINT(std::clamp(delayMs, 500, 10000)), nullptr);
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
    saveMiMoCredential("");
    saveMiniMaxApiKey("");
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
    nid.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP | NIF_SHOWTIP;
    nid.uCallbackMessage = MsgTray;
    nid.hIcon = LoadIconW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(1));
    wcsncpy_s(nid.szTip, L"AI Quota Bar (AGY · Codex · DeepSeek · MiMo)", _TRUNCATE);
    if (Shell_NotifyIconW(NIM_ADD, &nid)) {
        nid.uVersion = NOTIFYICON_VERSION_4;
        Shell_NotifyIconW(NIM_SETVERSION, &nid);
        trayAdded = true;
        lastTrayTip.clear();
        updateTrayTooltip(true);
    } else {
        trayRetryAt = GetTickCount64() + 5000;
    }
}

void Application::updateTrayTooltip(bool force) {
    if (!trayAdded || !controller) return;
    auto fmtPct = [](const std::optional<WindowQuota> &q) -> std::wstring {
        if (!q) return L"--";
        return std::to_wstring(int(std::lround(q->remaining))) + L"%";
    };

    std::wstring line1 = std::wstring(L"AI Quota Bar v") + AppVersion;
    std::wstring line2;
    if (settings.agyEnabled) {
        line2 += L"AGY " + fmtPct(agy.gemini5h) + L"/" + fmtPct(agy.gemini7d);
    }
    if (settings.cdxEnabled) {
        if (!line2.empty()) line2 += L" · ";
        line2 += L"CDX " + fmtPct(cdx.hour) + L"/" + fmtPct(cdx.week);
    }
    if (settings.mmxEnabled) {
        if (!line2.empty()) line2 += L" · ";
        line2 += L"MMX " + fmtPct(mmx.hour) + L"/" + fmtPct(mmx.week);
    }
    std::wstring line3;
    if (settings.dshEnabled) {
        line3 += L"DS " + moneyLabel(dsh.primaryBalance(), dsh.currency());
    }
    if (settings.mimoEnabled) {
        if (!line3.empty()) line3 += L" · ";
        line3 += L"MiMo " + moneyLabel(mimo.totalAvailable, mimo.displayCurrency());
    }

    std::wstring tip = line1;
    if (!line2.empty()) tip += L"\n" + line2;
    if (!line3.empty()) tip += L"\n" + line3;
    if (tip.size() > 125) tip.resize(125);
    if (!force && tip == lastTrayTip) return;
    lastTrayTip = tip;

    NOTIFYICONDATAW nid{sizeof(nid)};
    nid.hWnd = controller;
    nid.uID = 1;
    nid.uFlags = NIF_TIP | NIF_SHOWTIP;
    wcsncpy_s(nid.szTip, tip.c_str(), _TRUNCATE);
    Shell_NotifyIconW(NIM_MODIFY, &nid);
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

struct AgyUpdatePayload {
    AgyState state;
    std::optional<LocalPlatformStats> stats;
};

struct CodexUpdatePayload {
    CodexState state;
    std::optional<LocalPlatformStats> stats;
};

void Application::runAgyWorker() {
    int64_t lastCreditsAt = 0;
    int backoff = 0;
    while (!stopping) {
        Settings cfg;
        int gen = 0;
        bool forced = false;
        {
            std::lock_guard<std::mutex> lk(mu);
            cfg = settings; gen = generation;
            forced = agyRefreshReq; agyRefreshReq = false;
        }
        if (!cfg.agyEnabled) {
            std::unique_lock<std::mutex> lk(mu);
            cv.wait(lk, [&] { return stopping.load() || agyRefreshReq || gen != generation; });
            continue;
        }
        bool shouldRun = !cfg.agyFollowApp || agyProcessRunning();
        if (shouldRun) {
            int64_t now = utcNow();
            bool wantCredits = (lastCreditsAt == 0 || forced);
            auto st = readAntigravityQuota(cfg, stopping, wantCredits);
            if (wantCredits && st.error.empty()) lastCreditsAt = now;
            backoff = st.error.empty() ? 0 : std::min(backoff + 1, 4);
            auto *heap = new AgyUpdatePayload{std::move(st), std::nullopt};
            if (cfg.agyShowStats) heap->stats = usageTracker.scanAgy(now);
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
        if (!cfg.cdxEnabled) {
            client.reset();
            std::unique_lock<std::mutex> lk(mu);
            cv.wait(lk, [&] { return stopping.load() || cdxRefreshReq || gen != generation; });
            continue;
        }
        bool shouldRun = !cfg.cdxFollowApp || codexProcessRunning();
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
                auto *heap = new CodexUpdatePayload();
                heap->state.error = L"未找到 codex.exe（支持自动扫描 Codex 桌面端或手动指定路径）";
                if (cfg.cdxShowStats) heap->stats = usageTracker.scanCodex(now);
                if (!PostMessageW(controller, MsgCodexUpdate, 0, reinterpret_cast<LPARAM>(heap))) delete heap;
                nextPoll = now + 30;
            } else {
                try {
                    if (!client || activeExe != exe) {
                        client.reset();
                        activeExe = exe;
                        client = std::make_unique<CodexRpcClient>(exe, &stopping, [this](CodexState pushed) {
                            auto *heap = new CodexUpdatePayload{std::move(pushed), std::nullopt};
                            if (!PostMessageW(controller, MsgCodexUpdate, 0, reinterpret_cast<LPARAM>(heap))) delete heap;
                        });
                    }
                    auto st = client->readAll();
                    backoff = st.error.empty() ? 0 : std::min(backoff + 1, 4);
                    auto *heap = new CodexUpdatePayload{std::move(st), std::nullopt};
                    if (cfg.cdxShowStats) heap->stats = usageTracker.scanCodex(utcNow());
                    if (!PostMessageW(controller, MsgCodexUpdate, 0, reinterpret_cast<LPARAM>(heap))) delete heap;
                    nextPoll = utcNow() + (backoff > 0 ? std::min(300, cfg.cdxInterval * (1 << backoff)) : cfg.cdxInterval);
                } catch (...) {
                    client.reset();
                    backoff = std::min(backoff + 1, 4);
                    auto *heap = new CodexUpdatePayload();
                    heap->state.error = L"读取 Codex 额度失败，正在重试...";
                    if (!PostMessageW(controller, MsgCodexUpdate, 0, reinterpret_cast<LPARAM>(heap))) delete heap;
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

void Application::runMiniMaxWorker() {
    int backoff = 0;
    bool firstRun = true;
    while (!stopping) {
        Settings cfg;
        int gen = 0;
        bool forced = false;
        {
            std::lock_guard<std::mutex> lk(mu);
            cfg = settings; gen = generation; forced = mmxRefreshReq; mmxRefreshReq = false;
        }
        if (!cfg.mmxEnabled) {
            backoff = 0;
            std::unique_lock<std::mutex> lk(mu);
            cv.wait(lk, [&] { return stopping.load() || mmxRefreshReq || gen != generation; });
            continue;
        }
        if (firstRun && !forced) {
            std::unique_lock<std::mutex> lk(mu);
            cv.wait_for(lk, std::chrono::milliseconds(800), [&] { return stopping.load() || mmxRefreshReq || gen != generation; });
            if (stopping) break;
        }
        firstRun = false;
        std::string apiKey = minimaxApiKey();
        if (apiKey.empty()) {
            backoff = 0;
            auto *heap = new MiniMaxState();
            heap->error = L"请在「MiniMax」设置页填入 M Plan API Key";
            if (!PostMessageW(controller, MsgMiniMaxUpdate, 0, reinterpret_cast<LPARAM>(heap))) delete heap;
            std::unique_lock<std::mutex> lk(mu);
            cv.wait(lk, [&] { return stopping.load() || mmxRefreshReq || gen != generation; });
            continue;
        }
        auto st = readMiniMax(apiKey, cfg.mmxRegion, stopping);
        bool failed = !st.error.empty() && !st.hour && !st.week;
        backoff = failed ? std::min(backoff + 1, 3) : 0;
        auto *heap = new MiniMaxState(std::move(st));
        if (!PostMessageW(controller, MsgMiniMaxUpdate, 0, reinterpret_cast<LPARAM>(heap))) delete heap;

        int waitSec = backoff > 0 ? std::min(300, std::max(15, cfg.mmxInterval) * (1 << backoff)) : cfg.mmxInterval;
        std::unique_lock<std::mutex> lk(mu);
        cv.wait_for(lk, std::chrono::seconds(waitSec), [&] {
            return stopping.load() || mmxRefreshReq || gen != generation;
        });
    }
}

void Application::runDeepSeekWorker() {
    int backoff = 0;
    bool firstRun = true;
    while (!stopping) {
        Settings cfg;
        int gen = 0;
        bool forced = false;
        {
            std::lock_guard<std::mutex> lk(mu);
            cfg = settings; gen = generation; forced = dshRefreshReq; dshRefreshReq = false;
        }
        if (!cfg.dshEnabled) {
            backoff = 0;
            std::unique_lock<std::mutex> lk(mu);
            cv.wait(lk, [&] { return stopping.load() || dshRefreshReq || gen != generation; });
            continue;
        }
        if (firstRun && !forced) {
            std::unique_lock<std::mutex> lk(mu);
            cv.wait_for(lk, std::chrono::milliseconds(1600), [&] { return stopping.load() || dshRefreshReq || gen != generation; });
            if (stopping) break;
        }
        firstRun = false;
        bool shouldRun = !cfg.dshFollowHarness || harnessProcessRunning();
        if (shouldRun) {
            auto st = readDeepSeek(deepSeekCredential(), stopping);
            bool failed = !st.available && !st.balanceError.empty();
            backoff = failed ? std::min(backoff + 1, 3) : 0;
            auto *heap = new DeepSeekState(std::move(st));
            if (!PostMessageW(controller, MsgDeepSeekUpdate, 0, reinterpret_cast<LPARAM>(heap))) delete heap;
        }
        int baseWait = shouldRun ? cfg.dshInterval : 5;
        int waitSec = (shouldRun && backoff > 0) ? std::min(300, std::max(30, baseWait) * (1 << backoff)) : baseWait;
        std::unique_lock<std::mutex> lk(mu);
        cv.wait_for(lk, std::chrono::seconds(waitSec), [&] {
            return stopping.load() || dshRefreshReq || gen != generation;
        });
    }
}

void Application::runMiMoWorker() {
    int backoff = 0;
    bool firstRun = true;
    while (!stopping) {
        Settings cfg;
        int gen = 0;
        bool forced = false;
        {
            std::lock_guard<std::mutex> lk(mu);
            cfg = settings; gen = generation; forced = mimoRefreshReq; mimoRefreshReq = false;
        }
        if (!cfg.mimoEnabled) {
            backoff = 0;
            std::unique_lock<std::mutex> lk(mu);
            cv.wait(lk, [&] { return stopping.load() || mimoRefreshReq || gen != generation; });
            continue;
        }
        if (firstRun && !forced) {
            std::unique_lock<std::mutex> lk(mu);
            cv.wait_for(lk, std::chrono::milliseconds(2400), [&] { return stopping.load() || mimoRefreshReq || gen != generation; });
            if (stopping) break;
        }
        firstRun = false;
        std::string key = mimoCredential();
        if (key.empty()) {
            backoff = 0;
            auto *heap = new MiMoState();
            heap->balanceError = L"请在「MiMo」设置页填入 sk-... API Key";
            if (!PostMessageW(controller, MsgMiMoUpdate, 0, reinterpret_cast<LPARAM>(heap))) delete heap;
            std::unique_lock<std::mutex> lk(mu);
            cv.wait(lk, [&] { return stopping.load() || mimoRefreshReq || gen != generation; });
            continue;
        }
        auto st = readMiMo(key, stopping);
        bool failed = !st.isAvailable && !st.balanceError.empty();
        backoff = failed ? std::min(backoff + 1, 3) : 0;
        auto *heap = new MiMoState(std::move(st));
        if (!PostMessageW(controller, MsgMiMoUpdate, 0, reinterpret_cast<LPARAM>(heap))) delete heap;

        int waitSec = backoff > 0 ? std::min(300, std::max(30, cfg.mimoInterval) * (1 << backoff)) : cfg.mimoInterval;
        std::unique_lock<std::mutex> lk(mu);
        cv.wait_for(lk, std::chrono::seconds(waitSec), [&] {
            return stopping.load() || mimoRefreshReq || gen != generation;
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
            std::unique_ptr<AgyUpdatePayload> msgObj(reinterpret_cast<AgyUpdatePayload *>(lp));
            if (msgObj) {
                auto &st = msgObj->state;
                bool valid = st.error.empty() && (st.gemini5h || st.gemini7d || st.claude5h || st.claude7d);
                if (valid) {
                    bool sameAcc = self->agy.accountKey.empty() || st.accountKey == self->agy.accountKey;
                    if (!st.aiCredits && sameAcc && self->agy.aiCredits)
                        st.aiCredits = self->agy.aiCredits;
                    self->agy = st;
                } else if (self->agy.updatedAt > 0) {
                    self->agy.error = st.error;
                } else {
                    self->agy = st;
                }
                self->history.observeAgy(self->agy);
                self->usageTracker.observeAgy(self->agy);
                if (msgObj->stats) {
                    self->agyStats = std::move(*msgObj->stats);
                }
                // Sync today's live quota delta into cached agyStats immediately (matched by date, using max)
                {
                    std::lock_guard<std::mutex> lk(self->usageTracker.mu);
                    auto todayKey = localDateKey(utcNow());
                    if (auto it = self->usageTracker.dailyQuota.find(todayKey); it != self->usageTracker.dailyQuota.end()) {
                        for (auto &b : self->agyStats.days30) {
                            if (b.date == todayKey) {
                                b.quota7dA = std::max(b.quota7dA, it->second.agyGem7d);
                                b.quota7dB = std::max(b.quota7dB, it->second.agyCla7d);
                                b.quota5hA = std::max(b.quota5hA, it->second.agyGem5h);
                                b.quota5hB = std::max(b.quota5hB, it->second.agyCla5h);
                                break;
                            }
                        }
                    }
                }
                self->anim.observe(self->agy, self->cdx, self->settings.pref().animate, int64_t(GetTickCount64()));
                self->fireToasts(self->notifier.observeAgy(self->agy, self->settings));
                bool widthChanged = false;
                for (auto &o : self->overlays) {
                    int prevW = o->layout.width;
                    o->measure();
                    if (o->layout.width != prevW) widthChanged = true;
                }
                if (widthChanged) self->layoutOverlays();
                for (auto &o : self->overlays) { o->render(); o->ensureAnimTimer(); }
                self->updateTrayTooltip();
                if (self->flyout && self->flyout->visible) self->flyout->refreshLayoutAndPaint();
                if (self->settingsWin) self->settingsWin->refreshLiveViews();
            }
            return 0;
        }
        case MsgCodexUpdate: {
            std::unique_ptr<CodexUpdatePayload> msgObj(reinterpret_cast<CodexUpdatePayload *>(lp));
            if (msgObj) {
                auto &st = msgObj->state;
                bool valid = st.error.empty() && (st.hour || st.week);
                if (valid || self->cdx.updatedAt == 0) {
                    self->cdx = st;
                } else {
                    self->cdx.error = st.error;
                }
                self->history.observeCodex(self->cdx);
                self->usageTracker.observeCodex(self->cdx);
                if (msgObj->stats) {
                    self->cdxStats = std::move(*msgObj->stats);
                }
                {
                    std::lock_guard<std::mutex> lk(self->usageTracker.mu);
                    auto todayKey = localDateKey(utcNow());
                    if (auto it = self->usageTracker.dailyQuota.find(todayKey); it != self->usageTracker.dailyQuota.end()) {
                        for (auto &b : self->cdxStats.days30) {
                            if (b.date == todayKey) {
                                b.quota7dA = std::max(b.quota7dA, it->second.cdx7d);
                                b.quota5hA = std::max(b.quota5hA, it->second.cdx5h);
                                break;
                            }
                        }
                    }
                }
                self->anim.observe(self->agy, self->cdx, self->settings.pref().animate, int64_t(GetTickCount64()));
                self->fireToasts(self->notifier.observeCodex(self->cdx, self->settings));
                bool widthChanged = false;
                for (auto &o : self->overlays) {
                    int prevW = o->layout.width;
                    o->measure();
                    if (o->layout.width != prevW) widthChanged = true;
                }
                if (widthChanged) self->layoutOverlays();
                for (auto &o : self->overlays) { o->render(); o->ensureAnimTimer(); }
                self->updateTrayTooltip();
                if (self->flyout && self->flyout->visible) self->flyout->refreshLayoutAndPaint();
                if (self->settingsWin) self->settingsWin->refreshLiveViews();
            }
            return 0;
        }
        case MsgStats30Update: {
            std::unique_ptr<Stats30UpdateMsg> msgObj(reinterpret_cast<Stats30UpdateMsg *>(lp));
            if (msgObj) {
                if (msgObj->hasDsh) {
                    self->dsh30Busy = false;
                    self->dsh30 = std::move(msgObj->dsh);
                }
                if (msgObj->hasMimo) {
                    self->mimo30Busy = false;
                    self->mimo30 = std::move(msgObj->mimo);
                }
                if (self->settingsWin) self->settingsWin->refreshLiveViews();
            }
            return 0;
        }
        case MsgLocalStatsUpdate: {
            std::unique_ptr<LocalStatsUpdateMsg> msgObj(reinterpret_cast<LocalStatsUpdateMsg *>(lp));
            if (msgObj) {
                if (msgObj->agy) self->agyStats = std::move(*msgObj->agy);
                if (msgObj->cdx) self->cdxStats = std::move(*msgObj->cdx);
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
                self->fireToasts(self->notifier.observeDeepSeek(self->dsh, self->settings));
                self->layoutOverlays();
                for (auto &o : self->overlays) o->render();
                self->updateTrayTooltip();
                if (self->flyout && self->flyout->visible) self->flyout->refreshLayoutAndPaint();
                if (self->settingsWin) self->settingsWin->refreshLiveViews();
            }
            return 0;
        }
        case MsgMiMoUpdate: {
            std::unique_ptr<MiMoState> st(reinterpret_cast<MiMoState *>(lp));
            if (st) {
                bool valid = st->balanceError.empty() && (st->totalAvailable.has_value() || st->balanceAt > 0);
                if (valid || self->mimo.balanceAt == 0) {
                    self->mimo = *st;
                } else {
                    self->mimo.balanceError = st->balanceError;
                }
                self->fireToasts(self->notifier.observeMiMo(self->mimo, self->settings));
                self->layoutOverlays();
                for (auto &o : self->overlays) o->render();
                self->updateTrayTooltip();
                if (self->flyout && self->flyout->visible) self->flyout->refreshLayoutAndPaint();
                if (self->settingsWin) self->settingsWin->refreshLiveViews();
            }
            return 0;
        }
        case MsgMiniMaxUpdate: {
            std::unique_ptr<MiniMaxState> st(reinterpret_cast<MiniMaxState *>(lp));
            if (st) {
                bool valid = st->error.empty() && (st->hour || st->week);
                if (valid || self->mmx.updatedAt == 0) {
                    self->mmx = *st;
                } else {
                    self->mmx.error = st->error;
                }
                self->history.observeMiniMax(self->mmx);
                self->usageTracker.observeMiniMax(self->mmx);
                self->mmxStats = self->usageTracker.buildMiniMaxStats(utcNow());
                self->anim.observeMmx(self->mmx.hour, self->mmx.week, self->settings.pref().animate, int64_t(GetTickCount64()));
                self->fireToasts(self->notifier.observeMiniMax(self->mmx, self->settings));
                bool widthChanged = false;
                for (auto &o : self->overlays) {
                    int prevW = o->layout.width;
                    o->measure();
                    if (o->layout.width != prevW) widthChanged = true;
                }
                if (widthChanged) self->layoutOverlays();
                for (auto &o : self->overlays) { o->render(); o->ensureAnimTimer(); }
                self->updateTrayTooltip();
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
            else if (wp == 12) {
                KillTimer(h, 12);
                self->refreshAll(true);
            }
            return 0;
        case WM_POWERBROADCAST:
            if (wp == PBT_APMRESUMEAUTOMATIC || wp == PBT_APMRESUMESUSPEND)
                self->onSystemWake();
            return TRUE;
        case WM_WTSSESSION_CHANGE:
            if (wp == WTS_SESSION_UNLOCK)
                self->scheduleDeferredRefresh(2000, false);
            return 0;
        case MsgNetChanged:
            self->scheduleDeferredRefresh(3000, false);
            return 0;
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
