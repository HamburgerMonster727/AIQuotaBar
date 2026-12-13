#pragma once
#include "core.hpp"
#include "minimax.hpp"

namespace aqb {

struct TokenModelUsage {
    std::string name;
    bool isClaudeGroup = false; // AGY: true for Claude/GPT/3p models, false for Gemini
    int64_t freshInput = 0;     // uncached input tokens
    int64_t cacheRead = 0;      // cached input tokens
    int64_t output = 0;         // generated output tokens
    int64_t total = 0;          // freshInput + cacheRead + output
    int64_t count = 0;          // turns (AGY) or unique sessions (Codex)
};

struct LocalDayBucket {
    std::string date;           // "YYYY-MM-DD" in local time
    std::wstring label;         // L"今日" or L"MM/DD"
    int64_t totalTokens = 0;
    int64_t groupATokens = 0;   // AGY: Gemini tokens; CDX: totalTokens
    int64_t groupBTokens = 0;   // AGY: Claude/GPT tokens; CDX: 0
    int64_t count = 0;          // turns (AGY) or unique sessions (Codex)
    double quota7dA = 0.0;      // AGY: Gemini 7d consumed %; CDX: Codex 7d consumed %
    double quota7dB = 0.0;      // AGY: Claude 7d consumed %; CDX: 0
    double quota5hA = 0.0;      // AGY: Gemini 5h consumed %; CDX: Codex 5h consumed %
    double quota5hB = 0.0;      // AGY: Claude 5h consumed %; CDX: 0
    std::vector<TokenModelUsage> models;
};

struct LocalPlatformStats {
    std::array<LocalDayBucket, 30> days30; // [0]=29d ago .. [29]=today; last 7 days = [23..29]
    std::vector<TokenModelUsage> models7;
    std::vector<TokenModelUsage> models30;
    int64_t scannedAt = 0;
};

struct DailyQuotaRecord {
    double agyGem7d = 0.0;
    double agyGem5h = 0.0;
    double agyCla7d = 0.0;
    double agyCla5h = 0.0;
    double cdx7d = 0.0;
    double cdx5h = 0.0;
    double mmx7d = 0.0;
    double mmx5h = 0.0;
};

std::wstring formatTokensCompact(int64_t tokens);
std::wstring formatQuotaPctCompact(double pct);
bool isClaudeOr3pModel(const std::string &model);
fs::path antigravityBrainDir();

struct WindowWatermark {
    bool initialized = false;
    double minRemaining = 100.0;
    int64_t resetsAt = 0;
};

struct LocalUsageTracker {
    mutable std::mutex mu;
    std::map<std::string, DailyQuotaRecord> dailyQuota; // "YYYY-MM-DD" -> consumed %

    // Cycle low-water marks (prevents +/-0.5% server jitter double-counting!)
    std::string lastAgyAccount;
    WindowWatermark wmGem7d, wmGem5h, wmCla7d, wmCla5h;
    std::string lastCdxAccount;
    WindowWatermark wmCdx7d, wmCdx5h;
    std::string lastMmxAccount;
    WindowWatermark wmMmx7d, wmMmx5h;

    struct CachedDayModel {
        std::map<std::string, TokenModelUsage> byModel;
    };
    struct RateLimitSample {
        int64_t ts = 0;
        double used7d = -1.0;
        int64_t reset7d = 0;
        double used5h = -1.0;
        int64_t reset5h = 0;
    };
    struct FileCacheEntry {
        int64_t mtime = 0;
        uintmax_t size = 0;
        std::map<std::string, CachedDayModel> byDate; // "YYYY-MM-DD" -> models
        std::vector<RateLimitSample> rateSamples;     // Codex rate_limits timeline samples
    };
    std::map<std::wstring, FileCacheEntry> agyFileCache;
    std::map<std::wstring, FileCacheEntry> cdxFileCache;

    // --- Safe persistence -------------------------------------------------
    // All disk writes go through aqb::atomicWriteUtf8File() (unique temp name +
    // FlushFileBuffers + MoveFileExW) and are serialized by saveMu_ (never held
    // together with mu in the reverse order: order is always mu -> saveMu_).
    // snapshotJson_ is rebuilt under mu by every mutator, so public save() can
    // persist without blocking on (or dead-locking against) an external caller
    // that already holds mu (e.g. Application::stop()).
    mutable std::mutex saveMu_;
    mutable std::string snapshotJson_;
    mutable bool snapshotValid_ = false;
    mutable std::atomic<bool> pendingFlush_{false};
    mutable int64_t lastSaveAt_ = 0; // guarded by saveMu_
    static constexpr int64_t kSaveIntervalSec = 30;

    LocalUsageTracker() = default;
    ~LocalUsageTracker();
    LocalUsageTracker(const LocalUsageTracker &) = delete;
    LocalUsageTracker &operator=(const LocalUsageTracker &) = delete;

    void load(const fs::path &overrideFile = {});
    void backfillFromQuotaHistory(const fs::path &overrideHistoryFile = {}, bool persist = true);

    // Public entry point: safe from any thread, force=true bypasses the 30s throttle.
    void save(const fs::path &overrideFile = {}, bool force = true) const;
    void save(bool force) const { save({}, force); }
    // Internal helper for callers that already hold mu.
    void saveLocked(const fs::path &overrideFile = {}, bool force = true) const;
    // Rebuild the serialized snapshot; caller must hold mu.
    void refreshSnapshotLocked() const;
    // Atomic disk write of the current snapshot; throttled unless force.
    void writeSnapshot(const fs::path &overrideFile, bool force) const;
    // observe* helper: refresh snapshot + throttled write; caller must hold mu.
    void maybeSaveLocked(bool persist) const;

    void observeAgy(const AgyState &state, int64_t now = utcNow(), bool persist = true);
    void observeCodex(const CodexState &state, int64_t now = utcNow(), bool persist = true);
    void observeMiniMax(const MiniMaxState &state, int64_t now = utcNow(), bool persist = true);

    LocalPlatformStats scanAgy(int64_t now = utcNow(), const fs::path &overrideBrainDir = {});
    LocalPlatformStats scanCodex(int64_t now = utcNow(), const fs::path &overrideSessionsDir = {});
    LocalPlatformStats buildMiniMaxStats(int64_t now = utcNow());

    static LocalPlatformStats makeMockAgyStats(int64_t now = utcNow());
    static LocalPlatformStats makeMockCodexStats(int64_t now = utcNow());
    static LocalPlatformStats makeMockMiniMaxStats(int64_t now = utcNow());
};

// Pure file parsers (exposed for self-tests)
void parseAgyTranscriptStream(std::istream &in, std::map<std::string, LocalUsageTracker::CachedDayModel> &outByDate);
void parseCodexSessionStream(std::istream &in, std::map<std::string, LocalUsageTracker::CachedDayModel> &outByDate,
                             std::vector<LocalUsageTracker::RateLimitSample> *outRateSamples = nullptr);
void computeCodexQuotaByDate(std::vector<LocalUsageTracker::RateLimitSample> samples,
                             std::map<std::string, double> &out7dByDate,
                             std::map<std::string, double> &out5hByDate);

} // namespace aqb
