#pragma once
/**
 * @file FixedFeederModel.h
 * @brief Applies a known recurring feeder pattern. Intervals covered by the
 *        pattern receive 100% risk; all other intervals receive 0%.
 */

#include "voltguard/models/FeederPattern.h"
#include "voltguard/prediction/PredictionModel.h"

namespace voltguard {

class FixedFeederModel final : public PredictionModel {
public:
    explicit FixedFeederModel(FeederPattern pattern) : pattern_(std::move(pattern)) {}

    ModelKind kind() const noexcept override { return ModelKind::FixedFeeder; }
    std::string name() const override { return "Fixed Feeder Schedule"; }
    std::string description() const override;
    bool usesHistoricalRecords() const noexcept override { return false; }

    const FeederPattern& pattern() const noexcept { return pattern_; }

protected:
    RiskProfile doPredict(const ZoneProfile& zone, const std::vector<OutageRecord>& zoneRecords) const override;

private:
    FeederPattern pattern_;
};

}  // namespace voltguard
