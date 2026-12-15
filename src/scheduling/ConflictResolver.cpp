#include "voltguard/scheduling/ConflictResolver.h"

#include <algorithm>

#include "voltguard/scheduling/ScheduleStrategy.h"

namespace voltguard {

std::vector<std::string> ConflictResolver::resolve(Schedule& schedule, const HouseholdProfile& household,
                                                   const RiskProfile& risk, const ScheduleStrategy& strategy,
                                                   const ConstraintChecker& checker) const {
    std::vector<std::string> log;

    // Unscheduled tasks, most important first.
    std::vector<const Appliance*> pending;
    for (const auto& b : schedule.blocks()) {
        if (!b.isScheduled()) {
            if (const Appliance* a = household.findAppliance(b.applianceId)) {
                pending.push_back(a);
            }
        }
    }
    std::stable_sort(pending.begin(), pending.end(), [](const Appliance* a, const Appliance* b) { return *a < *b; });

    for (const Appliance* target : pending) {
        // Placed tasks, least important first: they are the first candidates to move.
        std::vector<const Appliance*> placed;
        for (const auto& b : schedule.blocks()) {
            if (b.isScheduled()) {
                if (const Appliance* a = household.findAppliance(b.applianceId)) {
                    placed.push_back(a);
                }
            }
        }
        std::stable_sort(placed.begin(), placed.end(), [](const Appliance* a, const Appliance* b) { return *b < *a; });

        for (const Appliance* mover : placed) {
            Schedule trial = schedule;
            trial.removeBlock(mover->id());
            trial.removeBlock(target->id());

            const auto targetSlot = strategy.bestPlacement(*target, trial, risk, checker);
            if (!targetSlot) {
                continue;
            }
            ScheduleBlock targetBlock = strategy.makeScheduledBlock(*target, *targetSlot, trial, risk);
            trial.addBlock(targetBlock);

            const auto moverSlot = strategy.bestPlacement(*mover, trial, risk, checker);
            if (!moverSlot) {
                continue;
            }
            ScheduleBlock moverBlock = strategy.makeScheduledBlock(*mover, *moverSlot, trial, risk);
            moverBlock.explanation += "; moved by conflict resolution";
            targetBlock.explanation += "; placed after moving " + mover->name();
            trial.replaceBlock(targetBlock);
            trial.addBlock(moverBlock);

            if (checker.audit(trial, household).empty()) {
                schedule = trial;
                log.push_back("Placed " + target->name() + " by moving " + mover->name() + " to " +
                              moverSlot->toString());
                break;
            }
        }
    }
    return log;
}

}  // namespace voltguard
