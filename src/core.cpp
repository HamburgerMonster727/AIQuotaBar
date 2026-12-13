#include "core.hpp"
#include <winhttp.h>
#include <wincred.h>
#include <ctime>

namespace aqb {

std::wstring wide(const std::string &s) {
    if (s.empty()) return {};
    int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), int(s.size()), nullptr, 0);
    if (n <= 0) return {};
    std::wstring out(n, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), int(s.size()), out.data(), n);
    return out;
}

std::string utf8(const std::wstring &s) {
    if (s.empty()) return {};
    int n = WideCharToMultiByte(CP_UTF8, 0, s.data(), int(s.size()), nullptr, 0, nullptr, nullptr);
    if (n <= 0) return {};
    std::string out(n, '\0');
    WideCharToMultiByte(CP_UTF8, 0, s.data(), int(s.size()), out.data(), n, nullptr, nullptr);
    return out;
}

std::wstring lowerW(std::wstring s) {
    for (auto &c : s) c = towlower(c);
    return s;
}

std::string lowerA(std::string s) {
    for (auto &c : s) c = char(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

fs::path executablePath() {
    std::wstring buf(32768, L'\0');
    DWORD n = GetModuleFileNameW(nullptr, buf.data(), DWORD(buf.size()));
    buf.resize(n);
    return fs::path(buf);
}

fs::path dataDirectory() {
    PWSTR local = nullptr;
    fs::path base;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &local)) && local) {
        base = fs::path(local);
        CoTaskMemFree(local);
    } else {
        base = executablePath().parent_path();
    }
    auto dir = base / L"AIQuotaBar";
    std::error_code ec;
    fs::create_directories(dir, ec);
    return dir;
}

fs::path codexHomeDir() {
    wchar_t buf[4096]{};
    DWORD n = GetEnvironmentVariableW(L"CODEX_HOME", buf, 4096);
    if (n > 0 && n < 4096) return fs::path(buf);
    PWSTR profile = nullptr;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_Profile, 0, nullptr, &profile)) && profile) {
        fs::path p(profile);
        CoTaskMemFree(profile);
        return p / L".codex";
    }
    return {};
}

std::wstring quoteArg(const std::wstring &s) {
    return L"\"" + s + L"\"";
}

int64_t utcNow() {
    return std::chrono::duration_cast<std::chrono::seconds>(
               std::chrono::system_clock::now().time_since_epoch())
        .count();
}

bool systemLightTheme() {
    DWORD value = 0, size = sizeof(value);
    if (RegGetValueW(HKEY_CURRENT_USER,
                     L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
                     L"SystemUsesLightTheme", RRF_RT_REG_DWORD, nullptr, &value, &size) == ERROR_SUCCESS) {
        return value != 0;
    }
    return false;
}

bool motionEnabled() {
    BOOL enabled = TRUE;
    SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION, 0, &enabled, 0);
    return enabled != FALSE;
}

std::wstring formatLocalTime(int64_t utcSec, bool withDate) {
    if (utcSec <= 0) return L"--";
    std::time_t t = static_cast<std::time_t>(utcSec);
    std::tm local{};
    if (localtime_s(&local, &t) != 0) return L"--";
    wchar_t buf[64]{};
    wcsftime(buf, 64, withDate ? L"%m/%d %H:%M" : L"%H:%M:%S", &local);
    return buf;
}

std::wstring formatShortCountdown(int64_t resetsAt, int64_t now) {
    if (resetsAt <= 0) return L"满额待用";
    int64_t diff = resetsAt - now;
    if (diff <= 0) return L"即将重置";
    int64_t mins = (diff + 59) / 60;
    int64_t days = mins / 1440;
    int64_t hours = (mins % 1440) / 60;
    int64_t remMins = mins % 60;
    std::wostringstream ss;
    if (days > 0) ss << days << L"天" << hours << L"h";
    else if (hours > 0) ss << hours << L"h" << remMins << L"m";
    else ss << remMins << L"m";
    return ss.str();
}

int64_t parseIsoUtc(const std::string &iso) {
    if (iso.size() < 19) return 0;
    int y = 0, mo = 0, d = 0, h = 0, mi = 0, s = 0;
    if (sscanf(iso.c_str(), "%d-%d-%dT%d:%d:%d", &y, &mo, &d, &h, &mi, &s) != 6) return 0;
    if (y <= 1970) return 0;
    std::tm t{};
    t.tm_year = y - 1900;
    t.tm_mon = mo - 1;
    t.tm_mday = d;
    t.tm_hour = h;
    t.tm_min = mi;
    t.tm_sec = s;
    int64_t epoch = static_cast<int64_t>(_mkgmtime(&t));
    return epoch > 0 ? epoch : 0;
}

int calendarDayDiffLocal(int64_t nowUtc, int64_t targetUtc) {
    if (targetUtc <= 0) return -999;
    std::time_t t1 = static_cast<std::time_t>(nowUtc);
    std::time_t t2 = static_cast<std::time_t>(targetUtc);
    std::tm l1{}, l2{};
    if (localtime_s(&l1, &t1) != 0 || localtime_s(&l2, &t2) != 0) return -999;
    l1.tm_hour = 12; l1.tm_min = 0; l1.tm_sec = 0; l1.tm_isdst = -1;
    l2.tm_hour = 12; l2.tm_min = 0; l2.tm_sec = 0; l2.tm_isdst = -1;
    double secs = difftime(mktime(&l2), mktime(&l1));
    return int(std::llround(secs / 86400.0));
}

std::string localDateKey(int64_t utcSec) {
    if (utcSec <= 0) return {};
    std::time_t t = static_cast<std::time_t>(utcSec);
    std::tm l{};
    if (localtime_s(&l, &t) != 0) return {};
    char buf[16]{};
    strftime(buf, sizeof(buf), "%Y-%m-%d", &l);
    return buf;
}

std::string hashKey(const std::string &value) {
    if (value.empty()) return {};
    uint64_t h = 14695981039346656037ULL;
    for (unsigned char c : value) {
        h ^= c;
        h *= 1099511628211ULL;
    }
    std::ostringstream ss;
    ss << std::hex << std::setw(16) << std::setfill('0') << h;
    return ss.str();
}

std::wstring maskEmail(const std::string &email) {
    auto at = email.find('@');
    if (at == std::string::npos || at == 0) return wide(email);
    std::string local = email.substr(0, at);
    std::string domain = email.substr(at);
    if (local.size() <= 2) return wide(local.substr(0, 1) + "***" + domain);
    return wide(local.substr(0, 2) + "***" + domain);
}

Color parseColor(const std::string &hex, Color fallback) {
    if (hex.size() == 7 && hex[0] == '#') {
        unsigned r = 0, g = 0, b = 0;
        if (sscanf(hex.c_str() + 1, "%02x%02x%02x", &r, &g, &b) == 3)
            return Color(255, BYTE(r), BYTE(g), BYTE(b));
    }
    return fallback;
}

std::string hexColor(Color c) {
    char buf[16]{};
    snprintf(buf, sizeof(buf), "#%02X%02X%02X", c.GetR(), c.GetG(), c.GetB());
    return buf;
}

static bool jBool(const json &j, const char *k, bool def) {
    return j.contains(k) && j[k].is_boolean() ? j[k].get<bool>() : def;
}
static int jInt(const json &j, const char *k, int def, int lo, int hi) {
    if (!j.contains(k) || !j[k].is_number_integer()) return def;
    return std::clamp(j[k].get<int>(), lo, hi);
}
static double jDbl(const json &j, const char *k, double def, double lo, double hi) {
    if (!j.contains(k) || !j[k].is_number()) return def;
    double v = j[k].get<double>();
    return std::isfinite(v) ? std::clamp(v, lo, hi) : def;
}
static std::string jStr(const json &j, const char *k, const std::string &def) {
    return j.contains(k) && j[k].is_string() ? j[k].get<std::string>() : def;
}

Settings Settings::fromJson(const json &j) {
    Settings s;
    if (!j.is_object()) return s;
    s.themeMode = jStr(j, "themeMode", "dark");
    s.merged = jBool(j, "merged", true);
    s.style = jStr(j, "style", "ticks");
    if (j.contains("scale") && j["scale"].is_number())
        s.scale = std::clamp(j["scale"].get<double>(), 0.6, 1.4);
    if (j.contains("flyoutScale") && j["flyoutScale"].is_number())
        s.flyoutScale = std::clamp(j["flyoutScale"].get<double>(), 0.7, 1.4);
    s.agy5hColor = jStr(j, "agy5hColor", "#60A5FA");
    s.agy7dColor = jStr(j, "agy7dColor", "#A78BFA");
    s.cdx5hColor = jStr(j, "cdx5hColor", "#EF4444");
    s.cdx7dColor = jStr(j, "cdx7dColor", "#38BDF8");
    s.mmx5hColor = jStr(j, "mmx5hColor", "#F43F5E");
    s.mmx7dColor = jStr(j, "mmx7dColor", "#FB923C");
    s.warnColoring = jBool(j, "warnColoring", true);
    s.backgroundOpacity = jInt(j, "backgroundOpacity", 0, 0, 100);
    s.iconOpacity = jInt(j, "iconOpacity", 100, 10, 100);
    s.showBrandIcons = jBool(j, "showBrandIcons", true);
    s.letters = jBool(j, "letters", true);

    if (j.contains("stylePrefs") && j["stylePrefs"].is_object()) {
        for (size_t i = 0; i < StyleIds.size(); ++i) {
            auto it = j["stylePrefs"].find(StyleIds[i]);
            if (it != j["stylePrefs"].end() && it->is_object()) {
                s.prefs[i].remaining = jBool(*it, "remaining", true);
                s.prefs[i].percent = jBool(*it, "percent", true);
                s.prefs[i].animate = jBool(*it, "animate", true);
            }
        }
    }

    if (j.contains("moduleOrder") && j["moduleOrder"].is_array()) {
        s.moduleOrder.clear();
        for (auto &m : j["moduleOrder"])
            if (m.is_string()) s.moduleOrder.push_back(m.get<std::string>());
        // Smooth upgrade from 4-module configs: place newly added MiniMax 3rd (right after Codex)
        if (std::find(s.moduleOrder.begin(), s.moduleOrder.end(), "mmx") == s.moduleOrder.end()) {
            auto cdxIt = std::find(s.moduleOrder.begin(), s.moduleOrder.end(), "cdx");
            if (cdxIt != s.moduleOrder.end()) s.moduleOrder.insert(cdxIt + 1, "mmx");
            else s.moduleOrder.insert(s.moduleOrder.begin() + std::min<size_t>(2, s.moduleOrder.size()), "mmx");
        }
    }
    s.sanitizeModuleOrder();

    s.displayMode = jStr(j, "displayMode", "all");
    if (j.contains("displays") && j["displays"].is_array()) {
        for (auto &d : j["displays"])
            if (d.is_string()) s.displays.push_back(d.get<std::string>());
    }
    s.avoidIcons = jBool(j, "avoidIcons", true);
    s.hideFullscreen = jBool(j, "hideFullscreen", true);
    s.flyoutGrid = jBool(j, "flyoutGrid", true);
    if (j.contains("savedPositions") && j["savedPositions"].is_object()) {
        for (auto it = j["savedPositions"].begin(); it != j["savedPositions"].end(); ++it) {
            if (it.value().is_number_integer()) s.savedPositions[it.key()] = it.value().get<int>();
        }
    }

    s.notifyEnabled = jBool(j, "notifyEnabled", true);
    s.notifyGeminiReset = jBool(j, "notifyGeminiReset", true);
    s.notifyClaudeReset = jBool(j, "notifyClaudeReset", true);
    s.notifyCodexReset = jBool(j, "notifyCodexReset", true);
    s.notifyMmxReset = jBool(j, "notifyMmxReset", true);
    s.notifyOnlyIfUsed = jBool(j, "notifyOnlyIfUsed", true);
    s.notifyLow5h = jBool(j, "notifyLow5h", true);
    s.notifyLow7d = jBool(j, "notifyLow7d", true);
    s.notifyAgyLow5h = jBool(j, "notifyAgyLow5h", s.notifyLow5h);
    s.notifyAgyLow5hThreshold = jInt(j, "notifyAgyLow5hThreshold", 20, 1, 99);
    s.notifyAgyLow7d = jBool(j, "notifyAgyLow7d", s.notifyLow7d);
    s.notifyAgyLow7dThreshold = jInt(j, "notifyAgyLow7dThreshold", 10, 1, 99);
    s.notifyCdxLow5h = jBool(j, "notifyCdxLow5h", s.notifyLow5h);
    s.notifyCdxLow5hThreshold = jInt(j, "notifyCdxLow5hThreshold", 20, 1, 99);
    s.notifyCdxLow7d = jBool(j, "notifyCdxLow7d", s.notifyLow7d);
    s.notifyCdxLow7dThreshold = jInt(j, "notifyCdxLow7dThreshold", 10, 1, 99);
    s.notifyMmxLow5h = jBool(j, "notifyMmxLow5h", s.notifyLow5h);
    s.notifyMmxLow5hThreshold = jInt(j, "notifyMmxLow5hThreshold", 20, 1, 99);
    s.notifyMmxLow7d = jBool(j, "notifyMmxLow7d", s.notifyLow7d);
    s.notifyMmxLow7dThreshold = jInt(j, "notifyMmxLow7dThreshold", 10, 1, 99);
    s.notifyCardAdded = jBool(j, "notifyCardAdded", true);
    s.notifyCardTomorrow = jBool(j, "notifyCardTomorrow", true);
    s.notifyCardOneHour = jBool(j, "notifyCardOneHour", true);
    s.notifyDshLowBalance = jBool(j, "notifyDshLowBalance", true);
    s.notifyDshLowThreshold = std::clamp(jDbl(j, "notifyDshLowThreshold", 5.0, 0.01, 99999.0), 0.01, 99999.0);
    s.notifyMimoLowBalance = jBool(j, "notifyMimoLowBalance", true);
    s.notifyMimoLowThreshold = std::clamp(jDbl(j, "notifyMimoLowThreshold", 5.0, 0.01, 99999.0), 0.01, 99999.0);
    s.notifyMuteFullscreen = jBool(j, "notifyMuteFullscreen", true);
    s.notifyQuietEnabled = jBool(j, "notifyQuietEnabled", false);
    s.notifyQuietStartHour = jInt(j, "notifyQuietStartHour", 23, 0, 23);
    s.notifyQuietEndHour = jInt(j, "notifyQuietEndHour", 8, 0, 23);
    s.notifyQuietAllowZero = jBool(j, "notifyQuietAllowZero", true);

    s.agyEnabled = jBool(j, "agyEnabled", true);
    s.agyFollowApp = jBool(j, "agyFollowApp", false);
    s.agyShow5h = jBool(j, "agyShow5h", true);
    s.agyShow7d = jBool(j, "agyShow7d", true);
    s.agyShowCredits = jBool(j, "agyShowCredits", true);
    s.agyShowStats = jBool(j, "agyShowStats", true);
    s.agyStatsMetric = jStr(j, "agyStatsMetric", "tokens");
    if (s.agyStatsMetric != "tokens" && s.agyStatsMetric != "pct") s.agyStatsMetric = "tokens";
    s.agyDetailOpen = jBool(j, "agyDetailOpen", false);
    s.agyPlanBadge = jStr(j, "agyPlanBadge", "Pro");
    s.agyPath = wide(jStr(j, "agyPath", ""));
    s.agyUseStatusLine = jBool(j, "agyUseStatusLine", false);
    s.agyInterval = jInt(j, "agyInterval", 30, 15, 300);

    s.cdxEnabled = jBool(j, "cdxEnabled", true);
    s.cdxFollowApp = jBool(j, "cdxFollowApp", false);
    if (j.contains("cdxShow5h") && j["cdxShow5h"].is_boolean()) s.cdxShow5h = j["cdxShow5h"].get<bool>();
    if (j.contains("cdxShow7d") && j["cdxShow7d"].is_boolean()) s.cdxShow7d = j["cdxShow7d"].get<bool>();
    s.cdxShowResetCards = jBool(j, "cdxShowResetCards", true);
    s.cdxShowStats = jBool(j, "cdxShowStats", true);
    s.cdxStatsMetric = jStr(j, "cdxStatsMetric", "tokens");
    if (s.cdxStatsMetric != "tokens" && s.cdxStatsMetric != "pct") s.cdxStatsMetric = "tokens";
    s.cdxDetailOpen = jBool(j, "cdxDetailOpen", false);
    s.cdxPath = wide(jStr(j, "cdxPath", ""));
    s.cdxInterval = jInt(j, "cdxInterval", 30, 15, 300);

    s.mmxEnabled = jBool(j, "mmxEnabled", false);
    s.mmxShow5h = jBool(j, "mmxShow5h", true);
    s.mmxShow7d = jBool(j, "mmxShow7d", true);
    s.mmxShowStats = jBool(j, "mmxShowStats", true);
    s.mmxPlanBadge = jStr(j, "mmxPlanBadge", "Go");
    s.mmxRegion = jStr(j, "mmxRegion", "cn");
    if (s.mmxRegion != "cn" && s.mmxRegion != "global") s.mmxRegion = "cn";
    s.mmxDetailOpen = jBool(j, "mmxDetailOpen", false);
    s.mmxInterval = jInt(j, "mmxInterval", 60, 30, 300);

    s.dshEnabled = jBool(j, "dshEnabled", true);
    s.dshFollowHarness = jBool(j, "dshFollowHarness", false);
    s.dshShowIcon = jBool(j, "dshShowIcon", true);
    s.dshDetailOpen = jBool(j, "dshDetailOpen", false);
    s.dshInterval = jInt(j, "dshInterval", 60, 30, 300);

    s.mimoEnabled = jBool(j, "mimoEnabled", false);
    s.mimoShowIcon = jBool(j, "mimoShowIcon", true);
    s.mimoDetailOpen = jBool(j, "mimoDetailOpen", false);
    s.mimoInterval = jInt(j, "mimoInterval", 60, 30, 300);

    s.ensureAtLeastOne();
    return s;
}

json Settings::toJson() const {
    json sp = json::object();
    for (size_t i = 0; i < StyleIds.size(); ++i) {
        sp[StyleIds[i]] = {
            {"remaining", prefs[i].remaining},
            {"percent", prefs[i].percent},
            {"animate", prefs[i].animate}
        };
    }
    json j = {
        {"themeMode", themeMode},
        {"merged", merged},
        {"style", style},
        {"scale", scale},
        {"flyoutScale", flyoutScale},
        {"agy5hColor", agy5hColor},
        {"agy7dColor", agy7dColor},
        {"cdx5hColor", cdx5hColor},
        {"cdx7dColor", cdx7dColor},
        {"mmx5hColor", mmx5hColor},
        {"mmx7dColor", mmx7dColor},
        {"warnColoring", warnColoring},
        {"backgroundOpacity", backgroundOpacity},
        {"iconOpacity", iconOpacity},
        {"showBrandIcons", showBrandIcons},
        {"letters", letters},
        {"stylePrefs", sp},
        {"moduleOrder", moduleOrder},
        {"displayMode", displayMode},
        {"displays", displays},
        {"avoidIcons", avoidIcons},
        {"hideFullscreen", hideFullscreen},
        {"flyoutGrid", flyoutGrid},
        {"savedPositions", savedPositions},
        {"notifyEnabled", notifyEnabled},
        {"notifyGeminiReset", notifyGeminiReset},
        {"notifyClaudeReset", notifyClaudeReset},
        {"notifyCodexReset", notifyCodexReset},
        {"notifyMmxReset", notifyMmxReset},
        {"notifyOnlyIfUsed", notifyOnlyIfUsed},
        {"notifyLow5h", notifyAgyLow5h || notifyCdxLow5h || notifyMmxLow5h},
        {"notifyLow7d", notifyAgyLow7d || notifyCdxLow7d || notifyMmxLow7d},
        {"notifyAgyLow5h", notifyAgyLow5h},
        {"notifyAgyLow5hThreshold", notifyAgyLow5hThreshold},
        {"notifyAgyLow7d", notifyAgyLow7d},
        {"notifyAgyLow7dThreshold", notifyAgyLow7dThreshold},
        {"notifyCdxLow5h", notifyCdxLow5h},
        {"notifyCdxLow5hThreshold", notifyCdxLow5hThreshold},
        {"notifyCdxLow7d", notifyCdxLow7d},
        {"notifyCdxLow7dThreshold", notifyCdxLow7dThreshold},
        {"notifyMmxLow5h", notifyMmxLow5h},
        {"notifyMmxLow5hThreshold", notifyMmxLow5hThreshold},
        {"notifyMmxLow7d", notifyMmxLow7d},
        {"notifyMmxLow7dThreshold", notifyMmxLow7dThreshold},
        {"notifyCardAdded", notifyCardAdded},
        {"notifyCardTomorrow", notifyCardTomorrow},
        {"notifyCardOneHour", notifyCardOneHour},
        {"notifyDshLowBalance", notifyDshLowBalance},
        {"notifyDshLowThreshold", notifyDshLowThreshold},
        {"notifyMimoLowBalance", notifyMimoLowBalance},
        {"notifyMimoLowThreshold", notifyMimoLowThreshold},
        {"notifyMuteFullscreen", notifyMuteFullscreen},
        {"notifyQuietEnabled", notifyQuietEnabled},
        {"notifyQuietStartHour", notifyQuietStartHour},
        {"notifyQuietEndHour", notifyQuietEndHour},
        {"notifyQuietAllowZero", notifyQuietAllowZero},
        {"agyEnabled", agyEnabled},
        {"agyFollowApp", agyFollowApp},
        {"agyShow5h", agyShow5h},
        {"agyShow7d", agyShow7d},
        {"agyShowCredits", agyShowCredits},
        {"agyShowStats", agyShowStats},
        {"agyStatsMetric", agyStatsMetric},
        {"agyDetailOpen", agyDetailOpen},
        {"agyPlanBadge", agyPlanBadge},
        {"agyPath", utf8(agyPath)},
        {"agyUseStatusLine", agyUseStatusLine},
        {"agyInterval", agyInterval},
        {"cdxEnabled", cdxEnabled},
        {"cdxFollowApp", cdxFollowApp},
        {"cdxShowResetCards", cdxShowResetCards},
        {"cdxShowStats", cdxShowStats},
        {"cdxStatsMetric", cdxStatsMetric},
        {"cdxDetailOpen", cdxDetailOpen},
        {"cdxPath", utf8(cdxPath)},
        {"cdxInterval", cdxInterval},
        {"mmxEnabled", mmxEnabled},
        {"mmxShow5h", mmxShow5h},
        {"mmxShow7d", mmxShow7d},
        {"mmxShowStats", mmxShowStats},
        {"mmxPlanBadge", mmxPlanBadge},
        {"mmxRegion", mmxRegion},
        {"mmxDetailOpen", mmxDetailOpen},
        {"mmxInterval", mmxInterval},
        {"dshEnabled", dshEnabled},
        {"dshFollowHarness", dshFollowHarness},
        {"dshShowIcon", dshShowIcon},
        {"dshDetailOpen", dshDetailOpen},
        {"dshInterval", dshInterval},
        {"mimoEnabled", mimoEnabled},
        {"mimoShowIcon", mimoShowIcon},
        {"mimoDetailOpen", mimoDetailOpen},
        {"mimoInterval", mimoInterval}
    };
    if (cdxShow5h) j["cdxShow5h"] = *cdxShow5h;
    if (cdxShow7d) j["cdxShow7d"] = *cdxShow7d;
    return j;
}

Settings Settings::load() {
    auto file = dataDirectory() / L"settings.json";
    std::ifstream in(file);
    if (!in) return Settings{};
    try {
        json j;
        in >> j;
        return fromJson(j);
    } catch (...) {
        return Settings{};
    }
}

void Settings::save() const {
    auto dir = dataDirectory();
    auto tmp = dir / L"settings.json.tmp";
    auto dst = dir / L"settings.json";
    std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
    if (!out) return;
    out << toJson().dump(2);
    out.close();
    MoveFileExW(tmp.c_str(), dst.c_str(), MOVEFILE_REPLACE_EXISTING);
}

std::vector<MonitorInfoEx> enumerateMonitors() {
    std::vector<MonitorInfoEx> list;
    EnumDisplayMonitors(nullptr, nullptr, [](HMONITOR hm, HDC, LPRECT, LPARAM lp) -> BOOL {
        auto &v = *reinterpret_cast<std::vector<MonitorInfoEx> *>(lp);
        MONITORINFOEXW mi{};
        mi.cbSize = sizeof(mi);
        if (!GetMonitorInfoW(hm, &mi)) return TRUE;
        MonitorInfoEx m;
        m.handle = hm;
        m.bounds = mi.rcMonitor;
        m.work = mi.rcWork;
        m.primary = (mi.dwFlags & MONITORINFOF_PRIMARY) != 0;
        m.name = mi.szDevice;
        UINT dx = 96, dy = 96;
        using GetDpiFn = HRESULT(WINAPI *)(HMONITOR, int, UINT *, UINT *);
        static auto fn = reinterpret_cast<GetDpiFn>(
            GetProcAddress(LoadLibraryW(L"shcore.dll"), "GetDpiForMonitor"));
        if (fn && SUCCEEDED(fn(hm, 0, &dx, &dy)) && dx > 0) m.dpi = int(dx);
        v.push_back(m);
        return TRUE;
    }, reinterpret_cast<LPARAM>(&list));
    return list;
}

std::vector<MonitorInfoEx> selectedMonitors(const Settings &s) {
    auto all = enumerateMonitors();
    if (all.empty() || s.displayMode == "all") return all;
    std::vector<MonitorInfoEx> res;
    if (s.displayMode == "primary") {
        for (auto &m : all) if (m.primary) res.push_back(m);
    } else {
        for (auto &m : all) {
            auto n = utf8(m.name);
            if (std::find(s.displays.begin(), s.displays.end(), n) != s.displays.end())
                res.push_back(m);
        }
    }
    if (res.empty() && !all.empty()) res.push_back(all.front());
    return res;
}

HWND taskbarWindowForMonitor(HMONITOR monitor) {
    struct Search { HMONITOR target; HWND found = nullptr; } s{monitor};
    auto check = [&](HWND w) {
        if (!w || !IsWindowVisible(w)) return;
        RECT r{};
        if (!GetWindowRect(w, &r)) return;
        if (MonitorFromRect(&r, MONITOR_DEFAULTTONEAREST) == s.target) s.found = w;
    };
    check(FindWindowW(L"Shell_TrayWnd", nullptr));
    if (s.found) return s.found;
    HWND sec = nullptr;
    while ((sec = FindWindowExW(nullptr, sec, L"Shell_SecondaryTrayWnd", nullptr)) != nullptr) {
        check(sec);
        if (s.found) return s.found;
    }
    return nullptr;
}

static bool isScreenshotOrShellOverlay(HWND window) {
    LONG_PTR ex = GetWindowLongPtrW(window, GWL_EXSTYLE);
    // Transient capture overlays almost always set WS_EX_TOOLWINDOW or topmost layered capture
    if ((ex & WS_EX_TOOLWINDOW) != 0) return true;
    if ((ex & WS_EX_TOPMOST) != 0 && (ex & WS_EX_LAYERED) != 0) return true;

    wchar_t cls[128]{};
    if (GetClassNameW(window, cls, 128) > 0) {
        std::wstring c(cls);
        if (c == L"Progman" || c == L"WorkerW" || c == L"Shell_TrayWnd" ||
            c == L"Shell_SecondaryTrayWnd" || c == L"ScreenClippingHost" ||
            c == L"ApplicationManager_ImmersiveShellWindow")
            return true;
    }

    DWORD pid = 0;
    if (GetWindowThreadProcessId(window, &pid) && pid) {
        HANDLE hp = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
        if (hp) {
            wchar_t path[MAX_PATH]{};
            DWORD sz = MAX_PATH;
            bool match = false;
            if (QueryFullProcessImageNameW(hp, 0, path, &sz)) {
                std::string base = lowerA(utf8(fs::path(path).filename().wstring()));
                if (base == "screenclippinghost.exe" || base == "snippingtool.exe" ||
                    base == "snipaste.exe" || base == "pixpin.exe" ||
                    base == "sharex.exe" || base == "flameshot.exe" ||
                    base == "fscapture.exe" || base == "wechat.exe" ||
                    base == "weixin.exe" || base == "wechatappex.exe" ||
                    base == "qq.exe" || base == "wxwork.exe" || base == "dingtalk.exe")
                    match = true;
            }
            CloseHandle(hp);
            if (match) return true;
        }
    }
    return false;
}

HMONITOR fullscreenMonitorForWindow(HWND window) {
    if (!window || window == GetDesktopWindow() || window == GetShellWindow() ||
        !IsWindowVisible(window) || IsIconic(window))
        return nullptr;
    if (isScreenshotOrShellOverlay(window)) return nullptr;
    if (IsZoomed(window) && (GetWindowLongPtrW(window, GWL_STYLE) & WS_CAPTION) == WS_CAPTION)
        return nullptr;
    DWORD cloaked = 0;
    if (SUCCEEDED(DwmGetWindowAttribute(window, DWMWA_CLOAKED, &cloaked, sizeof(cloaked))) && cloaked)
        return nullptr;
    RECT bounds{};
    if (FAILED(DwmGetWindowAttribute(window, DWMWA_EXTENDED_FRAME_BOUNDS, &bounds, sizeof(bounds))) &&
        !GetWindowRect(window, &bounds))
        return nullptr;
    HMONITOR mon = MonitorFromRect(&bounds, MONITOR_DEFAULTTONULL);
    MONITORINFO info{sizeof(info)};
    if (!mon || !GetMonitorInfoW(mon, &info)) return nullptr;
    const RECT &sc = info.rcMonitor;
    return (bounds.left <= sc.left && bounds.top <= sc.top &&
            bounds.right >= sc.right && bounds.bottom >= sc.bottom) ? mon : nullptr;
}

HMONITOR foregroundFullscreenMonitor() {
    HWND fg = GetForegroundWindow();
    DWORD pid = 0;
    if (!fg || !GetWindowThreadProcessId(fg, &pid) || pid == GetCurrentProcessId()) return nullptr;
    return fullscreenMonitorForWindow(fg);
}

bool startupEnabled() {
    wchar_t buf[2048]{};
    DWORD sz = sizeof(buf);
    return RegGetValueW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Run",
                        L"AIQuotaBar", RRF_RT_REG_SZ, nullptr, buf, &sz) == ERROR_SUCCESS;
}

bool setStartup(bool enabled) {
    HKEY key = nullptr;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Run",
                      0, KEY_SET_VALUE, &key) != ERROR_SUCCESS)
        return false;
    LONG rc = ERROR_SUCCESS;
    if (enabled) {
        auto val = quoteArg(executablePath().wstring());
        rc = RegSetValueExW(key, L"AIQuotaBar", 0, REG_SZ,
                            reinterpret_cast<const BYTE *>(val.c_str()),
                            DWORD((val.size() + 1) * sizeof(wchar_t)));
    } else {
        rc = RegDeleteValueW(key, L"AIQuotaBar");
        if (rc == ERROR_FILE_NOT_FOUND) rc = ERROR_SUCCESS;
    }
    RegCloseKey(key);
    return rc == ERROR_SUCCESS;
}

static bool anyProcessMatch(const std::vector<std::wstring> &names) {
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) return false;
    PROCESSENTRY32W pe{sizeof(pe)};
    bool found = false;
    if (Process32FirstW(snap, &pe)) {
        do {
            auto exe = lowerW(pe.szExeFile);
            for (auto &n : names) {
                if (exe == n) { found = true; break; }
            }
            if (found) break;
        } while (Process32NextW(snap, &pe));
    }
    CloseHandle(snap);
    return found;
}

bool agyProcessRunning() {
    return anyProcessMatch({L"antigravity.exe", L"agy.exe"});
}
bool codexProcessRunning() {
    return anyProcessMatch({L"chatgpt.exe", L"codex.exe"});
}
bool harnessProcessRunning() {
    return anyProcessMatch({L"harness.exe", L"deepseekharness.exe"});
}

std::wstring numberLabel(const std::optional<WindowQuota> &q, bool percent, double progress) {
    if (!q) return L"--";
    int val = int(std::lround(std::clamp(q->remaining * progress, 0.0, 100.0)));
    return std::to_wstring(val) + (percent ? L"%" : L"");
}

std::wstring percentPrecise(const std::optional<WindowQuota> &q) {
    if (!q) return L"--";
    std::wostringstream ss;
    ss << std::fixed << std::setprecision(2) << std::clamp(q->remaining, 0.0, 100.0) << L"%";
    return ss.str();
}

void SlotAnim::observe(const AgyState &a, const CodexState &c, bool enabled, int64_t now) {
    auto check = [&](const std::optional<WindowQuota> &q, double &last, int64_t &start) {
        if (!q) return;
        if (enabled && (last < 0 || (q->remaining >= 99.0 && last < 95.0)))
            start = now;
        last = q->remaining;
    };
    check(a.gemini5h, lastAgy5h, agy5hStart);
    check(a.gemini7d, lastAgy7d, agy7dStart);
    check(c.hour, lastCdx5h, cdx5hStart);
    check(c.week, lastCdx7d, cdx7dStart);
}

void SlotAnim::observeMmx(const std::optional<WindowQuota> &q5h, const std::optional<WindowQuota> &q7d, bool enabled, int64_t now) {
    auto check = [&](const std::optional<WindowQuota> &q, double &last, int64_t &start) {
        if (!q) return;
        if (enabled && (last < 0 || (q->remaining >= 99.0 && last < 95.0)))
            start = now;
        last = q->remaining;
    };
    check(q5h, lastMmx5h, mmx5hStart);
    check(q7d, lastMmx7d, mmx7dStart);
}

double SlotAnim::progress(int64_t start, int64_t now) const {
    if (start < 0 || !motionEnabled()) return 1.0;
    double t = std::clamp(double(now - start) / 620.0, 0.0, 1.0);
    return 1.0 - std::pow(1.0 - t, 3.0);
}

bool SlotAnim::running(int64_t now) const {
    auto active = [&](int64_t s) { return s >= 0 && now - s < 650; };
    return motionEnabled() && (active(agy5hStart) || active(agy7dStart) || active(cdx5hStart) || active(cdx7dStart) ||
                               active(mmx5hStart) || active(mmx7dStart));
}

namespace {

struct WinHttpHandleGuard {
    HINTERNET h = nullptr;
    explicit WinHttpHandleGuard(HINTERNET v = nullptr) : h(v) {}
    ~WinHttpHandleGuard() { if (h) WinHttpCloseHandle(h); }
    WinHttpHandleGuard(const WinHttpHandleGuard &) = delete;
    WinHttpHandleGuard &operator=(const WinHttpHandleGuard &) = delete;
    operator HINTERNET() const { return h; }
};

struct SharedWinHttpSession {
    HINTERNET h = nullptr;
    std::mutex mu;
    ~SharedWinHttpSession() {
        if (h) { WinHttpCloseHandle(h); h = nullptr; }
    }
    HINTERNET get() {
        std::lock_guard<std::mutex> lk(mu);
        if (!h) {
            std::wstring ua = std::wstring(L"AIQuotaBar/") + AppVersion;
            h = WinHttpOpen(ua.c_str(), WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,
                            WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
        }
        return h;
    }
};

SharedWinHttpSession &sharedHttpSession() {
    static SharedWinHttpSession inst;
    return inst;
}

} // namespace

HttpResult httpGet(const std::wstring &host, const std::wstring &path,
                   const std::wstring &headers, const std::atomic<bool> *stop,
                   const HttpOptions &opts) {
    HttpResult res;
    auto isStopped = [&]() { return stop && stop->load(); };
    if (isStopped()) {
        res.cancelled = true;
        res.error = "Cancelled";
        return res;
    }
    HINTERNET hSession = sharedHttpSession().get();
    if (!hSession) {
        res.error = "WinHttpOpen failed";
        return res;
    }

    WinHttpHandleGuard hConnect(WinHttpConnect(hSession, host.c_str(), INTERNET_DEFAULT_HTTPS_PORT, 0));
    if (!hConnect) {
        res.error = "WinHttpConnect failed";
        return res;
    }
    WinHttpHandleGuard hRequest(WinHttpOpenRequest(
        hConnect, L"GET", path.c_str(), nullptr, WINHTTP_NO_REFERER,
        WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE));
    if (!hRequest) {
        res.error = "WinHttpOpenRequest failed";
        return res;
    }

    WinHttpSetTimeouts(hRequest, opts.resolveTimeoutMs, opts.connectTimeoutMs,
                       opts.sendTimeoutMs, opts.receiveTimeoutMs);

    if (!opts.allowRedirects) {
        DWORD redirPolicy = WINHTTP_OPTION_REDIRECT_POLICY_NEVER;
        WinHttpSetOption(hRequest, WINHTTP_OPTION_REDIRECT_POLICY, &redirPolicy, sizeof(redirPolicy));
    }

    if (!headers.empty()) {
        WinHttpAddRequestHeaders(hRequest, headers.c_str(), DWORD(headers.size()),
                                 WINHTTP_ADDREQ_FLAG_ADD | WINHTTP_ADDREQ_FLAG_REPLACE);
    }

    if (isStopped()) {
        res.cancelled = true;
        res.error = "Cancelled";
        return res;
    }
    if (!WinHttpSendRequest(hRequest, WINHTTP_NO_ADDITIONAL_HEADERS, 0,
                            WINHTTP_NO_REQUEST_DATA, 0, 0, 0) ||
        !WinHttpReceiveResponse(hRequest, nullptr)) {
        if (isStopped()) {
            res.cancelled = true;
            res.error = "Cancelled";
        } else {
            res.error = "HTTP request failed (err=" + std::to_string(GetLastError()) + ")";
        }
        return res;
    }

    DWORD statusCode = 0;
    DWORD statusSize = sizeof(statusCode);
    WinHttpQueryHeaders(hRequest, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                        WINHTTP_HEADER_NAME_BY_INDEX, &statusCode, &statusSize, WINHTTP_NO_HEADER_INDEX);
    res.status = int(statusCode);

    if (res.status == 429 || res.status == 503) {
        wchar_t raBuf[64]{};
        DWORD raSz = sizeof(raBuf);
        if (WinHttpQueryHeaders(hRequest, WINHTTP_QUERY_RETRY_AFTER, WINHTTP_HEADER_NAME_BY_INDEX,
                                raBuf, &raSz, WINHTTP_NO_HEADER_INDEX)) {
            try {
                int sec = std::stoi(utf8(raBuf));
                if (sec > 0 && sec <= 3600) res.retryAfterSec = sec;
            } catch (...) {}
        }
    }

    DWORD avail = 0;
    while (WinHttpQueryDataAvailable(hRequest, &avail) && avail > 0) {
        if (isStopped()) {
            res.status = 0;
            res.body.clear();
            res.cancelled = true;
            res.error = "Cancelled";
            return res;
        }
        if (res.body.size() + avail > opts.maxBodyBytes) {
            res.status = 0;
            res.body.clear();
            res.truncated = true;
            res.error = "Response exceeded max size";
            return res;
        }
        size_t pos = res.body.size();
        res.body.resize(pos + avail);
        DWORD got = 0;
        if (!WinHttpReadData(hRequest, res.body.data() + pos, avail, &got)) {
            res.status = 0;
            res.body.clear();
            res.error = "WinHttpReadData failed";
            return res;
        }
        res.body.resize(pos + got);
        if (got == 0) break;
    }
    return res;
}

std::string credReadUtf8(const wchar_t *target, bool allowLegacyUtf16Fallback) {
    if (!target || !*target) return {};
    PCREDENTIALW cred = nullptr;
    if (!CredReadW(target, CRED_TYPE_GENERIC, 0, &cred) || !cred) return {};
    std::string out;
    if (cred->CredentialBlob && cred->CredentialBlobSize > 0) {
        const auto *bytes = reinterpret_cast<const unsigned char *>(cred->CredentialBlob);
        DWORD sz = cred->CredentialBlobSize;
        bool treatAsUtf16 = false;
        if (allowLegacyUtf16Fallback && sz >= 2 && (sz % 2) == 0) {
            // Detect legacy UTF-16LE ASCII/BMP credentials (every odd byte is 0 for ASCII keys)
            size_t zeroOdd = 0, pairs = sz / 2;
            for (size_t i = 0; i < pairs; ++i) {
                if (bytes[i * 2 + 1] == 0) ++zeroOdd;
            }
            if (zeroOdd * 2 >= pairs) treatAsUtf16 = true;
        }
        if (treatAsUtf16) {
            std::wstring ws(reinterpret_cast<const wchar_t *>(cred->CredentialBlob), sz / sizeof(wchar_t));
            while (!ws.empty() && ws.back() == L'\0') ws.pop_back();
            out = utf8(ws);
            if (!ws.empty()) SecureZeroMemory(ws.data(), ws.size() * sizeof(wchar_t));
        } else {
            out.assign(reinterpret_cast<const char *>(cred->CredentialBlob), sz);
            while (!out.empty() && out.back() == '\0') out.pop_back();
        }
        SecureZeroMemory(cred->CredentialBlob, cred->CredentialBlobSize);
    }
    CredFree(cred);
    return out;
}

bool credWriteUtf8(const wchar_t *target, const wchar_t *userName, const std::string &secret) {
    if (!target || !*target) return false;
    if (secret.empty()) return credDelete(target);
    std::string buf = secret;
    CREDENTIALW cred{};
    cred.Type = CRED_TYPE_GENERIC;
    cred.TargetName = const_cast<LPWSTR>(target);
    cred.UserName = const_cast<LPWSTR>(userName ? userName : L"default");
    cred.CredentialBlobSize = DWORD(buf.size());
    cred.CredentialBlob = reinterpret_cast<LPBYTE>(buf.data());
    cred.Persist = CRED_PERSIST_LOCAL_MACHINE;
    bool ok = CredWriteW(&cred, 0) == TRUE;
    if (!buf.empty()) SecureZeroMemory(buf.data(), buf.size());
    return ok;
}

bool credDelete(const wchar_t *target) {
    if (!target || !*target) return false;
    if (CredDeleteW(target, CRED_TYPE_GENERIC, 0)) return true;
    return GetLastError() == ERROR_NOT_FOUND;
}

bool atomicWriteUtf8File(const fs::path &dst, const std::string &content) {
    static std::atomic<uint64_t> seq{0};
    std::error_code ec;
    if (dst.has_parent_path()) fs::create_directories(dst.parent_path(), ec);
    uint64_t id = ++seq;
    DWORD pid = GetCurrentProcessId();
    DWORD tid = GetCurrentThreadId();
    fs::path tmp = dst;
    tmp += L"." + std::to_wstring(pid) + L"." + std::to_wstring(tid) + L"." + std::to_wstring(id) + L".tmp";

    HANDLE h = CreateFileW(tmp.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS,
                           FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;

    bool ok = true;
    const char *ptr = content.data();
    size_t left = content.size();
    while (left > 0) {
        DWORD chunk = DWORD(std::min<size_t>(left, 1024 * 1024));
        DWORD written = 0;
        if (!WriteFile(h, ptr, chunk, &written, nullptr) || written == 0) {
            ok = false;
            break;
        }
        ptr += written;
        left -= written;
    }
    if (ok) ok = (FlushFileBuffers(h) == TRUE);
    CloseHandle(h);

    if (!ok) {
        DeleteFileW(tmp.c_str());
        return false;
    }
    if (!MoveFileExW(tmp.c_str(), dst.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
        DeleteFileW(tmp.c_str());
        return false;
    }
    return true;
}

bool isQuotaCycleReset(int64_t prevResetsAt, int64_t newResetsAt,
                       double prevRemaining, double newRemaining,
                       int windowMinutes) {
    if (prevRemaining < 0.0 || newRemaining < 0.0) return false;
    const int64_t minAdvance = std::max<int64_t>(300, int64_t(std::max(10, windowMinutes)) * 30);
    if (prevResetsAt > 0 && newResetsAt > 0) {
        // Real cycle rollover advances resetsAt by at least half a window (e.g. >=2.5h for 5h, >=3.5d for 7d)
        // Small clock/API jitter or monotonic drift below minAdvance is treated as the same cycle.
        if (newResetsAt - prevResetsAt >= minAdvance) return true;
        // Same resetsAt window: only treat as reset if remaining jumped sharply from depleted to full
        if (newResetsAt >= prevResetsAt && newRemaining >= 99.0 && prevRemaining < 85.0 &&
            (newRemaining - prevRemaining) >= 15.0) {
            return true;
        }
        return false;
    }
    // Missing resetsAt on either side: require strong jump back to near-full
    return (newRemaining >= 98.5 && prevRemaining < 85.0 && (newRemaining - prevRemaining) >= 15.0);
}

} // namespace aqb
