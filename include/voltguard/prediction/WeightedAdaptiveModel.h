#pragma once
/**
 * @file WeightedAdaptiveModel.h
 * @brief Seven-day weighted frequency:
 *        P(t) = [sum(w_i x O_i(t)) / sum(w_i)] x 100.
 *
 * The window is the seven calendar days ending on the zone's most recent
 * record. The newest day has weight 7 and the oldest weight 1. Days in the
 * window with no record are missing and are left out of both sums.
 */

#include "voltguard/prediction/PredictionModel.h"

namespace voltguard {

class WeightedAdaptiveModel final : public PredictionModel {
public:
    static constexpr int kWindowDays = 7;

    ModelKind kind() const noexcept override { return ModelKind::WeightedAdaptive; }
    std::string name() const override { return "Seven-Day Weighted Adaptive"; }
    std::string description() const override {
        return "Last seven days of the selected zone, newest day weighted 7, oldest 1";
    }
    bool usesHistoricalRecords() const noexcept override { return true; }

protected:
    RiskProfile doPredict(const ZoneProfile& zone, const std::vector<OutageRecord>& zoneRecords) const override;
};

}  // namespace voltguard
