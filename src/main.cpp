#include "app.hpp"
#include "settings_stats.hpp"
#include <iostream>

namespace aqb {

static void assertCheck(bool cond, const char *msg, int &failed) {
    if (!cond) {
        std::cerr << "[FAIL] " << msg << "\n";
        ++failed;
    } else {
        std::cout << "[PASS] " << msg << "\n";
    }
}

int runSelfTests(std::ostream &out) {
    int failed = 0;
    auto check = [&](bool cond, const char *msg) {
        if (!cond) { out << "[FAIL] " << msg << "\n"; ++failed; }
        else { out << "[PASS] " << msg << "\n"; }
    };
    (void)assertCheck;

    // 1. Test real agy usage --json parsing
    {
        json j = json::parse(R"({
            "status": "SUCCESS",
            "command": {
                "name": "usage",
                "data": {
                    "groups": [
                        {"name": "Gemini Models", "buckets": [
                            {"id": "gemini-weekly", "window": "weekly", "remaining_fraction": 0.8827, "reset_time": "2026-12-13T06:08:27Z"},
                            {"id": "gemini-5h", "window": "5h", "remaining_fraction": 0.5287, "reset_time": "2026-12-07T11:18:31Z"}
                        ]},
                        {"name": "Claude and GPT models", "buckets": [
                            {"id": "3p-weekly", "window": "weekly", "remaining_fraction": 1.0, "reset_time": "1970-01-01T00:00:00Z"},
                            {"id": "3p-5h", "window": "5h", "remaining_fraction": 0.62, "reset_time": "2026-12-07T11:18:31Z"}
                        ]}
                    ]
                }
            }
        })");
        AgyState a;
        bool ok = parseAgyUsageJson(j, a, 1796629000);
        check(ok && a.gemini5h && std::abs(a.gemini5h->remaining - 52.87) < 0.05, "AGY usage --json Gemini 5h parse");
        check(a.gemini7d && std::abs(a.gemini7d->remaining - 88.27) < 0.05, "AGY usage --json Gemini 7d parse");
        check(a.claude5h && std::abs(a.claude5h->remaining - 62.0) < 0.05, "AGY usage --json Claude 5h parse");
        check(a.claude7d && a.claude7d->resetsAt == 0, "AGY 1970 epoch reset_time treated as idle (0)");
    }

    // 2. Test real Codex account/rateLimits/read + rateLimitResetCredits nearest expiresAt
    {
        json j = json::parse(R"({
            "rateLimits": {
                "limitId": "codex",
                "primary": {"usedPercent": 5, "windowDurationMins": 300, "resetsAt": 1796641523},
                "secondary": {"usedPercent": 10, "windowDurationMins": 10080, "resetsAt": 1796893578},
                "planType": "plus"
            },
            "rateLimitResetCredits": {
                "availableCount": 2,
                "credits": [
                    {"status": "available", "expiresAt": 1798263159},
                    {"status": "available", "expiresAt": 1797109034},
                    {"status": "redeemed", "expiresAt": 1790000000}
                ]
            },
            "accountId": "acct-123"
        })");
        CodexState c;
        bool ok = parseCodexRateLimits(j, c, 1796629000);
        check(ok && c.hour && c.hour->remaining == 95.0 && c.week && c.week->remaining == 90.0, "Codex 5h/7d remaining parse");
        check(c.resetCards.availableCount == 2 && c.resetCards.nearestExpiresAt == 1797109034, "Codex reset cards count & nearest available expiresAt");
    }

    // 3. Test Minimum-1-Active Guard
    {
        Settings s;
        s.agyEnabled = true; s.cdxEnabled = false; s.dshEnabled = false;
        check(!s.canToggleOff(BarKind::Agy), "Minimum-1-active guard blocks turning off last active bar");
        s.cdxEnabled = true;
        check(s.canToggleOff(BarKind::Agy), "Can turn off AGY when CDX is also active");
    }

    // 4. Test NotificationEngine: independent Gemini/Claude/Codex notifications + low quota + reset card gain/tomorrow/1h + account switch silent baseline
    {
        NotificationEngine ne;
        Settings s;
        int64_t t0 = 1796629000;
        AgyState a1;
        a1.accountKey = "accA"; a1.updatedAt = t0; a1.error.clear();
        a1.gemini5h = WindowQuota{40.0, t0 + 7200, 300};
        a1.claude5h = WindowQuota{50.0, t0 + 7200, 300};
        a1.gemini7d = WindowQuota{15.0, t0 + 86400 * 3, 10080};
        auto ev0 = ne.observeAgy(a1, s, t0);
        check(ev0.empty(), "Startup baseline emits zero notifications");

        // Drop Gemini 5h to 18% (<=20%) and Gemini 7d to 9% (<=10%)
        AgyState a2 = a1;
        a2.gemini5h->remaining = 18.0;
        a2.gemini7d->remaining = 9.0;
        auto ev1 = ne.observeAgy(a2, s, t0 + 60);
        check(ev1.size() == 2, "Gemini 5h<=20% and 7d<=10% each emit separate notification");

        // Further drop to 16% / 8% in same cycle -> NO duplicate!
        a2.gemini5h->remaining = 16.0;
        a2.gemini7d->remaining = 8.0;
        auto ev2 = ne.observeAgy(a2, s, t0 + 120);
        check(ev2.empty(), "Same-cycle deduplication prevents repeated low-quota spam");

        // Both Gemini 5h & Claude 5h reset at same time -> strictly 2 separate notifications (never mixed!)
        AgyState a3 = a2;
        a3.gemini5h = WindowQuota{100.0, t0 + 25200, 300};
        a3.claude5h = WindowQuota{100.0, t0 + 25200, 300};
        auto ev3 = ne.observeAgy(a3, s, t0 + 7300);
        check(ev3.size() == 2, "Gemini and Claude 5h resets emit 2 strictly independent notifications");

        // Account switch from accA (10%) to accB (100%) -> ZERO false reset notifications!
        AgyState a4 = a3;
        a4.accountKey = "accB";
        a4.gemini5h = WindowQuota{100.0, t0 + 99999, 300};
        auto ev4 = ne.observeAgy(a4, s, t0 + 7400);
        check(ev4.empty(), "Account switch silently re-baselines with zero false alarms");

        // Codex Reset Card hourly gain (+1) + tomorrow (1 calendar day) + 1h expiry
        CodexState c1;
        c1.accountKey = "cdxA"; c1.updatedAt = t0; c1.error.clear();
        c1.hour = WindowQuota{80.0, t0 + 3600, 300};
        c1.resetCards = {1, t0 + 86400 * 5, true};
        check(ne.observeCodex(c1, s, t0).empty(), "Codex baseline silent");

        // Real-time +1 new reset card (30s later!) + nearest expires tomorrow (calendar day diff == 1)
        CodexState c2 = c1;
        c2.resetCards = {2, t0 + 30 + 86400, true};
        auto ce1 = ne.observeCodex(c2, s, t0 + 30);
        check(ce1.size() == 2, "Codex real-time +1 card gain & tomorrow expiry both fire immediately");

        // 45 minutes before expiry -> 1h urgent alert!
        CodexState c3 = c2;
        int64_t expTs = c2.resetCards.nearestExpiresAt;
        auto ce2 = ne.observeCodex(c3, s, expTs - 2700);
        check(ce2.size() == 1 && ce2[0].tag == "codex_card_1h", "Codex reset card 1-hour urgent alert fires");
    }

    // 5. Test UIA taskbar widget non-overlapping layout for 3 split widgets
    {
        RECT lane{0, 0, 1920, 48};
        std::vector<RECT> occupied{{0, 0, 120, 48}, {720, 0, 1200, 48}, {1720, 0, 1920, 48}};
        auto res = arrangeTaskbarWidgets(lane, {160, 160, 120}, {130, 130, 130}, occupied, 8);
        check(res.size() == 3 && res[0] && res[1] && res[2], "3 split widgets all placed cleanly without overlapping icons");
    }

    // 6. Test Xiaomi MiMo official Financial OpenAPI parsers (balance + usage/daily + billing/daily)
    {
        MiMoState ms;
        int64_t now = 1796630400; // 2026-12-07 UTC
        json bj = json::parse(R"({
            "object": "balance",
            "is_available": true,
            "balance_infos": [
                {"currency": "CNY", "cash_balance": "80.50", "gift_balance": "20.00", "total_available": "100.50"}
            ]
        })");
        parseMiMoBalanceJson(ms, bj);
        check(ms.isAvailable && ms.currency == "CNY" && ms.totalAvailable && *ms.totalAvailable == int64_t(100.50 * MoneyScale),
              "MiMo /v1/platform/balance parse");

        json dj = json::parse(R"({
            "object": "list",
            "data": [
                {"date": "2026-12-07", "currency": "CNY", "original_amount": "1.00", "discount_amount": "0.15", "gift_amount": "0.20", "final_paid_amount": "0.65"}
            ]
        })");
        parseMiMoBillingDailyJson(ms, dj, now);
        check(ms.daily7.size() == 7 && ms.daily7.back().consumed == int64_t(0.85 * MoneyScale),
              "MiMo /v1/platform/billing/daily 7-day bar chart parse");

        json uj = json::parse(R"({
            "object": "list",
            "data": [
                {"date": "2026-12-07", "resource_type": "model", "name": "mimo-v2.6-pro", "currency": "CNY", "consumed_amount": "0.720000", "request_count": 86, "input_cache_hit_amount": "0.080000", "input_cache_miss_amount": "0.640000"},
                {"date": "2026-12-07", "resource_type": "model", "name": "mimo-v2.6-flash", "currency": "CNY", "consumed_amount": "0.130000", "request_count": 54, "input_cache_hit_amount": "0.020000", "input_cache_miss_amount": "0.110000"}
            ]
        })");
        parseMiMoUsageDailyJson(ms, uj, "2026-12-07");
        check(ms.todayCost && *ms.todayCost == int64_t(0.85 * MoneyScale) && ms.models.size() == 2 &&
              ms.models[0].name == "mimo-v2.6-pro" && ms.modelsByDay[6].size() == 2,
              "MiMo /v1/platform/usage/daily 7-day & per-day parse");
    }

    // 7. Test Antigravity transcript.jsonl & Codex sessions/*.jsonl local token parsers + quota delta tracking
    {
        std::istringstream agyIn(
            "{\"step_index\":1,\"type\":\"USER_INPUT\",\"created_at\":\"2026-12-07T06:00:00Z\"}\n"
            "{\"step_index\":2,\"type\":\"PLANNER_RESPONSE\",\"created_at\":\"2026-12-07T06:18:52Z\",\"model\":\"gemini-4-neon-high\",\"input_tokens\":10000,\"cache_read_tokens\":50000,\"output_tokens\":500}\n"
            "{\"step_index\":3,\"type\":\"PLANNER_RESPONSE\",\"created_at\":\"2026-12-07T06:20:00Z\",\"model\":\"claude-opus-5.5\",\"input_tokens\":2000,\"cache_read_tokens\":8000,\"output_tokens\":400}\n"
        );
        std::map<std::string, LocalUsageTracker::CachedDayModel> agyMap;
        parseAgyTranscriptStream(agyIn, agyMap);
        std::string dk = localDateKey(parseIsoUtc("2026-12-07T06:18:52Z"));
        auto &dm = agyMap[dk].byModel;
        check(dm.count("gemini-4-neon-high") && dm["gemini-4-neon-high"].total == 60500 && !dm["gemini-4-neon-high"].isClaudeGroup,
              "Antigravity transcript.jsonl Gemini token parse");
        check(dm.count("claude-opus-5.5") && dm["claude-opus-5.5"].total == 10400 && dm["claude-opus-5.5"].isClaudeGroup,
              "Antigravity transcript.jsonl Claude group classification");

        std::istringstream cdxIn(
            "{\"timestamp\":\"2026-12-06T08:00:00.000Z\",\"type\":\"session_meta\",\"payload\":{\"model\":\"gpt-6.1-terra\"}}\n"
            "{\"timestamp\":\"2026-12-06T08:05:00.000Z\",\"type\":\"event_msg\",\"payload\":{\"type\":\"token_count\",\"info\":{\"total_token_usage\":{\"input_tokens\":100000,\"cached_input_tokens\":80000,\"output_tokens\":2000,\"total_tokens\":102000}}}}\n"
            "{\"timestamp\":\"2026-12-06T08:05:01.000Z\",\"type\":\"event_msg\",\"payload\":{\"type\":\"token_count\",\"info\":{\"total_token_usage\":{\"input_tokens\":100000,\"cached_input_tokens\":80000,\"output_tokens\":2000,\"total_tokens\":102000}}}}\n"
            "{\"timestamp\":\"2026-12-07T09:00:00.000Z\",\"type\":\"turn_context\",\"payload\":{\"model\":\"codex-auto-review\"}}\n"
            "{\"timestamp\":\"2026-12-07T09:05:00.000Z\",\"type\":\"event_msg\",\"payload\":{\"type\":\"token_count\",\"info\":{\"total_token_usage\":{\"input_tokens\":150000,\"cached_input_tokens\":120000,\"output_tokens\":3500,\"total_tokens\":153500}}}}\n"
        );
        std::map<std::string, LocalUsageTracker::CachedDayModel> cdxMap;
        parseCodexSessionStream(cdxIn, cdxMap);
        std::string dk6 = localDateKey(parseIsoUtc("2026-12-06T08:05:00Z"));
        std::string dk7 = localDateKey(parseIsoUtc("2026-12-07T09:05:00Z"));
        check(cdxMap[dk6].byModel.count("gpt-6.1-terra") &&
              cdxMap[dk6].byModel["gpt-6.1-terra"].freshInput == 20000 &&
              cdxMap[dk6].byModel["gpt-6.1-terra"].cacheRead == 80000 &&
              cdxMap[dk6].byModel["gpt-6.1-terra"].total == 102000,
              "Codex JSONL dedup + cached subset math (fresh = input - cached)");
        check(cdxMap[dk7].byModel.count("codex-auto-review") &&
              cdxMap[dk7].byModel["codex-auto-review"].total == 51500,
              "Codex JSONL cross-day delta & dynamic model switch attribution");

        LocalUsageTracker tr;
        int64_t t0 = 1796630400;
        AgyState a1; a1.accountKey = "acc1"; a1.updatedAt = t0; a1.error.clear();
        a1.gemini7d = WindowQuota{90.0, t0 + 86400, 10080};
        a1.claude7d = WindowQuota{100.0, 0, 10080};
        tr.observeAgy(a1, t0, false);
        AgyState a2 = a1; a2.gemini7d->remaining = 76.0; a2.claude7d->remaining = 94.0;
        tr.observeAgy(a2, t0 + 60, false);
        // Simulate +/-0.5% server jitter bounce (76.0 -> 76.5 -> 76.0) -> must NOT double-count!
        AgyState aJitterUp = a2; aJitterUp.gemini7d->remaining = 76.5;
        tr.observeAgy(aJitterUp, t0 + 90, false);
        tr.observeAgy(a2, t0 + 110, false);
        // Reset back to 100% must NOT add negative or fake usage
        AgyState a3 = a2; a3.gemini7d->remaining = 100.0;
        tr.observeAgy(a3, t0 + 120, false);
        auto rec = tr.dailyQuota[localDateKey(t0)];
        check(std::abs(rec.agyGem7d - 14.0) < 0.01 && std::abs(rec.agyCla7d - 6.0) < 0.01,
              "LocalUsageTracker low-water mark ignores +/-0.5% jitter and reset back to 100%");

        Settings s0;
        check(s0.agyShowStats && s0.cdxShowStats, "AGY & Codex flyout stats default ON");
        s0.agyShowStats = false; s0.agyStatsMetric = "pct";
        s0.cdxShowStats = false; s0.cdxStatsMetric = "pct";
        auto s1 = Settings::fromJson(s0.toJson());
        check(!s1.agyShowStats && s1.agyStatsMetric == "pct" && !s1.cdxShowStats && s1.cdxStatsMetric == "pct",
              "Settings round-trip for AGY/CDX stats toggle and metric");
    }

    // 8. Test DeepSeek 30-day reader with mock transport
    {
        int64_t now = 1796630400; // 2026-12-07 UTC
        int64_t day = beijingDay(now);
        std::atomic<bool> stop{false};
        auto mockTr = [&](const std::wstring &, const std::wstring &path, const std::string &, std::atomic<bool> &) -> json {
            if (path.find(L"/cost") != std::wstring::npos) {
                return json{{"code", 0}, {"data", {{"biz_code", 0}, {"biz_data", {{"data", {{
                    {"currency", "CNY"},
                    {"series", {{
                        {"model", "deepseek-v4-pro"},
                        {"buckets", {{{"time", day - 20 * 86400}, {"cost", "1.25"}}, {{"time", day}, {"cost", "0.50"}}}}
                    }}}
                }}}}}}}};
            }
            return json::parse(
                "{\"code\":0,\"data\":{\"biz_code\":0,\"biz_data\":{\"series\":[{\"model\":\"deepseek-v4-pro\","
                "\"buckets\":[{\"time\":" + std::to_string(day) +
                ",\"usage\":{\"PROMPT_CACHE_HIT_TOKEN\":1000,\"PROMPT_CACHE_MISS_TOKEN\":200,\"RESPONSE_TOKEN\":300,\"REQUEST\":5}}]}]}}}"
            );
        };
        auto d30 = readDeepSeek30Days("valid-user-token-xyz", stop, mockTr, now);
        check(d30.error.empty() && d30.days.size() == 30 &&
              d30.days[9].consumed == int64_t(1.25 * MoneyScale) &&
              d30.days[29].consumed == int64_t(0.50 * MoneyScale) &&
              d30.modelsByDay[29].size() == 1 && d30.modelsByDay[29][0].requests == 5,
              "DeepSeek 30-day API parser & per-day model breakdown");
    }

    // 9. Test Codex historical JSONL rate_limits timeline + quota-history.json idempotent backfill
    {
        std::istringstream rlIn(
            "{\"timestamp\":\"2026-12-06T08:00:00Z\",\"type\":\"event_msg\",\"payload\":{\"type\":\"token_count\",\"rate_limits\":{\"limit_id\":\"codex\",\"primary\":{\"used_percent\":10.0,\"resets_at\":1796560000},\"secondary\":{\"used_percent\":4.0,\"resets_at\":1796893578}}}}\n"
            "{\"timestamp\":\"2026-12-06T10:00:00Z\",\"type\":\"event_msg\",\"payload\":{\"type\":\"token_count\",\"rate_limits\":{\"limit_id\":\"codex\",\"primary\":{\"used_percent\":25.0,\"resets_at\":1796560000},\"secondary\":{\"used_percent\":9.0,\"resets_at\":1796893578}}}}\n"
            "{\"timestamp\":\"2026-12-07T09:00:00Z\",\"type\":\"event_msg\",\"payload\":{\"type\":\"token_count\",\"rate_limits\":{\"limit_id\":\"codex\",\"primary\":{\"used_percent\":5.0,\"resets_at\":1796668899},\"secondary\":{\"used_percent\":12.0,\"resets_at\":1796893578}}}}\n"
        );
        std::map<std::string, LocalUsageTracker::CachedDayModel> dummy;
        std::vector<LocalUsageTracker::RateLimitSample> samples;
        parseCodexSessionStream(rlIn, dummy, &samples);
        std::map<std::string, double> q7, q5;
        computeCodexQuotaByDate(samples, q7, q5);
        std::string dk6 = localDateKey(parseIsoUtc("2026-12-06T10:00:00Z"));
        std::string dk7 = localDateKey(parseIsoUtc("2026-12-07T09:00:00Z"));
        check(samples.size() == 3 && std::abs(q7[dk6] - 5.0) < 0.01 && std::abs(q7[dk7] - 3.0) < 0.01 &&
              std::abs(q5[dk7] - 5.0) < 0.01,
              "Codex JSONL rate_limits timeline computes multi-day 7d & reset-aware 5h deltas");

        fs::path tmpHist = fs::temp_directory_path() / L"aqb_test_quota_hist.json";
        {
            std::ofstream fout(tmpHist, std::ios::trunc);
            fout << "{\"version\":1,\"series\":{\"gemini_7d\":{\"points\":[[1796630400,100.0],[1796634000,64.2],[1796637600,100.0]]}}}";
        }
        LocalUsageTracker tr;
        tr.backfillFromQuotaHistory(tmpHist, false);
        tr.backfillFromQuotaHistory(tmpHist, false); // idempotent second call must not double-count
        std::error_code ec;
        fs::remove(tmpHist, ec);
        std::string dk = localDateKey(1796634000);
        check(std::abs(tr.dailyQuota[dk].agyGem7d - 35.8) < 0.05,
              "quota-history.json backfill is accurate and idempotent");
    }

    // 10. Test DeepSeek & MiMo customizable low-balance Win11 alerts + anti-spam + recharge reset + v1.4 version
    {
        Settings s;
        check(std::wstring(AppVersion) == L"1.4" && s.notifyDshLowBalance && s.notifyMimoLowBalance &&
              std::abs(s.notifyDshLowThreshold - 5.0) < 0.001 && std::abs(s.notifyMimoLowThreshold - 5.0) < 0.001,
              "AppVersion is v1.4 and DS/MiMo balance alerts default to 5.0 RMB");
        s.dshEnabled = true; s.mimoEnabled = true;
        s.notifyDshLowThreshold = 10.0; s.notifyMimoLowThreshold = 5.0;
        auto sRt = Settings::fromJson(s.toJson());
        check(std::abs(sRt.notifyDshLowThreshold - 10.0) < 0.001 && std::abs(sRt.notifyMimoLowThreshold - 5.0) < 0.001,
              "Settings round-trip for custom DS/MiMo balance thresholds");

        NotificationEngine ne;
        int64_t t0 = 1796630400;
        DeepSeekState ds;
        ds.day = beijingDay(t0); ds.balanceAt = ds.costAt = t0; ds.balanceError.clear();
        ds.balances = {{"CNY", int64_t(12.0 * MoneyScale)}}; ds.costs = {{"CNY", int64_t(0.5 * MoneyScale)}};
        check(ne.observeDeepSeek(ds, s, t0).empty(), "DeepSeek above 10 RMB threshold emits no alert");

        // Drop to 8.50 (<= 10.0) -> fires once
        ds.balances[0].total = int64_t(8.5 * MoneyScale);
        auto e1 = ne.observeDeepSeek(ds, s, t0 + 60);
        check(e1.size() == 1 && e1[0].tag == "dsh_balance_low" && e1[0].icon == ToastIconKind::DeepSeek,
              "DeepSeek drop below custom 10 RMB fires branded low-balance alert");

        // Drop further to 4.00 -> anti-spam suppresses duplicate
        ds.balances[0].total = int64_t(4.0 * MoneyScale);
        check(ne.observeDeepSeek(ds, s, t0 + 120).empty(), "DeepSeek repeated low balance stays silent until recharge");

        // Drop to 0.00 -> urgent exhausted alert fires once
        ds.balances[0].total = 0;
        auto eZero = ne.observeDeepSeek(ds, s, t0 + 180);
        check(eZero.size() == 1 && eZero[0].tag == "dsh_balance_zero" && eZero[0].urgent,
              "DeepSeek 0.00 balance fires urgent exhausted alert");

        // Recharge to 20.00 then drop back to 9.00 -> re-arms and fires again
        ds.balances[0].total = int64_t(20.0 * MoneyScale);
        check(ne.observeDeepSeek(ds, s, t0 + 240).empty(), "DeepSeek recharge resets alert lock silently");
        ds.balances[0].total = int64_t(9.0 * MoneyScale);
        check(ne.observeDeepSeek(ds, s, t0 + 300).size() == 1, "DeepSeek re-armed alert fires after recharge");

        // MiMo balance below 5.00
        MiMoState mm;
        mm.balanceAt = t0; mm.balanceError.clear(); mm.currency = "CNY";
        mm.totalAvailable = int64_t(4.2 * MoneyScale);
        mm.cashBalance = int64_t(2.2 * MoneyScale);
        mm.giftBalance = int64_t(2.0 * MoneyScale);
        mm.todayCost = int64_t(0.05 * MoneyScale);
        auto em = ne.observeMiMo(mm, s, t0);
        check(em.size() == 1 && em[0].tag == "mimo_balance_low" && em[0].icon == ToastIconKind::MiMo,
              "MiMo balance below 5 RMB fires branded low-balance alert");
        check(ne.observeMiMo(mm, s, t0 + 60).empty(), "MiMo anti-spam suppresses duplicate alert");
        s.mimoEnabled = false;
        mm.totalAvailable = 0;
        check(ne.observeMiMo(mm, s, t0 + 120).empty(), "MiMo disabled bar suppresses balance alerts");
    }

    // 10. Custom AGY/Codex low-quota thresholds + Do Not Disturb + Module Order
    {
        Settings s;
        s.moduleOrder = {"mimo", "dsh", "invalid", "mimo", "agy"};
        s.sanitizeModuleOrder();
        check(s.moduleOrder.size() == 5 && s.moduleOrder[0] == "mimo" && s.moduleOrder[1] == "dsh" &&
              s.moduleOrder[2] == "agy" && s.moduleOrder[3] == "cdx" && s.moduleOrder[4] == "mmx",
              "moduleOrder sanitizes duplicates/invalid and appends missing modules");

        s.agyEnabled = true; s.cdxEnabled = false; s.dshEnabled = true; s.mimoEnabled = true;
        auto ord = s.orderedActiveBars();
        check(ord.size() == 3 && ord[0] == BarKind::MiMo && ord[1] == BarKind::DeepSeek && ord[2] == BarKind::Agy,
              "orderedActiveBars respects custom order and skips disabled modules");

        // Custom AGY 5h threshold = 35%
        NotificationEngine ne;
        s.notifyEnabled = true;
        s.notifyAgyLow5h = true; s.notifyAgyLow5hThreshold = 35;
        int64_t t0 = 1796630400;
        AgyState a;
        a.updatedAt = t0; a.error.clear(); a.accountKey = "acc1";
        a.gemini5h = WindowQuota{40.0, t0 + 7200, 300};
        check(ne.observeAgy(a, s, t0).empty(), "AGY baseline at 40% emits no alert");
        a.gemini5h->remaining = 32.0;
        auto ev = ne.observeAgy(a, s, t0 + 60);
        check(ev.size() == 1 && ev[0].tag == "agy_gem_5h_low",
              "AGY drop below custom 35% threshold fires low-quota alert");

        // Do Not Disturb (fullscreen + overnight quiet hours + ¥0.00 bypass)
        s.notifyMuteFullscreen = true;
        s.notifyQuietEnabled = true;
        s.notifyQuietStartHour = 23;
        s.notifyQuietEndHour = 8;
        s.notifyQuietAllowZero = true;
        check(isNotificationMuted(s, true, false, 14), "DND mutes normal alerts during fullscreen");
        check(!isNotificationMuted(s, true, true, 14), "DND allows ¥0.00 alert when bypass is enabled");
        check(isNotificationMuted(s, false, false, 23), "DND mutes at 23:00 (start of overnight quiet hours)");
        check(isNotificationMuted(s, false, false, 3), "DND mutes at 03:00 (inside overnight quiet hours)");
        check(!isNotificationMuted(s, false, false, 8), "DND unmutes at 08:00 (end of overnight quiet hours)");
        check(!isNotificationMuted(s, false, true, 2), "DND allows ¥0.00 alert during quiet hours when bypass is enabled");
        s.notifyQuietAllowZero = false;
        check(isNotificationMuted(s, false, true, 2), "DND mutes ¥0.00 alert during quiet hours when bypass is disabled");
    }

    // 11. MiniMax (M Plan) remains parser, reset cards parser, watermark stats & notifications
    {
        int64_t t0 = 1796630400;
        json rj = json::parse(R"({
            "plan_name": "Max",
            "model_remains": [
                {
                    "model_name": "MiniMax-M2.7",
                    "current_interval_total_count": 1000,
                    "current_interval_usage_count": 680,
                    "remains_time": 7200000,
                    "current_weekly_total_count": 10000,
                    "current_weekly_usage_count": 8200,
                    "weekly_remains_time": 259200000
                }
            ]
        })");
        MiniMaxState ms;
        bool ok = parseMiniMaxRemainsJson(rj, ms, t0);
        check(ok && ms.hour && std::abs(ms.hour->remaining - 68.0) < 0.05 &&
              ms.week && std::abs(ms.week->remaining - 82.0) < 0.05 &&
              ms.plan == "Max",
              "MiniMax remains JSON 5h/7d remaining & plan parse");

        LocalUsageTracker tr;
        ms.accountKey = "mmxA"; ms.updatedAt = t0; ms.error.clear();
        tr.observeMiniMax(ms, t0, false);
        MiniMaxState ms2 = ms;
        ms2.hour->remaining = 54.0;
        ms2.week->remaining = 75.0;
        tr.observeMiniMax(ms2, t0 + 120, false);
        auto mRec = tr.dailyQuota[localDateKey(t0)];
        check(std::abs(mRec.mmx5h - 14.0) < 0.05 && std::abs(mRec.mmx7d - 7.0) < 0.05,
              "LocalUsageTracker tracks MiniMax 5h and 7d quota consumption");

        NotificationEngine ne;
        Settings s;
        s.mmxEnabled = true;
        s.notifyEnabled = true;
        s.notifyMmxLow5h = true; s.notifyMmxLow5hThreshold = 20;
        check(ne.observeMiniMax(ms, s, t0).empty(), "MiniMax baseline emits zero notifications");

        MiniMaxState msLow = ms;
        msLow.hour->remaining = 18.0;
        auto me1 = ne.observeMiniMax(msLow, s, t0 + 30);
        check(me1.size() == 1 && me1[0].icon == ToastIconKind::MiniMax,
              "MiniMax low 5h emits branded notification");

        // Live M Plan percent-only format (total_count == 0, remaining_percent == 99)
        json mpj = json::parse(R"({
            "model_remains": [{
                "end_time": 1796997603538,
                "remains_time": 15183309,
                "current_interval_total_count": 0,
                "current_interval_usage_count": 0,
                "model_name": "general",
                "current_weekly_total_count": 0,
                "current_weekly_usage_count": 0,
                "weekly_end_time": 1797584403538,
                "weekly_remains_time": 601983309,
                "current_interval_remaining_percent": 99,
                "current_weekly_remaining_percent": 99
            }],
            "base_resp": {"status_code": 0, "status_msg": "success"}
        })");
        MiniMaxState mp;
        bool okMp = parseMiniMaxRemainsJson(mpj, mp, t0);
        check(okMp && mp.hour && std::abs(mp.hour->remaining - 99.0) < 0.05 &&
              mp.week && std::abs(mp.week->remaining - 99.0) < 0.05 &&
              mp.hour->resetsAt == 1796997603 && mp.week->resetsAt == 1797584403,
              "MiniMax M Plan current_interval_remaining_percent & weekly_remaining_percent parse");

        // Legacy 4-module config migration places mmx 3rd (right after cdx)
        json legacyJ = json{{"moduleOrder", {"agy", "cdx", "dsh", "mimo"}}};
        auto migrated = Settings::fromJson(legacyJ);
        check(migrated.moduleOrder.size() == 5 && migrated.moduleOrder[2] == "mmx",
              "Legacy 4-module moduleOrder migrates MiniMax to 3rd position (after Codex)");

        // P0: MiniMax remains_time fallback stability (60s bucketing) + ms/s threshold + no false reset toast
        json driftJ1 = json::parse(R"({
            "model_remains": [{
                "model_name": "general",
                "remains_time": 12000,
                "current_interval_remaining_percent": 75,
                "weekly_remains_time": 400000,
                "current_weekly_remaining_percent": 82
            }],
            "base_resp": {"status_code": 0}
        })");
        json driftJ2 = json::parse(R"({
            "model_remains": [{
                "model_name": "general",
                "remains_time": 11983,
                "current_interval_remaining_percent": 75,
                "weekly_remains_time": 399983,
                "current_weekly_remaining_percent": 82
            }],
            "base_resp": {"status_code": 0}
        })");
        MiniMaxState d1, d2;
        bool okD1 = parseMiniMaxRemainsJson(driftJ1, d1, 1796990000);
        bool okD2 = parseMiniMaxRemainsJson(driftJ2, d2, 1796990017);
        check(okD1 && okD2 && d1.hour && d2.hour && d1.hour->resetsAt == d2.hour->resetsAt &&
              d1.week && d2.week && d1.week->resetsAt == d2.week->resetsAt,
              "MiniMax remains_time fallback buckets resetsAt stably across polls");

        // P0: isQuotaCycleReset guards against small resetsAt drift while detecting real rollover
        check(!isQuotaCycleReset(1796990000, 1796990600, 75.0, 74.0, 300) &&
              isQuotaCycleReset(1796990000, 1797008000, 40.0, 100.0, 300),
              "isQuotaCycleReset ignores small drift and detects real 5h rollover");

        // P0: NotificationEngine does not spam reset toast on small MiniMax resetsAt drift
        {
            NotificationEngine ne;
            Settings ns;
            ns.notifyMmxReset = true;
            ns.notifyMmxLow5h = false;
            ns.notifyMmxLow7d = false;
            d1.error.clear();
            d1.updatedAt = 1796990000;
            d1.accountKey = "mmx_drift_test";
            auto t1 = ne.observeMiniMax(d1, ns);
            MiniMaxState dDrift = d1;
            dDrift.hour->resetsAt += 600; // +10 min drift (< half of 5h window)
            auto t2 = ne.observeMiniMax(dDrift, ns);
            check(t1.empty() && t2.empty(),
                  "NotificationEngine suppresses false MiniMax reset toast on small resetsAt drift");
        }

        // P1: atomicWriteUtf8File round-trip and overwrite
        {
            auto tmpTest = fs::temp_directory_path() / L"aqb_atomic_selftest.json";
            bool w1 = atomicWriteUtf8File(tmpTest, "{\"v\":1}");
            bool w2 = atomicWriteUtf8File(tmpTest, "{\"v\":2}");
            std::ifstream in(tmpTest, std::ios::binary);
            std::string got((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
            in.close();
            std::error_code ec;
            fs::remove(tmpTest, ec);
            check(w1 && w2 && got == "{\"v\":2}",
                  "atomicWriteUtf8File writes and overwrites atomically");
        }
    }

    // 12. P3: MiniMax fixed-sample resetsAt stability & cycle deduplication
    {
        int64_t now = 1796980000;
        json fixedEndJ = json::parse(R"({
            "model_remains": [{
                "model_name": "general",
                "end_time": 1796998000000,
                "weekly_end_time": 1797584800000,
                "current_interval_remaining_percent": 65,
                "current_weekly_remaining_percent": 80
            }],
            "base_resp": {"status_code": 0}
        })");
        MiniMaxState p1, p2, p3;
        bool b1 = parseMiniMaxRemainsJson(fixedEndJ, p1, now);
        bool b2 = parseMiniMaxRemainsJson(fixedEndJ, p2, now + 30);
        bool b3 = parseMiniMaxRemainsJson(fixedEndJ, p3, now + 60);
        check(b1 && b2 && b3 && p1.hour && p2.hour && p3.hour &&
              p1.hour->resetsAt == 1796998000 && p2.hour->resetsAt == 1796998000 && p3.hour->resetsAt == 1796998000 &&
              p1.week && p2.week && p3.week && p1.week->resetsAt == 1797584800 && p3.week->resetsAt == 1797584800,
              "MiniMax explicit end_time/weekly_end_time resetsAt stays identical across polls");

        // Fallback remains_time across 0s, +30s, +60s
        auto makeRemainsJ = [](int64_t remSec5h, int64_t remSec7d, int pct5h) {
            return json{
                {"model_remains", {{
                    {"model_name", "general"},
                    {"remains_time", remSec5h * 1000},
                    {"weekly_remains_time", remSec7d * 1000},
                    {"current_interval_remaining_percent", pct5h},
                    {"current_weekly_remaining_percent", 80}
                }}},
                {"base_resp", {{"status_code", 0}}}
            };
        };
        MiniMaxState f1, f2, f3;
        parseMiniMaxRemainsJson(makeRemainsJ(18000, 604800, 15), f1, now);
        parseMiniMaxRemainsJson(makeRemainsJ(17970, 604770, 15), f2, now + 30);
        parseMiniMaxRemainsJson(makeRemainsJ(17940, 604740, 12), f3, now + 60);
        check(f1.hour && f2.hour && f3.hour &&
              std::abs(f2.hour->resetsAt - f1.hour->resetsAt) <= 60 &&
              std::abs(f3.hour->resetsAt - f1.hour->resetsAt) <= 60,
              "MiniMax remains_time fallback stays within <= 60s drift across polls");

        // QuotaHistory + NotificationEngine jitter resilience & same-cycle dedup + real rollover
        QuotaHistory qh;
        f1.accountKey = "mmx_p3"; f1.updatedAt = now; f1.error.clear();
        qh.observeMiniMax(f1, now);
        MiniMaxState fJitter = f1;
        fJitter.updatedAt = now + 120;
        fJitter.hour->resetsAt += 90; // +90s jitter, remaining still 15%
        qh.observeMiniMax(fJitter, now + 120);
        const HistorySeries *hist = qh.find("mmx_5h");
        check(hist != nullptr && hist->points.size() >= 2 && hist->points.front().t == now,
              "QuotaHistory does not wipe MiniMax series on +-90s resetsAt jitter");

        NotificationEngine ne;
        Settings ns;
        ns.mmxEnabled = true; ns.notifyEnabled = true;
        ns.notifyMmxReset = true;
        ns.notifyMmxLow5h = true; ns.notifyMmxLow5hThreshold = 20;
        ns.notifyMmxLow7d = false;
        MiniMaxState baseOk = f1;
        baseOk.hour->remaining = 50.0;
        check(ne.observeMiniMax(baseOk, ns, now).empty(), "MiniMax P3 baseline emits 0 toasts");

        MiniMaxState low1 = baseOk; low1.hour->remaining = 15.0; low1.updatedAt = now + 30;
        auto tl1 = ne.observeMiniMax(low1, ns, now + 30);
        MiniMaxState low2 = low1; low2.hour->remaining = 12.0; low2.hour->resetsAt += 90; low2.updatedAt = now + 60;
        auto tl2 = ne.observeMiniMax(low2, ns, now + 60);
        check(tl1.size() == 1 && tl2.empty(),
              "MiniMax low-quota alert fires once per cycle and ignores +-90s jitter");

        MiniMaxState rolled = low2;
        rolled.hour->remaining = 100.0;
        rolled.hour->resetsAt = baseOk.hour->resetsAt + 18000;
        rolled.updatedAt = now + 18000;
        auto tr1 = ne.observeMiniMax(rolled, ns, now + 18000);
        auto tr2 = ne.observeMiniMax(rolled, ns, now + 18030);
        check(tr1.size() == 1 && tr2.empty(),
              "MiniMax true cross-cycle reset emits exactly 1 toast and deduplicates next poll");
    }

    // 13. P3: MiMo 7d vs 30d same-day usage + billing consistency
    {
        const std::string today = "2026-12-11";
        const int64_t anchor = parseIsoUtc("2026-12-11T12:00:00Z");
        // Day A (2026-12-10): usage (1.20 + 0.80 = 2.00) > billing (1.50)
        // Day B (2026-12-11): usage (0.60) < billing effective (paid 0.40 + gift 0.50 = 0.90)
        json usageJ = json::parse(R"({
            "data": [
                {"date": "2026-12-10", "name": "mimo-v2-pro", "resource_type": "model", "currency": "CNY",
                 "consumed_amount": "1.20", "input_cache_hit_amount": "0.20", "input_cache_miss_amount": "0.50", "request_count": 12},
                {"date": "2026-12-10", "name": "mimo-v2-flash", "resource_type": "model", "currency": "CNY",
                 "consumed_amount": "0.80", "input_cache_hit_amount": "0.10", "input_cache_miss_amount": "0.30", "request_count": 8},
                {"date": "2026-12-11", "name": "mimo-v2-pro", "resource_type": "model", "currency": "CNY",
                 "consumed_amount": "0.60", "input_cache_hit_amount": "0.10", "input_cache_miss_amount": "0.25", "request_count": 5}
            ]
        })");
        json billingJ = json::parse(R"({
            "data": [
                {"date": "2026-12-10", "original_amount": "2.00", "discount_amount": "0.50", "gift_amount": "0.00", "final_paid_amount": "1.50"},
                {"date": "2026-12-11", "original_amount": "1.00", "discount_amount": "0.10", "gift_amount": "0.50", "final_paid_amount": "0.40"}
            ]
        })");

        MiMoState m7;
        m7.daily7.resize(7);
        for (int i = 0; i < 7; ++i) m7.daily7[size_t(i)].date = utcDateString(anchor - int64_t(6 - i) * 86400);
        parseMiMoUsageDailyJson(m7, usageJ, today);
        parseMiMoBillingDailyJson(m7, billingJ, anchor);

        MiMo30Data m30;
        parseMiMo30UsageDailyJson(m30, usageJ, today);
        parseMiMo30BillingDailyJson(m30, billingJ);

        // 2026-12-10 is daily7[5] and days30[28]; 2026-12-11 is daily7[6] and days30[29]
        check(m7.daily7[5].date == "2026-12-10" && m30.days[28].date == "2026-12-10" &&
              m7.daily7[6].date == "2026-12-11" && m30.days[29].date == "2026-12-11" &&
              m7.daily7[5].consumed == 2 * MoneyScale && m30.days[28].consumed == 2 * MoneyScale &&
              m7.daily7[6].consumed == int64_t(9) * (MoneyScale / 10) &&
              m30.days[29].consumed == int64_t(9) * (MoneyScale / 10),
              "MiMo 7d and 30d daily consumed match on both usage>billing and billing>usage days without double-counting");

        check(m7.modelsByDay[5].size() == 2 && m30.modelsByDay[28].size() == 2 &&
              m7.modelsByDay[5][0].name == m30.modelsByDay[28][0].name &&
              m7.modelsByDay[5][0].consumed == m30.modelsByDay[28][0].consumed &&
              m7.modelsByDay[5][0].cacheHit == m30.modelsByDay[28][0].cacheHit &&
              m7.modelsByDay[5][0].requests == m30.modelsByDay[28][0].requests,
              "MiMo 7d and 30d per-day model breakdown match identically");
    }

    // 14. P3: Stats page short-array (<7 / <30) & cross-currency boundary tests
    {
        LocalPlatformStats emptyLocal;
        DeepSeekState dshEmpty;
        DeepSeek30Data dsh30Short;
        dsh30Short.currency = "CNY";
        for (int i = 0; i < 3; ++i) dsh30Short.days.push_back({L"12/01", 1 * MoneyScale});

        MiMoState mimoShort;
        mimoShort.daily7.push_back({"2026-12-11", L"今日", 25 * (MoneyScale / 10), 25 * (MoneyScale / 10), 0});
        MiMo30Data mimo30Short;
        for (int i = 0; i < 12; ++i) mimo30Short.days.push_back({"2026-12-01", L"12/01", 5 * (MoneyScale / 10), 5 * (MoneyScale / 10), 0});

        StatsDataSnapshot snap;
        snap.agyStats = &emptyLocal;
        snap.cdxStats = &emptyLocal;
        snap.mmxStats = &emptyLocal;
        snap.dsh = &dshEmpty;
        snap.dsh30 = &dsh30Short;
        snap.mimo = &mimoShort;
        snap.mimo30 = &mimo30Short;

        StatsQuery qShort;
        qShort.scope = StatsScope::DeepSeek;
        qShort.rangeDays = 30;
        qShort.selectedDay = 29; // out of bounds for size 3
        auto vmShortDs = buildStatsView(qShort, snap);
        check(vmShortDs.bars.size() == 3 && vmShortDs.clampedSelectedDay == -1,
              "buildStatsView clamps out-of-range selectedDay safely for short DeepSeek 30d array (<30)");

        qShort.scope = StatsScope::Antigravity;
        qShort.rangeDays = 7;
        qShort.selectedDay = 29; // out of bounds for 7d range
        auto vmEmptyAgy = buildStatsView(qShort, snap);
        check(vmEmptyAgy.bars.size() == 7 && vmEmptyAgy.clampedSelectedDay == -1,
              "buildStatsView clamps out-of-range selectedDay on empty AGY stats without crash");

        // Cross-currency Overview: DeepSeek USD ($1.50) + MiMo CNY (¥10.00)
        DeepSeekState dshUsd;
        int64_t nowUtc = utcNow();
        dshUsd.costAt = nowUtc;
        dshUsd.day = beijingDay(nowUtc);
        dshUsd.balances.push_back({"USD", 5 * MoneyScale});
        dshUsd.costs["USD"] = 15 * (MoneyScale / 10);
        dshUsd.daily7["USD"] = {{L"今日", 15 * (MoneyScale / 10)}};
        MiMoState mimoCny;
        mimoCny.currency = "CNY";
        mimoCny.todayCost = 10 * MoneyScale;
        mimoCny.daily7 = {{"2026-12-11", L"今日", 10 * MoneyScale, 10 * MoneyScale, 0}};
        snap.dsh = &dshUsd;
        snap.mimo = &mimoCny;

        StatsQuery qOv;
        qOv.scope = StatsScope::Overview;
        qOv.rangeDays = 7;
        qOv.overviewTokenMode = false;
        auto vmCross = buildStatsView(qOv, snap);
        check(vmCross.mixedCurrency && !vmCross.currencyNote.empty() &&
              vmCross.kpis[0].value.find(L"$") != std::wstring::npos &&
              vmCross.kpis[0].value.find(L"¥") != std::wstring::npos &&
              vmCross.kpis[0].value.find(L"11.50") == std::wstring::npos,
              "buildStatsView keeps mixed currencies (USD + CNY) separate instead of raw addition");

        // Same-currency Overview: DeepSeek CNY (¥4.20) + MiMo CNY (¥5.80) -> ¥10.00
        DeepSeekState dshCny;
        dshCny.costAt = nowUtc;
        dshCny.day = beijingDay(nowUtc);
        dshCny.balances.push_back({"CNY", 10 * MoneyScale});
        dshCny.costs["CNY"] = 42 * (MoneyScale / 10);
        dshCny.daily7["CNY"] = {{L"今日", 42 * (MoneyScale / 10)}};
        mimoCny.todayCost = 58 * (MoneyScale / 10);
        mimoCny.daily7 = {{"2026-12-11", L"今日", 58 * (MoneyScale / 10), 58 * (MoneyScale / 10), 0}};
        snap.dsh = &dshCny;
        auto vmSame = buildStatsView(qOv, snap);
        check(!vmSame.mixedCurrency && vmSame.kpis[0].value == L"¥10.00",
              "buildStatsView sums same-currency Overview costs accurately");
    }

    out << (failed == 0 ? "ALL SELF-TESTS PASSED\n" : "SELF-TESTS FAILED\n");
    return failed == 0 ? 0 : 1;
}

} // namespace aqb

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR cmdLine, int) {
    // Prevent agy.exe child processes from spawning detached auto-updater console windows (black flash)
    SetEnvironmentVariableW(L"AGY_CLI_DISABLE_AUTO_UPDATE", L"true");
    std::wstring args = cmdLine ? cmdLine : L"";
    if (args.find(L"--statusline-sink") != std::wstring::npos) {
        // Ultra-fast zero-console GUI sink for Antigravity statusLine hook (replaces cmd/powershell bridge)
        HANDLE hIn = GetStdHandle(STD_INPUT_HANDLE);
        if (hIn && hIn != INVALID_HANDLE_VALUE) {
            std::string payload;
            char buf[4096];
            DWORD rd = 0;
            while (ReadFile(hIn, buf, sizeof(buf), &rd, nullptr) && rd > 0) {
                payload.append(buf, rd);
                if (payload.size() >= 512 * 1024) break;
            }
            if (!payload.empty()) {
                aqb::atomicWriteUtf8File(aqb::dataDirectory() / L"live-state.json", payload);
            }
        }
        return 0;
    }

    bool selfTest = args.find(L"--self-test") != std::wstring::npos;
    bool mockMode = args.find(L"--mock") != std::wstring::npos;
    bool openSettingsOnStart = args.find(L"--settings") != std::wstring::npos;

    if (selfTest) {
        auto logPath = aqb::executablePath().parent_path() / L"self-test.log";
        std::ofstream log(logPath, std::ios::trunc);
        int rc = aqb::runSelfTests(log);
        log.close();
        return rc;
    }

    HANDLE singleMutex = CreateMutexW(nullptr, TRUE, L"Local\\AIQuotaBar.SingleInstance.Mutex");
    if (singleMutex && GetLastError() == ERROR_ALREADY_EXISTS) {
        if (HWND existing = FindWindowW(L"AIQuotaBar.Controller", nullptr)) {
            PostMessageW(existing, aqb::MsgOpenSettings, 0, 0);
        }
        CloseHandle(singleMutex);
        return 0;
    }

    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    Gdiplus::GdiplusStartupInput gdiIn;
    ULONG_PTR gdiToken = 0;
    Gdiplus::GdiplusStartup(&gdiToken, &gdiIn, nullptr);

    int exitCode = 0;
    try {
        aqb::Application app(mockMode);
        app.start();
        if (openSettingsOnStart) app.openSettings();

        MSG msg{};
        while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
        app.stop();
        exitCode = int(msg.wParam);
    } catch (const std::exception &e) {
        MessageBoxA(nullptr, e.what(), "AI Quota Bar 启动失败", MB_OK | MB_ICONERROR);
        exitCode = 1;
    }

    aqb::releaseBrandIcons();
    Gdiplus::GdiplusShutdown(gdiToken);
    CoUninitialize();
    if (singleMutex) CloseHandle(singleMutex);
    return exitCode;
}
