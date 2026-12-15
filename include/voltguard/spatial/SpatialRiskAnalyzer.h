#pragma once
/**
 * @file SpatialRiskAnalyzer.h
 * @brief Connects the GIS-preprocessed data with the prediction models (proposal D.10).
 *
 * Responsibilities:
 *  - retrieve the profile of the selected geographical zone;
 *  - filter the historical outage records by zoneId;
 *  - provide the zone-specific records to the prediction models.
 *
 * It works only on the zone list and records imported from CSV; no geometry
 * or shapefile processing happens here (that is done in QGIS).
 */

#include <string>
#include <vector>

#include "voltguard/models/OutageRecord.h"
#include "voltguard/models/RiskProfile.h"
#include "voltguard/models/ZoneProfile.h"

namespace voltguard {

class PredictionModel;

/// Per-zone descriptive statistics (used for the zone summary screen and to
/// cross-check the QGIS thematic map).
struct ZoneSummary {
    std::string zoneId;
    std::string zoneName;
    int recordCount = 0;      ///< Outage records (excluding no-outage markers).
    int observedDays = 0;     ///< Days with at least one valid record.
    double avgOutageHoursPerDay = 0.0;
    int busiestHour = -1;     ///< Hour of day with most outage intervals, -1 when none.
};

class SpatialRiskAnalyzer {
public:
    SpatialRiskAnalyzer() = default;
    SpatialRiskAnalyzer(std::vector<ZoneProfile> zones, std::vector<OutageRecord> records);

    const std::vector<ZoneProfile>& zones() const noexcept { return zones_; }
    std::size_t totalRecordCount() const noexcept { return records_.size(); }

    bool hasZone(const std::string& zoneId) const;

    /// Throws ZoneNotFoundException if the zone is not in ZoneProfiles.csv.
    const ZoneProfile& zone(const std::string& zoneId) const;

    /// Records whose zoneId equals the selected zone. Throws ZoneNotFoundException.
    std::vector<OutageRecord> recordsForZone(const std::string& zoneId) const;

    /// Number of distinct observed days for the zone.
    int observedDays(const std::string& zoneId) const;

    /// Statistics for every zone, in ZoneProfiles.csv order.
    std::vector<ZoneSummary> summaries() const;
    ZoneSummary summary(const std::string& zoneId) const;

    /**
     * Retrieves the zone, filters its records and runs the model on them.
     * @throws ZoneNotFoundException, InsufficientDataException (historical models
     *         when the zone has no records).
     */
    RiskProfile predictForZone(const std::string& zoneId, const PredictionModel& model) const;

private:
    std::vector<ZoneProfile> zones_;
    std::vector<OutageRecord> records_;
};

}  // namespace voltguard
