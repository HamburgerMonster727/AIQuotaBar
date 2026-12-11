#pragma once
#include "core.hpp"

namespace aqb {

constexpr int64_t MoneyScale = 100000000;

struct DeepSeekBalance {
    std::string currency;
    int64_t total = 0;
};

struct DeepSeekModel {
    std::string name;
    std::map<std::string, int64_t> costs;
    int64_t hit = 0, miss = 0, output = 0, requests = 0;
};

struct DeepSeekHourUsage {
    int64_t hit = 0, miss = 0, output = 0, requests = 0;
};

struct DeepSeekDailyPoint {
    std::wstring label; // L"MM/DD" or L"今日"
    int64_t consumed = 0;
};

struct DeepSeekState {
    std::vector<DeepSeekBalance> balances;
    std::vector<DeepSeekModel> models;
    std::array<std::vector<DeepSeekModel>, 7> modelsByDay;
    std::map<std::string, int64_t> costs;
    std::map<std::string, std::array<int64_t, 24>> hourly;
    std::map<std::string, std::vector<DeepSeekDailyPoint>> daily7;
    std::array<DeepSeekHourUsage, 24> hourlyTokens{};
    int64_t day = 0, balanceAt = 0, costAt = 0, tokensAt = 0;
    std::wstring balanceError = L"等待读取";
    std::wstring costError = L"等待读取";
    std::wstring tokensError;
    bool available = false;

    std::string currency() const;
    std::string billingCurrency() const;
    std::optional<int64_t> primaryBalance() const;
    std::optional<int64_t> todayCost(const std::string &unit, int64_t now = utcNow()) const;
};

int64_t beijingDay(int64_t now);
std::wstring beijingDate(int64_t now);
int64_t decimalMoney(const json &value);
std::wstring moneyLabel(std::optional<int64_t> amount, const std::string &currency, int digits = 2);
std::wstring compactCount(int64_t value);

void parseDeepSeekBalance(DeepSeekState &state, const json &value);
void parseDeepSeekCosts(DeepSeekState &state, const json &value);
void parseDeepSeekTokens(DeepSeekState &state, const json &value);

struct DeepSeek30Data {
    std::string currency = "CNY";
    std::vector<DeepSeekDailyPoint> days; // 30 bars: 29 days ago -> today
    std::vector<DeepSeekModel> models;    // 30-day aggregated
    std::array<std::vector<DeepSeekModel>, 30> modelsByDay;
    int64_t fetchedAt = 0;
    std::wstring error;
};

using DeepSeekTransport = std::function<json(const std::wstring &, const std::wstring &, const std::string &, std::atomic<bool> &)>;
DeepSeekState readDeepSeek(const std::string &token, std::atomic<bool> &stop, DeepSeekTransport transport = {}, int64_t now = utcNow());
DeepSeek30Data readDeepSeek30Days(const std::string &token, std::atomic<bool> &stop, DeepSeekTransport transport = {}, int64_t now = utcNow());
std::wstring validateDeepSeekCredential(const std::string &token, std::atomic<bool> &stop, DeepSeekTransport transport = {});

std::string deepSeekCredential();
void saveDeepSeekCredential(const std::string &value);
bool validDeepSeekCredential(const std::string &value);
std::string normalizeDeepSeekCredential(const std::string &text);

// One-click Edge/Chrome LevelDB read-only platform token acquisition
struct BrowserTokenResult {
    std::string token;
    std::wstring error;
};
BrowserTokenResult acquireDefaultBrowserDeepSeekToken(HWND owner, std::atomic<bool> &stop);

// Generic read-only Edge/Chrome Local Storage LevelDB scanner for a given origin (e.g. "https://platform.minimaxi.com")
std::map<std::string, std::string> scanBrowserLocalStorage(const std::string &origin, std::atomic<bool> &stop);

} // namespace aqb
