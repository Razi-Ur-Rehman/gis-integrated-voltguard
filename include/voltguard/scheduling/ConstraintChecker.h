#pragma once
/**
 * @file ConstraintChecker.h
 * @brief Hard-constraint checks of proposal section D.4.
 *
 * Hard constraints (a schedule must satisfy all of them):
 *  1. the block lies inside the appliance's permitted operating window;
 *  2. the block has exactly the required duration;
 *  3. household load never exceeds the wattage ceiling in any interval;
 *  4. the same appliance is never assigned overlapping blocks.
 * Outage risk is NOT a hard constraint; it is handled as a soft preference by
 * the strategies.
 */

#include <string>
#include <vector>

#include "voltguard/core/TimeSlot.h"
#include "voltguard/models/Appliance.h"
#include "voltguard/models/HouseholdProfile.h"
#include "voltguard/models/Schedule.h"

namespace voltguard {

enum class ViolationType { OutsideWindow, WrongDuration, WattageCeiling, OverlappingAssignment };

std::string violationName(ViolationType type);

struct ConstraintResult {
    std::vector<ViolationType> violations;
    int resultingPeakWatts = 0;  ///< Peak load inside the block if it were placed.

    bool satisfied() const noexcept { return violations.empty(); }
    bool has(ViolationType type) const noexcept;
};

class ConstraintChecker {
public:
    explicit ConstraintChecker(int maxLoadWatts);

    int maxLoadWatts() const noexcept { return maxLoadWatts_; }

    /// Checks one proposed placement against the blocks already in `schedule`.
    ConstraintResult check(const Appliance& appliance, const TimeSlot& block, const Schedule& schedule) const;

    bool isFeasible(const Appliance& appliance, const TimeSlot& block, const Schedule& schedule) const {
        return check(appliance, block, schedule).satisfied();
    }

    /// Like check(), but throws WattageOverloadException / InvalidTimeException / ValidationException.
    void enforce(const Appliance& appliance, const TimeSlot& block, const Schedule& schedule) const;

    /// Human-readable reason why no candidate block of the appliance is feasible.
    std::string diagnoseUnschedulable(const Appliance& appliance, const Schedule& schedule) const;

    /// Re-checks every hard constraint over a finished schedule. Returns one message per
    /// violation; an empty vector means the schedule is valid.
    std::vector<std::string> audit(const Schedule& schedule, const HouseholdProfile& household) const;

private:
    int maxLoadWatts_;
};

}  // namespace voltguard
