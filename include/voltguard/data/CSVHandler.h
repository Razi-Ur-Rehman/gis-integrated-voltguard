#pragma once
/**
 * @file CSVHandler.h
 * @brief Data layer entry point: loads Appliances.csv, Outages.csv and
 *        ZoneProfiles.csv, and saves GeneratedSchedule.csv (proposal D.6).
 *
 * The presentation layer never calls this class directly; it goes through
 * SchedulerEngine in the business-logic layer.
 */

#include <memory>
#include <string>
#include <vector>

#include "voltguard/data/ValidationReport.h"
#include "voltguard/models/Appliance.h"
#include "voltguard/models/OutageRecord.h"
#include "voltguard/models/Schedule.h"
#include "voltguard/models/ZoneProfile.h"

namespace voltguard {

/// Everything imported at start-up, already validated.
struct DataSet {
    std::vector<ZoneProfile> zones;
    std::vector<OutageRecord> outages;
    std::vector<std::unique_ptr<Appliance>> appliances;
    ValidationReport report;
};

class CSVHandler {
public:
    static constexpr const char* kAppliancesFile = "Appliances.csv";
    static constexpr const char* kOutagesFile = "Outages.csv";
    static constexpr const char* kZoneProfilesFile = "ZoneProfiles.csv";
    static constexpr const char* kScheduleFile = "GeneratedSchedule.csv";

    explicit CSVHandler(std::string dataDirectory);

    const std::string& dataDirectory() const noexcept { return dataDirectory_; }
    std::string pathOf(const std::string& fileName) const;

    // ---- Individual loaders (throw FileIOException / FileFormatException) -----------
    std::vector<ZoneProfile> loadZoneProfiles(ValidationReport& report) const;
    std::vector<OutageRecord> loadOutageRecords(const std::vector<ZoneProfile>& zones, ValidationReport& report) const;
    std::vector<std::unique_ptr<Appliance>> loadAppliances(ValidationReport& report) const;

    /// Loads all three input files. File-level failures are recorded in the report
    /// instead of being thrown, so the caller can show every problem at once.
    DataSet loadAll() const;

    /// Writes the schedule. Returns the path written. Throws FileIOException.
    std::string saveSchedule(const Schedule& schedule, const std::string& fileName = kScheduleFile) const;

    /// Column order of GeneratedSchedule.csv.
    static std::vector<std::string> scheduleHeader();

private:
    std::string dataDirectory_;
};

}  // namespace voltguard
