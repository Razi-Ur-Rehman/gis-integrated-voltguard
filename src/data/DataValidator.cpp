#include "voltguard/data/DataValidator.h"

#include "voltguard/core/Exceptions.h"
#include "voltguard/core/StringUtils.h"
#include "voltguard/models/ApplianceFactory.h"

namespace voltguard {

namespace {
std::string fileName(const std::string& path) {
    const auto pos = path.find_last_of("/\\");
    return pos == std::string::npos ? path : path.substr(pos + 1);
}
}  // namespace

bool DataValidator::requireFields(const CsvTable& table, const CsvRow& row,
                                  std::initializer_list<const char*> columns) {
    bool ok = true;
    for (const char* c : columns) {
        if (table.value(row, c).empty()) {
            report_.addError(fileName(table.source()), row.lineNumber,
                             std::string("missing required field '") + c + "' - record excluded");
            ok = false;
        }
    }
    return ok;
}

bool DataValidator::parsePositiveInt(const CsvTable& table, const CsvRow& row, const char* column, int& out) {
    const std::string raw = table.value(row, column);
    if (!str::tryParseInt(raw, out)) {
        report_.addError(fileName(table.source()), row.lineNumber,
                         std::string(column) + " '" + raw + "' is not a whole number - record excluded");
        return false;
    }
    if (out <= 0) {
        report_.addError(fileName(table.source()), row.lineNumber,
                         std::string(column) + " must be positive (got " + raw + ") - record excluded");
        return false;
    }
    return true;
}

void DataValidator::warnIfUnaligned(const CsvTable& table, const CsvRow& row, const std::string& clock,
                                    const char* column) {
    try {
        const int m = TimeSlot::parseClock(clock);
        if (m % kMinutesPerSlot != 0 && m != kMinutesPerDay - 1) {
            report_.addWarning(fileName(table.source()), row.lineNumber,
                               std::string(column) + " " + clock + " is not on a 15-minute boundary; it was rounded");
        }
    } catch (const InvalidTimeException&) {
        // Reported by the caller.
    }
}

// ------------------------------------------------------------------ ZoneProfiles.csv
std::optional<ZoneProfile> DataValidator::zoneFromRow(const CsvTable& table, const CsvRow& row,
                                                      std::set<std::string>& seenZoneIds) {
    const std::string file = fileName(table.source());
    if (!requireFields(table, row, {"ZoneId", "ZoneName"})) {
        return std::nullopt;
    }
    const std::string id = table.value(row, "ZoneId");
    if (!seenZoneIds.insert(id).second) {
        report_.addError(file, row.lineNumber, "duplicate ZoneId '" + id + "' - record excluded");
        return std::nullopt;
    }
    return ZoneProfile(id, table.value(row, "ZoneName"));
}

// ------------------------------------------------------------------ Outages.csv
std::optional<OutageRecord> DataValidator::outageFromRow(const CsvTable& table, const CsvRow& row,
                                                         const std::set<std::string>& validZoneIds) {
    const std::string file = fileName(table.source());
    if (!requireFields(table, row, {"Date", "StartTime", "EndTime", "ZoneId"})) {
        return std::nullopt;
    }
    const std::string zoneId = table.value(row, "ZoneId");
    if (validZoneIds.count(zoneId) == 0) {
        report_.addError(file, row.lineNumber,
                         "ZoneId '" + zoneId + "' is not defined in ZoneProfiles.csv - record excluded");
        return std::nullopt;
    }
    try {
        const Date date = Date::parse(table.value(row, "Date"));
        const std::string start = table.value(row, "StartTime");
        const std::string end = table.value(row, "EndTime");
        const bool startNone = str::iequals(start, kNoOutageMarker);
        const bool endNone = str::iequals(end, kNoOutageMarker);
        if (startNone || endNone) {
            if (startNone != endNone) {
                report_.addError(file, row.lineNumber,
                                 "use NONE for both StartTime and EndTime to record a day without outages");
                return std::nullopt;
            }
            return OutageRecord::noOutageDay(date, zoneId);
        }
        warnIfUnaligned(table, row, start, "StartTime");
        warnIfUnaligned(table, row, end, "EndTime");
        return OutageRecord(date, TimeSlot::coveringClock(start, end), zoneId);
    } catch (const VoltGuardException& e) {
        report_.addError(file, row.lineNumber, std::string(e.what()) + " - record excluded");
        return std::nullopt;
    }
}

// ------------------------------------------------------------------ Appliances.csv
std::unique_ptr<Appliance> DataValidator::applianceFromRow(const CsvTable& table, const CsvRow& row,
                                                           std::set<std::string>& seenApplianceIds) {
    const std::string file = fileName(table.source());
    if (!requireFields(table, row,
                       {"Id", "Name", "Category", "PowerWatts", "DurationMinutes", "Priority", "EarliestStart",
                        "LatestEnd"})) {
        return nullptr;
    }
    const std::string id = table.value(row, "Id");
    if (seenApplianceIds.count(id) > 0) {
        report_.addError(file, row.lineNumber, "duplicate appliance Id '" + id + "' - record excluded");
        return nullptr;
    }
    int watts = 0;
    int duration = 0;
    int priority = 0;
    if (!parsePositiveInt(table, row, "PowerWatts", watts) || !parsePositiveInt(table, row, "DurationMinutes", duration) ||
        !parsePositiveInt(table, row, "Priority", priority)) {
        return nullptr;
    }
    try {
        const std::string start = table.value(row, "EarliestStart");
        const std::string end = table.value(row, "LatestEnd");
        warnIfUnaligned(table, row, start, "EarliestStart");
        warnIfUnaligned(table, row, end, "LatestEnd");
        const TimeSlot window = TimeSlot::withinClock(start, end);
        auto appliance = ApplianceFactory::create(table.value(row, "Category"), id, table.value(row, "Name"), watts,
                                                  duration, priority, window);
        seenApplianceIds.insert(id);
        return appliance;
    } catch (const VoltGuardException& e) {
        report_.addError(file, row.lineNumber, std::string(e.what()) + " - record excluded");
        return nullptr;
    }
}

}  // namespace voltguard
