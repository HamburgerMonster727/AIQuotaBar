#pragma once
#include "core.hpp"

namespace aqb {

// Antigravity Provider (official agy CLI + StatusLine JSON bridge)
fs::path findAgyBinary(const std::wstring &configured);
bool parseAgyUsageJson(const json &j, AgyState &out, int64_t now = utcNow());
bool parseAgyUsageText(const std::string &text, AgyState &out, int64_t now = utcNow());
bool parseAgyCreditsJson(const json &j, AgyState &out);
bool readAgyStatusLineFile(AgyState &out, int64_t now = utcNow());
bool configureAgyStatusLineHook(bool enable, std::wstring *errorOut = nullptr);
AgyState readAntigravityQuota(const Settings &settings, std::atomic<bool> &stop, bool fetchCredits = true);
bool launchAgyOfficialInstaller(HWND owner);

// Codex Provider (official codex app-server JSON-RPC + auth.json mtime hot-switch)
fs::path findCodexBinary(const std::wstring &configured);
bool parseCodexRateLimits(const json &j, CodexState &out, int64_t now = utcNow());
fs::file_time_type codexAuthMtime();

class CodexRpcClient {
    HANDLE process_ = nullptr;
    HANDLE job_ = nullptr;
    HANDLE inputWrite_ = nullptr;
    HANDLE outputRead_ = nullptr;
    std::string buffer_;
    int nextId_ = 0;
    std::atomic<bool> *cancel_ = nullptr;
    std::string cachedPlan_;
    std::string cachedEmail_;
    std::string cachedOwnerKey_;
    CodexState last_;
    std::function<void(CodexState)> onPush_;

    void sendJson(const json &v);
    std::optional<json> recvJson(int timeoutMs);
    void handleNotification(const json &v);

public:
    CodexRpcClient(const fs::path &exePath, std::atomic<bool> *cancel,
                   std::function<void(CodexState)> onPush = {});
    ~CodexRpcClient();
    CodexRpcClient(const CodexRpcClient &) = delete;
    CodexRpcClient &operator=(const CodexRpcClient &) = delete;

    json request(const std::string &method, const json &params = json::object());
    CodexState readAll();
    void pollEvents();
};

// Mock builders for --mock preview mode
AgyState makeMockAgyState(int64_t now = utcNow());
CodexState makeMockCodexState(int64_t now = utcNow());

} // namespace aqb
