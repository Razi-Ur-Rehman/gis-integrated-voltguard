#pragma once
/**
 * @file ShiftableAppliance.h
 * @brief Loads with a fixed run time that can move inside a wide range
 *        (washing machine, water pump). An interrupted cycle usually has to be
 *        restarted, so outage exposure is weighted more heavily.
 */

#include "voltguard/models/Appliance.h"

namespace voltguard {

class ShiftableAppliance final : public Appliance {
public:
    using Appliance::Appliance;

    ApplianceCategory category() const noexcept override { return ApplianceCategory::Shiftable; }
    std::string categoryLabel() const override { return "Shiftable"; }
    double riskSensitivity() const noexcept override { return 1.5; }
    std::string placementNote(const TimeSlot& block, const RiskProfile& risk) const override;
    std::unique_ptr<Appliance> clone() const override { return std::make_unique<ShiftableAppliance>(*this); }
};

}  // namespace voltguard
