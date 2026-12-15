#pragma once
/**
 * @file TimeBoundAppliance.h
 * @brief Loads tied to a narrow user-defined window (microwave at breakfast,
 *        electric iron before work). The scheduler must keep them inside it.
 */

#include "voltguard/models/Appliance.h"

namespace voltguard {

class TimeBoundAppliance final : public Appliance {
public:
    using Appliance::Appliance;

    ApplianceCategory category() const noexcept override { return ApplianceCategory::TimeBound; }
    std::string categoryLabel() const override { return "Time-Bound"; }
    double riskSensitivity() const noexcept override { return 1.0; }
    std::string placementNote(const TimeSlot& block, const RiskProfile& risk) const override;
    std::unique_ptr<Appliance> clone() const override { return std::make_unique<TimeBoundAppliance>(*this); }
};

}  // namespace voltguard
