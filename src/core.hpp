#pragma once
#ifndef UNICODE
#define UNICODE
#define _UNICODE
#endif
#define NOMINMAX
#include <windows.h>
#include <gdiplus.h>
#include <shellapi.h>
#include <shlobj.h>
#include <tlhelp32.h>
#include <commctrl.h>
#include <dwmapi.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iomanip>
#include <iostream>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <set>
#include <sstream>
#include <string>
#include <string_view>
#include <thread>
#include <vector>
#include "vendor/json.hpp"

namespace aqb {

using json = nlohmann::json;
namespace fs = std::filesystem;
using namespace Gdiplus;

constexpr wchar_t AppVersion[] = L"1.4";
constexpr char AppVersionUtf8[] = "1.4";
constexpr wchar_t AppName[] = L"AI Quota Bar";
constexpr wchar_t AppUserModelId[] = L"AIQuotaBar.Native.Win11";

constexpr UINT MsgAgyUpdate = WM_APP + 1;
constexpr UINT MsgCodexUpdate = WM_APP + 2;
constexpr UINT MsgDeepSeekUpdate = WM_APP + 3;
constexpr UINT MsgTaskbarUpdate = WM_APP + 4;
constexpr UINT MsgOpenSettings = WM_APP + 5;
constexpr UINT MsgMiMoUpdate = WM_APP + 6;
constexpr UINT MsgStats30Update = WM_APP + 7;
constexpr UINT MsgLocalStatsUpdate = WM_APP + 8;
constexpr UINT MsgMiniMaxUpdate = WM_APP + 9;
constexpr UINT MsgTray = WM_APP + 12;
constexpr UINT MsgNetChanged = WM_APP + 13;

constexpr UINT CmdTraySettings = 40001;
constexpr UINT CmdTrayRefresh = 40002;
constexpr UINT CmdTrayToggleHide = 40003;
constexpr UINT CmdTrayExit = 40004;

enum class BarKind { Merged, Agy, Codex, MiniMax, DeepSeek, MiMo };

enum class Platform : uint8_t {
    Antigravity = 0,
    Codex       = 1,
    MiniMax     = 2,
    DeepSeek    = 3,
    MiMo        = 4,
    Count       = 5
};

enum class StatsScope : uint8_t {
    Overview    = 0,
    Antigravity = 1,
    Codex       = 2,
    MiniMax     = 3,
    DeepSeek    = 4,
    MiMo        = 5
};

enum class SettingsPage : int {
    Appearance    = 0,
    General       = 1,
    Notifications = 2,
    Stats         = 3,
    Antigravity   = 4,
    Codex         = 5,
    MiniMax       = 6,
    DeepSeek      = 7,
    MiMo          = 8,
    Advanced      = 9
};

constexpr const char *platformId(Platform p) {
    switch (p) {
    case Platform::Antigravity: return "agy";
    case Platform::Codex:       return "cdx";
    case Platform::MiniMax:     return "mmx";
    case Platform::DeepSeek:    return "dsh";
    case Platform::MiMo:        return "mimo";
    default:                    return "";
    }
}

inline std::optional<Platform> parsePlatformId(std::string_view id) {
    if (id == "agy") return Platform::Antigravity;
    if (id == "cdx") return Platform::Codex;
    if (id == "mmx") return Platform::MiniMax;
    if (id == "dsh") return Platform::DeepSeek;
    if (id == "mimo") return Platform::MiMo;
    return std::nullopt;
}

constexpr BarKind platformToBarKind(Platform p) {
    switch (p) {
    case Platform::Antigravity: return BarKind::Agy;
    case Platform::Codex:       return BarKind::Codex;
    case Platform::MiniMax:     return BarKind::MiniMax;
    case Platform::DeepSeek:    return BarKind::DeepSeek;
    case Platform::MiMo:        return BarKind::MiMo;
    default:                    return BarKind::Merged;
    }
}

constexpr SettingsPage platformToSettingsPage(Platform p) {
    switch (p) {
    case Platform::Antigravity: return SettingsPage::Antigravity;
    case Platform::Codex:       return SettingsPage::Codex;
    case Platform::MiniMax:     return SettingsPage::MiniMax;
    case Platform::DeepSeek:    return SettingsPage::DeepSeek;
    case Platform::MiMo:        return SettingsPage::MiMo;
    default:                    return SettingsPage::Appearance;
    }
}

constexpr std::optional<Platform> statsScopeToPlatform(StatsScope s) {
    switch (s) {
    case StatsScope::Antigravity: return Platform::Antigravity;
    case StatsScope::Codex:       return Platform::Codex;
    case StatsScope::MiniMax:     return Platform::MiniMax;
    case StatsScope::DeepSeek:    return Platform::DeepSeek;
    case StatsScope::MiMo:        return Platform::MiMo;
    default:                      return std::nullopt;
    }
}

constexpr StatsScope platformToStatsScope(Platform p) {
    switch (p) {
    case Platform::Antigravity: return StatsScope::Antigravity;
    case Platform::Codex:       return StatsScope::Codex;
    case Platform::MiniMax:     return StatsScope::MiniMax;
    case Platform::DeepSeek:    return StatsScope::DeepSeek;
    case Platform::MiMo:        return StatsScope::MiMo;
    default:                    return StatsScope::Overview;
    }
}

struct StylePref {
    bool remaining = true;
    bool percent = true;
    bool animate = true;
};

inline const std::vector<std::string> StyleIds = {
    "ticks", "gauges", "underline", "badges", "plain", "outlined", "side"
};
inline const std::vector<std::wstring> StyleNames = {
    L"双刻度", L"双仪表", L"细线（底线数字）", L"双徽标", L"纯数字", L"圆框数字", L"侧边数字"
};
constexpr int RefreshIntervals[] = {15, 30, 60, 120, 300};
constexpr int DeepSeekIntervals[] = {60, 120, 300};

// Utilities
std::wstring wide(const std::string &s);
std::string utf8(const std::wstring &s);
std::wstring lowerW(std::wstring s);
std::string lowerA(std::string s);
fs::path executablePath();
fs::path dataDirectory();
fs::path codexHomeDir();
std::wstring quoteArg(const std::wstring &s);
int64_t utcNow();
bool systemLightTheme();
bool motionEnabled();
std::wstring formatLocalTime(int64_t utcSec, bool withDate = true);
std::wstring formatShortCountdown(int64_t resetsAt, int64_t now = utcNow());
int64_t parseIsoUtc(const std::string &iso);
int calendarDayDiffLocal(int64_t nowUtc, int64_t targetUtc);
std::string localDateKey(int64_t utcSec);
std::string hashKey(const std::string &value);
std::wstring maskEmail(const std::string &email);
Color parseColor(const std::string &hex, Color fallback);
std::string hexColor(Color c);

// Core Data Models
struct WindowQuota {
    double remaining = 0.0; // 0..100
    int64_t resetsAt = 0;   // UTC unix seconds (0 = idle / not ticking)
    int windowMins = 300;
};

struct AgyState {
    std::optional<WindowQuota> gemini5h;
    std::optional<WindowQuota> gemini7d;
    std::optional<WindowQuota> claude5h;
    std::optional<WindowQuota> claude7d;
    std::optional<double> aiCredits;
    bool useG1Credits = false;
    std::string plan;
    std::string accountKey;
    std::wstring emailMasked;
    int64_t updatedAt = 0;
    std::wstring error = L"等待首次读取";
    bool active = true;

    bool stale(int interval, int64_t now = utcNow()) const {
        return !error.empty() || !updatedAt || (now - updatedAt > std::max<int64_t>(90, interval * 3));
    }
};

struct CodexResetCards {
    int availableCount = 0;
    int64_t nearestExpiresAt = 0; // UTC seconds, 0 if unknown/none
    bool hasExpiryField = false;
};

struct CodexState {
    std::optional<WindowQuota> hour;
    std::optional<WindowQuota> week;
    CodexResetCards resetCards;
    std::string plan;
    std::string accountKey;
    std::wstring emailMasked;
    int64_t updatedAt = 0;
    std::wstring error = L"等待首次读取";
    bool active = true;

    bool weekOnlyPlan() const {
        auto p = lowerA(plan);
        return p == "pro" || p == "prolite";
    }
    std::wstring planLabel() const {
        auto p = lowerA(plan);
        if (p == "plus") return L"Plus";
        if (p == "pro") return L"Pro";
        if (p == "prolite") return L"Pro Lite";
        if (p == "team") return L"Team";
        if (p == "enterprise") return L"Enterprise";
        if (p == "free") return L"Free";
        return wide(plan);
    }
    bool stale(int interval, int64_t now = utcNow()) const {
        return !error.empty() || !updatedAt || (now - updatedAt > std::max<int64_t>(90, interval * 3));
    }
};

struct Settings {
    // Appearance
    std::string themeMode = "dark"; // "dark", "light", "system"
    bool merged = true;             // Default: 3-in-1 single bar
    std::string style = "ticks";    // Default: 双刻度
    double scale = 1.0;             // 0.6..1.4
    double flyoutScale = 1.0;       // 0.7..1.4 (Acrylic flyout window scale)
    std::string agy5hColor = "#60A5FA";
    std::string agy7dColor = "#A78BFA";
    std::string cdx5hColor = "#EF4444";
    std::string cdx7dColor = "#38BDF8";
    std::string mmx5hColor = "#F43F5E";
    std::string mmx7dColor = "#FB923C";
    bool warnColoring = true;
    int backgroundOpacity = 0;      // 0..100
    int iconOpacity = 100;          // 10..100
    bool showBrandIcons = true;
    bool letters = true;
    std::vector<StylePref> prefs = std::vector<StylePref>(7);
    std::vector<std::string> moduleOrder = {"agy", "cdx", "mmx", "dsh", "mimo"};

    // General
    std::string displayMode = "all"; // "all", "primary", "selected"
    std::vector<std::string> displays;
    bool avoidIcons = true;
    bool hideFullscreen = true;
    bool flyoutGrid = true;         // true = 2x2 side-by-side, false = 4-row vertical
    std::map<std::string, int> savedPositions; // "monitorName:kind" -> x

    // Notifications (every item independently toggleable)
    bool notifyEnabled = true;
    bool notifyGeminiReset = true;
    bool notifyClaudeReset = true;
    bool notifyCodexReset = true;
    bool notifyMmxReset = true;
    bool notifyOnlyIfUsed = true;
    bool notifyLow5h = true;        // legacy fallback
    bool notifyLow7d = true;        // legacy fallback
    bool notifyAgyLow5h = true;
    int notifyAgyLow5hThreshold = 20; // 1..99 (%)
    bool notifyAgyLow7d = true;
    int notifyAgyLow7dThreshold = 10; // 1..99 (%)
    bool notifyCdxLow5h = true;
    int notifyCdxLow5hThreshold = 20; // 1..99 (%)
    bool notifyCdxLow7d = true;
    int notifyCdxLow7dThreshold = 10; // 1..99 (%)
    bool notifyMmxLow5h = true;
    int notifyMmxLow5hThreshold = 20; // 1..99 (%)
    bool notifyMmxLow7d = true;
    int notifyMmxLow7dThreshold = 10; // 1..99 (%)
    bool notifyCardAdded = true;    // Codex reset card real-time check
    bool notifyCardTomorrow = true; // Codex reset card 1 calendar day diff
    bool notifyCardOneHour = true;  // Codex reset card <= 60 mins
    bool notifyDshLowBalance = true;
    double notifyDshLowThreshold = 5.0;  // RMB
    bool notifyMimoLowBalance = true;
    double notifyMimoLowThreshold = 5.0; // RMB
    bool notifyMuteFullscreen = true;
    bool notifyQuietEnabled = false;
    int notifyQuietStartHour = 23;       // 0..23
    int notifyQuietEndHour = 8;          // 0..23
    bool notifyQuietAllowZero = true;    // allow ¥0.00 exhausted alerts during quiet hours

    // Antigravity (AGY)
    bool agyEnabled = true;
    bool agyFollowApp = false;      // false = always show
    bool agyShow5h = true;
    bool agyShow7d = true;
    bool agyShowCredits = true;
    bool agyShowStats = true;       // show 7-day chart in Acrylic flyout
    std::string agyStatsMetric = "tokens"; // "tokens" or "pct"
    bool agyDetailOpen = false;
    std::string agyPlanBadge = "Pro"; // "auto", "Plus", "Pro", "Ultra", "Free", "none"
    std::wstring agyPath;
    bool agyUseStatusLine = false;
    int agyInterval = 30;

    // Codex (CDX)
    bool cdxEnabled = true;
    bool cdxFollowApp = false;      // false = always show
    std::optional<bool> cdxShow5h;
    std::optional<bool> cdxShow7d;
    bool cdxShowResetCards = true;
    bool cdxShowStats = true;       // show 7-day chart in Acrylic flyout
    std::string cdxStatsMetric = "tokens"; // "tokens" or "pct"
    bool cdxDetailOpen = false;
    std::wstring cdxPath;
    int cdxInterval = 30;

    // MiniMax (M Plan)
    bool mmxEnabled = false;
    bool mmxShow5h = true;
    bool mmxShow7d = true;
    bool mmxShowStats = true;
    std::string mmxPlanBadge = "Go";    // "Go", "Explore", "Build", "Scale", "auto", "none"
    std::string mmxRegion = "cn"; // "cn" (minimaxi.com) or "global" (minimax.io)
    bool mmxDetailOpen = false;
    int mmxInterval = 60;

    // DeepSeek (DSH)
    bool dshEnabled = true;
    bool dshFollowHarness = false;  // false = always show
    bool dshShowIcon = true;
    bool dshDetailOpen = false;
    int dshInterval = 60;

    // Xiaomi MiMo (Pay-As-You-Go)
    bool mimoEnabled = false;
    bool mimoShowIcon = true;
    bool mimoDetailOpen = false;
    int mimoInterval = 60;

    bool effectiveDark() const {
        if (themeMode == "dark") return true;
        if (themeMode == "light") return false;
        return !systemLightTheme();
    }
    int styleIndex() const {
        for (size_t i = 0; i < StyleIds.size(); ++i)
            if (StyleIds[i] == style) return int(i);
        return 0;
    }
    const StylePref &pref() const { return prefs[styleIndex()]; }
    StylePref &prefMut() { return prefs[styleIndex()]; }

    int enabledCount() const {
        return int(agyEnabled) + int(cdxEnabled) + int(mmxEnabled) + int(dshEnabled) + int(mimoEnabled);
    }
    bool canToggleOff(BarKind k) const {
        if (enabledCount() <= 1) {
            if (k == BarKind::Agy && agyEnabled) return false;
            if (k == BarKind::Codex && cdxEnabled) return false;
            if (k == BarKind::MiniMax && mmxEnabled) return false;
            if (k == BarKind::DeepSeek && dshEnabled) return false;
            if (k == BarKind::MiMo && mimoEnabled) return false;
        }
        return true;
    }
    void sanitizeModuleOrder() {
        static const std::array<std::string, 5> kAll = {"agy", "cdx", "mmx", "dsh", "mimo"};
        std::vector<std::string> clean;
        for (const auto &id : moduleOrder) {
            bool valid = std::find(kAll.begin(), kAll.end(), id) != kAll.end();
            bool dup = std::find(clean.begin(), clean.end(), id) != clean.end();
            if (valid && !dup) clean.push_back(id);
        }
        for (const auto &id : kAll) {
            if (std::find(clean.begin(), clean.end(), id) == clean.end()) clean.push_back(id);
        }
        moduleOrder = std::move(clean);
    }
    std::vector<BarKind> orderedActiveBars() const {
        static const std::array<std::string, 5> kAll = {"agy", "cdx", "mmx", "dsh", "mimo"};
        std::vector<std::string> order = moduleOrder;
        for (const auto &id : kAll) {
            if (std::find(order.begin(), order.end(), id) == order.end()) order.push_back(id);
        }
        std::vector<BarKind> active;
        for (const auto &id : order) {
            if (id == "agy" && agyEnabled) active.push_back(BarKind::Agy);
            else if (id == "cdx" && cdxEnabled) active.push_back(BarKind::Codex);
            else if (id == "mmx" && mmxEnabled) active.push_back(BarKind::MiniMax);
            else if (id == "dsh" && dshEnabled) active.push_back(BarKind::DeepSeek);
            else if (id == "mimo" && mimoEnabled) active.push_back(BarKind::MiMo);
        }
        if (active.empty()) active.push_back(BarKind::Agy);
        return active;
    }
    void ensureAtLeastOne() {
        if (!agyEnabled && !cdxEnabled && !mmxEnabled && !dshEnabled && !mimoEnabled) agyEnabled = true;
        sanitizeModuleOrder();
    }
    bool cdxHourVisible(const CodexState &c) const {
        return cdxShow5h.value_or(!c.weekOnlyPlan());
    }
    bool cdxWeekVisible(const CodexState &) const {
        return cdxShow7d.value_or(true);
    }

    static Settings fromJson(const json &j);
    json toJson() const;
    static Settings load();
    void save() const;
};

// Monitors & System
struct MonitorInfoEx {
    HMONITOR handle = nullptr;
    RECT bounds{}, work{};
    bool primary = false;
    std::wstring name;
    int dpi = 96;
};

std::vector<MonitorInfoEx> enumerateMonitors();
std::vector<MonitorInfoEx> selectedMonitors(const Settings &s);
HWND taskbarWindowForMonitor(HMONITOR monitor);
HMONITOR fullscreenMonitorForWindow(HWND window);
HMONITOR foregroundFullscreenMonitor();

bool startupEnabled();
bool setStartup(bool enabled);
bool agyProcessRunning();
bool codexProcessRunning();
bool harnessProcessRunning();

std::wstring numberLabel(const std::optional<WindowQuota> &q, bool percent = true, double progress = 1.0);
std::wstring percentPrecise(const std::optional<WindowQuota> &q);

struct SlotAnim {
    double lastAgy5h = -1, lastAgy7d = -1, lastCdx5h = -1, lastCdx7d = -1, lastMmx5h = -1, lastMmx7d = -1;
    int64_t agy5hStart = -1, agy7dStart = -1, cdx5hStart = -1, cdx7dStart = -1, mmx5hStart = -1, mmx7dStart = -1;
    void restartAll(int64_t now) { agy5hStart = agy7dStart = cdx5hStart = cdx7dStart = mmx5hStart = mmx7dStart = now; }
    void observe(const AgyState &a, const CodexState &c, bool enabled, int64_t now);
    void observeMmx(const std::optional<WindowQuota> &q5h, const std::optional<WindowQuota> &q7d, bool enabled, int64_t now);
    double progress(int64_t start, int64_t now) const;
    bool running(int64_t now) const;
};

// Shared HTTP client (P1): process-wide session keep-alive, redirect-disabled by default,
// strict size cap, Retry-After parsing, and cooperative cancellation.
struct HttpOptions {
    int resolveTimeoutMs = 4000;
    int connectTimeoutMs = 4000;
    int sendTimeoutMs = 5000;
    int receiveTimeoutMs = 6000;
    size_t maxBodyBytes = 2 * 1024 * 1024;
    bool allowRedirects = false;
};

struct HttpResult {
    int status = 0;          // HTTP status code; 0 on network/cancel/truncation error
    std::string body;
    int retryAfterSec = 0;   // Parsed Retry-After seconds when status is 429/503
    bool cancelled = false;
    bool truncated = false;
    std::string error;       // Non-empty on network/cancel/truncation failure
};

HttpResult httpGet(const std::wstring &host, const std::wstring &path,
                   const std::wstring &headers, const std::atomic<bool> *stop = nullptr,
                   const HttpOptions &opts = {});

// Unified Windows Credential Manager store (UTF-8, checked writes, SecureZeroMemory on reads)
std::string credReadUtf8(const wchar_t *target, bool allowLegacyUtf16Fallback = false);
bool credWriteUtf8(const wchar_t *target, const wchar_t *userName, const std::string &secret);
bool credDelete(const wchar_t *target);

// Atomic file persistence with unique temp filename and FlushFileBuffers
bool atomicWriteUtf8File(const fs::path &dst, const std::string &content);

// Shared quota cycle reset detector (guards against small resetsAt jitter / drift)
bool isQuotaCycleReset(int64_t prevResetsAt, int64_t newResetsAt,
                       double prevRemaining, double newRemaining,
                       int windowMinutes = 300);

} // namespace aqb
