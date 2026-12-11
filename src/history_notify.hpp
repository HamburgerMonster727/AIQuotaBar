#pragma once
#include "core.hpp"
#include "deepseek.hpp"
#include "mimo.hpp"
#include "minimax.hpp"

namespace aqb {

struct HistoryPoint {
    int64_t t = 0;
    double remaining = 0.0;
};

struct HistorySeries {
    std::string id;         // "gemini_5h", "gemini_7d", "claude_5h", "claude_7d", "codex_5h", "codex_7d"
    std::string accountKey;
    int64_t resetsAt = 0;
    int windowMins = 300;
    std::vector<HistoryPoint> points;
};

class QuotaHistory {
    std::map<std::string, HistorySeries> series_;
    bool dirty_ = false;
    int64_t lastSave_ = 0;

    void recordPoint(const std::string &id, const std::string &accountKey,
                     const std::optional<WindowQuota> &q, int defaultMins, int64_t now);

public:
    void load();
    void save(bool force = false);
    void clear();
    void observeAgy(const AgyState &a, int64_t now = utcNow());
    void observeCodex(const CodexState &c, int64_t now = utcNow());
    void observeMiniMax(const MiniMaxState &m, int64_t now = utcNow());
    const HistorySeries *find(const std::string &id) const;
    void seedMock(int64_t now = utcNow());
};

enum class ToastIconKind { App, DeepSeek, MiMo, MiniMax };

struct ToastEvent {
    std::wstring title;
    std::wstring body;
    std::string tag; // e.g. "gemini_5h_reset", "codex_card_gain", "dsh_low_balance"
    bool urgent = false;
    ToastIconKind icon = ToastIconKind::App;
};

class NotificationEngine {
    struct WindowTrack {
        bool initialized = false;
        double lastRemaining = 100.0;
        double minInCycle = 100.0;
        int64_t lastResetsAt = 0;
        int64_t lowAlertedReset = -1;
        int64_t resetAlertedReset = -1;
        double lastThreshold = -1.0;
    };
    struct BalanceTrack {
        bool lowAlerted = false;
        bool zeroAlerted = false;
        double lastThreshold = -1.0;
    };

    std::string agyAccount_;
    std::string cdxAccount_;
    std::string mmxAccount_;
    std::map<std::string, WindowTrack> tracks_;
    BalanceTrack dshBalance_;
    BalanceTrack mimoBalance_;

    // Codex reset card tracking (real-time gain + tomorrow/1h expiry)
    bool cardBaselineReady_ = false;
    int cardBaselineCount_ = 0;
    std::string tomorrowAlertedKey_;
    std::string oneHourAlertedKey_;

    void resetPrefix(const std::string &prefix);
    void checkWindow(const std::string &key, const std::wstring &modelName, bool is5h,
                     const std::optional<WindowQuota> &q, bool allowReset, bool allowLow,
                     double threshold, bool onlyIfUsed, int64_t now, std::vector<ToastEvent> &out);

public:
    void rebaselineOnWake();
    std::vector<ToastEvent> observeAgy(const AgyState &a, const Settings &s, int64_t now = utcNow());
    std::vector<ToastEvent> observeCodex(const CodexState &c, const Settings &s, int64_t now = utcNow());
    std::vector<ToastEvent> observeMiniMax(const MiniMaxState &m, const Settings &s, int64_t now = utcNow());
    std::vector<ToastEvent> observeDeepSeek(const DeepSeekState &d, const Settings &s, int64_t now = utcNow());
    std::vector<ToastEvent> observeMiMo(const MiMoState &m, const Settings &s, int64_t now = utcNow());
};

// Do Not Disturb filter helper (fullscreen + quiet hours with optional ¥0.00 bypass)
bool isNotificationMuted(const Settings &s, bool isFullscreen, bool isZeroBalance, int localHour = -1);

// Native Windows 11 Notification Center delivery
void registerAppUserModelId();
bool sendWin11Toast(HWND trayOwner, UINT trayId, const ToastEvent &ev);

} // namespace aqb
