#pragma once
#include "deepseek.hpp"

namespace aqb {

struct MiMoModelUsage {
    std::string name;
    std::string resourceType; // "model" or "plugin"
    std::string currency;
    int64_t consumed = 0;     // scaled by MoneyScale
    int64_t cacheHit = 0;     // scaled by MoneyScale
    int64_t cacheMiss = 0;    // scaled by MoneyScale
    int64_t requests = 0;
};

struct MiMoDailyPoint {
    std::string date;         // "YYYY-MM-DD"
    std::wstring label;       // L"MM/DD" or L"今日"
    int64_t consumed = 0;     // scaled by MoneyScale (effective daily spend)
    int64_t finalPaid = 0;
    int64_t giftUsed = 0;
};

struct MiMoState {
    std::string currency = "CNY";
    std::optional<int64_t> totalAvailable;
    std::optional<int64_t> cashBalance;
    std::optional<int64_t> giftBalance;
    std::optional<int64_t> todayCost;
    bool isAvailable = false;

    std::vector<MiMoDailyPoint> daily7;   // 7 bars: 6 days ago -> today
    std::vector<MiMoModelUsage> models;   // 7-day aggregated breakdown
    std::array<std::vector<MiMoModelUsage>, 7> modelsByDay; // per-day breakdown matching daily7[0..6]
    int64_t balanceAt = 0;
    int64_t usageAt = 0;
    std::wstring balanceError = L"请在「MiMo」设置页填入 API Key";
    std::wstring usageError;

    std::string displayCurrency() const { return currency.empty() ? "CNY" : currency; }
};

std::string utcDateString(int64_t utcSec);
void parseMiMoBalanceJson(MiMoState &state, const json &value);
void parseMiMoUsageDailyJson(MiMoState &state, const json &value, const std::string &todayDate = "");
void parseMiMoBillingDailyJson(MiMoState &state, const json &value, int64_t now = utcNow());

struct MiMo30Data {
    std::string currency = "CNY";
    std::vector<MiMoDailyPoint> days; // 30 bars: 29 days ago -> today
    std::vector<MiMoModelUsage> models; // 30-day aggregated
    std::array<std::vector<MiMoModelUsage>, 30> modelsByDay;
    int64_t fetchedAt = 0;
    std::wstring error;
};

void parseMiMo30UsageDailyJson(MiMo30Data &out, const json &value, const std::string &todayDate = "");
void parseMiMo30BillingDailyJson(MiMo30Data &out, const json &value);

MiMoState readMiMo(const std::string &apiKey, std::atomic<bool> &stop, int64_t now = utcNow());
MiMo30Data readMiMo30Days(const std::string &apiKey, std::atomic<bool> &stop, int64_t now = utcNow());
std::wstring validateMiMoCredential(const std::string &apiKey, std::atomic<bool> &stop);

std::string mimoCredential();
void saveMiMoCredential(const std::string &value);
std::string normalizeMiMoCredential(const std::string &text);

MiMoState makeMockMiMoState(int64_t now = utcNow());

} // namespace aqb
