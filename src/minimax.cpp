#include "minimax.hpp"
#include <winhttp.h>
#include <wincred.h>

namespace aqb {

namespace {
constexpr wchar_t kMmxApiCredTarget[] = L"AIQuotaBar.MiniMax.ApiKey";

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

std::string minimaxApiKey() {
    return normalizeMiniMaxCredential(credReadUtf8(kMmxApiCredTarget));
}

bool saveMiniMaxApiKey(const std::string &key) {
    std::string cleaned = normalizeMiniMaxCredential(key);
    if (cleaned.empty()) return credDelete(kMmxApiCredTarget);
    return credWriteUtf8(kMmxApiCredTarget, L"minimax", cleaned);
}

bool parseMiniMaxRemainsJson(const json &j, MiniMaxState &out, int64_t now) {
    if (!j.is_object()) return false;
    // Always start from a clean slate: stale windows from a previous payload must never leak through.
    out.hour.reset();
    out.week.reset();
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
            // Values above 10,000,000 are milliseconds; smaller values (e.g. 500000) are already seconds.
            if (remTimeSec > 10000000LL) remTimeSec /= 1000;
            int64_t intReset = parseTimestampAny(m, "end_time", "reset_time", "interval_reset_time");
            // Fallback only when the server omits end_time: snap to the nearest 60s boundary
            // so the resetsAt value does not drift by a few seconds between polls.
            if (intReset <= 0 && remTimeSec > 0) intReset = ((now + remTimeSec + 30) / 60) * 60;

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
            if (wkRemSec > 10000000LL) wkRemSec /= 1000;
            int64_t wkReset = parseTimestampAny(m, "weekly_end_time", "weekly_reset_time");
            if (wkReset <= 0 && wkRemSec > 0) wkReset = ((now + wkRemSec + 30) / 60) * 60;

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

namespace {
// Remembers the quota endpoint that last answered successfully for each region so that
// subsequent polls try it first instead of walking all three paths again.
std::mutex &mmxEndpointMutex() {
    static std::mutex m;
    return m;
}

std::map<std::string, int> &mmxEndpointCache() {
    static std::map<std::string, int> cache;
    return cache;
}
} // namespace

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
    constexpr int kPathCount = 3;

    // Preferred endpoint first (cached per region), remaining ones as fallback.
    std::array<int, kPathCount> order{};
    {
        std::lock_guard<std::mutex> lk(mmxEndpointMutex());
        int preferred = -1;
        if (auto it = mmxEndpointCache().find(res.region); it != mmxEndpointCache().end())
            preferred = it->second;
        int n = 0;
        if (preferred >= 0 && preferred < kPathCount) order[size_t(n++)] = preferred;
        for (int i = 0; i < kPathCount; ++i)
            if (i != preferred) order[size_t(n++)] = i;
    }

    bool ok = false;
    int lastStatus = 0;
    std::wstring lastErr;
    for (int i = 0; i < kPathCount; ++i) {
        int pathIdx = order[size_t(i)];
        if (stop.load()) { res.error = L"已取消"; return res; }
        auto hr = httpGet(host, kQuotaPaths[pathIdx], bearerHdr, &stop);
        if (hr.cancelled || stop.load()) { res.error = L"已取消"; return res; }
        if (hr.truncated) {
            // Explicit failure: a partial body cannot be trusted for quota percentages.
            res.hour.reset();
            res.week.reset();
            res.error = L"MiniMax 响应过大（超过 2MB），已中止读取";
            return res;
        }
        if (!hr.error.empty()) { lastErr = L"连接 MiniMax 接口失败，请检查网络"; continue; }
        lastStatus = hr.status;
        if (hr.status == 401 || hr.status == 403) {
            // Short-circuit: the remaining endpoints share the same credential and would fail identically.
            res.hour.reset();
            res.week.reset();
            res.error = L"M Plan API Key 无效或已过期";
            return res;
        }
        if (hr.status == 429 || hr.status == 503) {
            lastErr = hr.retryAfterSec > 0
                ? (L"MiniMax 接口限流，请 " + std::to_wstring(hr.retryAfterSec) + L" 秒后重试")
                : L"MiniMax 接口限流或繁忙，请稍后重试";
            continue;
        }
        if (hr.status >= 200 && hr.status < 300) {
            auto parsed = json::parse(hr.body, nullptr, false);
            if (!parsed.is_discarded() && parseMiniMaxRemainsJson(parsed, res, now)) {
                ok = true;
                std::lock_guard<std::mutex> lk(mmxEndpointMutex());
                mmxEndpointCache()[res.region] = pathIdx;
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
        res.hour.reset();
        res.week.reset();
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
