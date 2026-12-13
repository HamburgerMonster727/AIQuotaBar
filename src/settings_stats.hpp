#pragma once
#include "core.hpp"
#include "deepseek.hpp"
#include "mimo.hpp"
#include "minimax.hpp"
#include "usage_stats.hpp"

namespace aqb {

struct StatsQuery {
    StatsScope scope = StatsScope::Overview;
    int rangeDays = 7;              // 7 or 30
    bool quotaMode = false;         // AGY/CDX: false=Token, true=Quota%
    bool overviewTokenMode = false; // Overview: false=API花费对比, true=Token消耗对比
    int selectedDay = -1;           // -1=区间汇总, 0..N-1=选中柱
};

struct StatsDataSnapshot {
    const LocalPlatformStats *agyStats = nullptr;
    const LocalPlatformStats *cdxStats = nullptr;
    const LocalPlatformStats *mmxStats = nullptr;
    const MiniMaxState *mmx = nullptr;
    const DeepSeekState *dsh = nullptr;
    const DeepSeek30Data *dsh30 = nullptr;
    const MiMoState *mimo = nullptr;
    const MiMo30Data *mimo30 = nullptr;
    std::string mmxPlanBadge = "go";
    bool dsh30Busy = false;
    bool mimo30Busy = false;
};

struct StatsViewModel {
    struct KpiCard {
        std::wstring title;
        std::wstring value;
        std::wstring sub;
    };
    struct BarPoint {
        std::wstring label;
        double valA = 0.0;
        double valB = 0.0;
        double total() const { return valA + valB; }
        std::wstring topText;
        std::wstring hoverText;
    };
    struct DetailRow {
        std::wstring name;
        std::wstring rightStat;
        std::wstring subLine;
        bool isAccentB = false; // e.g., Claude/GPT group in AGY, or MiMo/Codex in Overview
    };

    std::wstring subtitle;
    std::wstring chartTitle;
    std::array<KpiCard, 3> kpis;
    std::vector<BarPoint> bars;
    std::vector<DetailRow> rows;
    std::wstring detailHeader;
    std::wstring statusNotice;
    bool stackedMode = false;
    bool mixedCurrency = false;
    std::wstring currencyNote;
    int clampedSelectedDay = -1;
};

StatsViewModel buildStatsView(const StatsQuery &q, const StatsDataSnapshot &snap);

} // namespace aqb
