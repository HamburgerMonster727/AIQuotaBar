#pragma once
#include "app.hpp"

namespace aqb {

struct SettingsWindow {
    Application *app = nullptr;
    HWND window = nullptr;
    HWND tokenEdit = nullptr;
    HWND mimoKeyEdit = nullptr;
    HWND mmxApiKeyEdit = nullptr;
    HWND agy5hThreshEdit = nullptr;
    HWND agy7dThreshEdit = nullptr;
    HWND cdx5hThreshEdit = nullptr;
    HWND cdx7dThreshEdit = nullptr;
    HWND mmx5hThreshEdit = nullptr;
    HWND mmx7dThreshEdit = nullptr;
    HWND dshThreshEdit = nullptr;
    HWND mimoThreshEdit = nullptr;
    RECT mmxApiKeyRect{};
    RECT agy5hThreshRect{};
    RECT agy7dThreshRect{};
    RECT cdx5hThreshRect{};
    RECT cdx7dThreshRect{};
    RECT mmx5hThreshRect{};
    RECT mmx7dThreshRect{};
    RECT dshThreshRect{};
    RECT mimoThreshRect{};
    HFONT editFont = nullptr;
    HBRUSH editBrush = nullptr;
    BackdropMode backdrop = BackdropMode::Solid;
    MonitorInfoEx monitor;
    int dpi = 96;
    SettingsPage page = SettingsPage::Appearance;
    int scrollY = 0;
    int maxScroll = 0;
    bool startupDraft = false;
    bool clearDshCred = false;
    bool clearMimoCred = false;
    bool clearMmxApiKey = false;
    Settings draft;

    // Interactive states
    int hoverId = 0;
    int activeSlider = 0; // 1:scale 2:bgOpacity 3:iconOpacity
    int64_t animPreviewStart = -1;
    int appearSubTab = 0;       // 0:布局与排序 1:样式与配色 2:显示细节
    bool previewWarnSim = false;// simulate low-quota & ¥0.00 in Appearance preview dock
    int notifySubTab = 0;       // 0:预警阈值 1:重置与重置卡 2:勿扰模式
    int notifyBodyTop = 0;      // sticky top clip Y for Page 2 native EDIT controls

    // Data Statistics (Page 3) interactive states
    StatsScope statsScope = StatsScope::Overview;
    int statsRange = 7;         // 7 or 30
    bool statsQuotaMode = false;// false:Token, true:Quota% (for AGY/CDX)
    bool statsOverviewTokenMode = false; // false:API花费对比(DS+MiMo), true:Token消耗对比(AGY+CDX)
    int statsSelectedDay = -1;  // selected bar index in [0..statsRange-1], or -1 for range summary

    // One-click browser token state + MiMo key test state
    std::thread tokenThread;
    std::atomic<bool> tokenStop{false};
    bool tokenBusy = false;
    std::wstring tokenStatus;
    std::thread mimoTestThread;
    std::atomic<bool> mimoTestStop{false};
    bool mimoTestBusy = false;
    std::wstring mimoStatus;
    std::thread mmxTestThread;
    std::atomic<bool> mmxTestStop{false};
    bool mmxTestBusy = false;
    std::wstring mmxStatus;

    struct HitItem {
        int id = 0;
        RECT rect{};
        int type = 0; // 0:button/nav 1:toggle 2:dropdown 3:slider
    };
    std::vector<HitItem> hits;
    std::unique_ptr<Surface> canvas;

    SettingsWindow(Application *owner, HMONITOR mon);
    ~SettingsWindow();

    int px(double v) const { return int(std::lround(v * dpi / 96.0)); }
    float pxf(double v) const { return float(v * dpi / 96.0); }

    void reveal(HMONITOR mon = nullptr, int targetPage = -1);
    void selectPage(SettingsPage p);
    void selectPage(int p) { selectPage(static_cast<SettingsPage>(std::clamp(p, 0, 9))); }
    void refreshLiveViews();
    void onSystemThemeChanged();
    void render();
    struct PageLayout {
        float contentHeight = 0.f;
        int notifyBodyTop = 0;
        RECT mmxApiKeyRect{};
        RECT agy5hThreshRect{};
        RECT agy7dThreshRect{};
        RECT cdx5hThreshRect{};
        RECT cdx7dThreshRect{};
        RECT mmx5hThreshRect{};
        RECT mmx7dThreshRect{};
        RECT dshThreshRect{};
        RECT mimoThreshRect{};
    };
    PageLayout layoutPage(int W, int H);
    void renderGeneralPage(Graphics &g, float cx, float cw, float &y, const RectF &viewR, int W, int H);
    void renderStatsPage(Graphics &g, float cx, float cw, float &y, const RectF &viewR);
    void renderProvidersPage(Graphics &g, float cx, float cw, float &y, const RectF &viewR);
    bool handleGeneralClick(int id, POINT menuPt);
    bool handleStatsClick(int id);
    bool handleProvidersClick(int id, POINT menuPt);
    void syncTokenEditVisibility();
    void syncThresholdEditsToDraft();
    void loadThresholdEditsFromDraft();
    void handleClick(POINT pt);
    void handleSliderMove(POINT pt);
    void handleHover(POINT pt);
    void handleWheel(int delta);
    bool pickColor(std::string &hexTarget);
    bool browseExe(std::wstring &target, const wchar_t *title);
    void startBrowserTokenFetch();
    void startMiMoKeyTest();
    void startMiniMaxTest();
    // Safely cancels + joins all three async test threads (idempotent; safe from destructor / WM_CLOSE / WM_DESTROY).
    void stopAsyncTests();
    bool saveDraft();

    static LRESULT CALLBACK wndProc(HWND, UINT, WPARAM, LPARAM);
};

} // namespace aqb
