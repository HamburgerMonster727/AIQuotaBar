#include "mimo.hpp"
#include <winhttp.h>
#include <wincred.h>

namespace aqb {

static constexpr const wchar_t *MiMoCredTarget = L"AIQuotaBar.MiMo.ApiKey";

std::string utcDateString(int64_t utcSec) {
    time_t tt = static_cast<time_t>(utcSec);
    struct tm ut{};
    gmtime_s(&ut, &tt);
    char buf[16]{};
    snprintf(buf, sizeof(buf), "%04d-%02d-%02d", ut.tm_year + 1900, ut.tm_mon + 1, ut.tm_mday);
    return buf;
}

static std::vector<MiMoDailyPoint> makeEmpty7Days(int64_t now) {
    std::vector<MiMoDailyPoint> out;
    out.reserve(7);
    for (int i = 6; i >= 0; --i) {
        int64_t t = now - int64_t(i) * 86400;
        std::string ds = utcDateString(t);
        MiMoDailyPoint pt;
        pt.date = ds;
        if (i == 0) pt.label = L"今日";
        else pt.label = wide(ds.size() >= 10 ? ds.substr(5, 2) + "/" + ds.substr(8, 2) : ds);
        out.push_back(std::move(pt));
    }
    return out;
}

static int64_t safeMoneyField(const json &obj, const char *key) {
    if (!obj.is_object() || !obj.contains(key)) return 0;
    try { return decimalMoney(obj.at(key)); } catch (...) { return 0; }
}

void parseMiMoBalanceJson(MiMoState &state, const json &value) {
    if (!value.is_object()) return;
    if (value.contains("is_available") && value["is_available"].is_boolean())
        state.isAvailable = value["is_available"].get<bool>();
    if (!value.contains("balance_infos") || !value["balance_infos"].is_array() || value["balance_infos"].empty())
        return;

    const json *chosen = &value["balance_infos"][0];
    for (const auto &info : value["balance_infos"]) {
        if (info.is_object() && info.value("currency", std::string()) == "CNY") {
            chosen = &info;
            break;
        }
    }
    if (!chosen->is_object()) return;
    std::string cur = chosen->value("currency", std::string());
    if (!cur.empty()) state.currency = cur;
    state.totalAvailable = safeMoneyField(*chosen, "total_available");
    state.cashBalance = safeMoneyField(*chosen, "cash_balance");
    state.giftBalance = safeMoneyField(*chosen, "gift_balance");
}

void parseMiMoUsageDailyJson(MiMoState &state, const json &value, const std::string &todayDate) {
    if (!value.is_object() || !value.contains("data") || !value["data"].is_array()) return;

    struct Agg {
        std::string name;
        std::string resourceType;
        std::string currency;
        int64_t consumed = 0;
        int64_t hit = 0;
        int64_t miss = 0;
        int64_t req = 0;
    };
    std::map<std::string, Agg> byKey;
    std::array<std::map<std::string, Agg>, 7> byDayKey;
    std::map<std::string, size_t> dayIndex;
    for (size_t i = 0; i < state.daily7.size() && i < 7; ++i) dayIndex[state.daily7[i].date] = i;
    std::map<std::string, int64_t> byDate;
    int64_t todaySum = 0;
    std::string detectedCur;

    for (const auto &row : value["data"]) {
        if (!row.is_object()) continue;
        std::string ds = row.value("date", std::string());
        std::string name = row.value("name", std::string());
        std::string rtype = row.value("resource_type", std::string("model"));
        std::string cur = row.value("currency", std::string());
        if (detectedCur.empty() && !cur.empty()) detectedCur = cur;

        int64_t amt = safeMoneyField(row, "consumed_amount");
        int64_t hit = safeMoneyField(row, "input_cache_hit_amount");
        int64_t miss = safeMoneyField(row, "input_cache_miss_amount");
        int64_t req = row.value("request_count", int64_t(0));

        if (!ds.empty()) byDate[ds] += amt;
        if (todayDate.empty() || ds == todayDate) todaySum += amt;

        if (name.empty()) name = (rtype == "plugin") ? "plugin" : "mimo";
        std::string key = rtype + ":" + name;
        auto accum = [&](Agg &a) {
            a.name = name;
            a.resourceType = rtype;
            if (!cur.empty()) a.currency = cur;
            a.consumed += amt;
            a.hit += hit;
            a.miss += miss;
            a.req += req;
        };
        accum(byKey[key]);
        if (auto dit = dayIndex.find(ds); dit != dayIndex.end())
            accum(byDayKey[dit->second][key]);
    }

    if (state.currency.empty() && !detectedCur.empty()) state.currency = detectedCur;
    state.todayCost = todaySum;
    for (auto &pt : state.daily7) {
        auto it = byDate.find(pt.date);
        if (it != byDate.end() && it->second > pt.consumed) pt.consumed = it->second;
    }
    auto finalizeList = [&](const std::map<std::string, Agg> &src) {
        std::vector<MiMoModelUsage> out;
        for (const auto &[_, a] : src) {
            if (a.consumed <= 0 && a.req <= 0) continue;
            out.push_back({a.name, a.resourceType, a.currency.empty() ? state.displayCurrency() : a.currency,
                           a.consumed, a.hit, a.miss, a.req});
        }
        std::sort(out.begin(), out.end(), [](const MiMoModelUsage &a, const MiMoModelUsage &b) {
            if (a.consumed != b.consumed) return a.consumed > b.consumed;
            return a.requests > b.requests;
        });
        return out;
    };
    state.models = finalizeList(byKey);
    for (size_t i = 0; i < 7; ++i) state.modelsByDay[i] = finalizeList(byDayKey[i]);
}

void parseMiMoBillingDailyJson(MiMoState &state, const json &value, int64_t now) {
    if (state.daily7.size() != 7) state.daily7 = makeEmpty7Days(now);
    if (!value.is_object() || !value.contains("data") || !value["data"].is_array()) return;

    std::map<std::string, size_t> idxByDate;
    for (size_t i = 0; i < state.daily7.size(); ++i) idxByDate[state.daily7[i].date] = i;

    std::map<std::string, int64_t> billByDate;
    for (const auto &row : value["data"]) {
        if (!row.is_object()) continue;
        std::string ds = row.value("date", std::string());
        auto it = idxByDate.find(ds);
        if (it == idxByDate.end()) continue;
        auto &pt = state.daily7[it->second];
        int64_t orig = safeMoneyField(row, "original_amount");
        int64_t disc = safeMoneyField(row, "discount_amount");
        int64_t gift = safeMoneyField(row, "gift_amount");
        int64_t paid = safeMoneyField(row, "final_paid_amount");
        int64_t eff = (paid + gift > 0) ? (paid + gift) : std::max<int64_t>(0, orig - disc);
        billByDate[ds] += eff;
        pt.finalPaid += paid;
        pt.giftUsed += gift;
    }
    for (auto &pt : state.daily7) {
        // The usage endpoint already fills pt.consumed; billing must not double count it.
        if (auto it = billByDate.find(pt.date); it != billByDate.end() && it->second > pt.consumed)
            pt.consumed = it->second;
    }
}

namespace {
constexpr const wchar_t *kMiMoHost = L"api.xiaomimimo.com";

// Shared WinHTTP client wrapper: surfaces truncation / cancellation / transport errors
// instead of silently returning an empty body.
struct MiMoHttp {
    int status = 0;
    std::string body;
    bool truncated = false;
    bool cancelled = false;
    std::wstring error; // Non-empty on transport/cancel/truncation failure
};

std::wstring mimoHeaders(const std::string &apiKey) {
    return L"Authorization: Bearer " + wide(apiKey) +
           L"\r\napi-key: " + wide(apiKey) +
           L"\r\nAccept: application/json\r\n";
}

MiMoHttp mimoHttpGet(const std::wstring &path, const std::string &apiKey, std::atomic<bool> &stop) {
    MiMoHttp out;
    HttpOptions opts;
    opts.resolveTimeoutMs = 6000;
    opts.connectTimeoutMs = 6000;
    opts.sendTimeoutMs = 8000;
    opts.receiveTimeoutMs = 10000;
    auto hr = httpGet(kMiMoHost, path, mimoHeaders(apiKey), &stop, opts);
    out.status = hr.status;
    out.body = std::move(hr.body);
    out.truncated = hr.truncated;
    out.cancelled = hr.cancelled;
    if (hr.truncated) out.error = L"响应过大（超过 2MB），已中止读取";
    else if (hr.cancelled) out.error = L"已取消";
    else if (!hr.error.empty()) out.error = L"连接 api.xiaomimimo.com 失败，请检查网络";
    return out;
}

// Reads a JSON object body, mapping transport failures to a caller-visible error string.
bool mimoParseBody(const MiMoHttp &hr, json &out, std::wstring &err) {
    if (hr.error.empty()) {
        out = json::parse(hr.body, nullptr, false);
        if (out.is_object()) return true;
        err = L"返回格式异常";
        return false;
    }
    err = hr.error;
    return false;
}
} // namespace

MiMoState readMiMo(const std::string &apiKey, std::atomic<bool> &stop, int64_t now) {
    MiMoState st;
    st.daily7 = makeEmpty7Days(now);
    std::string key = normalizeMiMoCredential(apiKey);
    if (key.empty()) {
        st.balanceError = L"请在「MiMo」设置页填入 sk-... API Key";
        return st;
    }

    // 1. Account balance
    auto bResp = mimoHttpGet(L"/v1/platform/balance", key, stop);
    if (bResp.cancelled || stop.load()) { st.balanceError = L"已取消"; return st; }
    if (!bResp.error.empty()) { st.balanceError = bResp.error; return st; }
    if (bResp.status == 401 || bResp.status == 403) {
        st.balanceError = L"MiMo API Key 无效或无财务查询权限";
        return st;
    }
    if (bResp.status != 200) {
        st.balanceError = bResp.status > 0 ? (L"余额查询失败 (HTTP " + std::to_wstring(bResp.status) + L")")
                                           : L"连接 api.xiaomimimo.com 失败，请检查网络";
        return st;
    }
    json bj;
    {
        std::wstring parseErr;
        if (!mimoParseBody(bResp, bj, parseErr)) {
            st.balanceError = L"MiMo 余额" + parseErr;
            return st;
        }
    }
    parseMiMoBalanceJson(st, bj);
    st.balanceAt = now;
    st.balanceError.clear();

    // 2. Last 7 days per-model usage (UTC calendar days per official docs)
    std::string todayStr = utcDateString(now);
    std::string start7Str = utcDateString(now - 6 * 86400);
    if (!stop.load()) {
        std::wstring uPath = L"/v1/platform/usage/daily?start_date=" + wide(start7Str) + L"&end_date=" + wide(todayStr);
        auto uResp = mimoHttpGet(uPath, key, stop);
        if (uResp.cancelled || stop.load()) {
            st.usageError = L"已取消";
        } else if (!uResp.error.empty()) {
            // Truncation / transport failure must stay visible instead of looking like "no usage".
            st.usageError = L"近 7 日明细读取失败：" + uResp.error;
        } else if (uResp.status == 200) {
            json uj;
            std::wstring parseErr;
            if (mimoParseBody(uResp, uj, parseErr)) {
                parseMiMoUsageDailyJson(st, uj, todayStr);
                st.usageAt = now;
            } else {
                st.usageError = L"近 7 日明细" + parseErr;
            }
        } else if (uResp.status > 0) {
            st.usageError = L"近 7 日明细读取失败 (HTTP " + std::to_wstring(uResp.status) + L")";
        } else {
            st.usageError = L"连接 api.xiaomimimo.com 失败，请检查网络";
        }
    }

    // 3. Last 7 days daily billing chart
    if (!stop.load()) {
        std::wstring dPath = L"/v1/platform/billing/daily?start_date=" + wide(start7Str) + L"&end_date=" + wide(todayStr);
        auto dResp = mimoHttpGet(dPath, key, stop);
        if (dResp.cancelled || stop.load()) {
            if (st.usageError.empty()) st.usageError = L"已取消";
        } else if (!dResp.error.empty()) {
            if (st.usageError.empty()) st.usageError = L"近 7 日账单读取失败：" + dResp.error;
        } else if (dResp.status == 200) {
            json dj;
            std::wstring parseErr;
            if (mimoParseBody(dResp, dj, parseErr)) {
                parseMiMoBillingDailyJson(st, dj, now);
            } else if (st.usageError.empty()) {
                st.usageError = L"近 7 日账单" + parseErr;
            }
        } else if (dResp.status > 0) {
            if (st.usageError.empty()) st.usageError = L"近 7 日账单读取失败 (HTTP " + std::to_wstring(dResp.status) + L")";
        } else if (st.usageError.empty()) {
            st.usageError = L"连接 api.xiaomimimo.com 失败，请检查网络";
        }
    }

    // Keep today's 7th bar & todayCost synchronized
    if (!st.daily7.empty()) {
        auto &lastBar = st.daily7.back();
        if (st.todayCost && *st.todayCost > lastBar.consumed)
            lastBar.consumed = *st.todayCost;
        else if (!st.todayCost)
            st.todayCost = lastBar.consumed;
    }
    return st;
}

static std::vector<MiMoDailyPoint> makeEmptyMiMoNDays(int64_t now, int count) {
    std::vector<MiMoDailyPoint> out;
    out.reserve(size_t(count));
    for (int i = count - 1; i >= 0; --i) {
        int64_t t = now - int64_t(i) * 86400;
        std::string ds = utcDateString(t);
        MiMoDailyPoint pt;
        pt.date = ds;
        if (i == 0) pt.label = L"今日";
        else pt.label = wide(ds.size() >= 10 ? ds.substr(5, 2) + "/" + ds.substr(8, 2) : ds);
        out.push_back(std::move(pt));
    }
    return out;
}

void parseMiMo30UsageDailyJson(MiMo30Data &out, const json &value, const std::string &todayDate) {
    if (out.days.size() != 30) {
        int64_t anchor = utcNow();
        if (todayDate.size() >= 10) {
            int64_t parsed = parseIsoUtc(todayDate + "T00:00:00Z");
            if (parsed > 0) anchor = parsed;
        }
        out.days = makeEmptyMiMoNDays(anchor, 30);
    }
    if (!value.is_object() || !value.contains("data") || !value["data"].is_array()) return;

    std::map<std::string, size_t> idxByDate;
    for (size_t i = 0; i < out.days.size(); ++i) idxByDate[out.days[i].date] = i;

    struct Agg {
        std::string name, rtype, cur;
        int64_t consumed = 0, hit = 0, miss = 0, req = 0;
    };
    std::map<std::string, Agg> allKey;
    std::array<std::map<std::string, Agg>, 30> dayKey;
    std::map<std::string, int64_t> byDate;
    for (const auto &row : value["data"]) {
        if (!row.is_object()) continue;
        std::string ds = row.value("date", std::string());
        std::string name = row.value("name", std::string());
        std::string rtype = row.value("resource_type", std::string("model"));
        std::string cur = row.value("currency", std::string());
        if (!cur.empty()) out.currency = cur;
        int64_t amt = safeMoneyField(row, "consumed_amount");
        int64_t hit = safeMoneyField(row, "input_cache_hit_amount");
        int64_t miss = safeMoneyField(row, "input_cache_miss_amount");
        int64_t req = row.value("request_count", int64_t(0));
        if (!ds.empty()) byDate[ds] += amt;
        if (name.empty()) name = (rtype == "plugin") ? "plugin" : "mimo";
        std::string k = rtype + ":" + name;
        auto accum = [&](Agg &a) {
            a.name = name;
            a.rtype = rtype;
            if (!cur.empty()) a.cur = cur;
            a.consumed += amt;
            a.hit += hit;
            a.miss += miss;
            a.req += req;
        };
        accum(allKey[k]);
        if (auto dit = idxByDate.find(ds); dit != idxByDate.end() && dit->second < 30)
            accum(dayKey[dit->second][k]);
    }
    for (auto &pt : out.days) {
        if (auto it = byDate.find(pt.date); it != byDate.end() && it->second > pt.consumed)
            pt.consumed = it->second;
    }
    std::string fallbackCur = out.currency.empty() ? "CNY" : out.currency;
    auto fin = [&](const std::map<std::string, Agg> &src) {
        std::vector<MiMoModelUsage> v;
        for (const auto &[_, a] : src) {
            if (a.consumed <= 0 && a.req <= 0) continue;
            v.push_back({a.name, a.rtype, a.cur.empty() ? fallbackCur : a.cur,
                         a.consumed, a.hit, a.miss, a.req});
        }
        std::sort(v.begin(), v.end(), [](const MiMoModelUsage &a, const MiMoModelUsage &b) {
            if (a.consumed != b.consumed) return a.consumed > b.consumed;
            return a.requests > b.requests;
        });
        return v;
    };
    out.models = fin(allKey);
    for (size_t i = 0; i < 30; ++i) out.modelsByDay[i] = fin(dayKey[i]);
}

void parseMiMo30BillingDailyJson(MiMo30Data &out, const json &value) {
    if (!value.is_object() || !value.contains("data") || !value["data"].is_array()) return;
    std::map<std::string, int64_t> billByDate;
    std::map<std::string, int64_t> paidByDate;
    std::map<std::string, int64_t> giftByDate;
    for (const auto &row : value["data"]) {
        if (!row.is_object()) continue;
        std::string ds = row.value("date", std::string());
        int64_t orig = safeMoneyField(row, "original_amount");
        int64_t disc = safeMoneyField(row, "discount_amount");
        int64_t gift = safeMoneyField(row, "gift_amount");
        int64_t paid = safeMoneyField(row, "final_paid_amount");
        int64_t eff = (paid + gift > 0) ? (paid + gift) : std::max<int64_t>(0, orig - disc);
        billByDate[ds] += eff;
        paidByDate[ds] += paid;
        giftByDate[ds] += gift;
    }
    for (auto &pt : out.days) {
        if (auto it = billByDate.find(pt.date); it != billByDate.end() && it->second > pt.consumed)
            pt.consumed = it->second;
        if (auto it = paidByDate.find(pt.date); it != paidByDate.end())
            pt.finalPaid += it->second;
        if (auto it = giftByDate.find(pt.date); it != giftByDate.end())
            pt.giftUsed += it->second;
    }
}

MiMo30Data readMiMo30Days(const std::string &apiKey, std::atomic<bool> &stop, int64_t now) {
    MiMo30Data out;
    out.days = makeEmptyMiMoNDays(now, 30);
    std::string key = normalizeMiMoCredential(apiKey);
    if (key.empty()) {
        out.error = L"请先在「MiMo」设置页填入 sk-... API Key";
        return out;
    }

    std::string todayStr = utcDateString(now);
    std::string start30Str = utcDateString(now - 29 * 86400);

    // 1. 30-day usage breakdown
    if (!stop.load()) {
        std::wstring uPath = L"/v1/platform/usage/daily?start_date=" + wide(start30Str) + L"&end_date=" + wide(todayStr);
        auto uResp = mimoHttpGet(uPath, key, stop);
        if (uResp.cancelled || stop.load()) {
            out.error = L"已取消";
            return out;
        }
        if (!uResp.error.empty()) {
            out.error = L"近 30 日用量读取失败：" + uResp.error;
            return out;
        }
        if (uResp.status == 401 || uResp.status == 403) {
            out.error = L"MiMo API Key 无效或无财务查询权限";
            return out;
        }
        if (uResp.status == 200) {
            json uj;
            std::wstring parseErr;
            if (!mimoParseBody(uResp, uj, parseErr)) {
                out.error = L"近 30 日用量" + parseErr;
                return out;
            }
            parseMiMo30UsageDailyJson(out, uj, todayStr);
        } else if (uResp.status > 0) {
            out.error = L"近 30 日用量查询失败 (HTTP " + std::to_wstring(uResp.status) + L")";
        } else {
            out.error = L"连接 api.xiaomimimo.com 失败";
        }
    }

    // 2. 30-day billing totals
    if (!stop && out.error.empty()) {
        std::wstring dPath = L"/v1/platform/billing/daily?start_date=" + wide(start30Str) + L"&end_date=" + wide(todayStr);
        auto dResp = mimoHttpGet(dPath, key, stop);
        if (dResp.cancelled || stop.load()) {
            out.error = L"已取消";
            return out;
        }
        if (dResp.truncated) {
            out.error = L"近 30 日账单" + dResp.error;
        } else if (dResp.status == 200) {
            json dj = json::parse(dResp.body, nullptr, false);
            parseMiMo30BillingDailyJson(out, dj);
        }
    }

    out.fetchedAt = now;
    return out;
}

std::wstring validateMiMoCredential(const std::string &apiKey, std::atomic<bool> &stop) {
    auto st = readMiMo(apiKey, stop);
    if (!st.balanceError.empty()) return st.balanceError;
    return L"";
}

std::string normalizeMiMoCredential(const std::string &text) {
    std::string s = text;
    while (!s.empty() && (s.front() == ' ' || s.front() == '\t' || s.front() == '\r' || s.front() == '\n' || s.front() == '"'))
        s.erase(0, 1);
    while (!s.empty() && (s.back() == ' ' || s.back() == '\t' || s.back() == '\r' || s.back() == '\n' || s.back() == '"'))
        s.pop_back();
    if (s.size() > 7 && lowerA(s.substr(0, 7)) == "bearer ") {
        s = s.substr(7);
        while (!s.empty() && s.front() == ' ') s.erase(0, 1);
    }
    return s;
}

std::string mimoCredential() {
    PCREDENTIALW cred = nullptr;
    if (!CredReadW(MiMoCredTarget, CRED_TYPE_GENERIC, 0, &cred) || !cred) return {};
    std::string out;
    if (cred->CredentialBlob && cred->CredentialBlobSize > 0) {
        if (cred->CredentialBlobSize % 2 == 0) {
            std::wstring ws(reinterpret_cast<const wchar_t *>(cred->CredentialBlob),
                            cred->CredentialBlobSize / sizeof(wchar_t));
            out = utf8(ws);
        } else {
            out.assign(reinterpret_cast<const char *>(cred->CredentialBlob), cred->CredentialBlobSize);
        }
    }
    CredFree(cred);
    return normalizeMiMoCredential(out);
}

void saveMiMoCredential(const std::string &value) {
    std::string clean = normalizeMiMoCredential(value);
    if (clean.empty()) {
        CredDeleteW(MiMoCredTarget, CRED_TYPE_GENERIC, 0);
        return;
    }
    std::wstring wval = wide(clean);
    CREDENTIALW cred{};
    cred.Type = CRED_TYPE_GENERIC;
    cred.TargetName = const_cast<LPWSTR>(MiMoCredTarget);
    cred.CredentialBlobSize = DWORD(wval.size() * sizeof(wchar_t));
    cred.CredentialBlob = reinterpret_cast<LPBYTE>(wval.data());
    cred.Persist = CRED_PERSIST_LOCAL_MACHINE;
    cred.UserName = const_cast<LPWSTR>(L"MiMoApiKey");
    if (!CredWriteW(&cred, 0)) throw std::runtime_error("CredWriteW failed for MiMo");
}

MiMoState makeMockMiMoState(int64_t now) {
    MiMoState m;
    m.currency = "CNY";
    m.totalAvailable = int64_t(100.50 * MoneyScale);
    m.cashBalance = int64_t(80.50 * MoneyScale);
    m.giftBalance = int64_t(20.00 * MoneyScale);
    m.todayCost = int64_t(0.85 * MoneyScale);
    m.isAvailable = true;
    m.daily7 = makeEmpty7Days(now);
    const double vals[7] = {0.42, 1.15, 0.28, 0.0, 0.94, 0.61, 0.85};
    for (int i = 0; i < 7; ++i) m.daily7[i].consumed = int64_t(vals[i] * MoneyScale);
    m.models = {
        {"mimo-v2.6-pro", "model", "CNY", int64_t(0.72 * MoneyScale), int64_t(0.08 * MoneyScale), int64_t(0.64 * MoneyScale), 86},
        {"mimo-v2.6-flash", "model", "CNY", int64_t(0.13 * MoneyScale), int64_t(0.02 * MoneyScale), int64_t(0.11 * MoneyScale), 54}
    };
    m.balanceAt = m.usageAt = now;
    m.balanceError.clear();
    return m;
}

} // namespace aqb
