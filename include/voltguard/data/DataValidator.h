#pragma once
/**
 * @file DataValidator.h
 * @brief Converts CSV rows into domain objects, validating every field (D.8).
 *
 * Each method returns an empty result (std::nullopt / nullptr) for a row that
 * must be excluded, after adding a clear message to the ValidationReport.
 *
 * Checks performed:
 *  - missing required fields;
 *  - duplicate appliance and zone identifiers;
 *  - non-positive wattage or duration, invalid priority;
 *  - invalid dates and HH:MM times, end not after start;
 *  - operating windows that cannot contain the required duration;
 *  - outage records without a zoneId or with a zoneId that is not in ZoneProfiles.csv.
 */

#include <initializer_list>
#include <memory>
#include <optional>
#include <set>
#include <string>

#include "voltguard/data/CsvTable.h"
#include "voltguard/data/ValidationReport.h"
#include "voltguard/models/Appliance.h"
#include "voltguard/models/OutageRecord.h"
#include "voltguard/models/ZoneProfile.h"

namespace voltguard {

class DataValidator {
public:
    /// Marker used in Outages.csv for a day observed with no outage.
    static constexpr const char* kNoOutageMarker = "NONE";

    explicit DataValidator(ValidationReport& report) : report_(report) {}

    std::optional<ZoneProfile> zoneFromRow(const CsvTable& table, const CsvRow& row,
                                           std::set<std::string>& seenZoneIds);

    std::optional<OutageRecord> outageFromRow(const CsvTable& table, const CsvRow& row,
                                              const std::set<std::string>& validZoneIds);

    std::unique_ptr<Appliance> applianceFromRow(const CsvTable& table, const CsvRow& row,
                                                std::set<std::string>& seenApplianceIds);

private:
    /// Adds one error per empty column and returns false if any is empty.
    bool requireFields(const CsvTable& table, const CsvRow& row, std::initializer_list<const char*> columns);
    bool parsePositiveInt(const CsvTable& table, const CsvRow& row, const char* column, int& out);
    void warnIfUnaligned(const CsvTable& table, const CsvRow& row, const std::string& clock, const char* column);

    ValidationReport& report_;
};

}  // namespace voltguard
