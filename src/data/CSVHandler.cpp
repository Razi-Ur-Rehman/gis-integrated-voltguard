#include "voltguard/data/CSVHandler.h"

#include <set>

#include "voltguard/core/Exceptions.h"
#include "voltguard/core/StringUtils.h"
#include "voltguard/data/CsvTable.h"
#include "voltguard/data/DataValidator.h"

namespace voltguard {

CSVHandler::CSVHandler(std::string dataDirectory) : dataDirectory_(std::move(dataDirectory)) {
    while (dataDirectory_.size() > 1 && (dataDirectory_.back() == '/' || dataDirectory_.back() == '\\')) {
        dataDirectory_.pop_back();
    }
}

std::string CSVHandler::pathOf(const std::string& fileName) const {
    return dataDirectory_.empty() ? fileName : dataDirectory_ + "/" + fileName;
}

std::vector<ZoneProfile> CSVHandler::loadZoneProfiles(ValidationReport& report) const {
    const CsvTable table = CsvTable::readFile(pathOf(kZoneProfilesFile));
    table.requireColumns({"ZoneId", "ZoneName"});
    DataValidator validator(report);
    std::set<std::string> seen;
    std::vector<ZoneProfile> zones;
    for (const auto& row : table.rows()) {
        if (auto zone = validator.zoneFromRow(table, row, seen)) {
            zones.push_back(*zone);
        }
    }
    if (zones.empty()) {
        report.addError(kZoneProfilesFile, 0, "no valid geographical zones were found");
    }
    return zones;
}

std::vector<OutageRecord> CSVHandler::loadOutageRecords(const std::vector<ZoneProfile>& zones,
                                                        ValidationReport& report) const {
    const CsvTable table = CsvTable::readFile(pathOf(kOutagesFile));
    table.requireColumns({"Date", "StartTime", "EndTime", "ZoneId"});
    std::set<std::string> zoneIds;
    for (const auto& z : zones) {
        zoneIds.insert(z.zoneId());
    }
    DataValidator validator(report);
    std::vector<OutageRecord> records;
    for (const auto& row : table.rows()) {
        if (auto record = validator.outageFromRow(table, row, zoneIds)) {
            records.push_back(*record);
        }
    }
    // Every zone should have records, otherwise the historical models cannot be used for it.
    for (const auto& z : zones) {
        bool any = false;
        for (const auto& r : records) {
            if (r.zoneId() == z.zoneId()) {
                any = true;
                break;
            }
        }
        if (!any) {
            report.addWarning(kOutagesFile, 0,
                              z.displayName() + " has no valid outage records (only the Fixed Feeder model will work)");
        }
    }
    return records;
}

std::vector<std::unique_ptr<Appliance>> CSVHandler::loadAppliances(ValidationReport& report) const {
    const CsvTable table = CsvTable::readFile(pathOf(kAppliancesFile));
    table.requireColumns(
        {"Id", "Name", "Category", "PowerWatts", "DurationMinutes", "Priority", "EarliestStart", "LatestEnd"});
    DataValidator validator(report);
    std::set<std::string> seen;
    std::vector<std::unique_ptr<Appliance>> appliances;
    for (const auto& row : table.rows()) {
        if (auto a = validator.applianceFromRow(table, row, seen)) {
            appliances.push_back(std::move(a));
        }
    }
    if (appliances.empty()) {
        report.addError(kAppliancesFile, 0, "no valid appliances were found");
    }
    return appliances;
}

DataSet CSVHandler::loadAll() const {
    DataSet data;
    try {
        data.zones = loadZoneProfiles(data.report);
    } catch (const VoltGuardException& e) {
        data.report.addError(kZoneProfilesFile, 0, e.what());
    }
    try {
        data.outages = loadOutageRecords(data.zones, data.report);
    } catch (const VoltGuardException& e) {
        data.report.addError(kOutagesFile, 0, e.what());
    }
    try {
        data.appliances = loadAppliances(data.report);
    } catch (const VoltGuardException& e) {
        data.report.addError(kAppliancesFile, 0, e.what());
    }
    return data;
}

std::vector<std::string> CSVHandler::scheduleHeader() {
    return {"ZoneId",    "PredictionModel", "Strategy",   "ApplianceId",  "Appliance",  "Category",
            "PowerWatts", "Priority",       "StartTime",  "EndTime",      "Status",     "PeakRiskPercent",
            "RiskExposureHours", "Explanation"};
}

std::string CSVHandler::saveSchedule(const Schedule& schedule, const std::string& fileName) const {
    std::vector<std::vector<std::string>> rows;
    for (const auto& b : schedule.chronological()) {
        rows.push_back({schedule.zoneId(), schedule.modelName(), schedule.strategyName(), b.applianceId,
                        b.applianceName, b.categoryLabel, std::to_string(b.powerWatts), std::to_string(b.priority),
                        b.slot ? TimeSlot::slotToClock(b.slot->start()) : "",
                        b.slot ? TimeSlot::slotToClock(b.slot->end()) : "", statusName(b.status),
                        str::fixed(b.peakRisk, 1), str::fixed(b.riskExposure, 3), b.explanation});
    }
    const std::string path = pathOf(fileName);
    CsvTable::writeFile(path, scheduleHeader(), rows);
    return path;
}

}  // namespace voltguard
