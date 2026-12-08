#include "providers.hpp"
#include <shlobj.h>

namespace aqb {

static std::string runHiddenProcess(const std::wstring &exe, const std::wstring &args,
                                    std::atomic<bool> &stop, int timeoutMs = 15000) {
    SECURITY_ATTRIBUTES sa{sizeof(sa), nullptr, TRUE};
    HANDLE outRead = nullptr, outWrite = nullptr;
    if (!CreatePipe(&outRead, &outWrite, &sa, 0))
        throw std::runtime_error("Cannot create pipe");
    SetHandleInformation(outRead, HANDLE_FLAG_INHERIT, 0);

    HANDLE nulIn = CreateFileW(L"NUL", GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, &sa, OPEN_EXISTING, 0, nullptr);
    STARTUPINFOW si{sizeof(si)};
    si.dwFlags = STARTF_USESTDHANDLES | STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_HIDE;
    si.hStdOutput = outWrite;
    si.hStdError = outWrite;
    si.hStdInput = (nulIn && nulIn != INVALID_HANDLE_VALUE) ? nulIn : GetStdHandle(STD_INPUT_HANDLE);

    PROCESS_INFORMATION pi{};
    std::wstring cmd = quoteArg(exe) + L" " + args;
    std::wstring workDir = dataDirectory().wstring(); // Non-git folder so agy -p never spawns git.exe!
    SetEnvironmentVariableW(L"AGY_CLI_DISABLE_AUTO_UPDATE", L"true"); // Suppress agy detached auto-updater black console flash
    BOOL ok = CreateProcessW(nullptr, cmd.data(), nullptr, nullptr, TRUE,
                             CREATE_NO_WINDOW | CREATE_UNICODE_ENVIRONMENT,
                             nullptr, workDir.empty() ? nullptr : workDir.c_str(), &si, &pi);
    CloseHandle(outWrite);
    if (nulIn && nulIn != INVALID_HANDLE_VALUE) CloseHandle(nulIn);
    if (!ok) {
        CloseHandle(outRead);
        throw std::runtime_error("Cannot launch process");
    }

    HANDLE job = CreateJobObjectW(nullptr, nullptr);
    if (job) {
        JOBOBJECT_EXTENDED_LIMIT_INFORMATION info{};
        info.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
        SetInformationJobObject(job, JobObjectExtendedLimitInformation, &info, sizeof(info));
        AssignProcessToJobObject(job, pi.hProcess);
    }

    std::string output;
    ULONGLONG deadline = GetTickCount64() + ULONGLONG(timeoutMs);
    char buf[4096];
    for (;;) {
        if (stop) {
            TerminateProcess(pi.hProcess, 1);
            break;
        }
        DWORD avail = 0;
        if (PeekNamedPipe(outRead, nullptr, 0, nullptr, &avail, nullptr) && avail > 0) {
            DWORD rd = 0;
            if (ReadFile(outRead, buf, std::min<DWORD>(sizeof(buf), avail), &rd, nullptr) && rd > 0) {
                output.append(buf, rd);
                if (output.size() > 2 * 1024 * 1024) break;
            }
            continue;
        }
        if (WaitForSingleObject(pi.hProcess, 40) == WAIT_OBJECT_0) {
            // Drain remaining bytes
            for (;;) {
                DWORD av2 = 0, rd2 = 0;
                if (!PeekNamedPipe(outRead, nullptr, 0, nullptr, &av2, nullptr) || av2 == 0) break;
                if (!ReadFile(outRead, buf, std::min<DWORD>(sizeof(buf), av2), &rd2, nullptr) || rd2 == 0) break;
                output.append(buf, rd2);
            }
            break;
        }
        if (GetTickCount64() > deadline) {
            TerminateProcess(pi.hProcess, 1);
            break;
        }
    }

    CloseHandle(outRead);
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    if (job) CloseHandle(job);
    return output;
}

static std::vector<fs::path> pathDirs() {
    std::vector<fs::path> dirs;
    DWORD n = GetEnvironmentVariableW(L"PATH", nullptr, 0);
    if (!n) return dirs;
    std::wstring buf(n, L'\0');
    GetEnvironmentVariableW(L"PATH", buf.data(), n);
    std::wstringstream ss(buf);
    std::wstring part;
    while (std::getline(ss, part, L';')) {
        while (!part.empty() && (part.front() == L'"' || part.front() == L' ')) part.erase(0, 1);
        while (!part.empty() && (part.back() == L'"' || part.back() == L'\0' || part.back() == L' ')) part.pop_back();
        if (!part.empty()) dirs.emplace_back(part);
    }
    return dirs;
}

fs::path findAgyBinary(const std::wstring &configured) {
    std::error_code ec;
    if (!configured.empty()) {
        fs::path p(configured);
        if (fs::is_regular_file(p, ec)) return p;
        return {};
    }
    std::vector<fs::path> candidates;
    PWSTR local = nullptr;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &local)) && local) {
        candidates.push_back(fs::path(local) / L"agy" / L"bin" / L"agy.exe");
        CoTaskMemFree(local);
    }
    PWSTR prof = nullptr;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_Profile, 0, nullptr, &prof)) && prof) {
        candidates.push_back(fs::path(prof) / L".local" / L"bin" / L"agy.exe");
        CoTaskMemFree(prof);
    }
    for (auto &d : pathDirs()) candidates.push_back(d / L"agy.exe");
    for (auto &c : candidates)
        if (fs::is_regular_file(c, ec)) return c;
    return {};
}

static std::string normalizeAgyPlan(const std::string &raw) {
    std::string p = lowerA(raw);
    if (p.find("ultra") != std::string::npos) return "Ultra";
    if (p.find("pro") != std::string::npos) return "Pro";
    if (p.find("plus") != std::string::npos) return "Plus";
    if (p.find("free") != std::string::npos) return "Free";
    return raw;
}

bool parseAgyUsageJson(const json &j, AgyState &out, int64_t now) {
    if (!j.is_object()) return false;
    const json *groups = nullptr;
    if (j.contains("command") && j["command"].is_object() &&
        j["command"].contains("data") && j["command"]["data"].is_object() &&
        j["command"]["data"].contains("groups") && j["command"]["data"]["groups"].is_array()) {
        groups = &j["command"]["data"]["groups"];
    } else if (j.contains("groups") && j["groups"].is_array()) {
        groups = &j["groups"];
    }
    if (!groups) return false;

    bool any = false;
    std::string sig;
    for (const auto &g : *groups) {
        if (!g.is_object() || !g.contains("buckets") || !g["buckets"].is_array()) continue;
        std::string gName = lowerA(g.value("name", std::string()));
        for (const auto &b : g["buckets"]) {
            if (!b.is_object()) continue;
            std::string id = lowerA(b.value("id", std::string()));
            std::string win = lowerA(b.value("window", std::string()));
            double frac = -1.0;
            if (b.contains("remaining_fraction") && b["remaining_fraction"].is_number())
                frac = b["remaining_fraction"].get<double>();
            else if (b.contains("remainingFraction") && b["remainingFraction"].is_number())
                frac = b["remainingFraction"].get<double>();
            if (frac < 0.0) continue;

            WindowQuota wq;
            wq.remaining = std::clamp(frac <= 1.0001 ? frac * 100.0 : frac, 0.0, 100.0);
            wq.windowMins = (win == "5h" || id.find("5h") != std::string::npos) ? 300 : 10080;
            if (b.contains("reset_time") && b["reset_time"].is_string())
                wq.resetsAt = parseIsoUtc(b["reset_time"].get<std::string>());
            else if (b.contains("reset_in_seconds") && b["reset_in_seconds"].is_number_integer()) {
                int64_t sec = b["reset_in_seconds"].get<int64_t>();
                wq.resetsAt = sec > 0 ? now + sec : 0;
            }

            bool isGemini = (id.find("gemini") != std::string::npos) || (gName.find("gemini") != std::string::npos);
            bool isClaude = (id.find("3p") != std::string::npos) || (id.find("claude") != std::string::npos) ||
                            (gName.find("claude") != std::string::npos) || (gName.find("gpt") != std::string::npos);
            bool is5h = (win == "5h") || (id.find("5h") != std::string::npos);
            bool isWeek = (win == "weekly") || (id.find("week") != std::string::npos);

            if (isGemini && is5h) { out.gemini5h = wq; any = true; sig += "g5"; }
            else if (isGemini && isWeek) { out.gemini7d = wq; any = true; sig += "g7"; }
            else if (isClaude && is5h) { out.claude5h = wq; any = true; sig += "c5"; }
            else if (isClaude && isWeek) { out.claude7d = wq; any = true; sig += "c7"; }
        }
    }
    if (any) {
        std::string foundPlan;
        auto pickPlan = [&](const json &obj) {
            if (!obj.is_object() || !foundPlan.empty()) return;
            for (const char *k : {"plan_tier", "tier", "plan"}) {
                if (obj.contains(k) && obj[k].is_string() && !obj[k].get<std::string>().empty()) {
                    foundPlan = normalizeAgyPlan(obj[k].get<std::string>());
                    return;
                }
            }
        };
        pickPlan(j);
        if (j.contains("command") && j["command"].is_object() && j["command"].contains("data"))
            pickPlan(j["command"]["data"]);
        if (!foundPlan.empty()) out.plan = foundPlan;

        if (j.contains("email") && j["email"].is_string() && !j["email"].get<std::string>().empty()) {
            auto em = j["email"].get<std::string>();
            out.emailMasked = maskEmail(em);
            out.accountKey = hashKey("agy:" + em);
        } else if (out.accountKey.empty()) {
            out.accountKey = hashKey("agy:local");
        }
        out.updatedAt = now;
        out.error.clear();
    }
    return any;
}

bool parseAgyUsageText(const std::string &text, AgyState &out, int64_t now) {
    // Fallback TSV parser for: "Gemini Models\tFive Hour Limit Remaining\t54%\t2026-12-07T11:18:31Z"
    std::istringstream ss(text);
    std::string line;
    bool any = false;
    while (std::getline(ss, line)) {
        if (line.find('\t') == std::string::npos) continue;
        std::vector<std::string> cols;
        std::istringstream ls(line);
        std::string cell;
        while (std::getline(ls, cell, '\t')) cols.push_back(cell);
        if (cols.size() < 3) continue;
        std::string g = lowerA(cols[0]), w = lowerA(cols[1]), pctStr = cols[2];
        double pct = -1.0;
        if (sscanf(pctStr.c_str(), "%lf", &pct) != 1) continue;
        WindowQuota wq;
        wq.remaining = std::clamp(pct, 0.0, 100.0);
        if (cols.size() >= 4) wq.resetsAt = parseIsoUtc(cols[3]);
        bool is5h = w.find("five hour") != std::string::npos || w.find("5h") != std::string::npos;
        bool isWk = w.find("weekly") != std::string::npos;
        wq.windowMins = is5h ? 300 : 10080;
        if (g.find("gemini") != std::string::npos) {
            if (is5h) { out.gemini5h = wq; any = true; }
            else if (isWk) { out.gemini7d = wq; any = true; }
        } else if (g.find("claude") != std::string::npos || g.find("gpt") != std::string::npos) {
            if (is5h) { out.claude5h = wq; any = true; }
            else if (isWk) { out.claude7d = wq; any = true; }
        }
    }
    if (any) {
        out.updatedAt = now;
        out.error.clear();
        if (out.accountKey.empty()) out.accountKey = hashKey("agy:local");
    }
    return any;
}

bool parseAgyCreditsJson(const json &j, AgyState &out) {
    if (!j.is_object()) return false;
    if (j.contains("command") && j["command"].is_object() &&
        j["command"].contains("data") && j["command"]["data"].is_object()) {
        auto &d = j["command"]["data"];
        if (d.contains("remaining_credits") && d["remaining_credits"].is_number()) {
            out.aiCredits = d["remaining_credits"].get<double>();
            return true;
        }
    }
    return false;
}

bool readAgyStatusLineFile(AgyState &out, int64_t now) {
    auto file = dataDirectory() / L"live-state.json";
    std::error_code ec;
    if (!fs::is_regular_file(file, ec)) return false;
    std::ifstream in(file);
    if (!in) return false;
    json j = json::parse(in, nullptr, false);
    if (!j.is_object()) return false;
    if (j.contains("email") && j["email"].is_string() && !j["email"].get<std::string>().empty()) {
        auto em = j["email"].get<std::string>();
        out.emailMasked = maskEmail(em);
        out.accountKey = hashKey("agy:" + em);
    }
    if (j.contains("plan_tier") && j["plan_tier"].is_string() && !j["plan_tier"].get<std::string>().empty())
        out.plan = normalizeAgyPlan(j["plan_tier"].get<std::string>());
    if (!j.contains("quota") || !j["quota"].is_object()) return false;
    bool any = false;
    for (auto it = j["quota"].begin(); it != j["quota"].end(); ++it) {
        if (!it.value().is_object()) continue;
        std::string id = lowerA(it.key());
        const auto &b = it.value();
        if (b.contains("remaining_amount") && b["remaining_amount"].is_number() && id.find("credit") != std::string::npos) {
            out.aiCredits = b["remaining_amount"].get<double>();
            continue;
        }
        if (!b.contains("remaining_fraction") || !b["remaining_fraction"].is_number()) continue;
        WindowQuota wq;
        double f = b["remaining_fraction"].get<double>();
        wq.remaining = std::clamp(f <= 1.0001 ? f * 100.0 : f, 0.0, 100.0);
        if (b.contains("reset_time") && b["reset_time"].is_string())
            wq.resetsAt = parseIsoUtc(b["reset_time"].get<std::string>());
        else if (b.contains("reset_in_seconds") && b["reset_in_seconds"].is_number_integer()) {
            int64_t s = b["reset_in_seconds"].get<int64_t>();
            wq.resetsAt = s > 0 ? now + s : 0;
        }
        bool is5h = id.find("5h") != std::string::npos;
        wq.windowMins = is5h ? 300 : 10080;
        if (id.find("gemini") != std::string::npos) {
            if (is5h) { out.gemini5h = wq; any = true; } else { out.gemini7d = wq; any = true; }
        } else if (id.find("3p") != std::string::npos || id.find("claude") != std::string::npos) {
            if (is5h) { out.claude5h = wq; any = true; } else { out.claude7d = wq; any = true; }
        }
    }
    if (any) { out.updatedAt = now; out.error.clear(); }
    return any;
}

bool configureAgyStatusLineHook(bool enable, std::wstring *errorOut) {
    PWSTR prof = nullptr;
    if (FAILED(SHGetKnownFolderPath(FOLDERID_Profile, 0, nullptr, &prof)) || !prof) {
        if (errorOut) *errorOut = L"无法定位用户主目录";
        return false;
    }
    fs::path cliDir = fs::path(prof) / L".gemini" / L"antigravity-cli";
    CoTaskMemFree(prof);
    std::error_code ec;
    fs::create_directories(cliDir, ec);
    fs::path cfgPath = cliDir / L"settings.json";

    json cfg = json::object();
    if (fs::is_regular_file(cfgPath, ec)) {
        std::ifstream in(cfgPath);
        auto parsed = json::parse(in, nullptr, false);
        if (parsed.is_object()) cfg = parsed;
    }

    // Remove legacy .cmd bridge that spawned cmd.exe + powershell.exe (caused black console flashes)
    fs::path legacyScript = dataDirectory() / L"statusline-bridge.cmd";
    fs::remove(legacyScript, ec);

    if (enable) {
        // Point directly to our own -mwindows GUI binary (physically cannot spawn a console window!)
        std::wstring sinkCmd = quoteArg(executablePath().wstring()) + L" --statusline-sink";
        cfg["statusLine"] = {
            {"type", "command"},
            {"command", utf8(sinkCmd)},
            {"enabled", true},
            {"stack_with_default", true}
        };
    } else {
        if (cfg.contains("statusLine") && cfg["statusLine"].is_object()) {
            auto cmd = cfg["statusLine"].value("command", std::string());
            if (cmd.find("statusline-bridge.cmd") != std::string::npos ||
                cmd.find("--statusline-sink") != std::string::npos)
                cfg.erase("statusLine");
        }
    }
    std::ofstream out(cfgPath, std::ios::binary | std::ios::trunc);
    if (!out) {
        if (errorOut) *errorOut = L"无法写入 antigravity-cli/settings.json";
        return false;
    }
    out << cfg.dump(2);
    return true;
}

static json extractLastJsonObject(const std::string &raw) {
    auto pos = raw.rfind('{');
    if (pos == std::string::npos) return {};
    // Find matching top-level opening brace by trying from each '{'
    for (size_t i = 0; i < raw.size(); ++i) {
        if (raw[i] == '{') {
            auto parsed = json::parse(raw.substr(i), nullptr, false);
            if (parsed.is_object() && !parsed.is_discarded()) return parsed;
        }
    }
    return {};
}

AgyState readAntigravityQuota(const Settings &settings, std::atomic<bool> &stop, bool fetchCredits) {
    AgyState res;
    int64_t now = utcNow();

    // Check fresh StatusLine file first (optional real-time bridge)
    if (settings.agyUseStatusLine) {
        auto liveFile = dataDirectory() / L"live-state.json";
        std::error_code ec;
        if (fs::is_regular_file(liveFile, ec)) {
            auto ftime = fs::last_write_time(liveFile, ec);
            auto age = std::chrono::duration_cast<std::chrono::seconds>(
                           fs::file_time_type::clock::now() - ftime)
                           .count();
            if (!ec && age >= 0 && age <= 20) {
                if (readAgyStatusLineFile(res, now)) return res;
            }
        }
    }

    auto exe = findAgyBinary(settings.agyPath);
    if (exe.empty()) {
        res.error = L"未检测到官方 agy 组件，请在「Antigravity」设置页一键安装或指定路径";
        return res;
    }

    try {
        std::string out = runHiddenProcess(exe.wstring(), L"usage --json", stop, 15000);
        if (stop) { res.error = L"已取消"; return res; }
        auto j = extractLastJsonObject(out);
        bool ok = !j.is_null() && parseAgyUsageJson(j, res, now);
        if (!ok) ok = parseAgyUsageText(out, res, now);
        if (!ok) {
            if (lowerA(out).find("login") != std::string::npos || lowerA(out).find("auth") != std::string::npos)
                res.error = L"请在 Antigravity 桌面端登录账号";
            else
                res.error = L"读取 Antigravity 额度失败，稍后自动重试";
            return res;
        }

        if (fetchCredits && settings.agyShowCredits && !stop) {
            try {
                std::string credOut = runHiddenProcess(exe.wstring(),
                    L"-p \"/credits\" --output-format json --print-timeout 10s --settings \"{\\\"statusLine\\\":{\\\"enabled\\\":false},\\\"hooks\\\":{}}\"",
                    stop, 12000);
                auto cj = extractLastJsonObject(credOut);
                if (!cj.is_null()) parseAgyCreditsJson(cj, res);
            } catch (...) {}
        }

        // Also enrich email from statusline file if present
        if (res.emailMasked.empty()) {
            AgyState tmp;
            if (readAgyStatusLineFile(tmp, now) && !tmp.emailMasked.empty()) {
                res.emailMasked = tmp.emailMasked;
                res.accountKey = tmp.accountKey;
            }
        }
    } catch (const std::exception &) {
        res.error = L"调用 agy 失败，请检查安装状态";
    }
    return res;
}

bool launchAgyOfficialInstaller(HWND owner) {
    auto res = ShellExecuteW(owner, L"open", L"powershell.exe",
        L"-NoExit -ExecutionPolicy Bypass -Command \"Write-Host '正在安装官方 Antigravity CLI (agy)...'; irm https://antigravity.google/cli/install.ps1 | iex; Write-Host '安装完成，可关闭此窗口并返回 AI Quota Bar 点击刷新。'\"",
        nullptr, SW_SHOWNORMAL);
    return reinterpret_cast<INT_PTR>(res) > 32;
}

// ============================================================================
// Codex Provider (codex app-server JSON-RPC + rateLimitResetCredits)
// ============================================================================

fs::path findCodexBinary(const std::wstring &configured) {
    std::error_code ec;
    if (!configured.empty()) {
        fs::path p(configured);
        if (fs::is_regular_file(p, ec)) return p;
        return {};
    }
    std::vector<fs::path> candidates;
    // 1. Codex Desktop App bundled codex.exe (%LOCALAPPDATA%\OpenAI\Codex\bin\*\codex.exe), newest first!
    PWSTR local = nullptr;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &local)) && local) {
        fs::path binDir = fs::path(local) / L"OpenAI" / L"Codex" / L"bin";
        CoTaskMemFree(local);
        std::vector<fs::directory_entry> versions;
        if (fs::is_directory(binDir, ec)) {
            for (fs::directory_iterator it(binDir, fs::directory_options::skip_permission_denied, ec), end;
                 it != end; it.increment(ec)) {
                if (it->is_directory(ec)) versions.push_back(*it);
            }
            std::sort(versions.begin(), versions.end(), [](const auto &a, const auto &b) {
                std::error_code x, y;
                return a.last_write_time(x) > b.last_write_time(y);
            });
            for (auto &v : versions) candidates.push_back(v.path() / L"codex.exe");
        }
    }
    // 2. PATH & npm global installs
    for (auto &dir : pathDirs()) {
        candidates.push_back(dir / L"codex.exe");
        candidates.push_back(dir / L"node_modules/@openai/codex/node_modules/@openai/codex-win32-x64/vendor/x86_64-pc-windows-msvc/codex/codex.exe");
        candidates.push_back(dir / L"node_modules/@openai/codex/vendor/x86_64-pc-windows-msvc/codex/codex.exe");
    }
    for (auto &c : candidates)
        if (fs::is_regular_file(c, ec)) return c;
    return {};
}

fs::file_time_type codexAuthMtime() {
    std::error_code ec;
    auto p = codexHomeDir() / L"auth.json";
    if (!fs::is_regular_file(p, ec)) return {};
    return fs::last_write_time(p, ec);
}

static std::optional<WindowQuota> parseCodexWindow(const json &obj, int defaultMins) {
    if (!obj.is_object() || !obj.contains("usedPercent") || !obj["usedPercent"].is_number())
        return {};
    WindowQuota w;
    double used = obj["usedPercent"].get<double>();
    w.remaining = std::clamp(100.0 - used, 0.0, 100.0);
    if (obj.contains("resetsAt") && obj["resetsAt"].is_number_integer())
        w.resetsAt = obj["resetsAt"].get<int64_t>();
    if (obj.contains("windowDurationMins") && obj["windowDurationMins"].is_number_integer())
        w.windowMins = obj["windowDurationMins"].get<int>();
    else
        w.windowMins = defaultMins;
    return w;
}

bool parseCodexRateLimits(const json &j, CodexState &out, int64_t now) {
    if (!j.is_object()) return false;
    const json *bucket = nullptr;
    if (j.contains("rateLimitsByLimitId") && j["rateLimitsByLimitId"].is_object()) {
        auto &byId = j["rateLimitsByLimitId"];
        if (byId.contains("codex") && byId["codex"].is_object()) bucket = &byId["codex"];
    }
    if (!bucket && j.contains("rateLimits") && j["rateLimits"].is_object()) {
        auto &rl = j["rateLimits"];
        if (rl.value("limitId", std::string("codex")) == "codex") bucket = &rl;
    }
    if (!bucket) return false;

    std::optional<WindowQuota> primary = bucket->contains("primary") ? parseCodexWindow((*bucket)["primary"], 300) : std::nullopt;
    std::optional<WindowQuota> secondary = bucket->contains("secondary") ? parseCodexWindow((*bucket)["secondary"], 10080) : std::nullopt;

    // Map by duration (<= 720 mins = 5h window, > 720 mins = weekly window)
    out.hour.reset();
    out.week.reset();
    for (auto &opt : {primary, secondary}) {
        if (!opt) continue;
        if (opt->windowMins <= 720) out.hour = opt;
        else out.week = opt;
    }

    if (bucket->contains("planType") && (*bucket)["planType"].is_string())
        out.plan = (*bucket)["planType"].get<std::string>();

    // Parse rateLimitResetCredits (count + nearest available expiresAt!)
    CodexResetCards rc;
    if (j.contains("rateLimitResetCredits") && j["rateLimitResetCredits"].is_object()) {
        const auto &rrc = j["rateLimitResetCredits"];
        if (rrc.contains("availableCount") && rrc["availableCount"].is_number_integer())
            rc.availableCount = std::max(0, rrc["availableCount"].get<int>());
        if (rrc.contains("expiresAt") && rrc["expiresAt"].is_number_integer()) {
            rc.nearestExpiresAt = rrc["expiresAt"].get<int64_t>();
            rc.hasExpiryField = rc.nearestExpiresAt > 0;
        } else if (rrc.contains("nextExpiry") && rrc["nextExpiry"].is_number_integer()) {
            rc.nearestExpiresAt = rrc["nextExpiry"].get<int64_t>();
            rc.hasExpiryField = rc.nearestExpiresAt > 0;
        }
        if (rrc.contains("credits") && rrc["credits"].is_array()) {
            int availFromArray = 0;
            int64_t minExp = 0;
            for (const auto &c : rrc["credits"]) {
                if (!c.is_object()) continue;
                std::string st = lowerA(c.value("status", std::string("available")));
                if (st != "available") continue;
                ++availFromArray;
                int64_t exp = 0;
                if (c.contains("expiresAt") && c["expiresAt"].is_number_integer())
                    exp = c["expiresAt"].get<int64_t>();
                else if (c.contains("expires_at") && c["expires_at"].is_number_integer())
                    exp = c["expires_at"].get<int64_t>();
                if (exp > 0) {
                    rc.hasExpiryField = true;
                    if (minExp == 0 || exp < minExp) minExp = exp;
                }
            }
            if (rc.availableCount == 0 && availFromArray > 0) rc.availableCount = availFromArray;
            if (minExp > 0) rc.nearestExpiresAt = minExp;
        }
    }
    out.resetCards = rc;

    if (j.contains("accountId") && j["accountId"].is_string() && !j["accountId"].get<std::string>().empty())
        out.accountKey = hashKey("cdx:" + j["accountId"].get<std::string>());

    out.updatedAt = now;
    out.error.clear();
    return out.hour.has_value() || out.week.has_value();
}

CodexRpcClient::CodexRpcClient(const fs::path &exePath, std::atomic<bool> *cancel,
                               std::function<void(CodexState)> onPush)
    : cancel_(cancel), onPush_(std::move(onPush)) {
    SECURITY_ATTRIBUTES sa{sizeof(sa), nullptr, TRUE};
    HANDLE childInRead = nullptr, childInWrite = nullptr;
    HANDLE childOutRead = nullptr, childOutWrite = nullptr;
    if (!CreatePipe(&childInRead, &childInWrite, &sa, 0) ||
        !CreatePipe(&childOutRead, &childOutWrite, &sa, 0)) {
        if (childInRead) CloseHandle(childInRead);
        if (childInWrite) CloseHandle(childInWrite);
        if (childOutRead) CloseHandle(childOutRead);
        if (childOutWrite) CloseHandle(childOutWrite);
        throw std::runtime_error("Cannot create Codex pipes");
    }
    SetHandleInformation(childInWrite, HANDLE_FLAG_INHERIT, 0);
    SetHandleInformation(childOutRead, HANDLE_FLAG_INHERIT, 0);

    STARTUPINFOW si{sizeof(si)};
    si.dwFlags = STARTF_USESTDHANDLES | STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_HIDE;
    si.hStdInput = childInRead;
    si.hStdOutput = childOutWrite;
    si.hStdError = CreateFileW(L"NUL", GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, &sa, OPEN_EXISTING, 0, nullptr);

    PROCESS_INFORMATION pi{};
    std::wstring cmd = quoteArg(exePath.wstring()) + L" app-server";
    BOOL ok = CreateProcessW(nullptr, cmd.data(), nullptr, nullptr, TRUE,
                             CREATE_NO_WINDOW | CREATE_UNICODE_ENVIRONMENT,
                             nullptr, nullptr, &si, &pi);
    CloseHandle(childInRead);
    CloseHandle(childOutWrite);
    if (si.hStdError && si.hStdError != INVALID_HANDLE_VALUE) CloseHandle(si.hStdError);
    if (!ok) {
        CloseHandle(childInWrite);
        CloseHandle(childOutRead);
        throw std::runtime_error("Cannot launch codex app-server");
    }
    CloseHandle(pi.hThread);
    process_ = pi.hProcess;
    inputWrite_ = childInWrite;
    outputRead_ = childOutRead;

    job_ = CreateJobObjectW(nullptr, nullptr);
    if (job_) {
        JOBOBJECT_EXTENDED_LIMIT_INFORMATION info{};
        info.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
        SetInformationJobObject(job_, JobObjectExtendedLimitInformation, &info, sizeof(info));
        AssignProcessToJobObject(job_, process_);
    }

    request("initialize", {{"clientInfo", {{"name", "ai-quota-bar"}, {"version", AppVersionUtf8}}}});
    sendJson({{"method", "initialized"}, {"params", json::object()}});
}

CodexRpcClient::~CodexRpcClient() {
    if (inputWrite_) CloseHandle(inputWrite_);
    if (outputRead_) CloseHandle(outputRead_);
    if (process_) {
        TerminateProcess(process_, 0);
        WaitForSingleObject(process_, 1000);
        CloseHandle(process_);
    }
    if (job_) CloseHandle(job_);
}

void CodexRpcClient::sendJson(const json &v) {
    std::string line = v.dump() + "\n";
    DWORD written = 0;
    if (!WriteFile(inputWrite_, line.data(), DWORD(line.size()), &written, nullptr))
        throw std::runtime_error("Codex pipe write failed");
}

std::optional<json> CodexRpcClient::recvJson(int timeoutMs) {
    ULONGLONG deadline = GetTickCount64() + ULONGLONG(timeoutMs);
    char chunk[4096];
    for (;;) {
        auto nl = buffer_.find('\n');
        if (nl != std::string::npos) {
            std::string line = buffer_.substr(0, nl);
            buffer_.erase(0, nl + 1);
            if (!line.empty() && line.back() == '\r') line.pop_back();
            if (line.empty()) continue;
            auto parsed = json::parse(line, nullptr, false);
            if (parsed.is_object() && !parsed.is_discarded()) return parsed;
            continue;
        }
        if (cancel_ && *cancel_) return {};
        DWORD avail = 0;
        if (PeekNamedPipe(outputRead_, nullptr, 0, nullptr, &avail, nullptr) && avail > 0) {
            DWORD rd = 0;
            if (ReadFile(outputRead_, chunk, std::min<DWORD>(sizeof(chunk), avail), &rd, nullptr) && rd > 0) {
                buffer_.append(chunk, rd);
                continue;
            }
        }
        if (WaitForSingleObject(process_, 0) == WAIT_OBJECT_0)
            throw std::runtime_error("Codex app-server exited");
        if (GetTickCount64() >= deadline) return {};
        Sleep(20);
    }
}

void CodexRpcClient::handleNotification(const json &v) {
    std::string method = v.value("method", std::string());
    if (method == "account/rateLimits/updated" && v.contains("params") && v["params"].is_object()) {
        CodexState updated = last_;
        if (parseCodexRateLimits(v["params"], updated)) {
            if (updated.plan.empty()) updated.plan = cachedPlan_;
            if (!cachedEmail_.empty()) updated.emailMasked = maskEmail(cachedEmail_);
            if (!cachedOwnerKey_.empty())
                updated.accountKey = hashKey(updated.accountKey + ":" + cachedOwnerKey_);
            last_ = updated;
            if (onPush_) onPush_(updated);
        }
    }
}

json CodexRpcClient::request(const std::string &method, const json &params) {
    int id = ++nextId_;
    sendJson({{"id", id}, {"method", method}, {"params", params}});
    ULONGLONG deadline = GetTickCount64() + 12000;
    while (GetTickCount64() < deadline) {
        if (cancel_ && *cancel_) throw std::runtime_error("Cancelled");
        auto msg = recvJson(200);
        if (!msg) continue;
        if (msg->contains("id") && (*msg)["id"].is_number_integer() && (*msg)["id"].get<int>() == id) {
            if (msg->contains("error") && !(*msg)["error"].is_null())
                throw std::runtime_error("Codex RPC error");
            return msg->value("result", json::object());
        }
        handleNotification(*msg);
    }
    throw std::runtime_error("Codex RPC timeout");
}

CodexState CodexRpcClient::readAll() {
    cachedPlan_.clear();
    cachedEmail_.clear();
    cachedOwnerKey_.clear();
    try {
        auto acc = request("account/read", {{"refreshToken", false}});
        if (acc.contains("account") && acc["account"].is_object()) {
            const auto &a = acc["account"];
            cachedPlan_ = a.value("planType", std::string());
            cachedEmail_ = a.value("email", std::string());
            if (!cachedEmail_.empty()) cachedOwnerKey_ = hashKey("email:" + cachedEmail_);
        }
    } catch (...) {}

    auto rl = request("account/rateLimits/read", json::object());
    CodexState st;
    if (!parseCodexRateLimits(rl, st)) {
        st.error = L"未读取到 Codex 额度，请确认已在 Codex 登录";
        return st;
    }
    if (st.plan.empty()) st.plan = cachedPlan_;
    if (!cachedEmail_.empty()) st.emailMasked = maskEmail(cachedEmail_);
    if (!cachedOwnerKey_.empty())
        st.accountKey = hashKey(st.accountKey + ":" + cachedOwnerKey_);
    last_ = st;
    return st;
}

void CodexRpcClient::pollEvents() {
    for (int i = 0; i < 16; ++i) {
        auto msg = recvJson(5);
        if (!msg) break;
        handleNotification(*msg);
    }
}

// ============================================================================
// Mock Builders (--mock)
// ============================================================================

AgyState makeMockAgyState(int64_t now) {
    AgyState a;
    a.gemini5h = WindowQuota{86.0, now + 4 * 3600 + 18 * 60, 300};
    a.gemini7d = WindowQuota{92.0, now + 5 * 86400, 10080};
    a.claude5h = WindowQuota{62.0, now + 4 * 3600 + 18 * 60, 300};
    a.claude7d = WindowQuota{78.0, now + 5 * 86400, 10080};
    a.aiCredits = 420.0;
    a.useG1Credits = true;
    a.plan = "Pro";
    a.emailMasked = L"de***@gmail.com";
    a.accountKey = "mock-agy";
    a.updatedAt = now;
    a.error.clear();
    return a;
}

CodexState makeMockCodexState(int64_t now) {
    CodexState c;
    c.hour = WindowQuota{100.0, now + 4 * 3600 + 20 * 60, 300};
    c.week = WindowQuota{91.0, now + 3 * 86400 + 2 * 3600, 10080};
    c.resetCards = {2, now + 13 * 86400, true};
    c.plan = "plus";
    c.emailMasked = L"de***@openai.com";
    c.accountKey = "mock-cdx";
    c.updatedAt = now;
    c.error.clear();
    return c;
}

} // namespace aqb
