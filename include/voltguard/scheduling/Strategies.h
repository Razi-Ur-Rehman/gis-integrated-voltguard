#pragma once
/**
 * @file Strategies.h
 * @brief The three concrete scheduling strategies of proposal section D.3.
 *
 * | Strategy            | Placement order               | Score after the shared risk tier              |
 * |---------------------|-------------------------------|-----------------------------------------------|
 * | Priority-First      | priority, then wattage        | category penalty, earliest start              |
 * | Peak-Load-Balancing | wattage (largest first)       | peak load in block, category penalty, average |
 * |                     |                               | load in block, earliest start                 |
 * | Minimize-Disruption | priority, then sensitivity    | weighted outage exposure, category penalty,   |
 * |                     |                               | earliest start                                |
 *
 * The category penalty is 0 for Shiftable and Time-Bound loads; for UPS units it
 * is the gap (hours) between the end of charging and the next predicted outage.
 */

#include "voltguard/scheduling/ScheduleStrategy.h"

namespace voltguard {

class PriorityFirstStrategy final : public ScheduleStrategy {
public:
    StrategyKind kind() const noexcept override { return StrategyKind::PriorityFirst; }
    std::string name() const override { return "Priority-First"; }
    std::string description() const override {
        return "Places higher-priority appliances first, each in its earliest valid slot";
    }

protected:
    CandidateScore scoreCandidate(const Appliance& appliance, const TimeSlot& block, const Schedule& schedule,
                                  const RiskProfile& risk) const override;
    std::string selectionReason() const override { return "Placed in priority order at the earliest suitable slot"; }
};

class PeakLoadBalancingStrategy final : public ScheduleStrategy {
public:
    StrategyKind kind() const noexcept override { return StrategyKind::PeakLoadBalancing; }
    std::string name() const override { return "Peak-Load-Balancing"; }
    std::string description() const override {
        return "Spreads appliances across the day to keep the peak simultaneous load low";
    }

protected:
    std::vector<const Appliance*> orderAppliances(const HouseholdProfile& household) const override;
    CandidateScore scoreCandidate(const Appliance& appliance, const TimeSlot& block, const Schedule& schedule,
                                  const RiskProfile& risk) const override;
    std::string selectionReason() const override { return "Lowest resulting peak load"; }
};

class MinimizeDisruptionStrategy final : public ScheduleStrategy {
public:
    StrategyKind kind() const noexcept override { return StrategyKind::MinimizeDisruption; }
    std::string name() const override { return "Minimize-Disruption"; }
    std::string description() const override {
        return "Chooses the placement with the least risk-weighted outage exposure";
    }

protected:
    std::vector<const Appliance*> orderAppliances(const HouseholdProfile& household) const override;
    CandidateScore scoreCandidate(const Appliance& appliance, const TimeSlot& block, const Schedule& schedule,
                                  const RiskProfile& risk) const override;
    std::string selectionReason() const override { return "Least outage-risk exposure"; }
};

class StrategyFactory {
public:
    static std::unique_ptr<ScheduleStrategy> create(StrategyKind kind);
    /// Accepts "priority", "peak", "disruption" (and the full names). Throws ConfigurationException.
    static StrategyKind parseKind(const std::string& text);
    static std::vector<StrategyKind> allKinds() {
        return {StrategyKind::PriorityFirst, StrategyKind::PeakLoadBalancing, StrategyKind::MinimizeDisruption};
    }
};

}  // namespace voltguard
