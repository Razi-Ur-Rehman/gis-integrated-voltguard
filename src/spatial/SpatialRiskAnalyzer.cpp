#include "voltguard/spatial/SpatialRiskAnalyzer.h"

#include <array>
#include <set>

#include "voltguard/core/Exceptions.h"
#include "voltguard/prediction/PredictionModel.h"

namespace voltguard {

SpatialRiskAnalyzer::SpatialRiskAnalyzer(std::vector<ZoneProfile> zones, std::vector<OutageRecord> records)
    : zones_(std::move(zones)), records_(std::move(records)) {}

bool SpatialRiskAnalyzer::hasZone(const std::string& zoneId) const {
    for (const auto& z : zones_) {
        if (z.zoneId() == zoneId) {
            return true;
        }
    }
    return false;
}

const ZoneProfile& SpatialRiskAnalyzer::zone(const std::string& zoneId) const {
    for (const auto& z : zones_) {
        if (z.zoneId() == zoneId) {
            return z;
        }
    }
    throw ZoneNotFoundException(zoneId);
}

std::vector<OutageRecord> SpatialRiskAnalyzer::recordsForZone(const std::string& zoneId) const {
    zone(zoneId);  // validates existence
    std::vector<OutageRecord> filtered;
    for (const auto& r : records_) {
        if (r.zoneId() == zoneId) {
            filtered.push_back(r);
        }
    }
    return filtered;
}

int SpatialRiskAnalyzer::observedDays(const std::string& zoneId) const {
    std::set<long> days;
    for (const auto& r : recordsForZone(zoneId)) {
        days.insert(r.date().daysSinceEpoch());
    }
    return static_cast<int>(days.size());
}

ZoneSummary SpatialRiskAnalyzer::summary(const std::string& zoneId) const {
    const ZoneProfile& z = zone(zoneId);
    ZoneSummary s;
    s.zoneId = z.zoneId();
    s.zoneName = z.zoneName();
    std::set<long> days;
    std::array<int, 24> hourSlots{};
    int outageSlots = 0;
    for (const auto& r : recordsForZone(zoneId)) {
        days.insert(r.date().daysSinceEpoch());
        if (r.isNoOutageDay()) {
            continue;
        }
        ++s.recordCount;
        for (int t = r.startSlot(); t < r.endSlot(); ++t) {
            ++outageSlots;
            ++hourSlots[static_cast<std::size_t>(t / 4)];
        }
    }
    s.observedDays = static_cast<int>(days.size());
    if (s.observedDays > 0) {
        s.avgOutageHoursPerDay = outageSlots * (kMinutesPerSlot / 60.0) / s.observedDays;
    }
    int best = 0;
    for (int h = 0; h < 24; ++h) {
        if (hourSlots[static_cast<std::size_t>(h)] > best) {
            best = hourSlots[static_cast<std::size_t>(h)];
            s.busiestHour = h;
        }
    }
    return s;
}

std::vector<ZoneSummary> SpatialRiskAnalyzer::summaries() const {
    std::vector<ZoneSummary> result;
    for (const auto& z : zones_) {
        result.push_back(summary(z.zoneId()));
    }
    return result;
}

RiskProfile SpatialRiskAnalyzer::predictForZone(const std::string& zoneId, const PredictionModel& model) const {
    const ZoneProfile& z = zone(zoneId);
    const auto records = recordsForZone(zoneId);
    if (model.usesHistoricalRecords() && records.empty()) {
        throw InsufficientDataException(z.displayName() + " has no outage records in Outages.csv; choose the " +
                                        "Fixed Feeder model or add records for this zone");
    }
    return model.predict(z, records);
}

}  // namespace voltguard
