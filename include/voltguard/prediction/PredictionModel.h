#pragma once
/**
 * @file PredictionModel.h
 * @brief Common interface of the interchangeable outage-prediction models (proposal D.1).
 *
 * predict() is a non-virtual template method: it checks the input (records must
 * belong to the selected zone) and then calls the model-specific doPredict().
 * The rest of the workflow only sees PredictionModel, so a model can be swapped
 * at runtime without touching the schedulers.
 */

#include <array>
#include <bitset>
#include <map>
#include <string>
#include <vector>

#include "voltguard/core/Date.h"
#include "voltguard/core/TimeSlot.h"
#include "voltguard/models/OutageRecord.h"
#include "voltguard/models/RiskProfile.h"
#include "voltguard/models/ZoneProfile.h"

namespace voltguard {

enum class ModelKind { FixedFeeder, HistoricalFrequency, WeightedAdaptive };

class PredictionModel {
public:
    virtual ~PredictionModel() = default;

    virtual ModelKind kind() const noexcept = 0;
    virtual std::string name() const = 0;
    virtual std::string description() const = 0;
    /// True when the model reads the zone's historical records.
    virtual bool usesHistoricalRecords() const noexcept = 0;

    /**
     * Estimates the outage risk of every 15-minute interval of the next day.
     * @param zone        The household's selected zone.
     * @param zoneRecords Records already filtered to `zone` by SpatialRiskAnalyzer.
     * @throws ValidationException if a record belongs to another zone.
     * @throws InsufficientDataException if a historical model has no valid days.
     */
    RiskProfile predict(const ZoneProfile& zone, const std::vector<OutageRecord>& zoneRecords) const;

protected:
    PredictionModel() = default;

    /// Outage occupancy of one observed day: bit t is set if interval t had an outage.
    using DayOccupancy = std::bitset<kSlotsPerDay>;

    /// Groups records by date. Every date that has at least one record (including a
    /// no-outage marker) is an observed day; dates with no record are absent (missing).
    static std::map<Date, DayOccupancy> buildDailyOccupancy(const std::vector<OutageRecord>& records);

    virtual RiskProfile doPredict(const ZoneProfile& zone, const std::vector<OutageRecord>& zoneRecords) const = 0;
};

}  // namespace voltguard
