#include "voltguard/scheduling/ConstraintChecker.h"

#include <algorithm>
#include <array>

#include "voltguard/core/Exceptions.h"

namespace voltguard {

std::string violationName(ViolationType type) {
    switch (type) {
        case ViolationType::OutsideWindow:
            return "outside permitted window";
        case ViolationType::WrongDuration:
            return "wrong duration";
        case ViolationType::WattageCeiling:
            return "household wattage ceiling exceeded";
        case ViolationType::OverlappingAssignment:
        default:
            return "overlapping assignment of the same appliance";
    }
}

bool ConstraintResult::has(ViolationType type) const noexcept {
    return std::find(violations.begin(), violations.end(), type) != violations.end();
}

ConstraintChecker::ConstraintChecker(int maxLoadWatts) : maxLoadWatts_(maxLoadWatts) {
    if (maxLoadWatts_ <= 0) {
        throw ConfigurationException("Household wattage ceiling must be positive");
    }
}

ConstraintResult ConstraintChecker::check(const Appliance& appliance, const TimeSlot& block,
                                          const Schedule& schedule) const {
    ConstraintResult result;
    if (!appliance.window().contains(block)) {
        result.violations.push_back(ViolationType::OutsideWindow);
    }
    if (block.length() != appliance.durationSlots()) {
        result.violations.push_back(ViolationType::WrongDuration);
    }
    const ScheduleBlock* existing = schedule.findBlock(appliance.id());
    if (existing != nullptr && existing->isScheduled() && existing->slot->overlaps(block)) {
        result.violations.push_back(ViolationType::OverlappingAssignment);
    }
    const int peak = schedule.peakLoad(block) + appliance.powerWatts();
    result.resultingPeakWatts = peak;
    if (peak > maxLoadWatts_) {
        result.violations.push_back(ViolationType::WattageCeiling);
    }
    return result;
}

void ConstraintChecker::enforce(const Appliance& appliance, const TimeSlot& block, const Schedule& schedule) const {
    const ConstraintResult r = check(appliance, block, schedule);
    if (r.has(ViolationType::WattageCeiling)) {
        throw WattageOverloadException("Placing " + appliance.name() + " at " + block.toString() + " gives " +
                                       std::to_string(r.resultingPeakWatts) + " W, above the " +
                                       std::to_string(maxLoadWatts_) + " W ceiling");
    }
    if (r.has(ViolationType::OutsideWindow) || r.has(ViolationType::WrongDuration)) {
        throw InvalidTimeException("Block " + block.toString() + " is not a valid placement for " + appliance.name());
    }
    if (r.has(ViolationType::OverlappingAssignment)) {
        throw ValidationException(appliance.name() + " already has an overlapping block");
    }
}

std::string ConstraintChecker::diagnoseUnschedulable(const Appliance& appliance, const Schedule& schedule) const {
    if (appliance.powerWatts() > maxLoadWatts_) {
        return "No feasible slot: " + std::to_string(appliance.powerWatts()) + " W alone exceeds the " +
               std::to_string(maxLoadWatts_) + " W household ceiling";
    }
    const auto blocks = appliance.candidateBlocks();
    if (blocks.empty()) {
        return "No feasible slot: window " + appliance.window().toString() + " cannot contain the duration";
    }
    int lowestPeak = -1;
    for (const auto& b : blocks) {
        const int peak = schedule.peakLoad(b);
        if (lowestPeak < 0 || peak < lowestPeak) {
            lowestPeak = peak;
        }
    }
    return "No feasible slot: every placement in " + appliance.window().toString() +
           " would exceed the " + std::to_string(maxLoadWatts_) + " W ceiling (least loaded option already has " +
           std::to_string(lowestPeak) + " W)";
}

std::vector<std::string> ConstraintChecker::audit(const Schedule& schedule, const HouseholdProfile& household) const {
    std::vector<std::string> problems;
    std::array<int, kSlotsPerDay> load{};
    for (const auto& b : schedule.blocks()) {
        const int sameId = static_cast<int>(std::count_if(schedule.blocks().begin(), schedule.blocks().end(),
                                                          [&](const ScheduleBlock& o) {
                                                              return o.applianceId == b.applianceId;
                                                          }));
        if (sameId > 1) {
            problems.push_back(b.applianceName + ": " + violationName(ViolationType::OverlappingAssignment));
        }
        if (!b.isScheduled()) {
            continue;
        }
        const Appliance* a = household.findAppliance(b.applianceId);
        if (a == nullptr) {
            problems.push_back(b.applianceName + ": appliance not found in household profile");
            continue;
        }
        if (!a->window().contains(*b.slot)) {
            problems.push_back(b.applianceName + ": " + violationName(ViolationType::OutsideWindow));
        }
        if (b.slot->length() != a->durationSlots()) {
            problems.push_back(b.applianceName + ": " + violationName(ViolationType::WrongDuration));
        }
        for (int t = b.slot->start(); t < b.slot->end(); ++t) {
            load[static_cast<std::size_t>(t)] += b.powerWatts;
        }
    }
    for (int t = 0; t < kSlotsPerDay; ++t) {
        if (load[static_cast<std::size_t>(t)] > maxLoadWatts_) {
            problems.push_back("Interval " + TimeSlot(t, t + 1).toString() + ": load " +
                               std::to_string(load[static_cast<std::size_t>(t)]) + " W exceeds ceiling");
        }
    }
    return problems;
}

}  // namespace voltguard
