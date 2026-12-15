#pragma once
/**
 * @file ScheduleComparator.h
 * @brief Runs every strategy on the same inputs and summarises the trade-offs (D.7).
 */

#include <string>
#include <vector>

#include "voltguard/models/HouseholdProfile.h"
#include "voltguard/models/RiskProfile.h"
#include "voltguard/models/Schedule.h"

namespace voltguard {

struct ComparisonRow {
    std::string strategyName;
    int scheduled = 0;
    int unscheduled = 0;
    int riskWarnings = 0;
    int peakLoadWatts = 0;
    double totalRiskExposure = 0.0;  ///< Risk-hours of grid-dependent tasks.
    Schedule schedule;
};

class ScheduleComparator {
public:
    /// Same household + same risk estimate, all three strategies.
    static std::vector<ComparisonRow> compareAll(const HouseholdProfile& household, const RiskProfile& risk);
    static ComparisonRow summarise(const Schedule& schedule);
};

}  // namespace voltguard
