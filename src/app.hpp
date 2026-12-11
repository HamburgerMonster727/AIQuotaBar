#pragma once
#include "core.hpp"
#include <deque>
#include "deepseek.hpp"
#include "providers.hpp"
#include "history_notify.hpp"
#include "taskbar_uia.hpp"
#include "drawing.hpp"

namespace aqb {

struct Application;
struct SettingsWindow;

struct TaskbarOverlay {
    Application *app = nullptr;
    MonitorInfoEx monitor;
    BarKind kind = BarKind::Merged;
    HWND window = nullptr;
    HWND host = nullptr;
    WidgetLayout layout;
    bool hover = false;
    bool mouseTracked = false;
    bool animTimerOn = false;
    bool dragging = false;
    bool blocked = false;
    bool placed = false;
    int x = 0, y = 0;
    int visualX = 0, slideFrom = 0, slideTarget = 0;
    int64_t slideStart = -1;
    POINT dragStart{}, dragOrigin{};
    std::map<TaskbarOverlay *, int> peerOrigins;
    std::unique_ptr<Surface> surface;

    TaskbarOverlay(Application *a, const MonitorInfoEx &m, BarKind k);
    ~TaskbarOverlay();

    std::string posKey() const;
    void measure(bool resetPos = false);
    void place(int targetX, bool hidden, bool animate = false);
    void animateSlide(int64_t nowMs);
    void stopSlide();
    void beginDrag(POINT pt);
    void dragTo(POINT pt);
    void finishDrag(bool cancel = false);
    void render();
    void ensureAnimTimer();
    void tick(int64_t nowMs);

    static LRESULT CALLBACK wndProc(HWND, UINT, WPARAM, LPARAM);
};

struct FlyoutController {
    Application *app = nullptr;
    HWND window = nullptr;
    BackdropMode backdrop = BackdropMode::Solid;
    BarKind focusedKind = BarKind::Merged;
    MonitorInfoEx anchorMonitor;
    RECT anchorRect{};
    FlyoutHitMap hits;
    std::unique_ptr<Surface> surface;
    int hoverTarget = 0;
    int agyScroll = 0;
    int cdxScroll = 0;
    int mmxScroll = 0;
    int dshScroll = 0;
    int mimoScroll = 0;
    int agySelectedDay = -1;
    int cdxSelectedDay = -1;
    int mmxSelectedDay = -1;
    int dshSelectedDay = -1;
    int mimoSelectedDay = -1;
    bool visible = false;
    std::optional<bool> lastBackdropDark;
    bool showGuardToast = false;
    ULONGLONG guardToastUntil = 0;
    ULONGLONG lastInsideAt = 0;

    explicit FlyoutController(Application *a);
    ~FlyoutController();

    void showFor(TaskbarOverlay *ov);
    void refreshLayoutAndPaint(bool forceBackdrop = false);
    void hide();
    void tick();
    void handleClick(POINT clientPt);
    void handleHover(POINT clientPt);
    void handleWheel(int delta, POINT clientPt);

    static LRESULT CALLBACK wndProc(HWND, UINT, WPARAM, LPARAM);
};

struct Application {
    HWND controller = nullptr;
    UINT taskbarCreatedMsg = RegisterWindowMessageW(L"TaskbarCreated");
    bool trayAdded = false;
    ULONGLONG trayRetryAt = 0;
    bool userHiddenAll = false;
    bool mockMode = false;

    Settings settings;
    AgyState agy;
    CodexState cdx;
    MiniMaxState mmx;
    DeepSeekState dsh;
    MiMoState mimo;
    LocalUsageTracker usageTracker;
    LocalPlatformStats agyStats;
    LocalPlatformStats cdxStats;
    LocalPlatformStats mmxStats;
    DeepSeek30Data dsh30;
    MiMo30Data mimo30;
    bool dsh30Busy = false;
    bool mimo30Busy = false;
    SlotAnim anim;
    QuotaHistory history;
    NotificationEngine notifier;

    std::vector<std::unique_ptr<TaskbarOverlay>> overlays;
    std::unique_ptr<FlyoutController> flyout;
    std::unique_ptr<SettingsWindow> settingsWin;
    std::vector<TaskbarSpace> taskbarSpaces;
    HMONITOR fullscreenMon = nullptr;
    std::deque<ToastEvent> toastQueue;
    int64_t lastHeartbeatUtc = utcNow();
    std::wstring lastTrayTip;
    HANDLE netNotifyHandle = nullptr;
    bool wtsRegistered = false;

    std::mutex mu;
    std::condition_variable cv;
    std::atomic<bool> stopping{false};
    int generation = 0;
    bool agyRefreshReq = false;
    bool cdxRefreshReq = false;
    bool mmxRefreshReq = false;
    bool dshRefreshReq = false;
    bool mimoRefreshReq = false;

    std::thread agyThread;
    std::thread cdxThread;
    std::thread mmxThread;
    std::thread dshThread;
    std::thread mimoThread;
    std::thread uiaThread;
    std::thread stats30Thread;
    std::atomic<bool> stats30Stop{false};
    std::thread localStatsThread;
    std::atomic<bool> localStatsBusy{false};

    explicit Application(bool mock = false);
    ~Application();

    void start();
    void stop();
    void rebuildOverlays();
    void layoutOverlays(TaskbarOverlay *moving = nullptr, bool animate = false);
    void checkTaskbars();
    void refreshAll(bool immediate = true);
    void applySettings(const Settings &next, bool saveDisk = true);
    void toggleBarFromFlyout(BarKind kind);
    void toggleMergeFromFlyout();
    void collapseOtherFlyoutDetails(BarKind keep);
    void toggleAgyDetailFromFlyout();
    void toggleCdxDetailFromFlyout();
    void toggleMmxDetailFromFlyout();
    void setAgyStatsMetricFromFlyout(const std::string &metric);
    void setCdxStatsMetricFromFlyout(const std::string &metric);
    void toggleDshDetailFromFlyout();
    void toggleMiMoDetailFromFlyout();
    void refreshLocalStatsAsync(bool wantAgy = true, bool wantCdx = true);
    void requestRemote30Days(bool wantDsh, bool wantMimo, bool force = false);
    void openSettings(HMONITOR mon = nullptr, int page = -1);
    void fireToasts(const std::vector<ToastEvent> &events);
    void flushToastQueue();
    void onSystemWake();
    void scheduleDeferredRefresh(int delayMs, bool rebaseline);
    void sendTestToast();
    void portableUninstall();

    void addTrayIcon();
    void updateTrayTooltip(bool force = false);
    void removeTrayIcon();
    void showTrayMenu();

    void runAgyWorker();
    void runCodexWorker();
    void runMiniMaxWorker();
    void runDeepSeekWorker();
    void runMiMoWorker();
    void runUiaWorker();

    static LRESULT CALLBACK controllerProc(HWND, UINT, WPARAM, LPARAM);
};

int runSelfTests(std::ostream &out);

} // namespace aqb
