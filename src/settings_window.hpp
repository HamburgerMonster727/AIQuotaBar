#pragma once
#include "app.hpp"

namespace aqb {

struct SettingsWindow {
    Application *app = nullptr;
    HWND window = nullptr;
    HWND tokenEdit = nullptr;
    HFONT editFont = nullptr;
    HBRUSH editBrush = nullptr;
    BackdropMode backdrop = BackdropMode::Solid;
    MonitorInfoEx monitor;
    int dpi = 96;
    int page = 0; // 0:外观 1:常规 2:通知 3:趋势图表 4:AGY 5:CDX 6:DSH 7:高级
    int scrollY = 0;
    int maxScroll = 0;
    bool startupDraft = false;
    bool clearDshCred = false;
    Settings draft;

    // Interactive states
    int hoverId = 0;
    int activeSlider = 0; // 1:scale 2:bgOpacity 3:iconOpacity
    int64_t animPreviewStart = -1;

    // Trends chart interactive states
    int trendSeries = 0; // 0:All 1:Gemini 2:Claude 3:Codex 4:DeepSeek
    bool trendWeekly = false;
    bool trendRefLine = true;
    int trendHoverX = -1;
    RECT trendPlotRect{};

    // One-click browser token state
    std::thread tokenThread;
    std::atomic<bool> tokenStop{false};
    bool tokenBusy = false;
    std::wstring tokenStatus;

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
    void selectPage(int p);
    void refreshLiveViews();
    void onSystemThemeChanged();
    void render();
    void syncTokenEditVisibility();
    void handleClick(POINT pt);
    void handleSliderMove(POINT pt);
    void handleHover(POINT pt);
    void handleWheel(int delta);
    bool pickColor(std::string &hexTarget);
    bool browseExe(std::wstring &target, const wchar_t *title);
    void startBrowserTokenFetch();
    bool saveDraft();

    static LRESULT CALLBACK wndProc(HWND, UINT, WPARAM, LPARAM);
};

} // namespace aqb
