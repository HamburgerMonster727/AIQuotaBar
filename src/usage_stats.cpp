#include "usage_stats.hpp"
#include <ctime>

namespace aqb {

std::wstring formatTokensCompact(int64_t tokens) {
    if (tokens <= 0) return L"0";
    std::wostringstream ss;
    if (tokens >= 1000000000LL) {
        double v = double(tokens) / 1e9;
        ss << std::fixed << std::setprecision(v >= 10.0 ? 1 : 2) << v << L"B";
    } else if (tokens >= 1000000LL) {
        double v = double(tokens) / 1e6;
        ss << std::fixed << std::setprecision(v >= 100.0 ? 0 : 1) << v << L"M";
    } else if (tokens >= 1000LL) {
        double v = double(tokens) / 1e3;
        ss << std::fixed << std::setprecision(v >= 100.0 ? 0 : 1) << v << L"K";
    } else {
        ss << tokens;
    }
    return ss.str();
}

std::wstring formatQuotaPctCompact(double pct) {
    if (pct <= 0.05) return L"";
    int rounded = int(std::lround(pct));
    if (rounded <= 0) return L"<1%";
    return std::to_wstring(rounded) + L"%";
}

bool isClaudeOr3pModel(const std::string &model) {
    auto m = lowerA(model);
    if (m.find("claude") != std::string::npos) return true;
    if (m.find("sonnet") != std::string::npos || m.find("opus") != std::string::npos || m.find("haiku") != std::string::npos)
        return true;
    if (m.find("gpt") != std::string::npos || m.find("openai") != std::string::npos) return true;
    if (m.rfind("o3", 0) == 0 || m.rfind("o4", 0) == 0) return true;
    return false;
}

fs::path antigravityBrainDir() {
    wchar_t *prof = nullptr;
    if (SHGetKnownFolderPath(FOLDERID_Profile, 0, nullptr, &prof) == S_OK && prof) {
        fs::path p = fs::path(prof) / L".gemini" / L"antigravity" / L"brain";
        CoTaskMemFree(prof);
        return p;
    }
    return {};
}

static void initEmpty30Days(std::array<LocalDayBucket, 30> &days, int64_t now) {
    for (int i = 0; i < 30; ++i) {
        int daysAgo = 29 - i;
        int64_t t = now - int64_t(daysAgo) * 86400;
        std::string ds = localDateKey(t);
        days[size_t(i)] = LocalDayBucket{};
        days[size_t(i)].date = ds;
        if (daysAgo == 0) {
            days[size_t(i)].label = L"今日";
        } else {
            days[size_t(i)].label = wide(ds.size() >= 10 ? (ds.substr(5, 2) + "/" + ds.substr(8, 2)) : ds);
        }
    }
}

// Fast JSON top-level field extraction without allocating huge thinking/content fields
static bool extractJsonStringField(const std::string &line, const char *keyPattern, std::string &out) {
    size_t pos = line.find(keyPattern);
    if (pos == std::string::npos) return false;
    pos += std::strlen(keyPattern);
    while (pos < line.size() && (line[pos] == ' ' || line[pos] == '\t')) ++pos;
    if (pos >= line.size() || line[pos] != '"') return false;
    ++pos;
    std::string val;
    val.reserve(48);
    while (pos < line.size()) {
        char c = line[pos++];
        if (c == '\\' && pos < line.size()) {
            val.push_back(line[pos++]);
            continue;
        }
        if (c == '"') {
            out = std::move(val);
            return true;
        }
        val.push_back(c);
    }
    return false;
}

static int64_t extractJsonInt64Field(const std::string &line, const char *keyPattern) {
    size_t pos = line.find(keyPattern);
    if (pos == std::string::npos) return 0;
    pos += std::strlen(keyPattern);
    while (pos < line.size() && (line[pos] == ' ' || line[pos] == '\t')) ++pos;
    int64_t val = 0;
    bool any = false;
    while (pos < line.size() && line[pos] >= '0' && line[pos] <= '9') {
        any = true;
        int d = line[pos++] - '0';
        if (val <= (INT64_MAX - d) / 10) val = val * 10 + d;
    }
    return any ? val : 0;
}

void parseAgyTranscriptStream(std::istream &in, std::map<std::string, LocalUsageTracker::CachedDayModel> &outByDate) {
    outByDate.clear();
    std::string line;
    while (std::getline(in, line)) {
        if (line.find("\"input_tokens\"") == std::string::npos) continue;
        int64_t inTok = extractJsonInt64Field(line, "\"input_tokens\":");
        int64_t cacheTok = extractJsonInt64Field(line, "\"cache_read_tokens\":");
        int64_t outTok = extractJsonInt64Field(line, "\"output_tokens\":");
        int64_t tot = inTok + cacheTok + outTok;
        if (tot <= 0) continue;

        std::string ts;
        if (!extractJsonStringField(line, "\"created_at\":", ts)) continue;
        int64_t utc = parseIsoUtc(ts);
        if (utc <= 0) continue;
        std::string dk = localDateKey(utc);

        std::string model;
        if (!extractJsonStringField(line, "\"model\":", model) || model.empty())
            model = "gemini-unknown";

        auto &entry = outByDate[dk].byModel[model];
        entry.name = model;
        entry.isClaudeGroup = isClaudeOr3pModel(model);
        entry.freshInput += inTok;
        entry.cacheRead += cacheTok;
        entry.output += outTok;
        entry.total += tot;
        entry.count += 1;
    }
}

static int64_t safeJsonI64(const json &obj, const char *key) {
    if (!obj.is_object() || !obj.contains(key)) return 0;
    const auto &v = obj.at(key);
    if (v.is_number_integer()) return std::max<int64_t>(0, v.get<int64_t>());
    if (v.is_number_float()) return std::max<int64_t>(0, int64_t(std::llround(v.get<double>())));
    return 0;
}

static double safeJsonDouble(const json &obj, const char *key, double fallback = -1.0) {
    if (!obj.is_object() || !obj.contains(key)) return fallback;
    const auto &v = obj.at(key);
    if (v.is_number()) return v.get<double>();
    return fallback;
}

void parseCodexSessionStream(std::istream &in, std::map<std::string, LocalUsageTracker::CachedDayModel> &outByDate,
                             std::vector<LocalUsageTracker::RateLimitSample> *outRateSamples) {
    outByDate.clear();
    if (outRateSamples) outRateSamples->clear();
    std::string currentModel;
    int64_t prevTotIn = 0, prevTotCached = 0, prevTotOut = 0, prevTotAll = 0;
    bool hasPrevTotal = false;
    std::set<std::pair<std::string, std::string>> countedSessionDayModel;

    std::string line;
    while (std::getline(in, line)) {
        bool isMeta = line.find("\"session_meta\"") != std::string::npos;
        bool isTurn = line.find("\"turn_context\"") != std::string::npos;
        bool isTok = line.find("\"token_count\"") != std::string::npos;
        if (!isMeta && !isTurn && !isTok) continue;

        json j = json::parse(line, nullptr, false);
        if (!j.is_object()) continue;
        std::string type = j.value("type", std::string());

        if (type == "session_meta" || type == "turn_context") {
            if (j.contains("payload") && j["payload"].is_object()) {
                const auto &pl = j["payload"];
                if (pl.contains("model") && pl["model"].is_string()) {
                    std::string m = pl["model"].get<std::string>();
                    if (!m.empty()) currentModel = std::move(m);
                }
            }
            continue;
        }

        if (type != "event_msg" || !j.contains("payload") || !j["payload"].is_object()) continue;
        const auto &pl = j["payload"];
        if (pl.value("type", std::string()) != "token_count") continue;

        std::string ts = j.value("timestamp", std::string());
        int64_t utc = parseIsoUtc(ts);

        // Extract historical official rate_limits (secondary = weekly, primary = 5h)
        if (outRateSamples && utc > 0 && pl.contains("rate_limits") && pl["rate_limits"].is_object()) {
            const auto &rl = pl["rate_limits"];
            std::string lid = rl.contains("limit_id") && rl["limit_id"].is_string()
                ? lowerA(rl["limit_id"].get<std::string>()) : std::string();
            if (lid.empty() || lid == "codex") {
                LocalUsageTracker::RateLimitSample smp;
                smp.ts = utc;
                if (rl.contains("secondary") && rl["secondary"].is_object()) {
                    smp.used7d = safeJsonDouble(rl["secondary"], "used_percent", -1.0);
                    smp.reset7d = safeJsonI64(rl["secondary"], "resets_at");
                }
                if (rl.contains("primary") && rl["primary"].is_object()) {
                    smp.used5h = safeJsonDouble(rl["primary"], "used_percent", -1.0);
                    smp.reset5h = safeJsonI64(rl["primary"], "resets_at");
                }
                if (smp.used7d >= 0.0 || smp.used5h >= 0.0) {
                    bool dup = !outRateSamples->empty() &&
                               std::abs(outRateSamples->back().used7d - smp.used7d) < 0.01 &&
                               outRateSamples->back().reset7d == smp.reset7d &&
                               std::abs(outRateSamples->back().used5h - smp.used5h) < 0.01 &&
                               outRateSamples->back().reset5h == smp.reset5h &&
                               localDateKey(outRateSamples->back().ts) == localDateKey(smp.ts);
                    if (!dup) outRateSamples->push_back(smp);
                }
            }
        }

        if (!pl.contains("info") || !pl["info"].is_object()) continue;
        const auto &info = pl["info"];

        int64_t dIn = 0, dCached = 0, dOut = 0, dAll = 0;
        if (info.contains("total_token_usage") && info["total_token_usage"].is_object()) {
            const auto &tu = info["total_token_usage"];
            int64_t tIn = safeJsonI64(tu, "input_tokens");
            int64_t tCached = safeJsonI64(tu, "cached_input_tokens");
            int64_t tOut = safeJsonI64(tu, "output_tokens");
            int64_t tAll = safeJsonI64(tu, "total_tokens");
            if (tAll <= 0) tAll = tIn + tOut;

            if (hasPrevTotal && tAll == prevTotAll && tIn == prevTotIn && tOut == prevTotOut) {
                continue; // Duplicate cumulative telemetry event
            }
            if (!hasPrevTotal || tAll < prevTotAll) {
                if (info.contains("last_token_usage") && info["last_token_usage"].is_object() && hasPrevTotal) {
                    const auto &lu = info["last_token_usage"];
                    dIn = safeJsonI64(lu, "input_tokens");
                    dCached = safeJsonI64(lu, "cached_input_tokens");
                    dOut = safeJsonI64(lu, "output_tokens");
                    dAll = safeJsonI64(lu, "total_tokens");
                } else {
                    dIn = tIn;
                    dCached = tCached;
                    dOut = tOut;
                    dAll = tAll;
                }
            } else {
                dIn = std::max<int64_t>(0, tIn - prevTotIn);
                dCached = std::max<int64_t>(0, tCached - prevTotCached);
                dOut = std::max<int64_t>(0, tOut - prevTotOut);
                dAll = std::max<int64_t>(0, tAll - prevTotAll);
            }
            prevTotIn = tIn;
            prevTotCached = tCached;
            prevTotOut = tOut;
            prevTotAll = tAll;
            hasPrevTotal = true;
        } else if (info.contains("last_token_usage") && info["last_token_usage"].is_object()) {
            const auto &lu = info["last_token_usage"];
            dIn = safeJsonI64(lu, "input_tokens");
            dCached = safeJsonI64(lu, "cached_input_tokens");
            dOut = safeJsonI64(lu, "output_tokens");
            dAll = safeJsonI64(lu, "total_tokens");
        }

        if (dIn <= 0 && dOut <= 0 && dAll <= 0) continue;
        // In Codex schema, cached_input_tokens is a subset of input_tokens
        int64_t cacheRead = std::min(dCached, dIn);
        int64_t freshIn = std::max<int64_t>(0, dIn - cacheRead);
        int64_t total = freshIn + cacheRead + dOut;
        if (total <= 0) total = dAll;
        if (total <= 0) continue;

        if (utc <= 0) continue;
        std::string dk = localDateKey(utc);
        std::string model = currentModel.empty() ? "codex" : currentModel;

        auto &entry = outByDate[dk].byModel[model];
        entry.name = model;
        entry.isClaudeGroup = false;
        entry.freshInput += freshIn;
        entry.cacheRead += cacheRead;
        entry.output += dOut;
        entry.total += total;
        if (countedSessionDayModel.insert({dk, model}).second) {
            entry.count += 1; // 1 session per file per day per model
        }
    }
}

void computeCodexQuotaByDate(std::vector<LocalUsageTracker::RateLimitSample> samples,
                             std::map<std::string, double> &out7dByDate,
                             std::map<std::string, double> &out5hByDate) {
    out7dByDate.clear();
    out5hByDate.clear();
    if (samples.empty()) return;
    std::sort(samples.begin(), samples.end(), [](const auto &a, const auto &b) { return a.ts < b.ts; });

    auto walkWindow = [&](bool weekly, std::map<std::string, double> &dst) {
        int64_t windowSec = weekly ? (7 * 86400) : (5 * 3600);
        int64_t prevReset = 0;
        double prevUsed = 0.0;
        bool hasPrev = false;

        for (const auto &s : samples) {
            double used = weekly ? s.used7d : s.used5h;
            int64_t rst = weekly ? s.reset7d : s.reset5h;
            if (used < 0.0) continue;
            used = std::clamp(used, 0.0, 100.0);
            std::string dk = localDateKey(s.ts);

            if (!hasPrev) {
                hasPrev = true;
                prevReset = rst;
                prevUsed = used;
                // If this first sample occurs on the very first day of a freshly started cycle,
                // credit its initial used_percent to that day; otherwise treat as baseline.
                if (rst > 0 && used > 0.01) {
                    int64_t cycleStart = rst - windowSec;
                    if (s.ts >= cycleStart - 300 && s.ts <= cycleStart + 86400) {
                        dst[dk] += used;
                    }
                }
                continue;
            }

            bool sameCycle = (rst == 0 || prevReset == 0)
                ? (used + 0.5 >= prevUsed)
                : (std::abs(rst - prevReset) <= 300);

            if (sameCycle) {
                if (used > prevUsed + 0.01) {
                    dst[dk] += (used - prevUsed);
                    prevUsed = used;
                }
                if (rst > 0) prevReset = rst;
            } else if (rst > prevReset + 300) {
                // Brand new reset cycle started: everything used in the new cycle starts from 0%
                prevReset = rst;
                prevUsed = used;
                if (used > 0.01) dst[dk] += used;
            } else if (rst == 0 && used < prevUsed - 0.5) {
                // Fallback reset detection when resets_at is absent
                prevUsed = used;
                if (used > 0.01) dst[dk] += used;
            }
        }
    };

    walkWindow(true, out7dByDate);
    walkWindow(false, out5hByDate);
}

static json watermarkToJson(const WindowWatermark &w) {
    return {{"init", w.initialized}, {"min", w.minRemaining}, {"rst", w.resetsAt}};
}

static WindowWatermark watermarkFromJson(const json &obj, const char *key) {
    WindowWatermark w;
    if (!obj.is_object() || !obj.contains(key) || !obj[key].is_object()) return w;
    const auto &v = obj[key];
    w.initialized = v.value("init", false);
    w.minRemaining = std::clamp(v.value("min", 100.0), 0.0, 100.0);
    w.resetsAt = v.value("rst", int64_t(0));
    return w;
}

void LocalUsageTracker::load(const fs::path &overrideFile) {
    int loadedVersion = 0;
    bool changed = false;
    {
        std::lock_guard<std::mutex> lk(mu);
        fs::path file = overrideFile.empty() ? (dataDirectory() / L"daily-usage.json") : overrideFile;
        std::ifstream in(file);
        if (in) {
            try {
                json j;
                in >> j;
                if (j.is_object()) {
                    loadedVersion = j.value("version", 1);
                    if (j.contains("days") && j["days"].is_object()) {
                        dailyQuota.clear();
                        for (auto it = j["days"].begin(); it != j["days"].end(); ++it) {
                            if (!it.value().is_object()) continue;
                            DailyQuotaRecord r;
                            r.agyGem7d = std::max(0.0, it.value().value("agyGem7d", 0.0));
                            r.agyGem5h = std::max(0.0, it.value().value("agyGem5h", 0.0));
                            r.agyCla7d = std::max(0.0, it.value().value("agyCla7d", 0.0));
                            r.agyCla5h = std::max(0.0, it.value().value("agyCla5h", 0.0));
                            r.cdx7d = std::max(0.0, it.value().value("cdx7d", 0.0));
                            r.cdx5h = std::max(0.0, it.value().value("cdx5h", 0.0));
                            r.mmx7d = std::max(0.0, it.value().value("mmx7d", 0.0));
                            r.mmx5h = std::max(0.0, it.value().value("mmx5h", 0.0));
                            dailyQuota[it.key()] = r;
                        }
                        while (dailyQuota.size() > 35) dailyQuota.erase(dailyQuota.begin());
                        changed = true;
                    }
                    if (j.contains("watermarks") && j["watermarks"].is_object()) {
                        const auto &wm = j["watermarks"];
                        lastAgyAccount = wm.value("agyAccount", std::string());
                        lastCdxAccount = wm.value("cdxAccount", std::string());
                        wmGem7d = watermarkFromJson(wm, "gem7d");
                        wmGem5h = watermarkFromJson(wm, "gem5h");
                        wmCla7d = watermarkFromJson(wm, "cla7d");
                        wmCla5h = watermarkFromJson(wm, "cla5h");
                        wmCdx7d = watermarkFromJson(wm, "cdx7d");
                        wmCdx5h = watermarkFromJson(wm, "cdx5h");
                        lastMmxAccount = wm.value("mmxAccount", std::string());
                        wmMmx7d = watermarkFromJson(wm, "mmx7d");
                        wmMmx5h = watermarkFromJson(wm, "mmx5h");
                        changed = true;
                    }
                }
            } catch (...) {}
        }
        if (overrideFile.empty()) {
            // Upgrade v1 (which had jitter-inflated sums) by resetting before jitter-free v2 backfill
            if (loadedVersion == 1) {
                dailyQuota.clear();
                changed = true;
            }
        }
        if (changed) {
            refreshSnapshotLocked();
            pendingFlush_.store(true, std::memory_order_relaxed);
        }
    }
    if (overrideFile.empty()) {
        backfillFromQuotaHistory({}, true);
    }
}

void LocalUsageTracker::backfillFromQuotaHistory(const fs::path &overrideHistoryFile, bool persist) {
    fs::path histFile = overrideHistoryFile.empty() ? (dataDirectory() / L"quota-history.json") : overrideHistoryFile;
    std::ifstream in(histFile);
    if (!in) return;
    json j;
    try { in >> j; } catch (...) { return; }
    if (!j.is_object() || !j.contains("series") || !j["series"].is_object()) return;

    auto extractSeriesDrops = [&](const char *key, int windowMinutes) -> std::map<std::string, double> {
        std::map<std::string, double> byDate;
        const auto &ser = j["series"];
        if (!ser.contains(key) || !ser[key].is_object()) return byDate;
        const auto &sObj = ser[key];
        int winMins = windowMinutes;
        if (sObj.contains("windowMins") && sObj["windowMins"].is_number_integer()) {
            int w = int(sObj["windowMins"].get<int64_t>());
            if (w > 0) winMins = w;
        }
        if (!sObj.contains("points") || !sObj["points"].is_array()) return byDate;
        int64_t seriesResetsAt = sObj.value("resetsAt", int64_t(0));
        bool hasPrev = false;
        double minRem = 100.0; // Low-water mark within current cycle to filter +/-0.5% server jitter!
        int64_t prevTs = 0;
        for (const auto &pt : sObj["points"]) {
            if (!pt.is_array() || pt.size() < 2) continue;
            if (!pt[0].is_number() || !pt[1].is_number()) continue;
            int64_t ts = pt[0].get<int64_t>();
            double rem = std::clamp(pt[1].get<double>(), 0.0, 100.0);
            if (!hasPrev) {
                minRem = rem;
                prevTs = ts;
                hasPrev = true;
                continue;
            }
            // Unified cycle-reset detection (never triggered by small resetsAt jitter/drift).
            // Legacy points have no per-point resetsAt, so the series-level anchor is used
            // (safe no-op for same-cycle samples, real rollover still detected).
            int64_t estResetsAt = seriesResetsAt > 0 ? seriesResetsAt + (ts - prevTs) : 0;
            bool cycleReset = isQuotaCycleReset(seriesResetsAt, estResetsAt, minRem, rem, winMins);
            if (cycleReset) {
                minRem = rem;
                prevTs = ts;
                continue;
            }
            if (rem < minRem - 0.01) {
                byDate[localDateKey(ts)] += (minRem - rem);
                minRem = rem;
            }
            prevTs = ts;
        }
        return byDate;
    };

    auto g7 = extractSeriesDrops("gemini_7d", 10080);
    auto g5 = extractSeriesDrops("gemini_5h", 300);
    auto c7 = extractSeriesDrops("claude_7d", 10080);
    auto c5 = extractSeriesDrops("claude_5h", 300);
    auto x7 = extractSeriesDrops("codex_7d", 10080);
    auto x5 = extractSeriesDrops("codex_5h", 300);
    auto m7 = extractSeriesDrops("mmx_7d", 10080);
    auto m5 = extractSeriesDrops("mmx_5h", 300);

    std::lock_guard<std::mutex> lk(mu);
    bool changed = false;
    auto mergeMax = [&](const std::map<std::string, double> &src, double DailyQuotaRecord::*field) {
        for (const auto &[dk, val] : src) {
            if (val <= 0.01) continue;
            auto &rec = dailyQuota[dk];
            if (val > rec.*field + 0.01) {
                rec.*field = val;
                changed = true;
            }
        }
    };
    mergeMax(g7, &DailyQuotaRecord::agyGem7d);
    mergeMax(g5, &DailyQuotaRecord::agyGem5h);
    mergeMax(c7, &DailyQuotaRecord::agyCla7d);
    mergeMax(c5, &DailyQuotaRecord::agyCla5h);
    mergeMax(x7, &DailyQuotaRecord::cdx7d);
    mergeMax(x5, &DailyQuotaRecord::cdx5h);
    mergeMax(m7, &DailyQuotaRecord::mmx7d); // MiniMax 7d backfill from quota-history.json
    mergeMax(m5, &DailyQuotaRecord::mmx5h); // MiniMax 5h backfill from quota-history.json
    while (dailyQuota.size() > 35) dailyQuota.erase(dailyQuota.begin());
    if (changed) {
        refreshSnapshotLocked();
        if (persist) {
            pendingFlush_.store(true, std::memory_order_relaxed);
            saveLocked({}, true); // explicit backfill persists immediately
        }
    }
}

void LocalUsageTracker::refreshSnapshotLocked() const {
    json days = json::object();
    for (const auto &[k, r] : dailyQuota) {
        days[k] = {
            {"agyGem7d", r.agyGem7d},
            {"agyGem5h", r.agyGem5h},
            {"agyCla7d", r.agyCla7d},
            {"agyCla5h", r.agyCla5h},
            {"cdx7d", r.cdx7d},
            {"cdx5h", r.cdx5h},
            {"mmx7d", r.mmx7d},
            {"mmx5h", r.mmx5h}
        };
    }
    json watermarks = {
        {"agyAccount", lastAgyAccount},
        {"cdxAccount", lastCdxAccount},
        {"mmxAccount", lastMmxAccount},
        {"gem7d", watermarkToJson(wmGem7d)},
        {"gem5h", watermarkToJson(wmGem5h)},
        {"cla7d", watermarkToJson(wmCla7d)},
        {"cla5h", watermarkToJson(wmCla5h)},
        {"cdx7d", watermarkToJson(wmCdx7d)},
        {"cdx5h", watermarkToJson(wmCdx5h)},
        {"mmx7d", watermarkToJson(wmMmx7d)},
        {"mmx5h", watermarkToJson(wmMmx5h)}
    };
    json root = {{"version", 2}, {"days", days}, {"watermarks", watermarks}};
    std::string text = root.dump(); // compact JSON (atomicWriteUtf8File persists it verbatim)
    // Caller holds mu; publish under saveMu_ (lock order is always mu -> saveMu_).
    std::lock_guard<std::mutex> slk(saveMu_);
    snapshotJson_ = std::move(text);
    snapshotValid_ = true;
}

void LocalUsageTracker::writeSnapshot(const fs::path &overrideFile, bool force) const {
    std::lock_guard<std::mutex> lk(saveMu_);
    if (!snapshotValid_) return;
    int64_t now = utcNow();
    if (!force && now - lastSaveAt_ < kSaveIntervalSec) return; // 30s write throttle
    fs::path dst = overrideFile.empty() ? (dataDirectory() / L"daily-usage.json") : overrideFile;
    if (atomicWriteUtf8File(dst, snapshotJson_)) {
        lastSaveAt_ = now;
        pendingFlush_.store(false, std::memory_order_relaxed);
    }
}

void LocalUsageTracker::saveLocked(const fs::path &overrideFile, bool force) const {
    refreshSnapshotLocked(); // caller holds mu
    writeSnapshot(overrideFile, force);
}

void LocalUsageTracker::save(const fs::path &overrideFile, bool force) const {
    // Fast path: a fresh snapshot already exists, so no mu is needed here.
    // This keeps save() safe even when a caller already holds mu (no self-deadlock).
    bool needRefresh = true;
    {
        std::lock_guard<std::mutex> slk(saveMu_);
        needRefresh = !snapshotValid_;
    }
    if (needRefresh) {
        std::lock_guard<std::mutex> lk(mu);
        refreshSnapshotLocked();
    }
    writeSnapshot(overrideFile, force);
}

void LocalUsageTracker::maybeSaveLocked(bool persist) const {
    if (!persist) return;
    saveLocked({}, false); // throttled (30s); explicit save() / dtor flushes the rest
}

LocalUsageTracker::~LocalUsageTracker() {
    try {
        if (pendingFlush_.load(std::memory_order_relaxed)) save({}, true); // flush throttled writes
    } catch (...) {
    }
}

static bool accumulateWatermark(WindowWatermark &wm, const std::optional<WindowQuota> &cur,
                                int windowMinutes, double &target) {
    if (!cur) return false;
    double val = std::clamp(cur->remaining, 0.0, 100.0);
    int64_t rst = cur->resetsAt;
    int mins = windowMinutes > 0 ? windowMinutes
                                 : (cur->windowMins > 0 ? cur->windowMins : 300);
    if (!wm.initialized) {
        wm.initialized = true;
        wm.minRemaining = val;
        wm.resetsAt = rst;
        return false;
    }

    // Unified cycle-reset detection: small resetsAt jitter/drift must NOT start a new cycle.
    bool cycleReset = isQuotaCycleReset(wm.resetsAt, rst, wm.minRemaining, val, mins);
    if (cycleReset) {
        wm.resetsAt = rst;
        wm.minRemaining = val;
        if (val < 99.9) {
            target += (100.0 - val);
            return true;
        }
        return false;
    }

    if (rst > 0) wm.resetsAt = rst;
    // Only record drops strictly below the cycle low-water mark (immune to +/-0.5% server jitter!)
    if (val < wm.minRemaining - 0.01) {
        target += (wm.minRemaining - val);
        wm.minRemaining = val;
        return true;
    }
    return false;
}

void LocalUsageTracker::observeAgy(const AgyState &state, int64_t now, bool persist) {
    if (!state.error.empty() || !state.updatedAt) return;
    std::lock_guard<std::mutex> lk(mu);
    if (!lastAgyAccount.empty() && !state.accountKey.empty() && lastAgyAccount != state.accountKey) {
        wmGem7d = {}; wmGem5h = {}; wmCla7d = {}; wmCla5h = {};
    }
    if (!state.accountKey.empty()) lastAgyAccount = state.accountKey;

    auto &rec = dailyQuota[localDateKey(now)];
    bool changed = false;
    changed |= accumulateWatermark(wmGem7d, state.gemini7d, 10080, rec.agyGem7d);
    changed |= accumulateWatermark(wmGem5h, state.gemini5h, 300, rec.agyGem5h);
    changed |= accumulateWatermark(wmCla7d, state.claude7d, 10080, rec.agyCla7d);
    changed |= accumulateWatermark(wmCla5h, state.claude5h, 300, rec.agyCla5h);
    while (dailyQuota.size() > 35) dailyQuota.erase(dailyQuota.begin());
    if (changed) {
        refreshSnapshotLocked();
        if (persist) pendingFlush_.store(true, std::memory_order_relaxed);
        maybeSaveLocked(persist); // 30s throttled write; explicit save()/dtor flushes
    }
}

void LocalUsageTracker::observeCodex(const CodexState &state, int64_t now, bool persist) {
    if (!state.error.empty() || !state.updatedAt) return;
    std::lock_guard<std::mutex> lk(mu);
    if (!lastCdxAccount.empty() && !state.accountKey.empty() && lastCdxAccount != state.accountKey) {
        wmCdx7d = {}; wmCdx5h = {};
    }
    if (!state.accountKey.empty()) lastCdxAccount = state.accountKey;

    auto &rec = dailyQuota[localDateKey(now)];
    bool changed = false;
    changed |= accumulateWatermark(wmCdx7d, state.week, 10080, rec.cdx7d);
    changed |= accumulateWatermark(wmCdx5h, state.hour, 300, rec.cdx5h);
    while (dailyQuota.size() > 35) dailyQuota.erase(dailyQuota.begin());
    if (changed) {
        refreshSnapshotLocked();
        if (persist) pendingFlush_.store(true, std::memory_order_relaxed);
        maybeSaveLocked(persist); // 30s throttled write; explicit save()/dtor flushes
    }
}

void LocalUsageTracker::observeMiniMax(const MiniMaxState &state, int64_t now, bool persist) {
    if (!state.error.empty() || !state.updatedAt) return;
    std::lock_guard<std::mutex> lk(mu);
    if (!lastMmxAccount.empty() && !state.accountKey.empty() && lastMmxAccount != state.accountKey) {
        wmMmx7d = {}; wmMmx5h = {};
    }
    if (!state.accountKey.empty()) lastMmxAccount = state.accountKey;

    auto &rec = dailyQuota[localDateKey(now)];
    bool changed = false;
    changed |= accumulateWatermark(wmMmx7d, state.week, 10080, rec.mmx7d);
    changed |= accumulateWatermark(wmMmx5h, state.hour, 300, rec.mmx5h);
    while (dailyQuota.size() > 35) dailyQuota.erase(dailyQuota.begin());
    if (changed) {
        refreshSnapshotLocked();
        if (persist) pendingFlush_.store(true, std::memory_order_relaxed);
        maybeSaveLocked(persist); // 30s throttled write; explicit save()/dtor flushes
    }
}

LocalPlatformStats LocalUsageTracker::buildMiniMaxStats(int64_t now) {
    LocalPlatformStats out;
    initEmpty30Days(out.days30, now);
    {
        std::lock_guard<std::mutex> lk(mu);
        for (int i = 0; i < 30; ++i) {
            auto it = dailyQuota.find(out.days30[size_t(i)].date);
            if (it != dailyQuota.end()) {
                out.days30[size_t(i)].quota7dA = it->second.mmx7d;
                out.days30[size_t(i)].quota5hA = it->second.mmx5h;
            }
        }
    }
    out.scannedAt = now;
    return out;
}

LocalPlatformStats LocalUsageTracker::makeMockMiniMaxStats(int64_t now) {
    LocalPlatformStats out;
    initEmpty30Days(out.days30, now);
    static const double q7[7] = {3.0, 6.5, 4.0, 8.5, 5.5, 3.5, 5.0};
    static const double q5[7] = {12.0, 26.0, 16.0, 34.0, 22.0, 14.0, 24.0};
    for (int i = 0; i < 7; ++i) {
        auto &b = out.days30[size_t(23 + i)];
        b.quota7dA = q7[i];
        b.quota5hA = q5[i];
    }
    out.scannedAt = now;
    return out;
}

static std::vector<TokenModelUsage> sortModelsDesc(const std::map<std::string, TokenModelUsage> &src) {
    std::vector<TokenModelUsage> out;
    out.reserve(src.size());
    for (const auto &[_, m] : src) {
        if (m.total > 0 || m.count > 0) out.push_back(m);
    }
    std::sort(out.begin(), out.end(), [](const TokenModelUsage &a, const TokenModelUsage &b) {
        if (a.total != b.total) return a.total > b.total;
        return a.count > b.count;
    });
    return out;
}

static void mergeIntoModelMap(std::map<std::string, TokenModelUsage> &dst, const TokenModelUsage &m) {
    auto &e = dst[m.name];
    e.name = m.name;
    e.isClaudeGroup = m.isClaudeGroup;
    e.freshInput += m.freshInput;
    e.cacheRead += m.cacheRead;
    e.output += m.output;
    e.total += m.total;
    e.count += m.count;
}

static int64_t fileMtimeTicks(const fs::path &p) {
    std::error_code ec;
    auto ft = fs::last_write_time(p, ec);
    if (ec) return 0;
    return ft.time_since_epoch().count();
}

LocalPlatformStats LocalUsageTracker::scanAgy(int64_t now, const fs::path &overrideBrainDir) {
    fs::path root = overrideBrainDir.empty() ? antigravityBrainDir() : overrideBrainDir;
    LocalPlatformStats out;
    initEmpty30Days(out.days30, now);
    out.scannedAt = now;

    std::map<std::string, size_t> idxByDate;
    for (size_t i = 0; i < 30; ++i) idxByDate[out.days30[i].date] = i;

    // ---- Short lock #1: copy the cache metadata we need to decide what to re-parse ----
    std::map<std::wstring, std::pair<int64_t, uintmax_t>> knownMeta;
    {
        std::lock_guard<std::mutex> lk(mu);
        // Merge persistent quota deltas first
        for (size_t i = 0; i < 30; ++i) {
            if (auto it = dailyQuota.find(out.days30[i].date); it != dailyQuota.end()) {
                out.days30[i].quota7dA = it->second.agyGem7d;
                out.days30[i].quota7dB = it->second.agyCla7d;
                out.days30[i].quota5hA = it->second.agyGem5h;
                out.days30[i].quota5hB = it->second.agyCla5h;
            }
        }
        for (const auto &[key, ce] : agyFileCache) knownMeta[key] = {ce.mtime, ce.size};
    }

    // ---- Unlocked: full directory traversal + file reads + JSONL parsing ----
    std::set<std::wstring> seenFiles;
    std::map<std::wstring, FileCacheEntry> parsed; // only files that actually changed
    std::error_code ec;
    if (!root.empty() && fs::exists(root, ec)) {
        auto cutoffTime = fs::file_time_type::clock::now() - std::chrono::hours(24 * 32);
        for (const auto &ent : fs::directory_iterator(root, fs::directory_options::skip_permission_denied, ec)) {
            if (ec || !ent.is_directory(ec)) continue;
            fs::path logFile = ent.path() / L".system_generated" / L"logs" / L"transcript.jsonl";
            if (!fs::exists(logFile, ec)) {
                // Also support direct transcript.jsonl in test/override dirs
                logFile = ent.path() / L"transcript.jsonl";
                if (!fs::exists(logFile, ec)) continue;
            }
            auto lwt = fs::last_write_time(logFile, ec);
            if (!ec && overrideBrainDir.empty() && lwt < cutoffTime) continue;

            std::wstring key = logFile.wstring();
            seenFiles.insert(key);
            int64_t mt = fileMtimeTicks(logFile);
            uintmax_t sz = fs::file_size(logFile, ec);
            auto known = knownMeta.find(key);
            if (known != knownMeta.end() && known->second.first == mt && known->second.second == sz)
                continue; // unchanged -> reuse cached parse result
            std::ifstream fin(logFile, std::ios::binary);
            if (!fin) continue;
            FileCacheEntry ce;
            parseAgyTranscriptStream(fin, ce.byDate);
            ce.mtime = mt;
            ce.size = sz;
            parsed.emplace(key, std::move(ce));
        }
    }

    // ---- Short lock #2: merge parsed results into the cache, drop stale entries ----
    {
        std::lock_guard<std::mutex> lk(mu);
        for (auto &[key, ce] : parsed) agyFileCache[key] = std::move(ce);
        for (auto it = agyFileCache.begin(); it != agyFileCache.end();) {
            if (!seenFiles.count(it->first)) it = agyFileCache.erase(it);
            else ++it;
        }
    }

    // ---- Unlocked: aggregate from a consistent local snapshot of the cache ----
    std::map<std::wstring, FileCacheEntry> cacheSnapshot;
    {
        std::lock_guard<std::mutex> lk(mu);
        cacheSnapshot = agyFileCache;
    }

    std::array<std::map<std::string, TokenModelUsage>, 30> perDayModels;
    std::map<std::string, TokenModelUsage> agg7, agg30;
    for (const auto &[_, ce] : cacheSnapshot) {
        for (const auto &[dk, dm] : ce.byDate) {
            auto dit = idxByDate.find(dk);
            if (dit == idxByDate.end()) continue;
            size_t idx = dit->second;
            for (const auto &[__, m] : dm.byModel) {
                mergeIntoModelMap(perDayModels[idx], m);
                mergeIntoModelMap(agg30, m);
                if (idx >= 23) mergeIntoModelMap(agg7, m);
            }
        }
    }
    for (size_t i = 0; i < 30; ++i) {
        out.days30[i].models = sortModelsDesc(perDayModels[i]);
        for (const auto &m : out.days30[i].models) {
            out.days30[i].totalTokens += m.total;
            if (m.isClaudeGroup) out.days30[i].groupBTokens += m.total;
            else out.days30[i].groupATokens += m.total;
            out.days30[i].count += m.count;
        }
    }
    out.models7 = sortModelsDesc(agg7);
    out.models30 = sortModelsDesc(agg30);
    return out;
}

LocalPlatformStats LocalUsageTracker::scanCodex(int64_t now, const fs::path &overrideSessionsDir) {
    fs::path root = overrideSessionsDir.empty() ? (codexHomeDir() / L"sessions") : overrideSessionsDir;
    LocalPlatformStats out;
    initEmpty30Days(out.days30, now);
    out.scannedAt = now;

    std::map<std::string, size_t> idxByDate;
    for (size_t i = 0; i < 30; ++i) idxByDate[out.days30[i].date] = i;

    // ---- Short lock #1: copy the cache metadata we need to decide what to re-parse ----
    std::map<std::wstring, std::pair<int64_t, uintmax_t>> knownMeta;
    {
        std::lock_guard<std::mutex> lk(mu);
        for (size_t i = 0; i < 30; ++i) {
            if (auto it = dailyQuota.find(out.days30[i].date); it != dailyQuota.end()) {
                out.days30[i].quota7dA = it->second.cdx7d;
                out.days30[i].quota5hA = it->second.cdx5h;
            }
        }
        for (const auto &[key, ce] : cdxFileCache) knownMeta[key] = {ce.mtime, ce.size};
    }

    // ---- Unlocked: full recursive traversal + file reads + JSONL parsing ----
    std::set<std::wstring> seenFiles;
    std::map<std::wstring, FileCacheEntry> parsed; // only files that actually changed
    std::error_code ec;
    if (!root.empty() && fs::exists(root, ec)) {
        auto cutoffTime = fs::file_time_type::clock::now() - std::chrono::hours(24 * 32);
        for (const auto &ent : fs::recursive_directory_iterator(root, fs::directory_options::skip_permission_denied, ec)) {
            if (ec || !ent.is_regular_file(ec)) continue;
            if (ent.path().extension() != L".jsonl") continue;
            auto lwt = fs::last_write_time(ent.path(), ec);
            if (!ec && overrideSessionsDir.empty() && lwt < cutoffTime) continue;

            std::wstring key = ent.path().wstring();
            seenFiles.insert(key);
            int64_t mt = fileMtimeTicks(ent.path());
            uintmax_t sz = fs::file_size(ent.path(), ec);
            auto known = knownMeta.find(key);
            if (known != knownMeta.end() && known->second.first == mt && known->second.second == sz)
                continue; // unchanged -> reuse cached parse result
            std::ifstream fin(ent.path(), std::ios::binary);
            if (!fin) continue;
            FileCacheEntry ce;
            parseCodexSessionStream(fin, ce.byDate, &ce.rateSamples);
            ce.mtime = mt;
            ce.size = sz;
            parsed.emplace(key, std::move(ce));
        }
    }

    // ---- Short lock #2: merge parsed results into the cache, drop stale entries ----
    {
        std::lock_guard<std::mutex> lk(mu);
        for (auto &[key, ce] : parsed) cdxFileCache[key] = std::move(ce);
        for (auto it = cdxFileCache.begin(); it != cdxFileCache.end();) {
            if (!seenFiles.count(it->first)) it = cdxFileCache.erase(it);
            else ++it;
        }
    }

    // ---- Unlocked: aggregate from a consistent local snapshot of the cache ----
    std::map<std::wstring, FileCacheEntry> cacheSnapshot;
    {
        std::lock_guard<std::mutex> lk(mu);
        cacheSnapshot = cdxFileCache;
    }

    std::array<std::map<std::string, TokenModelUsage>, 30> perDayModels;
    std::map<std::string, TokenModelUsage> agg7, agg30;
    std::vector<RateLimitSample> allRateSamples;
    for (const auto &[_, ce] : cacheSnapshot) {
        for (const auto &rs : ce.rateSamples) allRateSamples.push_back(rs);
        for (const auto &[dk, dm] : ce.byDate) {
            auto dit = idxByDate.find(dk);
            if (dit == idxByDate.end()) continue;
            size_t idx = dit->second;
            for (const auto &[__, m] : dm.byModel) {
                mergeIntoModelMap(perDayModels[idx], m);
                mergeIntoModelMap(agg30, m);
                if (idx >= 23) mergeIntoModelMap(agg7, m);
            }
        }
    }

    // Merge official Codex JSONL rate_limits timeline (gives real 7d & 30d quota history immediately!)
    std::map<std::string, double> rl7d, rl5h;
    computeCodexQuotaByDate(std::move(allRateSamples), rl7d, rl5h);
    for (size_t i = 0; i < 30; ++i) {
        const auto &dk = out.days30[i].date;
        if (auto it = rl7d.find(dk); it != rl7d.end())
            out.days30[i].quota7dA = std::max(out.days30[i].quota7dA, it->second);
        if (auto it = rl5h.find(dk); it != rl5h.end())
            out.days30[i].quota5hA = std::max(out.days30[i].quota5hA, it->second);
    }

    for (size_t i = 0; i < 30; ++i) {
        out.days30[i].models = sortModelsDesc(perDayModels[i]);
        for (const auto &m : out.days30[i].models) {
            out.days30[i].totalTokens += m.total;
            out.days30[i].groupATokens += m.total;
            out.days30[i].count += m.count;
        }
    }
    out.models7 = sortModelsDesc(agg7);
    out.models30 = sortModelsDesc(agg30);
    return out;
}

LocalPlatformStats LocalUsageTracker::makeMockAgyStats(int64_t now) {
    LocalPlatformStats st;
    initEmpty30Days(st.days30, now);
    st.scannedAt = now;
    const int64_t gVals[7] = {12400000, 0, 21800000, 15200000, 0, 36400000, 83700000};
    const int64_t cVals[7] = {0, 0, 8600000, 0, 0, 6200000, 0};
    const double gPct[7] = {6, 0, 9, 7, 0, 14, 32};
    const double cPct[7] = {0, 0, 5, 0, 0, 4, 0};
    std::map<std::string, TokenModelUsage> agg;
    for (int i = 0; i < 7; ++i) {
        auto &b = st.days30[size_t(23 + i)];
        b.groupATokens = gVals[i];
        b.groupBTokens = cVals[i];
        b.totalTokens = gVals[i] + cVals[i];
        b.quota7dA = gPct[i];
        b.quota7dB = cPct[i];
        b.quota5hA = gPct[i] * 1.4;
        b.quota5hB = cPct[i] * 1.3;
        if (gVals[i] > 0) {
            TokenModelUsage m{"gemini-4-neon-high", false, gVals[i] / 18, gVals[i] * 16 / 18, gVals[i] / 18, gVals[i], std::max<int64_t>(8, gVals[i] / 240000)};
            b.models.push_back(m);
            mergeIntoModelMap(agg, m);
            b.count += m.count;
        }
        if (cVals[i] > 0) {
            TokenModelUsage m{"claude-sonnet-5.5", true, cVals[i] / 16, cVals[i] * 14 / 16, cVals[i] / 16, cVals[i], std::max<int64_t>(5, cVals[i] / 260000)};
            b.models.push_back(m);
            mergeIntoModelMap(agg, m);
            b.count += m.count;
        }
    }
    st.models7 = st.models30 = sortModelsDesc(agg);
    return st;
}

LocalPlatformStats LocalUsageTracker::makeMockCodexStats(int64_t now) {
    LocalPlatformStats st;
    initEmpty30Days(st.days30, now);
    st.scannedAt = now;
    const int64_t vals[7] = {4200000, 0, 12800000, 0, 6500000, 16400000, 6700000};
    const double pcts[7] = {3, 0, 7, 0, 4, 11, 4};
    std::map<std::string, TokenModelUsage> agg;
    for (int i = 0; i < 7; ++i) {
        auto &b = st.days30[size_t(23 + i)];
        b.totalTokens = b.groupATokens = vals[i];
        b.quota7dA = pcts[i];
        b.quota5hA = pcts[i] * 2.2;
        if (vals[i] > 0) {
            TokenModelUsage m{"gpt-6.1-terra", false, vals[i] / 8, vals[i] * 6 / 8, vals[i] / 8, vals[i], std::max<int64_t>(1, vals[i] / 2500000)};
            b.models.push_back(m);
            mergeIntoModelMap(agg, m);
            b.count += m.count;
        }
    }
    st.models7 = st.models30 = sortModelsDesc(agg);
    return st;
}

} // namespace aqb
