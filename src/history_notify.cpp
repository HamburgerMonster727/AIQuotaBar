#include "history_notify.hpp"
#include "drawing.hpp"
#include <shobjidl.h>
#include <propkey.h>
#include <propvarutil.h>

namespace aqb {

// ============================================================================
// QuotaHistory (local per-account, per-cycle sampling for Settings Trends tab)
// ============================================================================

void QuotaHistory::recordPoint(const std::string &id, const std::string &accountKey,
                               const std::optional<WindowQuota> &q, int defaultMins, int64_t now) {
    if (!q) return;
    std::string acc = accountKey.empty() ? "default" : accountKey;
    auto &s = series_[id];
    int winMins = q->windowMins > 0 ? q->windowMins : defaultMins;
    bool accountChanged = (s.accountKey != acc);
    // Unified cycle detection: small resetsAt jitter/drift must NOT wipe the series.
    double prevRem = s.points.empty() ? -1.0 : s.points.back().remaining;
    bool newCycle = accountChanged ||
                    isQuotaCycleReset(s.resetsAt, q->resetsAt, prevRem, q->remaining, winMins);
    if (s.id.empty() || newCycle) {
        s.id = id;
        s.accountKey = acc;
        s.resetsAt = q->resetsAt;
        s.windowMins = winMins;
        s.points.clear();
        // Anchor start of cycle at 100% if we know resetsAt
        if (q->resetsAt > 0) {
            int64_t cycleStart = q->resetsAt - int64_t(winMins) * 60;
            if (cycleStart < now - 60) s.points.push_back({cycleStart, 100.0});
        }
    } else if (q->resetsAt > 0) {
        s.resetsAt = q->resetsAt;
    }

    if (!s.points.empty()) {
        const auto &last = s.points.back();
        if (now - last.t < 60 && std::abs(last.remaining - q->remaining) < 0.25)
            return;
    }
    s.points.push_back({now, q->remaining});
    if (s.points.size() > 720) s.points.erase(s.points.begin());
    dirty_ = true;
}

void QuotaHistory::observeAgy(const AgyState &a, int64_t now) {
    if (!a.error.empty() || !a.updatedAt) return;
    recordPoint("gemini_5h", a.accountKey, a.gemini5h, 300, now);
    recordPoint("gemini_7d", a.accountKey, a.gemini7d, 10080, now);
    recordPoint("claude_5h", a.accountKey, a.claude5h, 300, now);
    recordPoint("claude_7d", a.accountKey, a.claude7d, 10080, now);
    save(false);
}

void QuotaHistory::observeCodex(const CodexState &c, int64_t now) {
    if (!c.error.empty() || !c.updatedAt) return;
    recordPoint("codex_5h", c.accountKey, c.hour, 300, now);
    recordPoint("codex_7d", c.accountKey, c.week, 10080, now);
    save(false);
}

void QuotaHistory::observeMiniMax(const MiniMaxState &m, int64_t now) {
    if (!m.error.empty() || !m.updatedAt) return;
    recordPoint("mmx_5h", m.accountKey, m.hour, 300, now);
    recordPoint("mmx_7d", m.accountKey, m.week, 10080, now);
    save(false);
}

const HistorySeries *QuotaHistory::find(const std::string &id) const {
    auto it = series_.find(id);
    return it == series_.end() ? nullptr : &it->second;
}

void QuotaHistory::clear() {
    series_.clear();
    dirty_ = true;
    save(true);
}

void QuotaHistory::load() {
    auto file = dataDirectory() / L"quota-history.json";
    std::ifstream in(file);
    if (!in) return;
    json j = json::parse(in, nullptr, false);
    if (!j.is_object() || !j.contains("series") || !j["series"].is_object()) return;
    for (auto it = j["series"].begin(); it != j["series"].end(); ++it) {
        if (!it.value().is_object()) continue;
        HistorySeries s;
        s.id = it.key();
        s.accountKey = it.value().value("accountKey", std::string());
        s.resetsAt = it.value().value("resetsAt", int64_t(0));
        s.windowMins = it.value().value("windowMins", 300);
        if (it.value().contains("points") && it.value()["points"].is_array()) {
            for (auto &pt : it.value()["points"]) {
                if (pt.is_array() && pt.size() >= 2 && pt[0].is_number_integer() && pt[1].is_number())
                    s.points.push_back({pt[0].get<int64_t>(), pt[1].get<double>()});
            }
        }
        series_[s.id] = std::move(s);
    }
}

void QuotaHistory::save(bool force) {
    int64_t now = utcNow();
    if (!dirty_ || (!force && now - lastSave_ < 45)) return;
    json root = {{"version", 1}, {"series", json::object()}};
    for (auto &[id, s] : series_) {
        json pts = json::array();
        for (auto &p : s.points) pts.push_back({p.t, std::round(p.remaining * 100.0) / 100.0});
        root["series"][id] = {
            {"accountKey", s.accountKey},
            {"resetsAt", s.resetsAt},
            {"windowMins", s.windowMins},
            {"points", pts}
        };
    }
    auto dst = dataDirectory() / L"quota-history.json";
    // Atomic write: unique temp file + FlushFileBuffers + MoveFileExW (no fixed .tmp path)
    if (atomicWriteUtf8File(dst, root.dump())) {
        dirty_ = false;
        lastSave_ = now;
    }
}

void QuotaHistory::seedMock(int64_t now) {
    auto add = [&](const std::string &id, int mins, const std::vector<double> &vals) {
        HistorySeries s;
        s.id = id;
        s.accountKey = "mock";
        s.windowMins = mins;
        int64_t span = int64_t(mins) * 60;
        int64_t elapsed = span * 6 / 10;
        s.resetsAt = now + (span - elapsed);
        int64_t start = now - elapsed;
        for (size_t i = 0; i < vals.size(); ++i) {
            int64_t t = start + (vals.size() > 1 ? elapsed * int64_t(i) / int64_t(vals.size() - 1) : 0);
            s.points.push_back({t, vals[i]});
        }
        series_[id] = std::move(s);
    };
    add("gemini_5h", 300, {100, 96, 91, 88, 86, 82, 76});
    add("claude_5h", 300, {100, 92, 84, 73, 64, 58, 52});
    add("codex_5h", 300, {100, 100, 95, 89, 85, 81, 79});
    add("gemini_7d", 10080, {100, 95, 92, 88});
    add("claude_7d", 10080, {100, 88, 78, 70});
    add("codex_7d", 10080, {100, 96, 91, 87});
}

// ============================================================================
// NotificationEngine (strictly independent per-model, per-window notifications)
// ============================================================================

void NotificationEngine::rebaselineOnWake() {
    tracks_.clear();
}

void NotificationEngine::resetPrefix(const std::string &prefix) {
    for (auto it = tracks_.begin(); it != tracks_.end();) {
        if (it->first.rfind(prefix, 0) == 0) it = tracks_.erase(it);
        else ++it;
    }
}

void NotificationEngine::checkWindow(const std::string &key, const std::wstring &modelName, bool is5h,
                                     const std::optional<WindowQuota> &q, bool allowReset, bool allowLow,
                                     double threshold, bool onlyIfUsed, int64_t now, std::vector<ToastEvent> &out) {
    if (!q) return;
    auto &tr = tracks_[key];
    double rem = q->remaining;
    int64_t rst = q->resetsAt;
    double th = std::clamp(threshold, 1.0, 99.0);

    if (!tr.initialized) {
        tr.initialized = true;
        tr.lastRemaining = rem;
        tr.minInCycle = rem;
        tr.lastResetsAt = rst;
        tr.lastThreshold = th;
        return;
    }
    if (tr.lastThreshold >= 0.0 && std::abs(th - tr.lastThreshold) > 0.01) {
        tr.lowAlertedReset = -1;
    }
    tr.lastThreshold = th;

    // Detect cycle reset (unified detector: small resetsAt jitter/drift never counts as a reset)
    int winMins = q->windowMins > 0 ? q->windowMins : (is5h ? 300 : 10080);
    bool cycleAdvanced =
        isQuotaCycleReset(tr.lastResetsAt, rst, tr.lastRemaining, rem, winMins) ||
        // Fallback when the API omits resetsAt: the old cycle end has passed and quota is restored
        (tr.lastResetsAt > 0 && now >= tr.lastResetsAt && rem >= 99.0 && tr.lastRemaining < 99.0);

    if (cycleAdvanced) {
        bool wasUsed = tr.minInCycle < 99.0;
        int64_t cycleKey = rst > 0 ? rst : (now / 300);
        if (allowReset && (!onlyIfUsed || wasUsed) && tr.resetAlertedReset != cycleKey) {
            ToastEvent ev;
            ev.tag = key + "_reset";
            ev.title = modelName + (is5h ? L" · 5 小时额度已重置" : L" · 每周额度已重置");
            std::wstring nextStr = rst > 0 ? (is5h ? L"下次重置 " + formatLocalTime(rst, false).substr(0, 5)
                                                   : L"下周重置 " + formatLocalTime(rst, true))
                                           : L"满额待用";
            ev.body = L"剩余额度已恢复至 100% · " + nextStr;
            out.push_back(std::move(ev));
            tr.resetAlertedReset = cycleKey;
        }
        tr.minInCycle = rem;
        tr.lowAlertedReset = -1;
        tr.lastResetsAt = rst;
        tr.lastRemaining = rem;
        return;
    }

    tr.minInCycle = std::min(tr.minInCycle, rem);
    int64_t cycleId = rst > 0 ? rst : 1;

    // Low-quota threshold crossing: strictly > th -> <= th, once per cycle
    if (allowLow && tr.lastRemaining > th && rem <= th && tr.lowAlertedReset != cycleId) {
        ToastEvent ev;
        ev.tag = key + "_low";
        ev.urgent = !is5h || rem <= 0.0;
        ev.title = modelName + (is5h ? L" · 5 小时额度偏低" : L" · 每周额度即将耗尽");
        int pctInt = int(std::lround(rem));
        int thInt = int(std::lround(th));
        if (is5h) {
            ev.body = L"剩余 " + std::to_wstring(pctInt) + L"%（预警线 " + std::to_wstring(thInt) +
                      L"%）· 距离重置 " + formatShortCountdown(rst, now) +
                      (rst > 0 ? L"（" + formatLocalTime(rst, false).substr(0, 5) + L"）" : L"");
        } else {
            ev.body = L"每周剩余仅 " + std::to_wstring(pctInt) + L"%（预警线 " + std::to_wstring(thInt) + L"%）" +
                      (rst > 0 ? L" · 下周重置 " + formatLocalTime(rst, true) : L"");
        }
        out.push_back(std::move(ev));
        tr.lowAlertedReset = cycleId;
    }

    if (rst > 0) tr.lastResetsAt = rst;
    tr.lastRemaining = rem;
}

std::vector<ToastEvent> NotificationEngine::observeAgy(const AgyState &a, const Settings &s, int64_t now) {
    std::vector<ToastEvent> out;
    if (!a.error.empty() || !a.updatedAt) return out;

    // Account switch -> silently re-baseline!
    if (!agyAccount_.empty() && !a.accountKey.empty() && a.accountKey != agyAccount_) {
        resetPrefix("agy_");
    }
    if (!a.accountKey.empty()) agyAccount_ = a.accountKey;

    bool en = s.notifyEnabled;
    checkWindow("agy_gem_5h", L"Gemini", true, a.gemini5h,
                en && s.notifyGeminiReset, en && s.notifyAgyLow5h, double(s.notifyAgyLow5hThreshold),
                s.notifyOnlyIfUsed, now, out);
    checkWindow("agy_gem_7d", L"Gemini", false, a.gemini7d,
                en && s.notifyGeminiReset, en && s.notifyAgyLow7d, double(s.notifyAgyLow7dThreshold),
                s.notifyOnlyIfUsed, now, out);
    checkWindow("agy_cla_5h", L"Claude", true, a.claude5h,
                en && s.notifyClaudeReset, en && s.notifyAgyLow5h, double(s.notifyAgyLow5hThreshold),
                s.notifyOnlyIfUsed, now, out);
    checkWindow("agy_cla_7d", L"Claude", false, a.claude7d,
                en && s.notifyClaudeReset, en && s.notifyAgyLow7d, double(s.notifyAgyLow7dThreshold),
                s.notifyOnlyIfUsed, now, out);
    return out;
}

std::vector<ToastEvent> NotificationEngine::observeCodex(const CodexState &c, const Settings &s, int64_t now) {
    std::vector<ToastEvent> out;
    if (!c.error.empty() || !c.updatedAt) return out;

    // Account switch -> silently re-baseline windows AND reset cards!
    if (!cdxAccount_.empty() && !c.accountKey.empty() && c.accountKey != cdxAccount_) {
        resetPrefix("cdx_");
        cardBaselineReady_ = false;
        tomorrowAlertedKey_.clear();
        oneHourAlertedKey_.clear();
    }
    if (!c.accountKey.empty()) cdxAccount_ = c.accountKey;

    bool en = s.notifyEnabled;
    checkWindow("cdx_5h", L"Codex", true, c.hour,
                en && s.notifyCodexReset, en && s.notifyCdxLow5h, double(s.notifyCdxLow5hThreshold),
                s.notifyOnlyIfUsed, now, out);
    checkWindow("cdx_7d", L"Codex", false, c.week,
                en && s.notifyCodexReset, en && s.notifyCdxLow7d, double(s.notifyCdxLow7dThreshold),
                s.notifyOnlyIfUsed, now, out);

    // Codex Reset Card notifications (real-time detection on every refresh)
    const auto &rc = c.resetCards;
    if (!cardBaselineReady_) {
        cardBaselineReady_ = true;
        cardBaselineCount_ = rc.availableCount;
    } else if (rc.availableCount > cardBaselineCount_) {
        int delta = rc.availableCount - cardBaselineCount_;
        if (en && s.notifyCardAdded) {
            ToastEvent ev;
            ev.tag = "codex_card_gain";
            ev.title = L"Codex · 收到新重置卡（+" + std::to_wstring(delta) + L" 张）";
            ev.body = L"当前可用重置卡共 " + std::to_wstring(rc.availableCount) + L" 张";
            if (rc.hasExpiryField && rc.nearestExpiresAt > 0)
                ev.body += L" · 最近到期 " + formatLocalTime(rc.nearestExpiresAt, true).substr(0, 5);
            out.push_back(std::move(ev));
        }
        cardBaselineCount_ = rc.availableCount;
    } else if (rc.availableCount < cardBaselineCount_) {
        // User redeemed a card: silently lower baseline so future additions still trigger
        cardBaselineCount_ = rc.availableCount;
    }

    if (rc.availableCount > 0 && rc.hasExpiryField && rc.nearestExpiresAt > now) {
        std::string acc = cdxAccount_.empty() ? "default" : cdxAccount_;
        int dayDiff = calendarDayDiffLocal(now, rc.nearestExpiresAt);
        std::string dateKey = acc + ":" + localDateKey(rc.nearestExpiresAt);
        if (en && s.notifyCardTomorrow && dayDiff == 1 && tomorrowAlertedKey_ != dateKey) {
            ToastEvent ev;
            ev.tag = "codex_card_tomorrow";
            ev.title = L"Codex · 重置卡明天到期";
            ev.body = L"最近 1 张重置卡将于明日（" + formatLocalTime(rc.nearestExpiresAt, true).substr(0, 5) + L"）过期，请注意使用";
            out.push_back(std::move(ev));
            tomorrowAlertedKey_ = dateKey;
        }

        int64_t remSec = rc.nearestExpiresAt - now;
        std::string hourKey = acc + ":" + std::to_string(rc.nearestExpiresAt);
        if (en && s.notifyCardOneHour && remSec > 0 && remSec <= 3600 && oneHourAlertedKey_ != hourKey) {
            ToastEvent ev;
            ev.tag = "codex_card_1h";
            ev.urgent = true;
            ev.title = L"Codex · 重置卡 1 小时内过期";
            ev.body = L"最近 1 张重置卡将于 " + formatLocalTime(rc.nearestExpiresAt, false).substr(0, 5) + L" 过期，请尽快使用";
            out.push_back(std::move(ev));
            oneHourAlertedKey_ = hourKey;
        }
    }

    return out;
}

std::vector<ToastEvent> NotificationEngine::observeMiniMax(const MiniMaxState &m, const Settings &s, int64_t now) {
    std::vector<ToastEvent> out;
    if (!s.mmxEnabled || !m.error.empty() || !m.updatedAt) return out;

    if (!mmxAccount_.empty() && !m.accountKey.empty() && m.accountKey != mmxAccount_) {
        resetPrefix("mmx_");
    }
    if (!m.accountKey.empty()) mmxAccount_ = m.accountKey;

    bool en = s.notifyEnabled;
    size_t prevSz = out.size();
    checkWindow("mmx_5h", L"MiniMax", true, m.hour,
                en && s.notifyMmxReset, en && s.notifyMmxLow5h, double(s.notifyMmxLow5hThreshold),
                s.notifyOnlyIfUsed, now, out);
    checkWindow("mmx_7d", L"MiniMax", false, m.week,
                en && s.notifyMmxReset, en && s.notifyMmxLow7d, double(s.notifyMmxLow7dThreshold),
                s.notifyOnlyIfUsed, now, out);
    for (size_t i = prevSz; i < out.size(); ++i) out[i].icon = ToastIconKind::MiniMax;
    return out;
}

static std::wstring formatThresholdRmb(double yuan) {
    wchar_t buf[32]{};
    swprintf_s(buf, L"¥%.2f", std::max(0.0, yuan));
    return buf;
}

std::vector<ToastEvent> NotificationEngine::observeDeepSeek(const DeepSeekState &d, const Settings &s, int64_t now) {
    std::vector<ToastEvent> out;
    if (!s.dshEnabled || !d.balanceError.empty() || !d.balanceAt) return out;
    auto bal = d.primaryBalance();
    if (!bal) return out;
    if (!s.notifyEnabled || !s.notifyDshLowBalance) return out;

    double th = std::clamp(s.notifyDshLowThreshold, 0.01, 99999.0);
    if (dshBalance_.lastThreshold >= 0.0 && std::abs(th - dshBalance_.lastThreshold) > 0.001) {
        dshBalance_.lowAlerted = false;
    }
    dshBalance_.lastThreshold = th;

    std::string cur = d.currency();
    std::string bcur = d.billingCurrency();
    double balVal = double(*bal) / double(MoneyScale);
    std::wstring balStr = moneyLabel(bal, cur);
    std::wstring todayStr = moneyLabel(d.todayCost(bcur, now), bcur);
    std::wstring thStr = formatThresholdRmb(th);

    if (*bal <= 0) {
        if (!dshBalance_.zeroAlerted) {
            ToastEvent ev;
            ev.tag = "dsh_balance_zero";
            ev.urgent = true;
            ev.icon = ToastIconKind::DeepSeek;
            ev.title = L"DeepSeek · 余额已耗尽（" + balStr + L"）";
            ev.body = L"当前可用余额 " + balStr + L" · 今日已消费 " + todayStr +
                      L"\n账户余额已归零，请立即充值以恢复 API 调用";
            out.push_back(std::move(ev));
            dshBalance_.zeroAlerted = true;
            dshBalance_.lowAlerted = true;
        }
    } else if (balVal <= th + 1e-6) {
        dshBalance_.zeroAlerted = false;
        if (!dshBalance_.lowAlerted) {
            ToastEvent ev;
            ev.tag = "dsh_balance_low";
            ev.urgent = false;
            ev.icon = ToastIconKind::DeepSeek;
            ev.title = L"DeepSeek · 余额低于 " + thStr;
            ev.body = L"当前可用余额 " + balStr + L" · 今日已消费 " + todayStr +
                      L"\n已低于设定预警线 " + thStr + L"，请及时充值避免中断";
            out.push_back(std::move(ev));
            dshBalance_.lowAlerted = true;
        }
    } else {
        dshBalance_.lowAlerted = false;
        dshBalance_.zeroAlerted = false;
    }
    return out;
}

std::vector<ToastEvent> NotificationEngine::observeMiMo(const MiMoState &m, const Settings &s, int64_t) {
    std::vector<ToastEvent> out;
    if (!s.mimoEnabled || !m.balanceError.empty() || !m.balanceAt || !m.totalAvailable) return out;
    if (!s.notifyEnabled || !s.notifyMimoLowBalance) return out;

    double th = std::clamp(s.notifyMimoLowThreshold, 0.01, 99999.0);
    if (mimoBalance_.lastThreshold >= 0.0 && std::abs(th - mimoBalance_.lastThreshold) > 0.001) {
        mimoBalance_.lowAlerted = false;
    }
    mimoBalance_.lastThreshold = th;

    std::string cur = m.displayCurrency();
    double balVal = double(*m.totalAvailable) / double(MoneyScale);
    std::wstring balStr = moneyLabel(m.totalAvailable, cur);
    std::wstring cashStr = moneyLabel(m.cashBalance, cur);
    std::wstring giftStr = moneyLabel(m.giftBalance, cur);
    std::wstring todayStr = moneyLabel(m.todayCost, cur);
    std::wstring thStr = formatThresholdRmb(th);

    if (*m.totalAvailable <= 0) {
        if (!mimoBalance_.zeroAlerted) {
            ToastEvent ev;
            ev.tag = "mimo_balance_zero";
            ev.urgent = true;
            ev.icon = ToastIconKind::MiMo;
            ev.title = L"小米 MiMo · 余额已耗尽（" + balStr + L"）";
            ev.body = L"可用余额 " + balStr + L"（现金 " + cashStr + L" / 赠金 " + giftStr + L"）· 今日 " + todayStr +
                      L"\n账户余额已归零，请立即充值以恢复接口调用";
            out.push_back(std::move(ev));
            mimoBalance_.zeroAlerted = true;
            mimoBalance_.lowAlerted = true;
        }
    } else if (balVal <= th + 1e-6) {
        mimoBalance_.zeroAlerted = false;
        if (!mimoBalance_.lowAlerted) {
            ToastEvent ev;
            ev.tag = "mimo_balance_low";
            ev.urgent = false;
            ev.icon = ToastIconKind::MiMo;
            ev.title = L"小米 MiMo · 余额低于 " + thStr;
            ev.body = L"可用余额 " + balStr + L"（现金 " + cashStr + L" / 赠金 " + giftStr + L"）· 今日 " + todayStr +
                      L"\n已低于设定预警线 " + thStr + L"，请及时充值避免中断";
            out.push_back(std::move(ev));
            mimoBalance_.lowAlerted = true;
        }
    } else {
        mimoBalance_.lowAlerted = false;
        mimoBalance_.zeroAlerted = false;
    }
    return out;
}

// ============================================================================
// Windows 11 Native Notification Delivery
// ============================================================================

static HICON createBrandedToastIcon(ToastIconKind kind, bool urgent) {
    if (kind == ToastIconKind::App) return nullptr;
    Bitmap bmp(48, 48, PixelFormat32bppARGB);
    Graphics g(&bmp);
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
    g.Clear(Color(0, 0, 0, 0));

    if (kind == ToastIconKind::DeepSeek) {
        drawPanel(g, RectF(2.f, 2.f, 40.f, 40.f), 10.f, Color(235, 29, 38, 71), Color(220, 77, 107, 254));
        drawDeepSeekGlyph(g, RectF(8.f, 8.f, 28.f, 28.f), true, false);
    } else if (kind == ToastIconKind::MiMo) {
        drawMiMoGlyph(g, RectF(2.f, 2.f, 40.f, 40.f), true, false);
    } else if (kind == ToastIconKind::MiniMax) {
        drawMiniMaxGlyph(g, RectF(2.f, 2.f, 40.f, 40.f), true, false);
    }

    // Bottom-right alert badge (!): amber for low balance, crimson for exhausted
    RectF badge(28.f, 28.f, 18.f, 18.f);
    SolidBrush bFill(urgent ? Color(255, 239, 68, 68) : Color(255, 251, 191, 36));
    Pen bRim(Color(255, 24, 24, 30), 1.6f);
    g.FillEllipse(&bFill, badge);
    g.DrawEllipse(&bRim, badge);
    drawUiText(g, L"!", RectF(badge.X, badge.Y - 0.5f, badge.Width, badge.Height),
               11.5f, urgent ? Color(255, 255, 255, 255) : Color(255, 20, 20, 24), true, true);

    HICON hIcon = nullptr;
    bmp.GetHICON(&hIcon);
    return hIcon;
}

void registerAppUserModelId() {
    SetCurrentProcessExplicitAppUserModelID(AppUserModelId);
    HKEY key = nullptr;
    std::wstring sub = std::wstring(L"Software\\Classes\\AppUserModelId\\") + AppUserModelId;
    if (RegCreateKeyExW(HKEY_CURRENT_USER, sub.c_str(), 0, nullptr, 0, KEY_SET_VALUE, nullptr, &key, nullptr) == ERROR_SUCCESS) {
        std::wstring disp = AppName;
        RegSetValueExW(key, L"DisplayName", 0, REG_SZ,
                       reinterpret_cast<const BYTE *>(disp.c_str()),
                       DWORD((disp.size() + 1) * sizeof(wchar_t)));
        std::wstring iconPath = executablePath().wstring() + L",0";
        RegSetValueExW(key, L"IconUri", 0, REG_SZ,
                       reinterpret_cast<const BYTE *>(iconPath.c_str()),
                       DWORD((iconPath.size() + 1) * sizeof(wchar_t)));
        RegCloseKey(key);
    }
}

bool isNotificationMuted(const Settings &s, bool isFullscreen, bool isZeroBalance, int localHour) {
    if (s.notifyMuteFullscreen && isFullscreen) {
        if (!(isZeroBalance && s.notifyQuietAllowZero)) return true;
    }
    if (s.notifyQuietEnabled) {
        if (isZeroBalance && s.notifyQuietAllowZero) return false;
        int h = localHour;
        if (h < 0 || h > 23) {
            SYSTEMTIME st{};
            GetLocalTime(&st);
            h = int(st.wHour);
        }
        int start = std::clamp(s.notifyQuietStartHour, 0, 23);
        int end = std::clamp(s.notifyQuietEndHour, 0, 23);
        bool inQuiet = false;
        if (start == end) inQuiet = false;
        else if (start < end) inQuiet = (h >= start && h < end);
        else inQuiet = (h >= start || h < end); // overnight wrap (e.g. 23 -> 08)
        if (inQuiet) return true;
    }
    return false;
}

bool sendWin11Toast(HWND trayOwner, UINT trayId, const ToastEvent &ev) {
    if (!trayOwner || !IsWindow(trayOwner)) return false;
    HICON customIcon = createBrandedToastIcon(ev.icon, ev.urgent);
    NOTIFYICONDATAW nid{};
    nid.cbSize = sizeof(nid);
    nid.hWnd = trayOwner;
    nid.uID = trayId;
    nid.uFlags = NIF_INFO;
    if (customIcon) {
        nid.dwInfoFlags = NIIF_USER | NIIF_LARGE_ICON;
        nid.hBalloonIcon = customIcon;
    } else {
        nid.dwInfoFlags = (ev.urgent ? NIIF_WARNING : NIIF_USER) | NIIF_LARGE_ICON;
        nid.hBalloonIcon = LoadIconW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(1));
    }
    wcsncpy_s(nid.szInfoTitle, ev.title.c_str(), _TRUNCATE);
    wcsncpy_s(nid.szInfo, ev.body.c_str(), _TRUNCATE);
    bool ok = Shell_NotifyIconW(NIM_MODIFY, &nid) != FALSE;
    if (customIcon) DestroyIcon(customIcon);
    return ok;
}

} // namespace aqb
