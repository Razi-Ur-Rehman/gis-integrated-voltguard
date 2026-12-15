#pragma once
/**
 * @file ScheduleStrategy.h
 * @brief Abstract base of the interchangeable scheduling strategies (Strategy pattern, D.3).
 *
 * generate() is a Template Method shared by every strategy:
 *   1. order the appliances           -> virtual orderAppliances()
 *   2. list each appliance's blocks   -> Appliance::candidateBlocks()
 *   3. drop blocks that break a hard constraint (ConstraintChecker)
 *   4. rank the remaining blocks      -> virtual scoreCandidate()
 *   5. keep the best block, or record the appliance as unscheduled with a reason
 *   6. try to place unscheduled tasks by moving one placed task (ConflictResolver)
 *
 * Scores are compared lexicographically (first key, then second, ...); lower is better.
 * Every strategy starts its key with the shared risk tier so that predicted outage
 * intervals are avoided whenever a feasible alternative exists (soft constraint).
 */

#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "voltguard/models/Appliance.h"
#include "voltguard/models/HouseholdProfile.h"
#include "voltguard/models/RiskProfile.h"
#include "voltguard/models/Schedule.h"
#include "voltguard/scheduling/ConstraintChecker.h"

namespace voltguard {

enum class StrategyKind { PriorityFirst, PeakLoadBalancing, MinimizeDisruption };

/// Lexicographic score; lower is better.
using CandidateScore = std::vector<double>;

class ScheduleStrategy {
public:
    virtual ~ScheduleStrategy() = default;

    virtual StrategyKind kind() const noexcept = 0;
    virtual std::string name() const = 0;
    virtual std::string description() const = 0;

    /// Builds a complete schedule for the household under the given risk estimate.
    Schedule generate(const HouseholdProfile& household, const RiskProfile& risk) const;

    /// Best feasible block for one appliance given the blocks already in `schedule`,
    /// or std::nullopt when no feasible block exists. Used by ConflictResolver.
    std::optional<TimeSlot> bestPlacement(const Appliance& appliance, const Schedule& schedule,
                                          const RiskProfile& risk, const ConstraintChecker& checker) const;

    /// Creates the ScheduleBlock (status, exposure, explanation) for a chosen placement.
    ScheduleBlock makeScheduledBlock(const Appliance& appliance, const TimeSlot& slot, const Schedule& schedule,
                                     const RiskProfile& risk) const;

    /// Creates an unscheduled ScheduleBlock with a reason.
    static ScheduleBlock makeUnscheduledBlock(const Appliance& appliance, const std::string& reason);

    /// 0 = block avoids all predicted windows, 1 = touches moderate risk only, 2 = touches high risk.
    static int riskTier(const TimeSlot& block, const RiskProfile& risk);

    /// Exposure weighted by the appliance's category sensitivity (0 for non-grid loads).
    static double weightedExposure(const Appliance& appliance, const TimeSlot& block, const RiskProfile& risk);

protected:
    ScheduleStrategy() = default;

    /// Order in which appliances are placed. Default: Appliance::operator< (priority first).
    virtual std::vector<const Appliance*> orderAppliances(const HouseholdProfile& household) const;

    /// Strategy-specific ranking of a feasible block.
    virtual CandidateScore scoreCandidate(const Appliance& appliance, const TimeSlot& block,
                                          const Schedule& schedule, const RiskProfile& risk) const = 0;

    /// Short reason describing why the strategy picked the block.
    virtual std::string selectionReason() const = 0;
};

}  // namespace voltguard
