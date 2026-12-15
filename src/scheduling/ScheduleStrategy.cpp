#include "voltguard/scheduling/ScheduleStrategy.h"

#include <algorithm>

#include "voltguard/core/StringUtils.h"
#include "voltguard/scheduling/ConflictResolver.h"

namespace voltguard {

Schedule ScheduleStrategy::generate(const HouseholdProfile& household, const RiskProfile& risk) const {
    Schedule schedule(risk.zoneId(), risk.modelName(), name(), household.maxLoadWatts());
    const ConstraintChecker checker(household.maxLoadWatts());

    // Steps 1-5: greedy placement in the strategy's order.
    for (const Appliance* appliance : orderAppliances(household)) {
        const auto best = bestPlacement(*appliance, schedule, risk, checker);
        if (best) {
            schedule.addBlock(makeScheduledBlock(*appliance, *best, schedule, risk));
        } else {
            schedule.addBlock(makeUnscheduledBlock(*appliance, checker.diagnoseUnschedulable(*appliance, schedule)));
        }
    }

    // Step 6: conflict-resolution pass for anything left unscheduled.
    if (schedule.unscheduledCount() > 0) {
        ConflictResolver().resolve(schedule, household, risk, *this, checker);
    }
    return schedule;
}

std::optional<TimeSlot> ScheduleStrategy::bestPlacement(const Appliance& appliance, const Schedule& schedule,
                                                        const RiskProfile& risk,
                                                        const ConstraintChecker& checker) const {
    std::optional<TimeSlot> best;
    CandidateScore bestScore;
    for (const TimeSlot& block : appliance.candidateBlocks()) {
        if (!checker.isFeasible(appliance, block, schedule)) {
            continue;  // hard constraint violated: never placed
        }
        CandidateScore score = scoreCandidate(appliance, block, schedule, risk);
        if (!best || score < bestScore) {  // std::vector compares lexicographically
            best = block;
            bestScore = std::move(score);
        }
    }
    return best;
}

ScheduleBlock ScheduleStrategy::makeScheduledBlock(const Appliance& appliance, const TimeSlot& slot,
                                                   const Schedule& schedule, const RiskProfile& risk) const {
    ScheduleBlock block;
    block.applianceId = appliance.id();
    block.applianceName = appliance.name();
    block.categoryLabel = appliance.categoryLabel();
    block.powerWatts = appliance.powerWatts();
    block.priority = appliance.priority();
    block.slot = slot;
    block.peakRisk = risk.maxRisk(slot);
    block.riskExposure = appliance.isGridDependent() ? risk.exposure(slot) : 0.0;
    block.status = riskTier(slot, risk) > 0 ? ScheduleStatus::ScheduledWithRisk : ScheduleStatus::Scheduled;

    const int peakAfter = schedule.peakLoad(slot) + appliance.powerWatts();
    block.explanation = selectionReason() + "; " + appliance.placementNote(slot, risk) + "; peak load " +
                        std::to_string(peakAfter) + "/" + std::to_string(schedule.maxLoadWatts()) + " W";
    if (block.status == ScheduleStatus::ScheduledWithRisk) {
        block.explanation += "; WARNING: up to " + str::fixed(block.peakRisk, 0) +
                             "% outage risk, no lower-risk feasible slot";
    }
    return block;
}

ScheduleBlock ScheduleStrategy::makeUnscheduledBlock(const Appliance& appliance, const std::string& reason) {
    ScheduleBlock block;
    block.applianceId = appliance.id();
    block.applianceName = appliance.name();
    block.categoryLabel = appliance.categoryLabel();
    block.powerWatts = appliance.powerWatts();
    block.priority = appliance.priority();
    block.status = ScheduleStatus::Unscheduled;
    block.explanation = reason;
    return block;
}

int ScheduleStrategy::riskTier(const TimeSlot& block, const RiskProfile& risk) {
    const double peak = risk.maxRisk(block);
    if (peak >= kHighRiskThreshold) {
        return 2;
    }
    if (peak >= kModerateRiskThreshold) {
        return 1;
    }
    return 0;
}

double ScheduleStrategy::weightedExposure(const Appliance& appliance, const TimeSlot& block, const RiskProfile& risk) {
    if (!appliance.isGridDependent()) {
        return 0.0;
    }
    return risk.exposure(block) * appliance.riskSensitivity();
}

std::vector<const Appliance*> ScheduleStrategy::orderAppliances(const HouseholdProfile& household) const {
    auto list = household.appliances();
    std::stable_sort(list.begin(), list.end(), [](const Appliance* a, const Appliance* b) { return *a < *b; });
    return list;
}

}  // namespace voltguard
