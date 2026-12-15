#pragma once
/**
 * @file HistoricalFrequencyModel.h
 * @brief P(t) = (observed days with an outage in t / days with valid records) x 100,
 *        computed over all records of the selected zone.
 */

#include "voltguard/prediction/PredictionModel.h"

namespace voltguard {

class HistoricalFrequencyModel final : public PredictionModel {
public:
    ModelKind kind() const noexcept override { return ModelKind::HistoricalFrequency; }
    std::string name() const override { return "Historical Frequency"; }
    std::string description() const override {
        return "Share of observed days with an outage in each 15-minute interval (selected zone)";
    }
    bool usesHistoricalRecords() const noexcept override { return true; }

protected:
    RiskProfile doPredict(const ZoneProfile& zone, const std::vector<OutageRecord>& zoneRecords) const override;
};

}  // namespace voltguard
