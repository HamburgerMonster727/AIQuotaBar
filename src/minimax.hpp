#pragma once
#include "core.hpp"

namespace aqb {

struct MiniMaxState {
    std::optional<WindowQuota> hour; // 5h rolling window (absent on Scale / week-only)
    std::optional<WindowQuota> week; // 7d weekly window
    std::string plan;                // "Go", "Explore", "Build", "Scale", etc.
    std::string region = "cn";       // "cn" (minimaxi.com) or "global" (minimax.io)
    std::string accountKey;
    int64_t updatedAt = 0;
    std::wstring error = L"等待首次读取";
    bool active = true;

    bool weekOnlyPlan() const {
        auto p = lowerA(plan);
        return p == "scale";
    }
    std::wstring planLabel() const {
        if (plan.empty()) return L"M Plan";
        return wide(plan);
    }
    std::wstring regionLabel() const {
        return region == "global" ? L"国际站" : L"国内站";
    }
    bool stale(int interval, int64_t now = utcNow()) const {
        return !error.empty() || !updatedAt || (now - updatedAt > std::max<int64_t>(90, interval * 3));
    }
};

// Windows Credential Manager storage (encrypted at rest, never written to settings.json)
std::string normalizeMiniMaxCredential(const std::string &raw);
std::string minimaxApiKey();
// Returns true when the credential was stored (or successfully cleared).
bool saveMiniMaxApiKey(const std::string &key);

// Pure JSON parser (unit-testable in --self-test)
bool parseMiniMaxRemainsJson(const json &j, MiniMaxState &out, int64_t now = utcNow());

// Live WinHTTP fetcher (5h/7d via M Plan API Key)
MiniMaxState readMiniMax(const std::string &apiKey, const std::string &region, std::atomic<bool> &stop);

// Mock state for Appearance preview & --mock mode
MiniMaxState makeMockMiniMaxState(int64_t now = utcNow());

} // namespace aqb
