/**
 * @file Strategies.cpp
 * @brief Ordering and scoring rules of the concrete strategies, plus StrategyFactory.
 */

#include "voltguard/scheduling/Strategies.h"

#include <algorithm>
#include <cmath>

#include "voltguard/core/Exceptions.h"
#include "voltguard/core/StringUtils.h"

namespace voltguard {

// =================================================================== Priority-First
CandidateScore PriorityFirstStrategy::scoreCandidate(const Appliance& appliance, const TimeSlot& block,
                                                     const Schedule& /*schedule*/, const RiskProfile& risk) const {
    return {static_cast<double>(riskTier(block, risk)), appliance.placementPenalty(block, risk),
            static_cast<double>(block.start())};
}

// =================================================================== Peak-Load-Balancing
std::vector<const Appliance*> PeakLoadBalancingStrategy::orderAppliances(const HouseholdProfile& household) const {
    auto list = household.appliances();
    // Largest loads first (they are the hardest to fit), ties broken by priority.
    std::stable_sort(list.begin(), list.end(), [](const Appliance* a, const Appliance* b) {
        if (a->powerWatts() != b->powerWatts()) {
            return a->powerWatts() > b->powerWatts();
        }
        return *a < *b;
    });
    return list;
}

CandidateScore PeakLoadBalancingStrategy::scoreCandidate(const Appliance& appliance, const TimeSlot& block,
                                                         const Schedule& schedule, const RiskProfile& risk) const {
    const double peakInBlock = schedule.peakLoad(block) + appliance.powerWatts();
    double loadSum = 0.0;
    for (int t = block.start(); t < block.end(); ++t) {
        loadSum += schedule.loadAt(t);
    }
    const double avgLoad = loadSum / block.length();
    return {static_cast<double>(riskTier(block, risk)), peakInBlock, appliance.placementPenalty(block, risk), avgLoad,
            static_cast<double>(block.start())};
}

// =================================================================== Minimize-Disruption
std::vector<const Appliance*> MinimizeDisruptionStrategy::orderAppliances(const HouseholdProfile& household) const {
    auto list = household.appliances();
    // Priority first; inside a priority level the most interruption-sensitive loads choose first.
    std::stable_sort(list.begin(), list.end(), [](const Appliance* a, const Appliance* b) {
        if (a->priority() != b->priority()) {
            return a->priority() < b->priority();
        }
        if (a->riskSensitivity() != b->riskSensitivity()) {
            return a->riskSensitivity() > b->riskSensitivity();
        }
        return *a < *b;
    });
    return list;
}

CandidateScore MinimizeDisruptionStrategy::scoreCandidate(const Appliance& appliance, const TimeSlot& block,
                                                          const Schedule& /*schedule*/, const RiskProfile& risk) const {
    // Round exposure so floating-point noise does not hide the start-time tie-breaker.
    const double exposure = std::round(weightedExposure(appliance, block, risk) * 1e6) / 1e6;
    return {static_cast<double>(riskTier(block, risk)), exposure, appliance.placementPenalty(block, risk),
            static_cast<double>(block.start())};
}

// =================================================================== StrategyFactory
std::unique_ptr<ScheduleStrategy> StrategyFactory::create(StrategyKind kind) {
    switch (kind) {
        case StrategyKind::PriorityFirst:
            return std::make_unique<PriorityFirstStrategy>();
        case StrategyKind::PeakLoadBalancing:
            return std::make_unique<PeakLoadBalancingStrategy>();
        case StrategyKind::MinimizeDisruption:
        default:
            return std::make_unique<MinimizeDisruptionStrategy>();
    }
}

StrategyKind StrategyFactory::parseKind(const std::string& text) {
    const std::string key = str::toLower(str::trim(text));
    if (key == "priority" || key == "priority-first" || key == "1") {
        return StrategyKind::PriorityFirst;
    }
    if (key == "peak" || key == "peak-load" || key == "peak-load-balancing" || key == "balance" || key == "2") {
        return StrategyKind::PeakLoadBalancing;
    }
    if (key == "disruption" || key == "minimize-disruption" || key == "min-disruption" || key == "3") {
        return StrategyKind::MinimizeDisruption;
    }
    throw ConfigurationException("Unknown scheduling strategy '" + text + "' (use priority, peak or disruption)");
}

}  // namespace voltguard
