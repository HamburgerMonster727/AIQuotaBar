#include "minimax.hpp"
#include <winhttp.h>
#include <wincred.h>

namespace aqb {

namespace {
constexpr wchar_t kMmxApiCredTarget[] = L"AIQuotaBar.MiniMax.ApiKey";
constexpr wchar_t kMmxConsoleCredTarget[] = L"AIQuotaBar.MiniMax.ConsoleToken";

struct MmxHttpGuard {
    HINTERNET h = nullptr;
    explicit MmxHttpGuard(HINTERNET v = nullptr) : h(v) {}
    ~MmxHttpGuard() { if (h) WinHttpCloseHandle(h); }
    operator HINTERNET() const { return h; }
};

std::string readCred(const wchar_t *target) {
    PCREDENTIALW cred = nullptr;
    if (!CredReadW(target, CRED_TYPE_GENERIC, 0, &cred) || !cred) return {};
    std::string val;
    if (cred->CredentialBlob && cred->CredentialBlobSize > 0) {
        val.assign(reinterpret_cast<const char *>(cred->CredentialBlob), cred->CredentialBlobSize);
    }
    CredFree(cred);
    return normalizeMiniMaxCredential(val);
}

void writeCred(const wchar_t *target, const std::string &raw) {
    std::string cleaned = normalizeMiniMaxCredential(raw);
    if (cleaned.empty()) {
        CredDeleteW(target, CRED_TYPE_GENERIC, 0);
        return;
    }
    CREDENTIALW cred{};
    cred.Type = CRED_TYPE_GENERIC;
    cred.TargetName = const_cast<LPWSTR>(target);
    cred.Persist = CRED_PERSIST_LOCAL_MACHINE;
    cred.CredentialBlobSize = DWORD(cleaned.size());
    cred.CredentialBlob = reinterpret_cast<LPBYTE>(cleaned.data());
    cred.UserName = const_cast<LPWSTR>(L"minimax");
    CredWriteW(&cred, 0);
}

struct HttpResp {
    DWORD status = 0;
    std::string body;
    std::wstring error;
};

HttpResp mmxHttpGet(const std::wstring &host, const std::wstring &path,
                    const std::wstring &extraHeaders, std::atomic<bool> &stop) {
    HttpResp res;
    MmxHttpGuard sess(WinHttpOpen(L"AIQuotaBar/1.2", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,
                                  WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0));
    if (!sess) { res.error = L"WinHTTP 初始化失败"; return res; }
    WinHttpSetTimeouts(sess, 6000, 6000, 8000, 10000);

    MmxHttpGuard conn(WinHttpConnect(sess, host.c_str(), INTERNET_DEFAULT_HTTPS_PORT, 0));
    if (!conn) { res.error = L"无法连接 MiniMax 服务器"; return res; }

    MmxHttpGuard req(WinHttpOpenRequest(conn, L"GET", path.c_str(), nullptr, WINHTTP_NO_REFERER,
                                        WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE));
    if (!req) { res.error = L"创建 MiniMax 请求失败"; return res; }

    if (!extraHeaders.empty()) {
        WinHttpAddRequestHeaders(req, extraHeaders.c_str(), DWORD(-1),
                                 WINHTTP_ADDREQ_FLAG_ADD | WINHTTP_ADDREQ_FLAG_REPLACE);
    }
    if (stop) { res.error = L"已取消"; return res; }

    if (!WinHttpSendRequest(req, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) ||
        !WinHttpReceiveResponse(req, nullptr)) {
        res.error = L"连接 MiniMax 接口失败，请检查网络";
        return res;
    }
    DWORD sz = sizeof(res.status);
    WinHttpQueryHeaders(req, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                        WINHTTP_HEADER_NAME_BY_INDEX, &res.status, &sz, WINHTTP_NO_HEADER_INDEX);

    DWORD avail = 0;
    while (!stop && WinHttpQueryDataAvailable(req, &avail) && avail > 0) {
        size_t oldSz = res.body.size();
        if (oldSz + avail > 2 * 1024 * 1024) break;
        res.body.resize(oldSz + avail);
        DWORD rd = 0;
        if (!WinHttpReadData(req, res.body.data() + oldSz, avail, &rd)) break;
        res.body.resize(oldSz + rd);
    }
    return res;
}

int64_t parseTimestampAny(const json &obj, const char *k1, const char *k2 = nullptr, const char *k3 = nullptr) {
    const char *keys[3] = {k1, k2, k3};
    for (const char *k : keys) {
        if (!k || !obj.contains(k)) continue;
        const auto &v = obj[k];
        if (v.is_number_integer()) {
            int64_t t = v.get<int64_t>();
            if (t > 1000000000000LL) t /= 1000; // ms -> sec
            if (t > 1000000000LL) return t;
        } else if (v.is_string()) {
            std::string s = v.get<std::string>();
            int64_t iso = parseIsoUtc(s);
            if (iso > 0) return iso;
            try {
                int64_t t = std::stoll(s);
                if (t > 1000000000000LL) t /= 1000;
                if (t > 1000000000LL) return t;
            } catch (...) {}
        }
    }
    return 0;
}

double readNum(const json &obj, const char *k, double def = -1.0) {
    if (!obj.contains(k)) return def;
    if (obj[k].is_number()) return obj[k].get<double>();
    if (obj[k].is_string()) {
        try { return std::stod(obj[k].get<std::string>()); } catch (...) {}
    }
    return def;
}
} // namespace

std::string normalizeMiniMaxCredential(const std::string &raw) {
    std::string s = raw;
    while (!s.empty() && (s.front() == ' ' || s.front() == '\t' || s.front() == '\r' || s.front() == '\n' || s.front() == '"'))
        s.erase(0, 1);
    while (!s.empty() && (s.back() == ' ' || s.back() == '\t' || s.back() == '\r' || s.back() == '\n' || s.back() == '"'))
        s.pop_back();
    if (s.rfind("Bearer ", 0) == 0 || s.rfind("bearer ", 0) == 0) s = s.substr(7);
    while (!s.empty() && s.front() == ' ') s.erase(0, 1);
    return s;
}

std::string minimaxApiKey() { return readCred(kMmxApiCredTarget); }
void saveMiniMaxApiKey(const std::string &key) { writeCred(kMmxApiCredTarget, key); }

bool parseMiniMaxRemainsJson(const json &j, MiniMaxState &out, int64_t now) {
    if (!j.is_object()) return false;
    if (j.contains("base_resp") && j["base_resp"].is_object()) {
        int code = j["base_resp"].value("status_code", 0);
        if (code != 0) return false;
    }

    const json *root = &j;
    if (j.contains("data") && j["data"].is_object()) root = &j["data"];

    // Optional plan tier name
    for (const char *pk : {"plan_name", "plan", "tier", "plan_tier"}) {
        if (root->contains(pk) && (*root)[pk].is_string() && !(*root)[pk].get<std::string>().empty()) {
            out.plan = (*root)[pk].get<std::string>();
            break;
        }
    }

    auto applyWindow = [&](std::optional<WindowQuota> &dst, double pct, int64_t resetAt, int mins) {
        WindowQuota wq;
        wq.remaining = std::clamp(pct, 0.0, 100.0);
        wq.resetsAt = resetAt;
        wq.windowMins = mins;
        if (!dst || wq.remaining < dst->remaining) dst = wq;
    };

    bool any = false;

    // Case 1: model_remains array (standard /v1/token_plan/remains & /coding_plan/remains)
    if (root->contains("model_remains") && (*root)["model_remains"].is_array()) {
        for (const auto &m : (*root)["model_remains"]) {
            if (!m.is_object()) continue;
            // 5h interval remaining: M Plan returns current_interval_remaining_percent (0..100) directly;
            // older Coding Plan returns current_interval_total_count / current_interval_usage_count
            double remPct = readNum(m, "current_interval_remaining_percent",
                                    readNum(m, "remains_percent", -1.0));
            double intTotal = readNum(m, "current_interval_total_count", -1.0);
            double intRem = readNum(m, "current_interval_usage_count", -1.0);
            int64_t remTimeSec = int64_t(readNum(m, "remains_time", -1.0));
            if (remTimeSec > 864000LL) remTimeSec /= 1000; // ms -> sec
            int64_t intReset = parseTimestampAny(m, "end_time", "reset_time", "interval_reset_time");
            if (intReset <= 0 && remTimeSec > 0) intReset = now + remTimeSec;

            if (remPct >= 0.0) {
                double pct = (remPct <= 1.0001 && !m.contains("current_interval_remaining_percent") && !m.contains("current_weekly_usage_count"))
                    ? remPct * 100.0 : remPct;
                applyWindow(out.hour, pct, intReset, 300);
                any = true;
            } else if (intTotal > 0.0 && intRem >= 0.0) {
                double pct = (intRem <= intTotal + 0.01) ? (intRem * 100.0 / intTotal) : 100.0;
                applyWindow(out.hour, pct, intReset, 300);
                any = true;
            }

            // 7d weekly remaining: M Plan returns current_weekly_remaining_percent (0..100) directly
            double wkPct = readNum(m, "current_weekly_remaining_percent",
                                   readNum(m, "weekly_remains_percent", -1.0));
            double wkTotal = readNum(m, "current_weekly_total_count", -1.0);
            double wkRem = readNum(m, "current_weekly_usage_count", -1.0);
            int64_t wkRemSec = int64_t(readNum(m, "weekly_remains_time", -1.0));
            if (wkRemSec > 864000LL) wkRemSec /= 1000;
            int64_t wkReset = parseTimestampAny(m, "weekly_end_time", "weekly_reset_time");
            if (wkReset <= 0 && wkRemSec > 0) wkReset = now + wkRemSec;

            if (wkPct >= 0.0) {
                double pct = (wkPct <= 1.0001 && !m.contains("current_weekly_remaining_percent"))
                    ? wkPct * 100.0 : wkPct;
                applyWindow(out.week, pct, wkReset, 10080);
                any = true;
            } else if (wkTotal > 0.0 && wkRem >= 0.0) {
                double pct = (wkRem <= wkTotal + 0.01) ? (wkRem * 100.0 / wkTotal) : 100.0;
                applyWindow(out.week, pct, wkReset, 10080);
                any = true;
            }
        }
    }

    // Case 2: flat object (/backend/account/token_plan/remains_percent style)
    if (!any) {
        double p5 = readNum(*root, "five_hour_remains_percent", readNum(*root, "interval_remains_percent", readNum(*root, "remains_percent", -1.0)));
        double p7 = readNum(*root, "weekly_remains_percent", readNum(*root, "week_remains_percent", -1.0));
        int64_t r5 = parseTimestampAny(*root, "five_hour_reset_time", "interval_reset_time", "reset_time");
        int64_t r7 = parseTimestampAny(*root, "weekly_reset_time", "week_reset_time");
        if (p5 >= 0.0) {
            applyWindow(out.hour, p5 <= 1.0001 ? p5 * 100.0 : p5, r5, 300);
            any = true;
        }
        if (p7 >= 0.0) {
            applyWindow(out.week, p7 <= 1.0001 ? p7 * 100.0 : p7, r7, 10080);
            any = true;
        }
    }

    // If only 5h returned on older plan without weekly field, keep week empty gracefully
    if (any) {
        out.updatedAt = now;
        out.error.clear();
    }
    return any;
}

MiniMaxState readMiniMax(const std::string &apiKey, const std::string &region, std::atomic<bool> &stop) {
    MiniMaxState res;
    res.region = (region == "global") ? "global" : "cn";
    int64_t now = utcNow();

    std::string key = normalizeMiniMaxCredential(apiKey);
    if (key.empty()) {
        res.error = L"请在「MiniMax」设置页填入 M Plan API Key";
        return res;
    }
    res.accountKey = hashKey("mmx:" + res.region + ":" + key.substr(0, std::min<size_t>(16, key.size())));

    std::wstring host = (res.region == "global") ? L"api.minimax.io" : L"api.minimaxi.com";
    std::wstring bearerHdr = L"Authorization: Bearer " + wide(key) + L"\r\nAccept: application/json\r\n";

    static const wchar_t *kQuotaPaths[3] = {
        L"/v1/token_plan/remains",
        L"/v1/api/openplatform/coding_plan/remains",
        L"/backend/account/token_plan/remains_percent"
    };

    bool ok = false;
    DWORD lastStatus = 0;
    std::wstring lastErr;
    for (const wchar_t *p : kQuotaPaths) {
        if (stop) { res.error = L"已取消"; return res; }
        auto hr = mmxHttpGet(host, p, bearerHdr, stop);
        if (!hr.error.empty()) { lastErr = hr.error; continue; }
        lastStatus = hr.status;
        if (hr.status == 401 || hr.status == 403) {
            lastErr = L"M Plan API Key 无效或已过期";
            continue;
        }
        if (hr.status >= 200 && hr.status < 300) {
            auto parsed = json::parse(hr.body, nullptr, false);
            if (!parsed.is_discarded() && parseMiniMaxRemainsJson(parsed, res, now)) {
                ok = true;
                break;
            }
            if (parsed.is_object() && parsed.contains("base_resp") && parsed["base_resp"].is_object()) {
                int sc = parsed["base_resp"].value("status_code", 0);
                std::string sm = parsed["base_resp"].value("status_msg", "");
                if (sc == 1004 || sc == 2049) lastErr = L"API Key 鉴权失败（请确认站点为国内站/国际站）";
                else if (sc != 0 && !sm.empty()) lastErr = L"MiniMax 返回错误：" + wide(sm);
            }
        }
    }

    if (!ok) {
        res.error = !lastErr.empty() ? lastErr
                  : (lastStatus ? (L"MiniMax 接口响应无法解析（HTTP " + std::to_wstring(lastStatus) + L"）")
                                : L"读取 MiniMax 额度失败，请检查 API Key 与站点设置");
        return res;
    }

    return res;
}

MiniMaxState makeMockMiniMaxState(int64_t now) {
    MiniMaxState m;
    m.region = "cn";
    m.plan = "Go";
    m.accountKey = "mock_mmx";
    m.hour = WindowQuota{76.0, now + 9660, 300};
    m.week = WindowQuota{64.0, now + 4 * 86400 + 21600, 10080};
    m.updatedAt = now;
    m.error.clear();
    return m;
}

} // namespace aqb
