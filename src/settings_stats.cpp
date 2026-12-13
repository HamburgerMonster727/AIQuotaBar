#include "settings_stats.hpp"
#include "settings_internal.hpp"

namespace aqb {

namespace {

template <typename Vec>
auto safeAtPtr(const Vec &v, int idx) -> const typename Vec::value_type * {
    return (idx >= 0 && idx < int(v.size())) ? &v[size_t(idx)] : nullptr;
}

std::string upperAscii(std::string s) {
    for (char &c : s) c = char(std::toupper(static_cast<unsigned char>(c)));
    return s;
}

std::wstring fmtQuotaDelta(double v) {
    int iv = int(std::lround(v));
    return iv > 0 ? (L"-" + std::to_wstring(iv) + L"%") : L"0%";
}

} // namespace

StatsViewModel buildStatsView(const StatsQuery &q, const StatsDataSnapshot &snap) {
    static const LocalPlatformStats kEmptyLocal{};
    static const MiniMaxState kEmptyMmx{};
    static const DeepSeekState kEmptyDsh{};
    static const DeepSeek30Data kEmptyDsh30{};
    static const MiMoState kEmptyMimo{};
    static const MiMo30Data kEmptyMimo30{};

    const LocalPlatformStats &agyStats = snap.agyStats ? *snap.agyStats : kEmptyLocal;
    const LocalPlatformStats &cdxStats = snap.cdxStats ? *snap.cdxStats : kEmptyLocal;
    const LocalPlatformStats &mmxStats = snap.mmxStats ? *snap.mmxStats : kEmptyLocal;
    const MiniMaxState &mmx = snap.mmx ? *snap.mmx : kEmptyMmx;
    const DeepSeekState &dsh = snap.dsh ? *snap.dsh : kEmptyDsh;
    const DeepSeek30Data &dsh30 = snap.dsh30 ? *snap.dsh30 : kEmptyDsh30;
    const MiMoState &mimo = snap.mimo ? *snap.mimo : kEmptyMimo;
    const MiMo30Data &mimo30 = snap.mimo30 ? *snap.mimo30 : kEmptyMimo30;

    StatsViewModel vm;
    int nDays = (q.rangeDays == 30) ? 30 : 7;

    // 1. Subtitle & Chart Title
    if (q.scope == StatsScope::Overview) {
        vm.subtitle = q.overviewTokenMode
            ? L"汇总 Antigravity 与 Codex 本地会话每日 Token 消耗对比（零网络）。"
            : L"汇总 DeepSeek 与小米 MiMo 每日 API 消费对比及本地总 Token 概览。";
        vm.stackedMode = true;
    } else if (q.scope == StatsScope::Antigravity) {
        vm.subtitle = q.quotaMode
            ? L"本地采样累计每日周额度消耗（最多保留 35 天，不依赖网络）。"
            : L"离线解析 ~/.gemini/antigravity/brain/*/transcript.jsonl（增量缓存，零网络）。";
        vm.chartTitle = L"Antigravity · 近 " + std::to_wstring(nDays) + L" 日" +
                        (q.quotaMode ? L"额度消耗" : L" Token 用量");
        vm.stackedMode = true;
    } else if (q.scope == StatsScope::Codex) {
        vm.subtitle = q.quotaMode
            ? L"自动结合 ~/.codex/sessions 历史 rate_limits 与本地采样还原近 30 日周额度消耗。"
            : L"离线解析 ~/.codex/sessions/**/*.jsonl（增量缓存，零网络）。";
        vm.chartTitle = L"Codex · 近 " + std::to_wstring(nDays) + L" 日" +
                        (q.quotaMode ? L"额度消耗" : L" Token 用量");
    } else if (q.scope == StatsScope::MiniMax) {
        vm.subtitle = L"本地采样累计 MiniMax 每日周额度消耗（最多保留 35 天）。";
        vm.chartTitle = L"MiniMax · 近 " + std::to_wstring(nDays) + L" 日额度消耗";
    } else if (q.scope == StatsScope::DeepSeek) {
        vm.subtitle = nDays == 30
            ? L"DeepSeek 官方接口按需查询近 30 日账单与模型明细（缓存 5 分钟）。"
            : L"DeepSeek 官方接口近 7 日每日消费与模型明细（北京时间 0 点切日）。";
        vm.chartTitle = L"DeepSeek · 近 " + std::to_wstring(nDays) + L" 日每日消费";
    } else {
        vm.subtitle = nDays == 30
            ? L"小米 MiMo 官方财务接口按需查询近 30 日账单与模型明细（缓存 5 分钟）。"
            : L"小米 MiMo 官方财务接口近 7 日每日消费与模型明细（零推理 Token 消耗）。";
        vm.chartTitle = L"MiMo · 近 " + std::to_wstring(nDays) + L" 日每日消费";
    }

    int64_t ovSumDs = 0, ovSumMm = 0, ovSumAgyTok = 0, ovSumCdxTok = 0;
    int64_t ovSumAgyCnt = 0, ovSumCdxCnt = 0;
    std::string ovDsCur = "CNY", ovMmCur = "CNY";
    std::vector<int> ovLocalDayIdx; // maps bar index -> days30 index if available

    // 2. Build bars & KPIs
    if (q.scope == StatsScope::Overview) {
        ovDsCur = upperAscii((nDays == 30 && !dsh30.currency.empty()) ? dsh30.currency : dsh.billingCurrency());
        if (ovDsCur.empty()) ovDsCur = "CNY";
        ovMmCur = upperAscii((nDays == 30 && !mimo30.currency.empty()) ? mimo30.currency : mimo.displayCurrency());
        if (ovMmCur.empty()) ovMmCur = "CNY";
        bool sameCur = (ovDsCur == ovMmCur);
        vm.mixedCurrency = !sameCur;
        if (vm.mixedCurrency) {
            vm.currencyNote = L"跨币种分列显示（DS " + wide(ovDsCur) + L" / MiMo " + wide(ovMmCur) + L"），不直接相加";
        }

        std::vector<DeepSeekDailyPoint> dsDays;
        std::vector<MiMoDailyPoint> mmDays;
        if (nDays == 30) {
            if (snap.dsh30Busy || snap.mimo30Busy) vm.statusNotice = L"正在拉取近 30 日 API 账单数据...";
            dsDays = dsh30.days;
            mmDays = mimo30.days;
        } else {
            if (auto it = dsh.daily7.find(ovDsCur); it != dsh.daily7.end()) dsDays = it->second;
            mmDays = mimo.daily7;
        }

        int64_t todayDs = dsh.todayCost(ovDsCur).value_or(0);
        int64_t todayMm = mimo.todayCost.value_or(0);

        int agyN = int(agyStats.days30.size());
        int cdxN = int(cdxStats.days30.size());

        for (int i = 0; i < nDays; ++i) {
            int offFromEnd = nDays - 1 - i;
            const DeepSeekDailyPoint *dPt = safeAtPtr(dsDays, int(dsDays.size()) - 1 - offFromEnd);
            const MiMoDailyPoint *mPt = safeAtPtr(mmDays, int(mmDays.size()) - 1 - offFromEnd);
            const LocalDayBucket *aDay = safeAtPtr(agyStats.days30, agyN - 1 - offFromEnd);
            const LocalDayBucket *cDay = safeAtPtr(cdxStats.days30, cdxN - 1 - offFromEnd);

            int64_t dC = dPt ? dPt->consumed : 0;
            int64_t mC = mPt ? mPt->consumed : 0;
            ovSumDs += dC;
            ovSumMm += mC;
            ovSumAgyTok += aDay ? aDay->totalTokens : 0;
            ovSumCdxTok += cDay ? cDay->totalTokens : 0;
            ovSumAgyCnt += aDay ? aDay->count : 0;
            ovSumCdxCnt += cDay ? cDay->count : 0;

            StatsViewModel::BarPoint it;
            if (aDay && !aDay->label.empty()) it.label = aDay->label;
            else if (cDay && !cDay->label.empty()) it.label = cDay->label;
            else if (dPt && !dPt->label.empty()) it.label = dPt->label;
            else if (mPt && !mPt->label.empty()) it.label = mPt->label;
            else it.label = L"--";

            if (!q.overviewTokenMode) {
                it.valA = double(dC);
                it.valB = double(mC);
                int64_t tot = dC + mC;
                if (sameCur) {
                    it.topText = tot > 0 ? moneyLabel(tot, ovDsCur) : L"";
                    it.hoverText = it.label + L" · 共 " + moneyLabel(tot, ovDsCur) +
                                   L"（DS " + moneyLabel(dC, ovDsCur) + L" + MiMo " + moneyLabel(mC, ovMmCur) + L"）";
                } else {
                    it.topText = L"";
                    it.hoverText = it.label + L" · DS " + moneyLabel(dC, ovDsCur) + L" + MiMo " + moneyLabel(mC, ovMmCur);
                }
            } else {
                int64_t aTok = aDay ? aDay->totalTokens : 0;
                int64_t cTok = cDay ? cDay->totalTokens : 0;
                it.valA = double(aTok);
                it.valB = double(cTok);
                int64_t tot = aTok + cTok;
                it.topText = tot > 0 ? formatTokensCompact(tot) : L"";
                it.hoverText = it.label + L" · 共 " + formatTokensCompact(tot) +
                               L"（AGY " + formatTokensCompact(aTok) +
                               L" + Codex " + formatTokensCompact(cTok) + L"）";
            }
            vm.bars.push_back(std::move(it));
            ovLocalDayIdx.push_back(offFromEnd);
        }

        int64_t rangeTok = ovSumAgyTok + ovSumCdxTok;
        int agyPct = rangeTok > 0 ? int(std::lround(double(ovSumAgyTok) * 100.0 / double(rangeTok))) : 0;
        int cdxPct = rangeTok > 0 ? (100 - agyPct) : 0;

        if (sameCur) {
            int64_t rangeCost = ovSumDs + ovSumMm;
            int dsPct = rangeCost > 0 ? int(std::lround(double(ovSumDs) * 100.0 / double(rangeCost))) : 0;
            int mmPct = rangeCost > 0 ? (100 - dsPct) : 0;
            vm.kpis[0] = {L"今日总花费（DS + MiMo）", moneyLabel(todayDs + todayMm, ovDsCur),
                          L"DS " + moneyLabel(todayDs, ovDsCur) + L" · MiMo " + moneyLabel(todayMm, ovMmCur)};
            vm.kpis[1] = {L"近 " + std::to_wstring(nDays) + L" 天总花费", moneyLabel(rangeCost, ovDsCur),
                          L"DS " + moneyLabel(ovSumDs, ovDsCur) + L" (" + std::to_wstring(dsPct) + L"%) · MiMo " +
                              moneyLabel(ovSumMm, ovMmCur) + L" (" + std::to_wstring(mmPct) + L"%)"};
        } else {
            vm.kpis[0] = {L"今日花费（分币种）",
                          moneyLabel(todayDs, ovDsCur) + L" + " + moneyLabel(todayMm, ovMmCur),
                          L"DS " + wide(ovDsCur) + L" · MiMo " + wide(ovMmCur) + L"（不直接相加）"};
            vm.kpis[1] = {L"近 " + std::to_wstring(nDays) + L" 天花费（分币种）",
                          moneyLabel(ovSumDs, ovDsCur) + L" + " + moneyLabel(ovSumMm, ovMmCur),
                          L"DS " + wide(ovDsCur) + L" · MiMo " + wide(ovMmCur) + L"（不直接相加）"};
        }
        vm.kpis[2] = {L"近 " + std::to_wstring(nDays) + L" 天本地总 Token", formatTokensCompact(rangeTok),
                      L"AGY " + formatTokensCompact(ovSumAgyTok) + L" (" + std::to_wstring(agyPct) + L"%) · CDX " +
                          formatTokensCompact(ovSumCdxTok) + L" (" + std::to_wstring(cdxPct) + L"%)"};
    } else if (q.scope == StatsScope::Antigravity || q.scope == StatsScope::Codex) {
        bool isAgy = (q.scope == StatsScope::Antigravity);
        const auto &ls = isAgy ? agyStats : cdxStats;
        bool isTok = !q.quotaMode;
        double sumA = 0, sumB = 0, otherSum = 0, peakVal = 0;
        int activeDays = 0, peakIdx = 0;
        int64_t totalCount = 0;

        int srcN = int(ls.days30.size());
        int startOff = std::max(0, srcN - nDays);
        for (int idx = startOff; idx < srcN; ++idx) {
            const LocalDayBucket &b = ls.days30[size_t(idx)];
            StatsViewModel::BarPoint it;
            it.label = b.label;
            if (isTok) {
                it.valA = double(b.groupATokens);
                it.valB = double(b.groupBTokens);
                it.topText = (b.totalTokens > 0) ? formatTokensCompact(b.totalTokens) : L"";
                otherSum += (b.quota7dA + b.quota7dB);
            } else {
                it.valA = b.quota7dA;
                it.valB = b.quota7dB;
                it.topText = formatQuotaPctCompact(b.quota7dA + b.quota7dB);
                otherSum += double(b.totalTokens);
            }
            sumA += it.valA;
            sumB += it.valB;
            totalCount += b.count;
            if (it.total() > 0.05) ++activeDays;
            int barIdx = int(vm.bars.size());
            if (it.total() > peakVal) { peakVal = it.total(); peakIdx = barIdx; }
            vm.bars.push_back(std::move(it));
        }

        int denom = std::max(1, int(vm.bars.size()));
        double sumTot = sumA + sumB;
        std::wstring peakLbl = (peakIdx >= 0 && peakIdx < int(vm.bars.size()) && peakVal > 0.05)
            ? vm.bars[size_t(peakIdx)].label : L"--";
        if (isTok) {
            vm.kpis[0] = {L"近 " + std::to_wstring(nDays) + L" 日总 Token",
                          formatTokensCompact(int64_t(std::llround(sumTot))),
                          isAgy
                              ? (L"Gemini " + formatTokensCompact(int64_t(std::llround(sumA))) + L" · Claude " + formatTokensCompact(int64_t(std::llround(sumB))))
                              : (L"共 " + std::to_wstring(totalCount) + L" 次会话")};
            vm.kpis[1] = {L"日均消耗",
                          formatTokensCompact(int64_t(std::llround(sumTot / double(denom)))),
                          L"活跃 " + std::to_wstring(activeDays) + L" / " + std::to_wstring(denom) + L" 天"};
            vm.kpis[2] = {L"峰值日",
                          formatTokensCompact(int64_t(std::llround(peakVal))),
                          peakLbl + L" · 区间周额度 -" + std::to_wstring(int(std::lround(otherSum))) + L"%"};
        } else {
            vm.kpis[0] = {L"近 " + std::to_wstring(nDays) + L" 日累计周额度",
                          L"-" + std::to_wstring(int(std::lround(sumTot))) + L"%",
                          isAgy
                              ? (L"Gemini -" + std::to_wstring(int(std::lround(sumA))) + L"% · Claude -" + std::to_wstring(int(std::lround(sumB))) + L"%")
                              : (L"共 " + std::to_wstring(totalCount) + L" 次会话")};
            wchar_t avgBuf[32]{};
            swprintf_s(avgBuf, L"-%.1f%%", sumTot / double(denom));
            vm.kpis[1] = {L"日均消耗", avgBuf,
                          L"活跃 " + std::to_wstring(activeDays) + L" / " + std::to_wstring(denom) + L" 天"};
            vm.kpis[2] = {L"峰值日", L"-" + std::to_wstring(int(std::lround(peakVal))) + L"%",
                          peakLbl + L" · 同期 Token " + formatTokensCompact(int64_t(std::llround(otherSum)))};
        }
    } else if (q.scope == StatsScope::MiniMax) {
        double sumVal = 0, otherSum = 0, peakVal = 0;
        int activeDays = 0, peakIdx = 0;
        int srcN = int(mmxStats.days30.size());
        int startOff = std::max(0, srcN - nDays);
        for (int idx = startOff; idx < srcN; ++idx) {
            const LocalDayBucket &b = mmxStats.days30[size_t(idx)];
            StatsViewModel::BarPoint it;
            it.label = b.label;
            it.valA = b.quota7dA;
            it.topText = formatQuotaPctCompact(b.quota7dA);
            sumVal += b.quota7dA;
            otherSum += b.quota5hA;
            if (b.quota7dA > 0.05) ++activeDays;
            int barIdx = int(vm.bars.size());
            if (b.quota7dA > peakVal) { peakVal = b.quota7dA; peakIdx = barIdx; }
            vm.bars.push_back(std::move(it));
        }
        int denom = std::max(1, int(vm.bars.size()));
        wchar_t avgBuf[32]{};
        double avg = sumVal / double(denom);
        if (avg > 0.05) swprintf_s(avgBuf, L"-%.1f%%", avg);
        else wcscpy_s(avgBuf, L"0%");
        std::wstring peakLbl = (peakIdx >= 0 && peakIdx < int(vm.bars.size()) && peakVal > 0.05)
            ? vm.bars[size_t(peakIdx)].label : L"--";
        std::wstring pLbl = (snap.mmxPlanBadge != "none" && snap.mmxPlanBadge != "auto")
            ? wide(snap.mmxPlanBadge) : mmx.planLabel();

        vm.kpis[0] = {L"近 " + std::to_wstring(nDays) + L" 日累计周额度", fmtQuotaDelta(sumVal), L"5h 累计 " + fmtQuotaDelta(otherSum)};
        vm.kpis[1] = {L"日均消耗", avgBuf, L"活跃 " + std::to_wstring(activeDays) + L" / " + std::to_wstring(denom) + L" 天"};
        vm.kpis[2] = {L"峰值日 / 套餐", fmtQuotaDelta(peakVal), peakLbl + L" · " + pLbl};
    } else if (q.scope == StatsScope::DeepSeek) {
        std::string bcur = (nDays == 30 && !dsh30.currency.empty()) ? dsh30.currency : dsh.billingCurrency();
        std::vector<DeepSeekDailyPoint> srcDays;
        if (nDays == 30) {
            if (snap.dsh30Busy) vm.statusNotice = L"正在从 DeepSeek 拉取近 30 日账单数据...";
            else if (!dsh30.error.empty()) vm.statusNotice = dsh30.error;
            srcDays = dsh30.days;
        } else {
            if (auto it = dsh.daily7.find(bcur); it != dsh.daily7.end()) srcDays = it->second;
            if (srcDays.empty() && !dsh.balanceError.empty()) vm.statusNotice = dsh.balanceError;
        }
        int64_t sumC = 0, peakC = 0;
        int activeDays = 0, peakIdx = 0;
        for (int i = 0; i < int(srcDays.size()) && i < nDays; ++i) {
            StatsViewModel::BarPoint it;
            it.label = srcDays[size_t(i)].label;
            it.valA = double(srcDays[size_t(i)].consumed);
            it.topText = srcDays[size_t(i)].consumed > 0 ? moneyLabel(srcDays[size_t(i)].consumed, bcur) : L"";
            sumC += srcDays[size_t(i)].consumed;
            if (srcDays[size_t(i)].consumed > 0) ++activeDays;
            if (srcDays[size_t(i)].consumed > peakC) { peakC = srcDays[size_t(i)].consumed; peakIdx = i; }
            vm.bars.push_back(std::move(it));
        }
        int denom = std::max(1, int(vm.bars.size()));
        std::wstring peakLbl = (!vm.bars.empty() && peakC > 0) ? vm.bars[size_t(peakIdx)].label : L"--";
        vm.kpis[0] = {L"近 " + std::to_wstring(nDays) + L" 日总消费", moneyLabel(sumC, bcur),
                      L"活跃 " + std::to_wstring(activeDays) + L" / " + std::to_wstring(denom) + L" 天"};
        vm.kpis[1] = {L"日均消费", moneyLabel(sumC / denom, bcur), L"北京时间 0 点切日"};
        vm.kpis[2] = {L"峰值日 / 当前余额", moneyLabel(peakC, bcur),
                      peakLbl + L" · 余额 " + moneyLabel(dsh.primaryBalance(), dsh.currency())};
    } else {
        std::string cur = (nDays == 30 && !mimo30.currency.empty()) ? mimo30.currency : mimo.displayCurrency();
        std::vector<MiMoDailyPoint> srcDays;
        if (nDays == 30) {
            if (snap.mimo30Busy) vm.statusNotice = L"正在从小米开放平台拉取近 30 日账单数据...";
            else if (!mimo30.error.empty()) vm.statusNotice = mimo30.error;
            srcDays = mimo30.days;
        } else {
            srcDays = mimo.daily7;
            if (srcDays.empty() && !mimo.balanceError.empty()) vm.statusNotice = mimo.balanceError;
        }
        int64_t sumC = 0, peakC = 0;
        int activeDays = 0, peakIdx = 0;
        for (int i = 0; i < int(srcDays.size()) && i < nDays; ++i) {
            StatsViewModel::BarPoint it;
            it.label = srcDays[size_t(i)].label;
            it.valA = double(srcDays[size_t(i)].consumed);
            it.topText = srcDays[size_t(i)].consumed > 0 ? moneyLabel(srcDays[size_t(i)].consumed, cur) : L"";
            sumC += srcDays[size_t(i)].consumed;
            if (srcDays[size_t(i)].consumed > 0) ++activeDays;
            if (srcDays[size_t(i)].consumed > peakC) { peakC = srcDays[size_t(i)].consumed; peakIdx = i; }
            vm.bars.push_back(std::move(it));
        }
        int denom = std::max(1, int(vm.bars.size()));
        std::wstring peakLbl = (!vm.bars.empty() && peakC > 0) ? vm.bars[size_t(peakIdx)].label : L"--";
        vm.kpis[0] = {L"近 " + std::to_wstring(nDays) + L" 日总消费", moneyLabel(sumC, cur),
                      L"活跃 " + std::to_wstring(activeDays) + L" / " + std::to_wstring(denom) + L" 天"};
        vm.kpis[1] = {L"日均消费", moneyLabel(sumC / denom, cur), L"小米开放平台财务口径"};
        vm.kpis[2] = {L"峰值日 / 可用余额", moneyLabel(peakC, cur),
                      peakLbl + L" · 余额 " + moneyLabel(mimo.totalAvailable, mimo.displayCurrency())};
    }

    // 3. Clamp selectedDay safely
    int sel = (q.selectedDay >= 0 && q.selectedDay < int(vm.bars.size())) ? q.selectedDay : -1;
    vm.clampedSelectedDay = sel;
    bool hasDay = (sel >= 0);

    vm.detailHeader = hasDay
        ? (vm.bars[size_t(sel)].label + L" 当日明细（再点高亮柱恢复区间汇总）")
        : (L"近 " + std::to_wstring(nDays) + L" 天模型汇总（点击上方柱子看单日明细）");

    // 4. Detail rows
    if (q.scope == StatsScope::Overview) {
        if (!q.overviewTokenMode) {
            int64_t dsV = hasDay ? int64_t(std::llround(vm.bars[size_t(sel)].valA)) : ovSumDs;
            int64_t mmV = hasDay ? int64_t(std::llround(vm.bars[size_t(sel)].valB)) : ovSumMm;
            if (!vm.mixedCurrency) {
                int64_t tot = dsV + mmV;
                int dsP = tot > 0 ? int(std::lround(double(dsV) * 100.0 / double(tot))) : 0;
                int mmP = tot > 0 ? (100 - dsP) : 0;
                vm.rows.push_back({L"DeepSeek",
                                   moneyLabel(dsV, ovDsCur) + L"（占 " + std::to_wstring(dsP) + L"%）",
                                   L"当前账户余额 " + moneyLabel(dsh.primaryBalance(), dsh.currency()), false});
                vm.rows.push_back({L"Xiaomi MiMo",
                                   moneyLabel(mmV, ovMmCur) + L"（占 " + std::to_wstring(mmP) + L"%）",
                                   L"当前可用余额 " + moneyLabel(mimo.totalAvailable, mimo.displayCurrency()), true});
            } else {
                vm.rows.push_back({L"DeepSeek", moneyLabel(dsV, ovDsCur),
                                   L"当前账户余额 " + moneyLabel(dsh.primaryBalance(), dsh.currency()), false});
                vm.rows.push_back({L"Xiaomi MiMo", moneyLabel(mmV, ovMmCur),
                                   L"当前可用余额 " + moneyLabel(mimo.totalAvailable, mimo.displayCurrency()), true});
            }
        } else {
            int64_t agyV = hasDay ? int64_t(std::llround(vm.bars[size_t(sel)].valA)) : ovSumAgyTok;
            int64_t cdxV = hasDay ? int64_t(std::llround(vm.bars[size_t(sel)].valB)) : ovSumCdxTok;
            int64_t tot = agyV + cdxV;
            int agyP = tot > 0 ? int(std::lround(double(agyV) * 100.0 / double(tot))) : 0;
            int cdxP = tot > 0 ? (100 - agyP) : 0;
            int offFromEnd = hasDay ? ovLocalDayIdx[size_t(sel)] : 0;
            const LocalDayBucket *aDay = hasDay ? safeAtPtr(agyStats.days30, int(agyStats.days30.size()) - 1 - offFromEnd) : nullptr;
            const LocalDayBucket *cDay = hasDay ? safeAtPtr(cdxStats.days30, int(cdxStats.days30.size()) - 1 - offFromEnd) : nullptr;
            int64_t aCnt = hasDay ? (aDay ? aDay->count : 0) : ovSumAgyCnt;
            int64_t cCnt = hasDay ? (cDay ? cDay->count : 0) : ovSumCdxCnt;
            vm.rows.push_back({L"Antigravity",
                               formatTokensCompact(agyV) + L"（占 " + std::to_wstring(agyP) + L"%）",
                               L"本地对话记录共 " + std::to_wstring(aCnt) + L" 次", false});
            vm.rows.push_back({L"Codex",
                               formatTokensCompact(cdxV) + L"（占 " + std::to_wstring(cdxP) + L"%）",
                               L"本地会话记录共 " + std::to_wstring(cCnt) + L" 次", true});
        }
    } else if (q.scope == StatsScope::Antigravity || q.scope == StatsScope::Codex) {
        bool isAgy = (q.scope == StatsScope::Antigravity);
        const auto &ls = isAgy ? agyStats : cdxStats;
        int srcN = int(ls.days30.size());
        int startOff = std::max(0, srcN - nDays);
        if (!q.quotaMode) {
            const LocalDayBucket *dayB = hasDay ? safeAtPtr(ls.days30, startOff + sel) : nullptr;
            const auto &models = dayB ? dayB->models : (nDays == 30 ? ls.models30 : ls.models7);
            for (const auto &m : models) {
                StatsViewModel::DetailRow r;
                r.name = wide(m.name);
                r.isAccentB = (isAgy && m.isClaudeGroup);
                r.rightStat = formatTokensCompact(m.total) + L" · " + std::to_wstring(m.count) + (isAgy ? L" 次请求" : L" 次会话");
                r.subLine = L"新输入 " + formatTokensCompact(m.freshInput) + L" / 缓存 " +
                            formatTokensCompact(m.cacheRead) + L" / 输出 " + formatTokensCompact(m.output);
                vm.rows.push_back(std::move(r));
            }
        } else {
            double g7 = 0, c7 = 0, g5 = 0, c5 = 0;
            int64_t cnt = 0, gemReq = 0, claReq = 0;
            if (hasDay) {
                if (const LocalDayBucket *b = safeAtPtr(ls.days30, startOff + sel)) {
                    g7 = b->quota7dA; c7 = b->quota7dB; g5 = b->quota5hA; c5 = b->quota5hB; cnt = b->count;
                    for (const auto &m : b->models) { if (m.isClaudeGroup) claReq += m.count; else gemReq += m.count; }
                }
            } else {
                for (int i = startOff; i < srcN; ++i) {
                    const auto &b = ls.days30[size_t(i)];
                    g7 += b.quota7dA; c7 += b.quota7dB; g5 += b.quota5hA; c5 += b.quota5hB; cnt += b.count;
                }
                const auto &ms = (nDays == 30) ? ls.models30 : ls.models7;
                for (const auto &m : ms) { if (m.isClaudeGroup) claReq += m.count; else gemReq += m.count; }
            }
            if (isAgy) {
                vm.rows.push_back({L"Gemini 组", L"周额度 " + fmtQuotaDelta(g7),
                                   L"5h 累计 " + fmtQuotaDelta(g5) + L" · " + std::to_wstring(gemReq) + L" 次请求", false});
                vm.rows.push_back({L"Claude / GPT 组", L"周额度 " + fmtQuotaDelta(c7),
                                   L"5h 累计 " + fmtQuotaDelta(c5) + L" · " + std::to_wstring(claReq) + L" 次请求", true});
            } else {
                vm.rows.push_back({L"Codex", L"周额度 " + fmtQuotaDelta(g7),
                                   L"5h 累计 " + fmtQuotaDelta(g5) + L" · " + std::to_wstring(cnt) + L" 次会话", false});
            }
        }
    } else if (q.scope == StatsScope::MiniMax) {
        int srcN = int(mmxStats.days30.size());
        int startOff = std::max(0, srcN - nDays);
        double q7 = 0, q5 = 0;
        if (hasDay) {
            if (const LocalDayBucket *b = safeAtPtr(mmxStats.days30, startOff + sel)) {
                q7 = b->quota7dA; q5 = b->quota5hA;
            }
        } else {
            for (int i = startOff; i < srcN; ++i) {
                q7 += mmxStats.days30[size_t(i)].quota7dA;
                q5 += mmxStats.days30[size_t(i)].quota5hA;
            }
        }
        vm.rows.push_back({L"MiniMax", L"周额度 " + fmtQuotaDelta(q7), L"5h 累计 " + fmtQuotaDelta(q5), false});
    } else if (q.scope == StatsScope::DeepSeek) {
        std::string bcur = (nDays == 30 && !dsh30.currency.empty()) ? dsh30.currency : dsh.billingCurrency();
        const std::vector<DeepSeekModel> &models = (nDays == 30)
            ? (hasDay && sel < 30 ? dsh30.modelsByDay[size_t(sel)] : dsh30.models)
            : (hasDay && sel < 7 ? dsh.modelsByDay[size_t(sel)] : dsh.models);
        for (const auto &m : models) {
            auto it = m.costs.find(bcur);
            std::optional<int64_t> mc = (it != m.costs.end()) ? std::optional<int64_t>(it->second) : std::nullopt;
            StatsViewModel::DetailRow r;
            r.name = wide(m.name);
            r.rightStat = moneyLabel(mc, bcur) + L" · " + std::to_wstring(m.requests) + L" 次";
            r.subLine = L"缓存命中 " + compactCount(m.hit) + L" / 未命中 " + compactCount(m.miss) + L" · 输出 " + compactCount(m.output);
            vm.rows.push_back(std::move(r));
        }
    } else {
        std::string cur = (nDays == 30 && !mimo30.currency.empty()) ? mimo30.currency : mimo.displayCurrency();
        const std::vector<MiMoModelUsage> &models = (nDays == 30)
            ? (hasDay && sel < 30 ? mimo30.modelsByDay[size_t(sel)] : mimo30.models)
            : (hasDay && sel < 7 ? mimo.modelsByDay[size_t(sel)] : mimo.models);
        for (const auto &m : models) {
            std::string mcur = m.currency.empty() ? cur : m.currency;
            StatsViewModel::DetailRow r;
            r.name = wide(m.name);
            r.rightStat = moneyLabel(m.consumed, mcur) + L" · " + std::to_wstring(m.requests) + L" 次";
            r.subLine = (m.resourceType == "plugin")
                ? L"插件调用"
                : (L"缓存命中 " + moneyLabel(m.cacheHit, mcur) + L" / 未命中 " + moneyLabel(m.cacheMiss, mcur));
            vm.rows.push_back(std::move(r));
        }
    }

    return vm;
}

void SettingsWindow::renderStatsPage(Graphics &g, float cx, float cw, float &y, const RectF &viewR) {
    using namespace settings_ui;
    bool dark = draft.effectiveDark();
    const auto &pal = glassPalette(dark);

    StatsQuery q;
    q.scope = statsScope;
    q.rangeDays = statsRange;
    q.quotaMode = statsQuotaMode;
    q.overviewTokenMode = statsOverviewTokenMode;
    q.selectedDay = statsSelectedDay;

    StatsDataSnapshot snap;
    snap.agyStats = &app->agyStats;
    snap.cdxStats = &app->cdxStats;
    snap.mmxStats = &app->mmxStats;
    snap.mmx = &app->mmx;
    snap.dsh = &app->dsh;
    snap.dsh30 = &app->dsh30;
    snap.mimo = &app->mimo;
    snap.mimo30 = &app->mimo30;
    snap.mmxPlanBadge = draft.mmxPlanBadge;
    snap.dsh30Busy = app->dsh30Busy;
    snap.mimo30Busy = app->mimo30Busy;

    StatsViewModel vm = buildStatsView(q, snap);
    statsSelectedDay = vm.clampedSelectedDay;

    float hy = y;
    drawPageHeader(*this, g, pal, cx, cw, y, L"数据统计", vm.subtitle);

    // Top-right controls: [近 7 天 | 近 30 天] + [↻]
    RectF rfBtn(cx + cw - pxf(30), hy + pxf(2), pxf(30), pxf(26));
    drawPanel(g, rfBtn, pxf(6), hoverId == IdStatsRefresh ? pal.active : pal.hover, pal.border);
    drawUiText(g, L"↻", rfBtn, pxf(13), pal.ink, true, true);
    addHit(*this, IdStatsRefresh, rfBtn, 0, viewR);

    RectF r30(rfBtn.X - pxf(66), hy + pxf(2), pxf(60), pxf(26));
    RectF r7(r30.X - pxf(58), hy + pxf(2), pxf(56), pxf(26));
    drawPanel(g, r7, pxf(6), statsRange == 7 ? Color(65, 59, 130, 246) : pal.card, statsRange == 7 ? pal.accent : pal.border);
    drawPanel(g, r30, pxf(6), statsRange == 30 ? Color(65, 59, 130, 246) : pal.card, statsRange == 30 ? pal.accent : pal.border);
    drawUiText(g, L"近 7 天", r7, pxf(11), statsRange == 7 ? pal.ink : pal.secondary, statsRange == 7, true);
    drawUiText(g, L"近 30 天", r30, pxf(11), statsRange == 30 ? pal.ink : pal.secondary, statsRange == 30, true);
    addHit(*this, IdStatsRange7, r7, 0, viewR);
    addHit(*this, IdStatsRange30, r30, 0, viewR);

    // Row 1: Platform tabs (总览 + 5 Platforms in enum Platform order)
    const wchar_t *pNames[5] = {L"Antigravity", L"Codex", L"MiniMax", L"DeepSeek", L"MiMo"};
    const Color pAcc[5] = {
        dark ? Color(255, 56, 189, 248) : Color(255, 37, 99, 235),  // Antigravity
        dark ? Color(255, 52, 211, 153) : Color(255, 5, 150, 105),   // Codex
        dark ? Color(255, 244, 63, 94)  : Color(255, 225, 29, 72),   // MiniMax
        dark ? Color(255, 99, 102, 241) : Color(255, 79, 70, 229),   // DeepSeek
        dark ? Color(255, 255, 105, 0)  : Color(255, 234, 88, 12)    // MiMo
    };
    float px0 = cx;
    {
        Color ovAcc = dark ? Color(255, 76, 194, 255) : Color(255, 37, 99, 235);
        RectF ovR(px0, y, pxf(56), pxf(26));
        bool sel = (statsScope == StatsScope::Overview);
        Color fill = sel ? Color(dark ? 66 : 225, ovAcc.GetR(), ovAcc.GetG(), ovAcc.GetB())
                         : (hoverId == IdStatsOverview ? pal.hover : pal.card);
        Color txt = sel ? (dark ? pal.ink : Color(255, 255, 255, 255)) : pal.secondary;
        drawPanel(g, ovR, pxf(6), fill, sel ? ovAcc : pal.border);
        drawUiText(g, L"✦ 总览", ovR, pxf(11.0), txt, sel, true);
        addHit(*this, IdStatsOverview, ovR, 0, viewR);
        px0 += ovR.Width + pxf(5);
    }
    for (int i = 0; i < static_cast<int>(Platform::Count); ++i) {
        Platform plat = static_cast<Platform>(i);
        StatsScope sc = platformToStatsScope(plat);
        float pw = pxf(plat == Platform::Antigravity ? 78 : (plat == Platform::DeepSeek ? 68 : (plat == Platform::MiniMax ? 64 : 52)));
        RectF pr(px0, y, pw, pxf(26));
        bool sel = (statsScope == sc);
        Color fill = sel ? Color(dark ? 62 : 225, pAcc[i].GetR(), pAcc[i].GetG(), pAcc[i].GetB())
                         : (hoverId == IdStatsPlatBase + i ? pal.hover : pal.card);
        Color edge = sel ? pAcc[i] : pal.border;
        Color txt = sel ? (dark ? pal.ink : Color(255, 255, 255, 255)) : pal.secondary;
        drawPanel(g, pr, pxf(6), fill, edge);
        drawUiText(g, pNames[i], pr, pxf(11.0), txt, sel, true);
        addHit(*this, IdStatsPlatBase + i, pr, 0, viewR);
        px0 += pw + pxf(5);
    }

    if (statsScope == StatsScope::Antigravity || statsScope == StatsScope::Codex) {
        int pi = static_cast<int>(*statsScopeToPlatform(statsScope));
        RectF mPct(cx + cw - pxf(64), y, pxf(64), pxf(26));
        RectF mTok(mPct.X - pxf(70), y, pxf(68), pxf(26));
        Color acc = (statsScope == StatsScope::Codex && statsQuotaMode)
            ? (dark ? Color(255, 56, 189, 248) : Color(255, 2, 132, 199))
            : pAcc[pi];
        Color actFill(dark ? 64 : 225, acc.GetR(), acc.GetG(), acc.GetB());
        Color actTxt = dark ? pal.ink : Color(255, 255, 255, 255);
        drawPanel(g, mTok, pxf(6), !statsQuotaMode ? actFill : pal.card, !statsQuotaMode ? acc : pal.border);
        drawPanel(g, mPct, pxf(6), statsQuotaMode ? actFill : pal.card, statsQuotaMode ? acc : pal.border);
        drawUiText(g, L"Token 用量", mTok, pxf(10.8), !statsQuotaMode ? actTxt : pal.secondary, !statsQuotaMode, true);
        drawUiText(g, L"周额度 %", mPct, pxf(10.8), statsQuotaMode ? actTxt : pal.secondary, statsQuotaMode, true);
        addHit(*this, IdStatsMetricTok, mTok, 0, viewR);
        addHit(*this, IdStatsMetricPct, mPct, 0, viewR);
    }
    y += pxf(36);

    auto curPlat = statsScopeToPlatform(statsScope);
    Color barColA = curPlat ? pAcc[static_cast<int>(*curPlat)]
        : (statsOverviewTokenMode ? (dark ? Color(255, 129, 140, 248) : Color(255, 99, 102, 241))
                                  : (dark ? Color(255, 77, 107, 254) : Color(255, 59, 130, 246)));
    Color barColB = curPlat
        ? (dark ? Color(255, 251, 191, 36) : Color(255, 234, 88, 12))
        : (statsOverviewTokenMode ? (dark ? Color(255, 52, 211, 153) : Color(255, 5, 150, 105))
                                  : (dark ? Color(255, 255, 105, 0) : Color(255, 234, 88, 12)));
    Color hiInk = curPlat ? barColA : (dark ? Color(255, 76, 194, 255) : Color(255, 37, 99, 235));
    if (statsScope == StatsScope::Codex && statsQuotaMode) {
        barColA = dark ? Color(255, 56, 189, 248) : Color(255, 2, 132, 199);
        hiInk = barColA;
    }
    if (dark && statsScope == StatsScope::DeepSeek) hiInk = Color(255, 165, 180, 252);
    if (dark && statsScope == StatsScope::MiMo) hiInk = Color(255, 253, 186, 116);
    if (dark && statsScope == StatsScope::MiniMax) hiInk = Color(255, 253, 164, 175);

    // Row 2: 3 KPI Summary Cards
    float kGap = pxf(8);
    float kW = (cw - kGap * 2.f) / 3.f;
    float kH = pxf(62);
    for (int i = 0; i < 3; ++i) {
        RectF kr(cx + float(i) * (kW + kGap), y, kW, kH);
        drawPanel(g, kr, pxf(8), pal.card, pal.border);
        drawUiText(g, vm.kpis[size_t(i)].title, RectF(kr.X + pxf(10), kr.Y + pxf(6), kr.Width - pxf(20), pxf(14)), pxf(10.5), pal.muted, false, false);
        drawUiText(g, vm.kpis[size_t(i)].value, RectF(kr.X + pxf(10), kr.Y + pxf(21), kr.Width - pxf(20), pxf(21)), pxf(16), hiInk, true, false);
        drawUiText(g, vm.kpis[size_t(i)].sub, RectF(kr.X + pxf(10), kr.Y + pxf(43), kr.Width - pxf(20), pxf(14)), pxf(10), pal.secondary, false, false);
    }
    y += kH + pxf(10);

    // Row 3: Interactive 7-day / 30-day Bar Chart Card
    float chartH = pxf(182);
    RectF chartCard(cx, y, cw, chartH);
    drawPanel(g, chartCard, pxf(10), dark ? Color(95, 14, 17, 24) : Color(220, 242, 246, 252), pal.border);
    if (statsScope == StatsScope::Overview) {
        RectF bCost(chartCard.X + pxf(10), chartCard.Y + pxf(7), pxf(82), pxf(22));
        RectF bTok(bCost.GetRight() + pxf(4), chartCard.Y + pxf(7), pxf(92), pxf(22));
        Color actBg(dark ? 68 : 220, pal.accent.GetR(), pal.accent.GetG(), pal.accent.GetB());
        Color actTxt = dark ? pal.ink : Color(255, 255, 255, 255);
        drawPanel(g, bCost, pxf(5), !statsOverviewTokenMode ? actBg : pal.card, !statsOverviewTokenMode ? pal.accent : pal.border);
        drawPanel(g, bTok, pxf(5), statsOverviewTokenMode ? actBg : pal.card, statsOverviewTokenMode ? pal.accent : pal.border);
        drawUiText(g, L"API 花费对比", bCost, pxf(10.5), !statsOverviewTokenMode ? actTxt : pal.secondary, !statsOverviewTokenMode, true);
        drawUiText(g, L"Token 消耗对比", bTok, pxf(10.5), statsOverviewTokenMode ? actTxt : pal.secondary, statsOverviewTokenMode, true);
        addHit(*this, IdStatsOvCost, bCost, 0, viewR);
        addHit(*this, IdStatsOvTok, bTok, 0, viewR);

        float lx = bTok.GetRight() + pxf(10);
        float ly = chartCard.Y + pxf(14);
        fillRound(g, RectF(lx, ly, pxf(8), pxf(8)), 2.f, barColA);
        std::wstring legA = statsOverviewTokenMode ? L"AGY" : L"DS";
        std::wstring legB = statsOverviewTokenMode ? L"Codex" : L"MiMo";
        drawUiText(g, legA, RectF(lx + pxf(11), chartCard.Y + pxf(8), pxf(34), pxf(18)), pxf(10.2), pal.secondary, false, false);
        float lx2 = lx + pxf(statsOverviewTokenMode ? 44 : 34);
        fillRound(g, RectF(lx2, ly, pxf(8), pxf(8)), 2.f, barColB);
        drawUiText(g, legB, RectF(lx2 + pxf(11), chartCard.Y + pxf(8), pxf(44), pxf(18)), pxf(10.2), pal.secondary, false, false);
    } else {
        drawUiText(g, vm.chartTitle,
                   RectF(chartCard.X + pxf(12), chartCard.Y + pxf(8), chartCard.Width * 0.48f, pxf(16)),
                   pxf(11.5), pal.ink, true, false);
    }

    int nDays = (statsRange == 30) ? 30 : 7;
    int hovBarIdx = (hoverId >= IdStatsBarBase && hoverId < IdStatsBarBase + int(vm.bars.size()))
        ? (hoverId - IdStatsBarBase) : -1;
    std::wstring rightHint;
    bool hiRight = false;
    if (hovBarIdx >= 0) {
        const auto &hb = vm.bars[size_t(hovBarIdx)];
        rightHint = !hb.hoverText.empty()
            ? (L"悬停：" + hb.hoverText)
            : (L"悬停：" + hb.label + L" · " + (hb.topText.empty() ? L"0" : hb.topText) + L"（点击锁定明细）");
        hiRight = true;
    } else if (vm.mixedCurrency && !statsOverviewTokenMode) {
        rightHint = vm.currencyNote;
        hiRight = true;
    } else {
        rightHint = nDays == 30 ? L"30 天自动标峰值/选中日 · 悬停查看每日" : L"非 0 柱顶标数值 · 点击柱子看单日";
    }
    drawUiText(g, rightHint,
               RectF(chartCard.X + chartCard.Width * 0.46f, chartCard.Y + pxf(9), chartCard.Width * 0.54f - pxf(12), pxf(16)),
               pxf(10.0), hiRight ? hiInk : pal.muted, hiRight, false, true);

    RectF plot(chartCard.X + pxf(14), chartCard.Y + pxf(44), chartCard.Width - pxf(28), chartH - pxf(72));
    if (!vm.statusNotice.empty() && vm.bars.empty()) {
        drawUiText(g, vm.statusNotice, plot, pxf(12), pal.warn, false, true);
    } else if (!vm.bars.empty()) {
        double peak = 0.0001;
        int peakIdx = -1;
        for (int i = 0; i < int(vm.bars.size()); ++i) {
            if (vm.bars[size_t(i)].total() > peak) { peak = vm.bars[size_t(i)].total(); peakIdx = i; }
        }
        int cnt = int(vm.bars.size());
        float gap = (cnt <= 7) ? pxf(14) : pxf(3);
        float bw = std::max(pxf(4), (plot.Width - gap * float(std::max(1, cnt - 1))) / float(cnt));
        Color idleCol = dark ? Color(36, 255, 255, 255) : Color(42, 15, 23, 42);
        Color pastA(dark ? 172 : 178, barColA.GetR(), barColA.GetG(), barColA.GetB());
        Color pastB(dark ? 180 : 188, barColB.GetR(), barColB.GetG(), barColB.GetB());

        for (int i = 0; i < cnt && i < 30; ++i) {
            const auto &b = vm.bars[size_t(i)];
            double tot = b.total();
            bool isToday = (i == cnt - 1);
            bool isSel = (statsSelectedDay == i);
            bool isHov = (hoverId == IdStatsBarBase + i);
            float bx = plot.X + float(i) * (bw + gap);
            RectF hitR(bx - (cnt <= 7 ? pxf(3) : pxf(1)), plot.Y - pxf(14),
                       bw + (cnt <= 7 ? pxf(6) : pxf(2)), plot.Height + pxf(32));
            addHit(*this, IdStatsBarBase + i, hitR, 0, viewR);

            if (isSel) {
                Color sBg(dark ? 42 : 28, barColA.GetR(), barColA.GetG(), barColA.GetB());
                Color sBd(dark ? 145 : 155, barColA.GetR(), barColA.GetG(), barColA.GetB());
                drawPanel(g, hitR, pxf(4), sBg, sBd);
            } else if (isHov) {
                fillRound(g, hitR, pxf(4), pal.hover);
            }

            float bh = (tot > 0.05) ? std::max(pxf(4), plot.Height * float(tot / peak)) : pxf(2.5);
            float by = plot.GetBottom() - bh;
            if (tot <= 0.05) {
                fillRound(g, RectF(bx, by, bw, bh), 2.f, idleCol);
            } else if (vm.stackedMode && b.valB > 0.05 && b.valA > 0.05) {
                float hB = std::max(pxf(2.5), bh * float(b.valB / tot));
                float hA = std::max(pxf(2.5), bh - hB);
                fillRound(g, RectF(bx, plot.GetBottom() - hA, bw, hA), 1.5f, (isToday || isSel || isHov) ? barColA : pastA);
                fillRound(g, RectF(bx, plot.GetBottom() - hA - hB, bw, hB), 2.5f, (isToday || isSel || isHov) ? barColB : pastB);
            } else if (vm.stackedMode && b.valB > 0.05) {
                fillRound(g, RectF(bx, by, bw, bh), 2.5f, (isToday || isSel || isHov) ? barColB : pastB);
            } else {
                fillRound(g, RectF(bx, by, bw, bh), 2.5f, (isToday || isSel || isHov) ? barColA : pastA);
            }

            bool showVal = !b.topText.empty() &&
                           (cnt <= 7 || isSel || isHov || (statsSelectedDay < 0 && i == peakIdx));
            if (showVal) {
                float lw = std::max(bw + pxf(10), pxf(48));
                float lx = std::clamp(bx + bw * 0.5f - lw * 0.5f, chartCard.X + pxf(4), chartCard.GetRight() - pxf(4) - lw);
                drawUiText(g, b.topText, RectF(lx, by - pxf(15), lw, pxf(13)),
                           pxf(9.8), (isToday || isSel || isHov) ? hiInk : pal.secondary, (isToday || isSel || isHov), true);
            }

            bool showTick = (cnt <= 7) || (i == 0 || i == cnt - 1 || i % 5 == 0 || isSel);
            if (showTick) {
                float tw = std::max(bw + pxf(8), pxf(36));
                float tx = std::clamp(bx + bw * 0.5f - tw * 0.5f, chartCard.X + pxf(4), chartCard.GetRight() - pxf(4) - tw);
                drawUiText(g, b.label, RectF(tx, plot.GetBottom() + pxf(5), tw, pxf(14)),
                           pxf(9.8), (isToday || isSel) ? hiInk : pal.muted, (isToday || isSel), true);
            }
        }
        if (!vm.statusNotice.empty()) {
            drawUiText(g, vm.statusNotice, RectF(chartCard.X + pxf(12), chartCard.Y + pxf(25), chartCard.Width - pxf(24), pxf(15)),
                       pxf(10.5), pal.warn, false, false);
        }
    }
    y += chartH + pxf(10);

    // Row 4: Per-Model Detail Card
    bool hasDay = (statsSelectedDay >= 0 && statsSelectedDay < int(vm.bars.size()));
    Color claudeInk = dark ? Color(255, 252, 211, 77) : Color(255, 194, 65, 12);
    float rowH = pxf(40);
    float detailCardH = pxf(34) + (vm.rows.empty() ? pxf(34) : float(vm.rows.size()) * rowH + pxf(4));
    RectF detailCard(cx, y, cw, detailCardH);
    drawPanel(g, detailCard, pxf(10), pal.card, pal.border);
    drawUiText(g, vm.detailHeader, RectF(detailCard.X + pxf(12), detailCard.Y + pxf(8), detailCard.Width - pxf(24), pxf(16)),
               pxf(11.5), hasDay ? hiInk : pal.ink, true, false);
    float ry = detailCard.Y + pxf(30);
    if (vm.rows.empty()) {
        drawUiText(g, hasDay ? L"当日无消耗记录" : L"该区间暂无模型消耗明细",
                   RectF(detailCard.X + pxf(12), ry, detailCard.Width - pxf(24), pxf(26)), pxf(11.5), pal.muted, false, true);
    } else {
        for (const auto &dr : vm.rows) {
            Color nameCol = dr.isAccentB
                ? (statsScope == StatsScope::Antigravity ? claudeInk : barColB)
                : (statsScope == StatsScope::Overview ? barColA : hiInk);
            RectF mr(detailCard.X + pxf(10), ry, detailCard.Width - pxf(20), rowH - pxf(5));
            fillRound(g, mr, pxf(6), dark ? Color(48, 0, 0, 0) : Color(18, 15, 23, 42));
            drawUiText(g, dr.name, RectF(mr.X + pxf(8), mr.Y + pxf(3), mr.Width * 0.56f, pxf(15)), pxf(11.5), nameCol, true, false);
            drawUiText(g, dr.rightStat, RectF(mr.X + mr.Width * 0.52f, mr.Y + pxf(3), mr.Width * 0.48f - pxf(8), pxf(15)),
                       pxf(11), pal.ink, false, false, true);
            drawUiText(g, dr.subLine, RectF(mr.X + pxf(8), mr.Y + pxf(19), mr.Width - pxf(16), pxf(14)), pxf(10.2), pal.muted, false, false);
            ry += rowH;
        }
    }
    y += detailCardH + pxf(12);
}

bool SettingsWindow::handleStatsClick(int id) {
    using namespace settings_ui;
    if (id >= IdStatsBarBase && id < IdStatsBarBase + 30) {
        int idx = id - IdStatsBarBase;
        statsSelectedDay = (statsSelectedDay == idx) ? -1 : idx;
        render();
        return true;
    }
    if (id == IdStatsOverview) {
        statsScope = StatsScope::Overview;
        statsSelectedDay = -1;
        app->refreshLocalStatsAsync(true, true);
        if (statsRange == 30) app->requestRemote30Days(true, true);
        render();
        return true;
    }
    if (id >= IdStatsPlatBase && id < IdStatsPlatBase + static_cast<int>(Platform::Count)) {
        Platform plat = static_cast<Platform>(id - IdStatsPlatBase);
        statsScope = platformToStatsScope(plat);
        statsSelectedDay = -1;
        if (plat == Platform::Antigravity || plat == Platform::Codex)
            app->refreshLocalStatsAsync(plat == Platform::Antigravity, plat == Platform::Codex);
        else if ((plat == Platform::DeepSeek || plat == Platform::MiMo) && statsRange == 30)
            app->requestRemote30Days(plat == Platform::DeepSeek, plat == Platform::MiMo);
        render();
        return true;
    }
    switch (id) {
        case IdStatsRange7:
            statsRange = 7; statsSelectedDay = -1; render(); return true;
        case IdStatsRange30:
            statsRange = 30; statsSelectedDay = -1;
            if (statsScope == StatsScope::Overview) {
                app->refreshLocalStatsAsync(true, true);
                app->requestRemote30Days(true, true);
            } else if (statsScope == StatsScope::Antigravity || statsScope == StatsScope::Codex) {
                app->refreshLocalStatsAsync(statsScope == StatsScope::Antigravity, statsScope == StatsScope::Codex);
            } else {
                app->requestRemote30Days(statsScope == StatsScope::DeepSeek, statsScope == StatsScope::MiMo);
            }
            render();
            return true;
        case IdStatsOvCost:
            statsOverviewTokenMode = false; statsSelectedDay = -1; render(); return true;
        case IdStatsOvTok:
            statsOverviewTokenMode = true; statsSelectedDay = -1; render(); return true;
        case IdStatsMetricTok:
            statsQuotaMode = false; render(); return true;
        case IdStatsMetricPct:
            statsQuotaMode = true; render(); return true;
        case IdStatsRefresh:
            if (statsScope == StatsScope::Overview) {
                app->refreshLocalStatsAsync(true, true);
                if (statsRange == 30) app->requestRemote30Days(true, true, true);
                else app->refreshAll(true);
            } else if (statsScope == StatsScope::Antigravity || statsScope == StatsScope::Codex) {
                app->refreshLocalStatsAsync(true, true);
            } else if (statsRange == 30) {
                app->requestRemote30Days(statsScope == StatsScope::DeepSeek, statsScope == StatsScope::MiMo, true);
            } else {
                app->refreshAll(true);
            }
            render();
            return true;
        default:
            return false;
    }
}

} // namespace aqb
