#pragma once
/**
 * @file UPSUnit.h
 * @brief Backup storage charging. Charging only helps if it happens while the
 *        grid is available, and it is most useful when it finishes shortly
 *        before the next predicted outage window.
 */

#include "voltguard/models/Appliance.h"

namespace voltguard {

class UPSUnit final : public Appliance {
public:
    using Appliance::Appliance;

    ApplianceCategory category() const noexcept override { return ApplianceCategory::Backup; }
    std::string categoryLabel() const override { return "Backup"; }
    double riskSensitivity() const noexcept override { return 1.2; }

    /// Penalty = hours between the end of charging and the next predicted outage window.
    /// When no later window exists, a fixed penalty is used so that a placement before
    /// an outage is always preferred.
    double placementPenalty(const TimeSlot& block, const RiskProfile& risk) const override;

    std::string placementNote(const TimeSlot& block, const RiskProfile& risk) const override;
    std::unique_ptr<Appliance> clone() const override { return std::make_unique<UPSUnit>(*this); }

    static constexpr double kNoLaterOutagePenaltyHours = 24.0;
};

}  // namespace voltguard
