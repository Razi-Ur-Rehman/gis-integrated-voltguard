#pragma once
/**
 * @file ConflictResolver.h
 * @brief Second pass of the scheduler: tries to place each unscheduled task by
 *        moving one already-placed task to another feasible slot (D.4).
 *
 * A move is accepted only if both tasks end up scheduled and every hard
 * constraint still holds, so the repair can never reduce the number of
 * scheduled tasks or unschedule a higher-priority task.
 */

#include <string>
#include <vector>

#include "voltguard/models/HouseholdProfile.h"
#include "voltguard/models/RiskProfile.h"
#include "voltguard/models/Schedule.h"
#include "voltguard/scheduling/ConstraintChecker.h"

namespace voltguard {

class ScheduleStrategy;

class ConflictResolver {
public:
    /// Returns a log line for each successful repair.
    std::vector<std::string> resolve(Schedule& schedule, const HouseholdProfile& household, const RiskProfile& risk,
                                     const ScheduleStrategy& strategy, const ConstraintChecker& checker) const;
};

}  // namespace voltguard
