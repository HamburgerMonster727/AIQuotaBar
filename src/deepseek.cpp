#include "deepseek.hpp"
#include <winhttp.h>
#include <wincred.h>
#include <ctime>
#include <limits>
#include <string_view>

namespace aqb {

int64_t beijingDay(int64_t now) {
    return (now + 28800) / 86400 * 86400 - 28800;
}

std::wstring beijingDate(int64_t now) {
    std::time_t stamp = static_cast<std::time_t>(now + 28800);
    std::tm date{};
    gmtime_s(&date, &stamp);
    wchar_t result[32]{};
    wcsftime(result, 32, L"%Y-%m-%d", &date);
    return result;
}

static int64_t safeAdd(int64_t a, int64_t b) {
    if ((b > 0 && a > INT64_MAX - b) || (b < 0 && a < INT64_MIN - b))
        throw std::runtime_error("DeepSeek numeric overflow");
    return a + b;
}

int64_t decimalMoney(const json &value) {
    auto text = value.is_string() ? value.get<std::string>() : value.is_number() ? value.dump() : "";
    if (text.empty() || text.size() > 64)
        throw std::runtime_error("Invalid DeepSeek amount");
    size_t i = text[0] == '-' ? 1 : 0;
    bool negative = i != 0, dot = false, digit = false;
    int decimals = 0;
    int64_t result = 0;
    for (; i < text.size(); ++i) {
        char c = text[i];
        if (c == '.' && !dot) { dot = true; continue; }
        if (c < '0' || c > '9') throw std::runtime_error("Invalid DeepSeek decimal");
        digit = true;
        if (dot && ++decimals > 8) {
            if (c != '0') throw std::runtime_error("Unsupported DeepSeek precision");
            continue;
        }
        if (result > (INT64_MAX - (c - '0')) / 10) throw std::runtime_error("DeepSeek overflow");
        result = result * 10 + (c - '0');
    }
    if (!digit) throw std::runtime_error("Invalid DeepSeek decimal");
    for (int n = std::min(decimals, 8); n < 8; ++n) {
        if (result > INT64_MAX / 10) throw std::runtime_error("DeepSeek overflow");
        result *= 10;
    }
    return negative ? -result : result;
}

std::wstring moneyLabel(std::optional<int64_t> amount, const std::string &currency, int digits) {
    if (!amount) return L"--";
    std::wostringstream text;
    text << (currency == "CNY" ? L"¥" : currency == "USD" ? L"$" : wide(currency) + L" ");
    auto val = static_cast<long double>(*amount) / MoneyScale;
    if (*amount > 0 && val < std::pow(10.0L, -digits))
        text << L"<" << std::fixed << std::setprecision(digits) << std::pow(10.0L, -digits);
    else
        text << std::fixed << std::setprecision(digits) << val;
    return text.str();
}

std::wstring compactCount(int64_t v) {
    std::wostringstream ss;
    if (v >= 1000000) ss << std::fixed << std::setprecision(1) << (v / 1000000.0) << L"M";
    else if (v >= 1000) ss << std::fixed << std::setprecision(1) << (v / 1000.0) << L"k";
    else ss << v;
    return ss.str();
}

std::string DeepSeekState::currency() const {
    for (auto &b : balances) if (b.currency == "CNY") return b.currency;
    if (!balances.empty()) return balances.front().currency;
    if (costs.count("CNY")) return "CNY";
    return costs.empty() ? "CNY" : costs.begin()->first;
}

std::string DeepSeekState::billingCurrency() const {
    auto u = currency();
    if (costs.count(u)) return u;
    return costs.empty() ? u : costs.begin()->first;
}

std::optional<int64_t> DeepSeekState::primaryBalance() const {
    if (!balanceAt || balances.empty()) return {};
    auto u = currency();
    for (auto &b : balances) if (b.currency == u) return b.total;
    return balances.front().total;
}

std::optional<int64_t> DeepSeekState::todayCost(const std::string &unit, int64_t now) const {
    if (!costAt || day != beijingDay(now)) return {};
    auto it = costs.find(unit);
    return it == costs.end() ? std::optional<int64_t>{} : it->second;
}

static const json &platformData(const json &value) {
    if (!value.is_object() || !value.contains("code") || !value["code"].is_number_integer())
        throw std::runtime_error("Invalid DeepSeek envelope");
    int code = value["code"].get<int>();
    if (code == 40002 || code == 40003) throw std::runtime_error("DeepSeek session expired");
    if (code != 0 || !value.contains("data") || !value["data"].is_object())
        throw std::runtime_error("DeepSeek request rejected");
    auto &data = value["data"];
    if (data.value("biz_code", -1) == 40002 || data.value("biz_code", -1) == 40003)
        throw std::runtime_error("DeepSeek session expired");
    if (data.value("biz_code", -1) != 0 || !data.contains("biz_data") || !data["biz_data"].is_object())
        throw std::runtime_error("Invalid DeepSeek biz_data");
    return data["biz_data"];
}

void parseDeepSeekBalance(DeepSeekState &state, const json &value) {
    auto &body = platformData(value);
    if (!body.contains("normal_wallets") || !body["normal_wallets"].is_array() || body["normal_wallets"].empty())
        throw std::runtime_error("Missing DeepSeek wallets");
    std::vector<DeepSeekBalance> balances;
    for (auto &w : body["normal_wallets"]) {
        auto cur = w.at("currency").get<std::string>();
        if (cur != "CNY" && cur != "USD") continue;
        balances.push_back({cur, decimalMoney(w.at("balance"))});
    }
    if (balances.empty()) throw std::runtime_error("Missing DeepSeek wallets");
    state.available = std::any_of(balances.begin(), balances.end(), [](auto &b) { return b.total > 0; });
    state.balances = std::move(balances);
}

static DeepSeekModel &findOrAddModel(std::vector<DeepSeekModel> &rows, const std::string &name) {
    for (auto &r : rows) if (r.name == name) return r;
    rows.push_back({});
    rows.back().name = name;
    return rows.back();
}

static std::vector<DeepSeekDailyPoint> makeEmptyDsh7Days(int64_t todayBeijingStart) {
    std::vector<DeepSeekDailyPoint> out;
    out.reserve(7);
    for (int i = 6; i >= 0; --i) {
        int64_t bjSec = todayBeijingStart - int64_t(i) * 86400 + 28800;
        time_t tt = static_cast<time_t>(bjSec);
        struct tm ut{};
        gmtime_s(&ut, &tt);
        DeepSeekDailyPoint pt;
        if (i == 0) {
            pt.label = L"今日";
        } else {
            wchar_t buf[16]{};
            swprintf_s(buf, L"%02d/%02d", ut.tm_mon + 1, ut.tm_mday);
            pt.label = buf;
        }
        out.push_back(std::move(pt));
    }
    return out;
}

void parseDeepSeekCosts(DeepSeekState &state, const json &value) {
    auto &body = platformData(value);
    if (!body.contains("data") || !body["data"].is_array())
        throw std::runtime_error("Missing DeepSeek cost series");
    std::map<std::string, int64_t> totals;
    std::map<std::string, std::array<int64_t, 24>> hourly;
    std::map<std::string, std::vector<DeepSeekDailyPoint>> daily7;
    int64_t weekStart = state.day - 6 * 86400;
    int64_t dayEnd = state.day + 86400;
    auto models = state.models;
    for (auto &r : models) r.costs.clear();
    auto modelsByDay = state.modelsByDay;
    for (auto &dayList : modelsByDay)
        for (auto &r : dayList) r.costs.clear();

    for (auto &curBlock : body["data"]) {
        auto cur = curBlock.at("currency").get<std::string>();
        if (cur != "CNY" && cur != "USD") continue;
        if (!curBlock.contains("series") || !curBlock["series"].is_array()) continue;
        totals[cur] = 0;
        auto &hours = hourly[cur];
        auto &days = daily7[cur];
        if (days.size() != 7) days = makeEmptyDsh7Days(state.day);
        for (auto &series : curBlock["series"]) {
            auto model = series.at("model").get<std::string>();
            auto &row = findOrAddModel(models, model);
            if (!series.contains("buckets") || !series["buckets"].is_array()) continue;
            for (auto &b : series["buckets"]) {
                auto t = b.at("time").get<int64_t>();
                if (t < weekStart || t >= dayEnd) continue;
                auto cost = decimalMoney(b.at("cost"));
                int dayIdx = int((t - weekStart) / 86400);
                if (dayIdx >= 0 && dayIdx < 7) {
                    days[size_t(dayIdx)].consumed = safeAdd(days[size_t(dayIdx)].consumed, cost);
                    if (cost > 0) {
                        auto &dRow = findOrAddModel(modelsByDay[size_t(dayIdx)], model);
                        dRow.costs[cur] = safeAdd(dRow.costs[cur], cost);
                    }
                }
                row.costs[cur] = safeAdd(row.costs[cur], cost);
                if (t >= state.day && t < dayEnd) {
                    totals[cur] = safeAdd(totals[cur], cost);
                    size_t hr = size_t((t + 28800) % 86400 / 3600);
                    hours[hr] = safeAdd(hours[hr], cost);
                }
            }
        }
    }
    if (totals.empty()) {
        totals[state.currency()] = 0;
        daily7[state.currency()] = makeEmptyDsh7Days(state.day);
    }
    state.costs = std::move(totals);
    state.hourly = std::move(hourly);
    state.daily7 = std::move(daily7);
    state.models = std::move(models);
    state.modelsByDay = std::move(modelsByDay);
}

static int64_t parseTokenNum(const json &v) {
    if (v.is_number_integer()) return std::max<int64_t>(0, v.get<int64_t>());
    if (v.is_string()) {
        try { return std::max<int64_t>(0, std::stoll(v.get<std::string>())); } catch (...) {}
    }
    return 0;
}

void parseDeepSeekTokens(DeepSeekState &state, const json &value) {
    auto &body = platformData(value);
    if (!body.contains("series") || !body["series"].is_array()) return;
    auto models = state.models;
    for (auto &r : models) r.hit = r.miss = r.output = r.requests = 0;
    auto modelsByDay = state.modelsByDay;
    for (auto &dayList : modelsByDay)
        for (auto &r : dayList) r.hit = r.miss = r.output = r.requests = 0;
    std::array<DeepSeekHourUsage, 24> hourly{};

    int64_t weekStart = state.day - 6 * 86400;
    int64_t dayEnd = state.day + 86400;
    for (auto &series : body["series"]) {
        auto model = series.at("model").get<std::string>();
        auto &row = findOrAddModel(models, model);
        if (!series.contains("buckets") || !series["buckets"].is_array()) continue;
        for (auto &b : series["buckets"]) {
            auto t = b.at("time").get<int64_t>();
            if (t < weekStart || t >= dayEnd) continue;
            if (!b.contains("usage") || !b["usage"].is_object()) continue;
            const auto &u = b["usage"];
            int64_t hit = u.contains("PROMPT_CACHE_HIT_TOKEN") ? parseTokenNum(u["PROMPT_CACHE_HIT_TOKEN"]) : 0;
            int64_t miss = u.contains("PROMPT_CACHE_MISS_TOKEN") ? parseTokenNum(u["PROMPT_CACHE_MISS_TOKEN"]) : 0;
            int64_t out = u.contains("RESPONSE_TOKEN") ? parseTokenNum(u["RESPONSE_TOKEN"]) : 0;
            int64_t req = u.contains("REQUEST") ? parseTokenNum(u["REQUEST"]) : 0;
            row.hit = safeAdd(row.hit, hit);
            row.miss = safeAdd(row.miss, miss);
            row.output = safeAdd(row.output, out);
            row.requests = safeAdd(row.requests, req);
            int dayIdx = int((t - weekStart) / 86400);
            if (dayIdx >= 0 && dayIdx < 7 && (hit > 0 || miss > 0 || out > 0 || req > 0)) {
                auto &dRow = findOrAddModel(modelsByDay[size_t(dayIdx)], model);
                dRow.hit = safeAdd(dRow.hit, hit);
                dRow.miss = safeAdd(dRow.miss, miss);
                dRow.output = safeAdd(dRow.output, out);
                dRow.requests = safeAdd(dRow.requests, req);
            }
            if (t >= state.day && t < dayEnd) {
                size_t hr = size_t((t + 28800) % 86400 / 3600);
                hourly[hr].hit = safeAdd(hourly[hr].hit, hit);
                hourly[hr].miss = safeAdd(hourly[hr].miss, miss);
                hourly[hr].output = safeAdd(hourly[hr].output, out);
                hourly[hr].requests = safeAdd(hourly[hr].requests, req);
            }
        }
    }
    state.models = std::move(models);
    state.modelsByDay = std::move(modelsByDay);
    state.hourlyTokens = hourly;
}

struct WinHttpGuard {
    HINTERNET h = nullptr;
    explicit WinHttpGuard(HINTERNET v) : h(v) {
        if (!v) throw std::runtime_error("DeepSeek network error");
    }
    ~WinHttpGuard() { WinHttpCloseHandle(h); }
};

static json httpGetDeepSeek(const std::wstring &host, const std::wstring &path,
                            const std::string &token, std::atomic<bool> &stop) {
    if (stop) throw std::runtime_error("Cancelled");
    if (host != L"platform.deepseek.com") throw std::runtime_error("Invalid DeepSeek host");
    if (!validDeepSeekCredential(token)) throw std::runtime_error("Invalid DeepSeek credential");

    WinHttpGuard session(WinHttpOpen(L"AIQuotaBar/1.2", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,
                                     WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0));
    WinHttpSetTimeouts(session.h, 3000, 3000, 3000, 5000);
    WinHttpGuard conn(WinHttpConnect(session.h, host.c_str(), INTERNET_DEFAULT_HTTPS_PORT, 0));
    WinHttpGuard req(WinHttpOpenRequest(conn.h, L"GET", path.c_str(), nullptr,
                                        WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE));
    DWORD noRedirect = WINHTTP_OPTION_REDIRECT_POLICY_NEVER;
    WinHttpSetOption(req.h, WINHTTP_OPTION_REDIRECT_POLICY, &noRedirect, sizeof(noRedirect));
    std::wstring headers = L"Accept: application/json\r\nx-client-platform: web\r\nAuthorization: Bearer " + wide(token) + L"\r\n";
    if (stop || !WinHttpSendRequest(req.h, headers.c_str(), DWORD(headers.size()), WINHTTP_NO_REQUEST_DATA, 0, 0, 0) ||
        !WinHttpReceiveResponse(req.h, nullptr))
        throw std::runtime_error("DeepSeek network error");

    DWORD status = 0, sz = sizeof(status);
    WinHttpQueryHeaders(req.h, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                        WINHTTP_HEADER_NAME_BY_INDEX, &status, &sz, WINHTTP_NO_HEADER_INDEX);
    if (status == 401) throw std::runtime_error("DeepSeek session expired");
    if (status == 403) throw std::runtime_error("DeepSeek access denied");
    if (status == 429) throw std::runtime_error("DeepSeek rate limited");
    if (status != 200) throw std::runtime_error("DeepSeek HTTP " + std::to_string(status));

    std::string body;
    for (;;) {
        if (stop) throw std::runtime_error("Cancelled");
        char chunk[8192];
        DWORD rd = 0;
        if (!WinHttpReadData(req.h, chunk, sizeof(chunk), &rd)) throw std::runtime_error("DeepSeek network error");
        if (!rd) break;
        body.append(chunk, rd);
        if (body.size() > 2 * 1024 * 1024) throw std::runtime_error("DeepSeek response too large");
    }
    return json::parse(body);
}

static std::wstring deepSeekErrText(const std::exception &e) {
    std::string k = e.what();
    if (k == "DeepSeek session expired") return L"登录态已失效，请更新 DeepSeek userToken";
    if (k == "DeepSeek access denied") return L"DeepSeek 拒绝访问，请检查凭证";
    if (k == "DeepSeek rate limited") return L"请求过于频繁，稍后自动重试";
    if (k == "DeepSeek network error") return L"网络请求失败，请检查网络或代理";
    return L"读取失败，稍后自动重试";
}

std::wstring validateDeepSeekCredential(const std::string &token, std::atomic<bool> &stop, DeepSeekTransport transport) {
    if (stop) return L"已取消";
    if (token.empty() || !validDeepSeekCredential(token)) return L"未找到有效的平台 userToken";
    try {
        if (!transport) transport = httpGetDeepSeek;
        DeepSeekState st;
        parseDeepSeekBalance(st, transport(L"platform.deepseek.com", L"/api/v0/users/get_user_summary", token, stop));
        return L"";
    } catch (const std::exception &e) {
        return deepSeekErrText(e);
    }
}

DeepSeekState readDeepSeek(const std::string &rawToken, std::atomic<bool> &stop,
                           DeepSeekTransport transport, int64_t now) {
    DeepSeekState res;
    res.day = beijingDay(now);
    if (stop) return res;
    if (!transport) transport = httpGetDeepSeek;
    auto token = normalizeDeepSeekCredential(rawToken);
    if (token.empty()) {
        res.balanceError = L"请在「DeepSeek」设置页获取或填写 userToken";
        res.costError = L"未配置 DeepSeek 凭证";
        return res;
    }
    if (!validDeepSeekCredential(token)) {
        res.balanceError = res.costError = L"请填写平台 userToken（不是 sk- API Key）";
        return res;
    }
    try {
        parseDeepSeekBalance(res, transport(L"platform.deepseek.com", L"/api/v0/users/get_user_summary", token, stop));
        res.balanceAt = now;
        res.balanceError.clear();
    } catch (const std::exception &e) { res.balanceError = deepSeekErrText(e); }

    int64_t weekStart = res.day - 6 * 86400;
    auto q7 = L"?start=" + std::to_wstring(weekStart) + L"&end=" + std::to_wstring(res.day + 86400) + L"&tz=28800";
    auto q1 = L"?start=" + std::to_wstring(res.day) + L"&end=" + std::to_wstring(res.day + 86400) + L"&tz=28800";
    if (stop) return res;
    try {
        try {
            parseDeepSeekCosts(res, transport(L"platform.deepseek.com", L"/api/v0/usage/by_api_key/cost" + q7, token, stop));
        } catch (...) {
            parseDeepSeekCosts(res, transport(L"platform.deepseek.com", L"/api/v0/usage/by_api_key/cost" + q1, token, stop));
        }
        res.costAt = now;
        res.costError.clear();
    } catch (const std::exception &e) { res.costError = deepSeekErrText(e); }

    if (stop) return res;
    try {
        try {
            parseDeepSeekTokens(res, transport(L"platform.deepseek.com", L"/api/v0/usage/by_api_key/amount" + q7, token, stop));
        } catch (...) {
            parseDeepSeekTokens(res, transport(L"platform.deepseek.com", L"/api/v0/usage/by_api_key/amount" + q1, token, stop));
        }
        res.tokensAt = now;
    } catch (const std::exception &e) { res.tokensError = deepSeekErrText(e); }
    return res;
}

static std::vector<DeepSeekDailyPoint> makeEmptyDshNDays(int64_t todayBeijingStart, int count) {
    std::vector<DeepSeekDailyPoint> out;
    out.reserve(size_t(count));
    for (int i = count - 1; i >= 0; --i) {
        int64_t bjSec = todayBeijingStart - int64_t(i) * 86400 + 28800;
        time_t tt = static_cast<time_t>(bjSec);
        struct tm ut{};
        gmtime_s(&ut, &tt);
        DeepSeekDailyPoint pt;
        if (i == 0) {
            pt.label = L"今日";
        } else {
            wchar_t buf[16]{};
            swprintf_s(buf, L"%02d/%02d", ut.tm_mon + 1, ut.tm_mday);
            pt.label = buf;
        }
        out.push_back(std::move(pt));
    }
    return out;
}

DeepSeek30Data readDeepSeek30Days(const std::string &rawToken, std::atomic<bool> &stop,
                                  DeepSeekTransport transport, int64_t now) {
    DeepSeek30Data out;
    int64_t day = beijingDay(now);
    out.days = makeEmptyDshNDays(day, 30);
    if (stop) return out;
    if (!transport) transport = httpGetDeepSeek;
    auto token = normalizeDeepSeekCredential(rawToken);
    if (token.empty() || !validDeepSeekCredential(token)) {
        out.error = L"请先在「DeepSeek」设置页获取或填写 userToken";
        return out;
    }

    int64_t start30 = day - 29 * 86400;
    int64_t dayEnd = day + 86400;
    auto q30 = L"?start=" + std::to_wstring(start30) + L"&end=" + std::to_wstring(dayEnd) + L"&tz=28800";

    try {
        json cj = transport(L"platform.deepseek.com", L"/api/v0/usage/by_api_key/cost" + q30, token, stop);
        const auto &body = platformData(cj);
        if (body.contains("data") && body["data"].is_array()) {
            const json *picked = nullptr;
            for (const auto &cb : body["data"]) {
                auto c = cb.value("currency", std::string());
                if (c == "CNY") { picked = &cb; break; }
                if (!picked && c == "USD") picked = &cb;
            }
            if (picked) {
                out.currency = picked->value("currency", std::string("CNY"));
                if (picked->contains("series") && (*picked)["series"].is_array()) {
                    for (const auto &series : (*picked)["series"]) {
                        auto model = series.at("model").get<std::string>();
                        auto &row = findOrAddModel(out.models, model);
                        if (!series.contains("buckets") || !series["buckets"].is_array()) continue;
                        for (const auto &b : series["buckets"]) {
                            int64_t t = b.at("time").get<int64_t>();
                            if (t < start30 || t >= dayEnd) continue;
                            int64_t cost = decimalMoney(b.at("cost"));
                            int idx = int((t - start30) / 86400);
                            if (idx >= 0 && idx < 30) {
                                out.days[size_t(idx)].consumed = safeAdd(out.days[size_t(idx)].consumed, cost);
                                if (cost > 0) {
                                    auto &dRow = findOrAddModel(out.modelsByDay[size_t(idx)], model);
                                    dRow.costs[out.currency] = safeAdd(dRow.costs[out.currency], cost);
                                }
                            }
                            row.costs[out.currency] = safeAdd(row.costs[out.currency], cost);
                        }
                    }
                }
            }
        }
    } catch (const std::exception &e) {
        out.error = deepSeekErrText(e);
        return out;
    }

    if (!stop) {
        try {
            json tj = transport(L"platform.deepseek.com", L"/api/v0/usage/by_api_key/amount" + q30, token, stop);
            const auto &body = platformData(tj);
            if (body.contains("series") && body["series"].is_array()) {
                for (const auto &series : body["series"]) {
                    auto model = series.at("model").get<std::string>();
                    auto &row = findOrAddModel(out.models, model);
                    if (!series.contains("buckets") || !series["buckets"].is_array()) continue;
                    for (const auto &b : series["buckets"]) {
                        int64_t t = b.at("time").get<int64_t>();
                        if (t < start30 || t >= dayEnd) continue;
                        if (!b.contains("usage") || !b["usage"].is_object()) continue;
                        const auto &u = b["usage"];
                        int64_t hit = u.contains("PROMPT_CACHE_HIT_TOKEN") ? parseTokenNum(u["PROMPT_CACHE_HIT_TOKEN"]) : 0;
                        int64_t miss = u.contains("PROMPT_CACHE_MISS_TOKEN") ? parseTokenNum(u["PROMPT_CACHE_MISS_TOKEN"]) : 0;
                        int64_t resp = u.contains("RESPONSE_TOKEN") ? parseTokenNum(u["RESPONSE_TOKEN"]) : 0;
                        int64_t req = u.contains("REQUEST") ? parseTokenNum(u["REQUEST"]) : 0;
                        row.hit = safeAdd(row.hit, hit);
                        row.miss = safeAdd(row.miss, miss);
                        row.output = safeAdd(row.output, resp);
                        row.requests = safeAdd(row.requests, req);
                        int idx = int((t - start30) / 86400);
                        if (idx >= 0 && idx < 30 && (hit > 0 || miss > 0 || resp > 0 || req > 0)) {
                            auto &dRow = findOrAddModel(out.modelsByDay[size_t(idx)], model);
                            dRow.hit = safeAdd(dRow.hit, hit);
                            dRow.miss = safeAdd(dRow.miss, miss);
                            dRow.output = safeAdd(dRow.output, resp);
                            dRow.requests = safeAdd(dRow.requests, req);
                        }
                    }
                }
            }
        } catch (...) {}
    }

    auto sortModels = [&](std::vector<DeepSeekModel> &list) {
        std::sort(list.begin(), list.end(), [&](const DeepSeekModel &a, const DeepSeekModel &b) {
            int64_t ca = a.costs.count(out.currency) ? a.costs.at(out.currency) : 0;
            int64_t cb = b.costs.count(out.currency) ? b.costs.at(out.currency) : 0;
            if (ca != cb) return ca > cb;
            return a.requests > b.requests;
        });
    };
    sortModels(out.models);
    for (auto &dList : out.modelsByDay) sortModels(dList);
    out.fetchedAt = now;
    return out;
}

bool validDeepSeekCredential(const std::string &value) {
    return value.rfind("sk-", 0) != 0 && value.rfind("SK-", 0) != 0 &&
           value.size() <= CRED_MAX_CREDENTIAL_BLOB_SIZE &&
           std::all_of(value.begin(), value.end(), [](unsigned char c) {
               return c > 32 && c < 127 && c != '"' && c != '{' && c != '}' && c != '[' && c != ']';
           });
}

std::string normalizeDeepSeekCredential(const std::string &text) {
    auto trim = [](std::string v) {
        auto f = v.find_first_not_of(" \t\r\n");
        return f == std::string::npos ? std::string() : v.substr(f, v.find_last_not_of(" \t\r\n") - f + 1);
    };
    auto v = trim(text);
    if (!v.empty() && (v.front() == '"' || v.front() == '{')) {
        auto parsed = json::parse(v, nullptr, false);
        if (parsed.is_string()) v = parsed.get<std::string>();
        else if (parsed.is_object() && parsed.contains("value") && parsed["value"].is_string())
            v = parsed["value"].get<std::string>();
    }
    v = trim(v);
    if (v.size() >= 7 && lowerA(v.substr(0, 7)) == "bearer ") v = trim(v.substr(7));
    return v;
}

std::string deepSeekCredential() {
    // Check AIQuotaBar credential first, fallback seamlessly to existing CodexQuotaBar credential!
    for (const wchar_t *target : {L"AIQuotaBar.DeepSeek.PlatformToken", L"CodexQuotaBar.DeepSeek.PlatformToken"}) {
        PCREDENTIALW cred = nullptr;
        if (CredReadW(target, CRED_TYPE_GENERIC, 0, &cred) && cred) {
            std::string res(reinterpret_cast<char *>(cred->CredentialBlob), cred->CredentialBlobSize);
            SecureZeroMemory(cred->CredentialBlob, cred->CredentialBlobSize);
            CredFree(cred);
            if (!res.empty()) return res;
        }
    }
    return {};
}

void saveDeepSeekCredential(const std::string &value) {
    const wchar_t *target = L"AIQuotaBar.DeepSeek.PlatformToken";
    if (value.empty()) {
        CredDeleteW(target, CRED_TYPE_GENERIC, 0);
        return;
    }
    if (!validDeepSeekCredential(value)) throw std::runtime_error("Invalid DeepSeek credential");
    CREDENTIALW cred{};
    cred.Type = CRED_TYPE_GENERIC;
    cred.TargetName = const_cast<LPWSTR>(target);
    cred.UserName = const_cast<LPWSTR>(L"DeepSeek");
    cred.Persist = CRED_PERSIST_LOCAL_MACHINE;
    cred.CredentialBlob = reinterpret_cast<LPBYTE>(const_cast<char *>(value.data()));
    cred.CredentialBlobSize = DWORD(value.size());
    if (!CredWriteW(&cred, 0)) throw std::runtime_error("Cannot save DeepSeek credential");
}

// ============================================================================
// Read-only Chromium LevelDB Local Storage reader (Edge / Chrome one-click)
// ============================================================================
namespace {
using View = std::string_view;
constexpr size_t DbLimit = 64 * 1024 * 1024;
void req(bool ok) { if (!ok) throw std::runtime_error("Browser storage unavailable"); }

uint64_t ufixed(View s, size_t pos, size_t bytes) {
    req(pos <= s.size() && bytes <= s.size() - pos);
    uint64_t n = 0;
    for (size_t i = 0; i < bytes; ++i) n |= uint64_t(uint8_t(s[pos + i])) << (8 * i);
    return n;
}
uint64_t uvarint(View &s) {
    uint64_t n = 0;
    for (int sh = 0; sh <= 63; sh += 7) {
        req(!s.empty());
        auto c = uint8_t(s.front()); s.remove_prefix(1);
        req(sh != 63 || c <= 1);
        n |= uint64_t(c & 127) << sh;
        if (!(c & 128)) return n;
    }
    req(false); return 0;
}
View takeV(View &s, uint64_t n) { req(n <= s.size()); auto o = s.substr(0, size_t(n)); s.remove_prefix(size_t(n)); return o; }
View fieldV(View &s) { auto n = uvarint(s); return takeV(s, n); }

uint32_t crc32cMasked(View s) {
    static const auto tbl = [] {
        std::array<uint32_t, 256> out{};
        for (uint32_t i = 0; i < 256; ++i) {
            uint32_t n = i;
            for (int j = 0; j < 8; ++j) n = (n >> 1) ^ ((n & 1) ? 0x82f63b78u : 0);
            out[i] = n;
        }
        return out;
    }();
    uint32_t n = ~0u;
    for (unsigned char c : s) n = tbl[(n ^ c) & 255] ^ (n >> 8);
    n = ~n;
    return ((n >> 15) | (n << 17)) + 0xa282ead8u;
}

std::string readSharedFile(const fs::path &p, size_t &budget) {
    struct H { HANDLE h; ~H() { if (h != INVALID_HANDLE_VALUE) CloseHandle(h); } }
        f{CreateFileW(p.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                      nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL | FILE_FLAG_SEQUENTIAL_SCAN, nullptr)};
    req(f.h != INVALID_HANDLE_VALUE);
    LARGE_INTEGER sz{};
    req(GetFileSizeEx(f.h, &sz) && sz.QuadPart >= 0 && uint64_t(sz.QuadPart) <= DbLimit && uint64_t(sz.QuadPart) <= budget);
    budget -= size_t(sz.QuadPart);
    std::string data(size_t(sz.QuadPart), '\0');
    size_t pos = 0;
    while (pos < data.size()) {
        DWORD rd = 0;
        req(ReadFile(f.h, data.data() + pos, DWORD(std::min<size_t>(65536, data.size() - pos)), &rd, nullptr) && rd);
        pos += rd;
    }
    return data;
}

void walkRecords(View file, const std::function<void(View)> &visit) {
    size_t pos = 0;
    std::string partial;
    bool assembling = false;
    while (pos < file.size()) {
        size_t rem = 32768 - pos % 32768;
        if (rem < 7) { pos += rem; continue; }
        if (file.size() - pos < 7) break;
        size_t len = size_t(ufixed(file, pos + 4, 2));
        int type = uint8_t(file[pos + 6]);
        if (!len && !type) { pos += rem; continue; }
        req(len <= rem - 7);
        if (len > file.size() - pos - 7) break;
        auto data = file.substr(pos + 7, len);
        req(crc32cMasked(file.substr(pos + 6, len + 1)) == ufixed(file, pos, 4));
        pos += len + 7;
        if (type == 1) { req(!assembling); visit(data); }
        else if (type == 2) { req(!assembling); partial.assign(data); assembling = true; }
        else if (type == 3 || type == 4) {
            req(assembling && partial.size() + data.size() <= DbLimit);
            partial.append(data);
            if (type == 4) { visit(partial); partial.clear(); assembling = false; }
        } else req(false);
    }
}

std::string snappyDecode(View in) {
    auto len = uvarint(in);
    req(len <= DbLimit);
    std::string out; out.reserve(size_t(len));
    while (!in.empty()) {
        unsigned tag = uint8_t(in.front()); in.remove_prefix(1);
        uint64_t count = 0, offset = 0;
        if (!(tag & 3)) {
            count = (tag >> 2) + 1;
            if (count > 60) { size_t b = size_t(count - 60); count = ufixed(in, 0, b) + 1; in.remove_prefix(b); }
            req(count <= len - out.size());
            out.append(takeV(in, count));
        } else {
            if ((tag & 3) == 1) {
                count = 4 + ((tag >> 2) & 7);
                offset = ((tag & 224) << 3) | ufixed(in, 0, 1); in.remove_prefix(1);
            } else {
                count = 1 + (tag >> 2);
                size_t b = (tag & 3) == 2 ? 2 : 4;
                offset = ufixed(in, 0, b); in.remove_prefix(b);
            }
            req(offset && offset <= out.size() && count <= len - out.size());
            while (count--) out.push_back(out[out.size() - size_t(offset)]);
        }
    }
    req(out.size() == len);
    return out;
}

void walkBlockEntries(View blk, const std::function<void(View, View)> &visit) {
    req(blk.size() >= 4);
    auto restarts = ufixed(blk, blk.size() - 4, 4);
    req(restarts && restarts <= (blk.size() - 4) / 4);
    size_t end = blk.size() - 4 - size_t(restarts) * 4;
    View data = blk.substr(0, end);
    std::string key;
    while (!data.empty()) {
        auto sh = uvarint(data), suf = uvarint(data), vsz = uvarint(data);
        req(sh <= key.size() && suf <= DbLimit - sh);
        key.resize(size_t(sh)); key.append(takeV(data, suf));
        visit(key, takeV(data, vsz));
    }
}

struct BlkHandle { uint64_t off, sz; };
BlkHandle readHandle(View &v) { auto o = uvarint(v); return {o, uvarint(v)}; }

std::string readTableBlock(View file, BlkHandle h) {
    req(file.size() >= 48 && h.off <= file.size() - 48 && h.sz <= file.size() - 48 - h.off &&
        file.size() - 48 - h.off - h.sz >= 5);
    size_t off = size_t(h.off), sz = size_t(h.sz);
    req(crc32cMasked(file.substr(off, sz + 1)) == ufixed(file, off + sz + 1, 4));
    auto data = file.substr(off, sz);
    auto comp = uint8_t(file[off + sz]);
    if (!comp) return std::string(data);
    req(comp == 1);
    return snappyDecode(data);
}

struct LatestToken {
    bool found = false;
    uint64_t seq = 0;
    std::string val;
    void offer(View key, View data, uint64_t s, unsigned type) {
        const std::string pfx = std::string("_https://platform.deepseek.com") + '\0';
        if (key.substr(0, pfx.size()) != pfx) return;
        auto suf = key.substr(pfx.size());
        const std::string latin = std::string(1, '\1') + "userToken";
        std::string u16(1, '\0');
        for (char c : std::string("userToken")) { u16 += c; u16 += '\0'; }
        if (suf != latin && suf != u16) return;
        if (!found || s > seq) { found = true; seq = s; val = type ? std::string(data) : std::string(); }
    }
};

std::string readLevelDbUserToken(const fs::path &db, std::atomic<bool> &stop) {
    std::error_code ec;
    if (!fs::exists(db, ec)) return {};
    size_t budget = 256 * 1024 * 1024;
    auto cur = readSharedFile(db / L"CURRENT", budget);
    req(cur.size() > 10 && cur.back() == '\n');
    auto mname = cur.substr(0, cur.size() - 1);
    auto mbytes = readSharedFile(db / wide(mname), budget);
    std::set<uint64_t> tables;
    uint64_t logNo = 0, prevLog = 0;
    walkRecords(mbytes, [&](View in) {
        while (!in.empty()) {
            auto tag = uvarint(in);
            if (tag == 1) fieldV(in);
            else if (tag == 2) logNo = uvarint(in);
            else if (tag == 9) prevLog = uvarint(in);
            else if (tag == 3 || tag == 4) uvarint(in);
            else if (tag == 5) { uvarint(in); fieldV(in); }
            else if (tag == 6) { uvarint(in); tables.erase(uvarint(in)); }
            else if (tag == 7) { uvarint(in); auto num = uvarint(in); uvarint(in); fieldV(in); fieldV(in); tables.insert(num); }
            else req(false);
        }
    });
    LatestToken latest;
    for (auto n : tables) {
        if (stop) return {};
        std::wostringstream ss; ss << std::setw(6) << std::setfill(L'0') << n;
        auto p = db / (ss.str() + L".ldb");
        if (!fs::exists(p, ec)) p = db / (ss.str() + L".sst");
        if (!fs::exists(p, ec)) continue;
        auto file = readSharedFile(p, budget);
        req(file.size() >= 48 && ufixed(file, file.size() - 8, 8) == 0xdb4775248b80fb57ULL);
        auto footer = View(file).substr(file.size() - 48, 40);
        readHandle(footer);
        auto idx = readTableBlock(file, readHandle(footer));
        walkBlockEntries(idx, [&](View, View val) {
            auto dblk = readTableBlock(file, readHandle(val));
            walkBlockEntries(dblk, [&](View k, View v) {
                if (k.size() < 8) return;
                auto tag = ufixed(k, k.size() - 8, 8);
                latest.offer(k.substr(0, k.size() - 8), v, tag >> 8, unsigned(tag & 255));
            });
        });
    }
    for (auto &ent : fs::directory_iterator(db, ec)) {
        if (stop) return {};
        if (ent.path().extension() != L".log") continue;
        auto stem = utf8(ent.path().stem().wstring());
        uint64_t n = 0;
        try { n = std::stoull(stem); } catch (...) { continue; }
        if (n < logNo && n != prevLog) continue;
        auto data = readSharedFile(ent.path(), budget);
        walkRecords(data, [&](View in) {
            if (in.size() < 12) return;
            auto seq = ufixed(in, 0, 8), cnt = ufixed(in, 8, 4); in.remove_prefix(12);
            for (uint64_t i = 0; i < cnt && !in.empty(); ++i) {
                auto type = uint8_t(in.front()); in.remove_prefix(1);
                auto k = fieldV(in); auto v = type ? fieldV(in) : View();
                latest.offer(k, v, seq + i, type);
            }
        });
    }
    if (!latest.found || latest.val.empty()) return {};
    std::string text;
    if (latest.val.front() == '\1') text = latest.val.substr(1);
    else if (latest.val.front() == '\0' && latest.val.size() % 2 == 1) {
        for (size_t i = 1; i < latest.val.size(); i += 2) text.push_back(latest.val[i]);
    }
    auto tok = normalizeDeepSeekCredential(text);
    return validDeepSeekCredential(tok) ? tok : std::string();
}
} // namespace

BrowserTokenResult acquireDefaultBrowserDeepSeekToken(HWND owner, std::atomic<bool> &stop) {
    PWSTR local = nullptr;
    if (FAILED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &local)) || !local)
        return {{}, L"无法访问本地用户数据目录"};
    fs::path localDir(local);
    CoTaskMemFree(local);

    std::vector<fs::path> userDatas = {
        localDir / L"Microsoft" / L"Edge" / L"User Data",
        localDir / L"Google" / L"Chrome" / L"User Data"
    };

    auto tryScan = [&]() -> std::string {
        std::error_code ec;
        for (auto &ud : userDatas) {
            if (!fs::is_directory(ud, ec)) continue;
            std::string prof = "Default";
            try {
                size_t b = DbLimit;
                auto ls = json::parse(readSharedFile(ud / L"Local State", b), nullptr, false);
                if (ls.is_object() && ls.contains("profile") && ls["profile"].is_object()) {
                    if (ls["profile"].contains("last_used") && ls["profile"]["last_used"].is_string())
                        prof = ls["profile"]["last_used"].get<std::string>();
                }
            } catch (...) {}
            try {
                auto tok = readLevelDbUserToken(ud / wide(prof) / L"Local Storage" / L"leveldb", stop);
                if (!tok.empty()) return tok;
            } catch (...) {}
        }
        return {};
    };

    // First try silent read if user is already logged in
    std::string tok = tryScan();
    if (!tok.empty()) {
        auto err = validateDeepSeekCredential(tok, stop);
        if (err.empty()) return {tok, L""};
    }

    // Open platform page in default browser and poll briefly
    ShellExecuteW(owner, L"open", L"https://platform.deepseek.com/usage", nullptr, nullptr, SW_SHOWNORMAL);
    for (int i = 0; i < 12 && !stop; ++i) {
        Sleep(1000);
        tok = tryScan();
        if (!tok.empty()) {
            auto err = validateDeepSeekCredential(tok, stop);
            if (err.empty()) return {tok, L""};
        }
    }
    return {{}, L"未在 Edge/Chrome 中检测到有效 DeepSeek 登录态，请在打开的网页登录后重试，或手动粘贴 userToken。"};
}

std::map<std::string, std::string> scanBrowserLocalStorage(const std::string &origin, std::atomic<bool> &stop) {
    std::map<std::string, std::string> out;
    PWSTR local = nullptr;
    if (FAILED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &local)) || !local) return out;
    fs::path localDir(local);
    CoTaskMemFree(local);

    std::vector<fs::path> userDatas = {
        localDir / L"Microsoft" / L"Edge" / L"User Data",
        localDir / L"Google" / L"Chrome" / L"User Data"
    };
    std::string pfx = "_" + origin + '\0';

    auto decodeStr = [](const std::string &raw) -> std::string {
        if (raw.empty()) return {};
        if (raw.front() == '\1') return raw.substr(1);
        if (raw.front() == '\0' && raw.size() % 2 == 1) {
            std::string s;
            s.reserve(raw.size() / 2);
            for (size_t i = 1; i < raw.size(); i += 2) s.push_back(raw[i]);
            return s;
        }
        return raw;
    };

    struct Entry { uint64_t seq = 0; std::string val; };
    std::map<std::string, Entry> latest;

    auto offerEntry = [&](View key, View data, uint64_t seq, unsigned type) {
        if (key.size() <= pfx.size() || key.substr(0, pfx.size()) != pfx) return;
        std::string k = decodeStr(std::string(key.substr(pfx.size())));
        if (k.empty()) return;
        auto it = latest.find(k);
        if (it == latest.end() || seq > it->second.seq) {
            latest[k] = {seq, type ? decodeStr(std::string(data)) : std::string()};
        }
    };

    std::error_code ec;
    for (auto &ud : userDatas) {
        if (stop || !fs::is_directory(ud, ec)) continue;
        std::string prof = "Default";
        try {
            size_t b = DbLimit;
            auto ls = json::parse(readSharedFile(ud / L"Local State", b), nullptr, false);
            if (ls.is_object() && ls.contains("profile") && ls["profile"].is_object()) {
                if (ls["profile"].contains("last_used") && ls["profile"]["last_used"].is_string())
                    prof = ls["profile"]["last_used"].get<std::string>();
            }
        } catch (...) {}

        fs::path db = ud / wide(prof) / L"Local Storage" / L"leveldb";
        if (!fs::exists(db, ec)) continue;
        try {
            size_t budget = 256 * 1024 * 1024;
            auto cur = readSharedFile(db / L"CURRENT", budget);
            req(cur.size() > 10 && cur.back() == '\n');
            auto mname = cur.substr(0, cur.size() - 1);
            auto mbytes = readSharedFile(db / wide(mname), budget);
            std::set<uint64_t> tables;
            uint64_t logNo = 0, prevLog = 0;
            walkRecords(mbytes, [&](View in) {
                while (!in.empty()) {
                    auto tag = uvarint(in);
                    if (tag == 1) fieldV(in);
                    else if (tag == 2) logNo = uvarint(in);
                    else if (tag == 9) prevLog = uvarint(in);
                    else if (tag == 3 || tag == 4) uvarint(in);
                    else if (tag == 5) { uvarint(in); fieldV(in); }
                    else if (tag == 6) { uvarint(in); tables.erase(uvarint(in)); }
                    else if (tag == 7) { uvarint(in); auto num = uvarint(in); uvarint(in); fieldV(in); fieldV(in); tables.insert(num); }
                    else req(false);
                }
            });
            for (auto n : tables) {
                if (stop) break;
                std::wostringstream ss; ss << std::setw(6) << std::setfill(L'0') << n;
                auto p = db / (ss.str() + L".ldb");
                if (!fs::exists(p, ec)) p = db / (ss.str() + L".sst");
                if (!fs::exists(p, ec)) continue;
                auto file = readSharedFile(p, budget);
                req(file.size() >= 48 && ufixed(file, file.size() - 8, 8) == 0xdb4775248b80fb57ULL);
                auto footer = View(file).substr(file.size() - 48, 40);
                readHandle(footer);
                auto idx = readTableBlock(file, readHandle(footer));
                walkBlockEntries(idx, [&](View, View val) {
                    auto dblk = readTableBlock(file, readHandle(val));
                    walkBlockEntries(dblk, [&](View k, View v) {
                        if (k.size() < 8) return;
                        auto tag = ufixed(k, k.size() - 8, 8);
                        offerEntry(k.substr(0, k.size() - 8), v, tag >> 8, unsigned(tag & 255));
                    });
                });
            }
            for (auto &ent : fs::directory_iterator(db, ec)) {
                if (stop) break;
                if (ent.path().extension() != L".log") continue;
                auto stem = utf8(ent.path().stem().wstring());
                uint64_t n = 0;
                try { n = std::stoull(stem); } catch (...) { continue; }
                if (n < logNo && n != prevLog) continue;
                auto data = readSharedFile(ent.path(), budget);
                walkRecords(data, [&](View in) {
                    if (in.size() < 12) return;
                    auto seq = ufixed(in, 0, 8), cnt = ufixed(in, 8, 4); in.remove_prefix(12);
                    for (uint64_t i = 0; i < cnt && !in.empty(); ++i) {
                        auto type = uint8_t(in.front()); in.remove_prefix(1);
                        auto k = fieldV(in); auto v = type ? fieldV(in) : View();
                        offerEntry(k, v, seq + i, type);
                    }
                });
            }
        } catch (...) {}
    }

    for (const auto &[k, e] : latest) {
        if (!e.val.empty()) out[k] = e.val;
    }
    return out;
}

} // namespace aqb
