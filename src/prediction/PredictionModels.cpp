/**
 * @file PredictionModels.cpp
 * @brief Base template method and the three concrete prediction models.
 */

#include <algorithm>

#include "voltguard/core/Exceptions.h"
#include "voltguard/core/StringUtils.h"
#include "voltguard/prediction/FixedFeederModel.h"
#include "voltguard/prediction/HistoricalFrequencyModel.h"
#include "voltguard/prediction/PredictionModelFactory.h"
#include "voltguard/prediction/WeightedAdaptiveModel.h"

namespace voltguard {

// =================================================================== PredictionModel
RiskProfile PredictionModel::predict(const ZoneProfile& zone, const std::vector<OutageRecord>& zoneRecords) const {
    for (const auto& r : zoneRecords) {
        if (r.zoneId() != zone.zoneId()) {
            throw ValidationException("Outage record of zone '" + r.zoneId() + "' passed to a prediction for zone '" +
                                      zone.zoneId() + "'");
        }
    }
    return doPredict(zone, zoneRecords);
}

std::map<Date, PredictionModel::DayOccupancy> PredictionModel::buildDailyOccupancy(
    const std::vector<OutageRecord>& records) {
    std::map<Date, DayOccupancy> days;
    for (const auto& r : records) {
        DayOccupancy& day = days[r.date()];  // creates the observed day if needed
        if (r.isNoOutageDay()) {
            continue;
        }
        for (int t = r.startSlot(); t < r.endSlot(); ++t) {
            day.set(static_cast<std::size_t>(t));
        }
    }
    return days;
}

// =================================================================== FixedFeederModel
std::string FixedFeederModel::description() const { return "Recurring feeder pattern: " + pattern_.toString(); }

RiskProfile FixedFeederModel::doPredict(const ZoneProfile& zone, const std::vector<OutageRecord>& /*records*/) const {
    RiskProfile profile(name(), zone.zoneId());
    for (const TimeSlot& interval : pattern_.intervals()) {
        for (int t = interval.start(); t < interval.end(); ++t) {
            profile.setRisk(t, 100.0);
        }
    }
    profile.setDaysAnalysed(0);
    profile.setNote("Based on the supplied feeder pattern, not on historical records");
    return profile;
}

// =================================================================== HistoricalFrequencyModel
RiskProfile HistoricalFrequencyModel::doPredict(const ZoneProfile& zone,
                                                const std::vector<OutageRecord>& zoneRecords) const {
    const auto days = buildDailyOccupancy(zoneRecords);
    if (days.empty()) {
        throw InsufficientDataException("No valid outage records for " + zone.displayName() +
                                        "; the Historical Frequency model cannot be used");
    }
    std::array<int, kSlotsPerDay> outageDays{};
    for (const auto& entry : days) {
        for (int t = 0; t < kSlotsPerDay; ++t) {
            if (entry.second.test(static_cast<std::size_t>(t))) {
                ++outageDays[static_cast<std::size_t>(t)];
            }
        }
    }
    RiskProfile profile(name(), zone.zoneId());
    const double n = static_cast<double>(days.size());
    for (int t = 0; t < kSlotsPerDay; ++t) {
        profile.setRisk(t, outageDays[static_cast<std::size_t>(t)] / n * 100.0);
    }
    profile.setDaysAnalysed(static_cast<int>(days.size()));
    profile.setNote(std::to_string(days.size()) + " observed days from " + days.begin()->first.toString() + " to " +
                    days.rbegin()->first.toString());
    return profile;
}

// =================================================================== WeightedAdaptiveModel
RiskProfile WeightedAdaptiveModel::doPredict(const ZoneProfile& zone,
                                             const std::vector<OutageRecord>& zoneRecords) const {
    const auto days = buildDailyOccupancy(zoneRecords);
    if (days.empty()) {
        throw InsufficientDataException("No valid outage records for " + zone.displayName() +
                                        "; the Seven-Day Weighted Adaptive model cannot be used");
    }
    const Date latest = days.rbegin()->first;
    std::array<double, kSlotsPerDay> weighted{};
    double weightSum = 0.0;
    int used = 0;
    for (const auto& entry : days) {
        const long age = latest - entry.first;  // 0 = newest day
        if (age < 0 || age >= kWindowDays) {
            continue;
        }
        const double w = static_cast<double>(kWindowDays - age);  // 7 (newest) ... 1 (oldest)
        weightSum += w;
        ++used;
        for (int t = 0; t < kSlotsPerDay; ++t) {
            if (entry.second.test(static_cast<std::size_t>(t))) {
                weighted[static_cast<std::size_t>(t)] += w;
            }
        }
    }
    RiskProfile profile(name(), zone.zoneId());
    for (int t = 0; t < kSlotsPerDay; ++t) {
        profile.setRisk(t, weighted[static_cast<std::size_t>(t)] / weightSum * 100.0);
    }
    profile.setDaysAnalysed(used);
    const int missing = kWindowDays - used;
    std::string note = std::to_string(used) + " of the last " + std::to_string(kWindowDays) + " days ending " +
                       latest.toString() + " have records";
    if (missing > 0) {
        note += " (" + std::to_string(missing) + " missing day(s) excluded)";
    }
    profile.setNote(note);
    return profile;
}

// =================================================================== PredictionModelFactory
std::unique_ptr<PredictionModel> PredictionModelFactory::create(ModelKind kind, const FeederPattern& feederPattern) {
    switch (kind) {
        case ModelKind::FixedFeeder:
            return std::make_unique<FixedFeederModel>(feederPattern);
        case ModelKind::HistoricalFrequency:
            return std::make_unique<HistoricalFrequencyModel>();
        case ModelKind::WeightedAdaptive:
        default:
            return std::make_unique<WeightedAdaptiveModel>();
    }
}

ModelKind PredictionModelFactory::parseKind(const std::string& text) {
    const std::string key = str::toLower(str::trim(text));
    if (key == "fixed" || key == "feeder" || key == "fixed-feeder" || key == "1") {
        return ModelKind::FixedFeeder;
    }
    if (key == "historical" || key == "frequency" || key == "historical-frequency" || key == "2") {
        return ModelKind::HistoricalFrequency;
    }
    if (key == "weighted" || key == "adaptive" || key == "weighted-adaptive" || key == "3") {
        return ModelKind::WeightedAdaptive;
    }
    throw ConfigurationException("Unknown prediction model '" + text + "' (use fixed, historical or weighted)");
}

std::string PredictionModelFactory::displayName(ModelKind kind) {
    switch (kind) {
        case ModelKind::FixedFeeder:
            return "Fixed Feeder Schedule";
        case ModelKind::HistoricalFrequency:
            return "Historical Frequency";
        case ModelKind::WeightedAdaptive:
        default:
            return "Seven-Day Weighted Adaptive";
    }
}

}  // namespace voltguard
