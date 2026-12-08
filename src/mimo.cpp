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
        pt.consumed += eff;
        pt.finalPaid += paid;
        pt.giftUsed += gift;
    }
}

static std::pair<int, std::string> mimoHttpGet(const std::wstring &path, const std::string &apiKey,
                                               std::atomic<bool> &stop) {
    HINTERNET sess = WinHttpOpen(L"AIQuotaBar/1.2", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,
                                 WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!sess) return {0, "WinHttpOpen failed"};
    WinHttpSetTimeouts(sess, 6000, 6000, 8000, 10000);
    HINTERNET conn = WinHttpConnect(sess, L"api.xiaomimimo.com", INTERNET_DEFAULT_HTTPS_PORT, 0);
    if (!conn) { WinHttpCloseHandle(sess); return {0, "WinHttpConnect failed"}; }
    HINTERNET req = WinHttpOpenRequest(conn, L"GET", path.c_str(), nullptr,
                                       WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE);
    if (!req) { WinHttpCloseHandle(conn); WinHttpCloseHandle(sess); return {0, "WinHttpOpenRequest failed"}; }

    std::wstring hdrs = L"Authorization: Bearer " + wide(apiKey) +
                        L"\r\napi-key: " + wide(apiKey) +
                        L"\r\nAccept: application/json\r\n";
    BOOL ok = WinHttpSendRequest(req, hdrs.c_str(), DWORD(hdrs.size()), WINHTTP_NO_REQUEST_DATA, 0, 0, 0) &&
              WinHttpReceiveResponse(req, nullptr);
    int status = 0;
    std::string body;
    if (ok) {
        DWORD stSz = sizeof(status);
        WinHttpQueryHeaders(req, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                            WINHTTP_HEADER_NAME_BY_INDEX, &status, &stSz, WINHTTP_NO_HEADER_INDEX);
        for (;;) {
            if (stop) break;
            DWORD avail = 0;
            if (!WinHttpQueryDataAvailable(req, &avail) || avail == 0) break;
            std::string chunk(avail, '\0');
            DWORD rd = 0;
            if (!WinHttpReadData(req, chunk.data(), avail, &rd) || rd == 0) break;
            body.append(chunk.data(), rd);
            if (body.size() > 2 * 1024 * 1024) break;
        }
    }
    WinHttpCloseHandle(req);
    WinHttpCloseHandle(conn);
    WinHttpCloseHandle(sess);
    return {status, body};
}

MiMoState readMiMo(const std::string &apiKey, std::atomic<bool> &stop, int64_t now) {
    MiMoState st;
    st.daily7 = makeEmpty7Days(now);
    std::string key = normalizeMiMoCredential(apiKey);
    if (key.empty()) {
        st.balanceError = L"请在「MiMo」设置页填入 sk-... API Key";
        return st;
    }

    // 1. Account balance
    auto [bCode, bBody] = mimoHttpGet(L"/v1/platform/balance", key, stop);
    if (stop) { st.balanceError = L"已取消"; return st; }
    if (bCode == 401 || bCode == 403) {
        st.balanceError = L"MiMo API Key 无效或无财务查询权限";
        return st;
    }
    if (bCode != 200) {
        st.balanceError = bCode > 0 ? (L"余额查询失败 (HTTP " + std::to_wstring(bCode) + L")")
                                    : L"连接 api.xiaomimimo.com 失败，请检查网络";
        return st;
    }
    json bj = json::parse(bBody, nullptr, false);
    if (!bj.is_object()) {
        st.balanceError = L"MiMo 余额返回格式异常";
        return st;
    }
    parseMiMoBalanceJson(st, bj);
    st.balanceAt = now;
    st.balanceError.clear();

    // 2. Last 7 days per-model usage (UTC calendar days per official docs)
    std::string todayStr = utcDateString(now);
    std::string start7Str = utcDateString(now - 6 * 86400);
    if (!stop) {
        std::wstring uPath = L"/v1/platform/usage/daily?start_date=" + wide(start7Str) + L"&end_date=" + wide(todayStr);
        auto [uCode, uBody] = mimoHttpGet(uPath, key, stop);
        if (uCode == 200) {
            json uj = json::parse(uBody, nullptr, false);
            if (uj.is_object()) {
                parseMiMoUsageDailyJson(st, uj, todayStr);
                st.usageAt = now;
            }
        } else if (uCode > 0) {
            st.usageError = L"近 7 日明细读取失败 (HTTP " + std::to_wstring(uCode) + L")";
        }
    }

    // 3. Last 7 days daily billing chart
    if (!stop) {
        std::wstring dPath = L"/v1/platform/billing/daily?start_date=" + wide(start7Str) + L"&end_date=" + wide(todayStr);
        auto [dCode, dBody] = mimoHttpGet(dPath, key, stop);
        if (dCode == 200) {
            json dj = json::parse(dBody, nullptr, false);
            if (dj.is_object()) parseMiMoBillingDailyJson(st, dj, now);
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

MiMo30Data readMiMo30Days(const std::string &apiKey, std::atomic<bool> &stop, int64_t now) {
    MiMo30Data out;
    out.days = makeEmptyMiMoNDays(now, 30);
    std::string key = normalizeMiMoCredential(apiKey);
    if (key.empty()) {
        out.error = L"请先在「MiMo」设置页填入 sk-... API Key";
        return out;
    }

    std::map<std::string, size_t> idxByDate;
    for (size_t i = 0; i < out.days.size(); ++i) idxByDate[out.days[i].date] = i;

    std::string todayStr = utcDateString(now);
    std::string start30Str = utcDateString(now - 29 * 86400);

    // 1. 30-day usage breakdown
    if (!stop) {
        std::wstring uPath = L"/v1/platform/usage/daily?start_date=" + wide(start30Str) + L"&end_date=" + wide(todayStr);
        auto [uCode, uBody] = mimoHttpGet(uPath, key, stop);
        if (uCode == 401 || uCode == 403) {
            out.error = L"MiMo API Key 无效或无财务查询权限";
            return out;
        }
        if (uCode == 200) {
            json uj = json::parse(uBody, nullptr, false);
            if (uj.is_object() && uj.contains("data") && uj["data"].is_array()) {
                struct Agg {
                    std::string name, rtype, cur;
                    int64_t consumed = 0, hit = 0, miss = 0, req = 0;
                };
                std::map<std::string, Agg> allKey;
                std::array<std::map<std::string, Agg>, 30> dayKey;
                std::map<std::string, int64_t> byDate;
                for (const auto &row : uj["data"]) {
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
                        a.name = name; a.rtype = rtype;
                        if (!cur.empty()) a.cur = cur;
                        a.consumed += amt; a.hit += hit; a.miss += miss; a.req += req;
                    };
                    accum(allKey[k]);
                    if (auto dit = idxByDate.find(ds); dit != idxByDate.end())
                        accum(dayKey[dit->second][k]);
                }
                for (auto &pt : out.days) {
                    if (auto it = byDate.find(pt.date); it != byDate.end() && it->second > pt.consumed)
                        pt.consumed = it->second;
                }
                auto fin = [&](const std::map<std::string, Agg> &src) {
                    std::vector<MiMoModelUsage> v;
                    for (const auto &[_, a] : src) {
                        if (a.consumed <= 0 && a.req <= 0) continue;
                        v.push_back({a.name, a.rtype, a.cur.empty() ? out.currency : a.cur,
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
        } else if (uCode > 0) {
            out.error = L"近 30 日用量查询失败 (HTTP " + std::to_wstring(uCode) + L")";
        } else {
            out.error = L"连接 api.xiaomimimo.com 失败";
        }
    }

    // 2. 30-day billing totals
    if (!stop && out.error.empty()) {
        std::wstring dPath = L"/v1/platform/billing/daily?start_date=" + wide(start30Str) + L"&end_date=" + wide(todayStr);
        auto [dCode, dBody] = mimoHttpGet(dPath, key, stop);
        if (dCode == 200) {
            json dj = json::parse(dBody, nullptr, false);
            if (dj.is_object() && dj.contains("data") && dj["data"].is_array()) {
                std::map<std::string, int64_t> billByDate;
                for (const auto &row : dj["data"]) {
                    if (!row.is_object()) continue;
                    std::string ds = row.value("date", std::string());
                    int64_t orig = safeMoneyField(row, "original_amount");
                    int64_t disc = safeMoneyField(row, "discount_amount");
                    int64_t gift = safeMoneyField(row, "gift_amount");
                    int64_t paid = safeMoneyField(row, "final_paid_amount");
                    int64_t eff = (paid + gift > 0) ? (paid + gift) : std::max<int64_t>(0, orig - disc);
                    billByDate[ds] += eff;
                }
                for (auto &pt : out.days) {
                    if (auto it = billByDate.find(pt.date); it != billByDate.end() && it->second > pt.consumed)
                        pt.consumed = it->second;
                }
            }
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
