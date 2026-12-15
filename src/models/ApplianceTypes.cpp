/**
 * @file ApplianceTypes.cpp
 * @brief Overridden behaviour of the three appliance categories.
 */

#include "voltguard/models/ShiftableAppliance.h"
#include "voltguard/models/TimeBoundAppliance.h"
#include "voltguard/models/UPSUnit.h"

namespace voltguard {

namespace {
bool touchesRisk(const TimeSlot& block, const RiskProfile& risk) {
    return risk.slotsAtOrAbove(block, kModerateRiskThreshold) > 0;
}
}  // namespace

// ---------------------------------------------------------------- ShiftableAppliance
std::string ShiftableAppliance::placementNote(const TimeSlot& block, const RiskProfile& risk) const {
    if (touchesRisk(block, risk)) {
        return "Continuous cycle overlaps a predicted outage-risk interval (no safer feasible slot)";
    }
    return "Continuous cycle placed in a safe grid window";
}

// ---------------------------------------------------------------- TimeBoundAppliance
std::string TimeBoundAppliance::placementNote(const TimeSlot& block, const RiskProfile& risk) const {
    const std::string base = "Kept inside the required window " + window().toString();
    if (touchesRisk(block, risk)) {
        return base + "; window overlaps predicted outage risk";
    }
    return base;
}

// ---------------------------------------------------------------- UPSUnit
double UPSUnit::placementPenalty(const TimeSlot& block, const RiskProfile& risk) const {
    const int next = risk.nextWindowStart(block.end(), kHighRiskThreshold);
    const int nextAny = next >= 0 ? next : risk.nextWindowStart(block.end(), kModerateRiskThreshold);
    if (nextAny < 0) {
        return kNoLaterOutagePenaltyHours;
    }
    return (nextAny - block.end()) * kMinutesPerSlot / 60.0;
}

std::string UPSUnit::placementNote(const TimeSlot& block, const RiskProfile& risk) const {
    if (touchesRisk(block, risk)) {
        return "Charging overlaps predicted outage risk (no safer feasible slot)";
    }
    const int nextHigh = risk.nextWindowStart(block.end(), kHighRiskThreshold);
    if (nextHigh >= 0) {
        return "Charged on grid power before the high-risk outage interval at " + TimeSlot::slotToClock(nextHigh);
    }
    const int nextModerate = risk.nextWindowStart(block.end(), kModerateRiskThreshold);
    if (nextModerate >= 0) {
        return "Charged on grid power before the moderate-risk outage interval at " +
               TimeSlot::slotToClock(nextModerate);
    }
    return "Charged during grid availability (no later outage predicted)";
}

}  // namespace voltguard
