#include "voltguard/scheduling/ScheduleComparator.h"

#include "voltguard/scheduling/Strategies.h"

namespace voltguard {

ComparisonRow ScheduleComparator::summarise(const Schedule& schedule) {
    ComparisonRow row;
    row.strategyName = schedule.strategyName();
    row.scheduled = schedule.scheduledCount();
    row.unscheduled = schedule.unscheduledCount();
    row.riskWarnings = schedule.riskWarningCount();
    row.peakLoadWatts = schedule.peakLoad();
    row.totalRiskExposure = schedule.totalRiskExposure();
    row.schedule = schedule;
    return row;
}

std::vector<ComparisonRow> ScheduleComparator::compareAll(const HouseholdProfile& household, const RiskProfile& risk) {
    std::vector<ComparisonRow> rows;
    for (StrategyKind kind : StrategyFactory::allKinds()) {
        const auto strategy = StrategyFactory::create(kind);  // runtime polymorphism via unique_ptr<base>
        rows.push_back(summarise(strategy->generate(household, risk)));
    }
    return rows;
}

}  // namespace voltguard
