#include "app.hpp"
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

    out << (failed == 0 ? "ALL SELF-TESTS PASSED\n" : "SELF-TESTS FAILED\n");
    return failed == 0 ? 0 : 1;
}

} // namespace aqb

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR cmdLine, int) {
    std::wstring args = cmdLine ? cmdLine : L"";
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
