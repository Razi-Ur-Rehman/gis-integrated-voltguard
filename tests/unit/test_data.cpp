/**
 * Unit tests: CSV parsing, input validation (including zone checks) and schedule export.
 */

#include <fstream>

#include "TestFramework.h"
#include "TestHelpers.h"
#include "voltguard/core/Exceptions.h"
#include "voltguard/data/CSVHandler.h"
#include "voltguard/data/CsvTable.h"

using namespace voltguard;

namespace {
const std::string kInvalidDir = std::string(VOLTGUARD_FIXTURE_DIR) + "/invalid";

int countMatching(const ValidationReport& r, const std::string& file, const std::string& text) {
    int n = 0;
    for (const auto& i : r.issues()) {
        if (i.file == file && i.message.find(text) != std::string::npos) ++n;
    }
    return n;
}
}  // namespace

TEST_CASE("CsvTable handles quotes, comments, blank lines and CRLF") {
    const CsvTable t = CsvTable::parse("# comment\r\nA,B\r\n\r\n\"x, y\",\"say \"\"hi\"\"\"\r\n", "mem");
    CHECK_EQ(t.header().size(), std::size_t(2));
    CHECK_EQ(t.rows().size(), std::size_t(1));
    CHECK_EQ(t.value(t.rows()[0], "a"), std::string("x, y"));
    CHECK_EQ(t.value(t.rows()[0], "B"), std::string("say \"hi\""));
    CHECK_EQ(t.rows()[0].lineNumber, 4);
    CHECK_THROWS(CsvTable::parse("A\n\"open", "mem"), FileFormatException);
    CHECK_THROWS(CsvTable::parse("", "mem"), FileFormatException);
    CHECK_EQ(CsvTable::escape("a,b"), std::string("\"a,b\""));
}

TEST_CASE("Missing file and missing column are reported as exceptions") {
    ValidationReport r;
    CHECK_THROWS(CSVHandler("no/such/dir").loadZoneProfiles(r), FileIOException);
    CHECK_THROWS(CSVHandler(std::string(VOLTGUARD_FIXTURE_DIR) + "/missing_column").loadAppliances(r),
                 FileFormatException);
}

TEST_CASE("Invalid appliance rows are reported and excluded") {
    ValidationReport r;
    const auto list = CSVHandler(kInvalidDir).loadAppliances(r);
    CHECK_EQ(list.size(), std::size_t(3));  // X01, X08, X10
    CHECK_EQ(countMatching(r, "Appliances.csv", "duplicate appliance Id"), 1);
    CHECK_EQ(countMatching(r, "Appliances.csv", "missing required field 'Name'"), 1);
    CHECK_EQ(countMatching(r, "Appliances.csv", "PowerWatts must be positive"), 1);
    CHECK_EQ(countMatching(r, "Appliances.csv", "DurationMinutes must be positive"), 1);
    CHECK_EQ(countMatching(r, "Appliances.csv", "outside 00:00-24:00"), 1);
    CHECK_EQ(countMatching(r, "Appliances.csv", "cannot contain the required duration"), 1);
    CHECK_EQ(countMatching(r, "Appliances.csv", "Unknown appliance category"), 1);
    CHECK_EQ(countMatching(r, "Appliances.csv", "is not a whole number"), 1);
    CHECK_EQ(r.errorCount(), 8);
    CHECK_EQ(r.warningCount(), 2);  // X10 times rounded to 15-minute boundaries
}

TEST_CASE("Zone validation: duplicates and blank ids are rejected") {
    ValidationReport r;
    const auto zones = CSVHandler(kInvalidDir).loadZoneProfiles(r);
    CHECK_EQ(zones.size(), std::size_t(3));  // A, B, E
    CHECK_EQ(countMatching(r, "ZoneProfiles.csv", "duplicate ZoneId"), 1);
    CHECK_EQ(countMatching(r, "ZoneProfiles.csv", "missing required field 'ZoneId'"), 1);
}

TEST_CASE("Outage validation: zone id must exist, dates and times must be valid") {
    ValidationReport zr;
    const auto zones = CSVHandler(kInvalidDir).loadZoneProfiles(zr);
    ValidationReport r;
    const auto recs = CSVHandler(kInvalidDir).loadOutageRecords(zones, r);
    CHECK_EQ(recs.size(), std::size_t(4));
    CHECK_EQ(countMatching(r, "Outages.csv", "missing required field 'ZoneId'"), 1);
    CHECK_EQ(countMatching(r, "Outages.csv", "'Z' is not defined in ZoneProfiles.csv"), 1);
    CHECK_EQ(countMatching(r, "Outages.csv", "does not exist"), 1);           // 2026-02-30
    CHECK_EQ(countMatching(r, "Outages.csv", "must be after start"), 1);     // 10:00 -> 09:00
    CHECK_EQ(countMatching(r, "Outages.csv", "use NONE for both"), 1);
    CHECK_EQ(countMatching(r, "Outages.csv", "HH:MM format"), 1);            // 9am
    CHECK_EQ(countMatching(r, "Outages.csv", "Zone E - Empty Zone has no valid outage records"), 1);
    int noOutageDays = 0;
    for (const auto& rec : recs) {
        CHECK(rec.zoneId() == "A" || rec.zoneId() == "B");
        if (rec.isNoOutageDay()) ++noOutageDays;
    }
    CHECK_EQ(noOutageDays, 1);
}

TEST_CASE("loadAll collects file-level failures instead of throwing") {
    const DataSet d = CSVHandler("no/such/dir").loadAll();
    CHECK(d.zones.empty());
    CHECK(d.appliances.empty());
    CHECK(d.report.errorCount() >= 3);
}

TEST_CASE("Schedule export writes a readable CSV") {
    Schedule s("A", "Model", "Priority-First", 2500);
    ScheduleBlock b;
    b.applianceId = "A01";
    b.applianceName = "Water Pump";
    b.categoryLabel = "Shiftable";
    b.powerWatts = 1000;
    b.priority = 1;
    b.slot = TimeSlot(32, 36);
    b.status = ScheduleStatus::Scheduled;
    b.explanation = "Safe window, peak 1000/2500 W";
    s.addBlock(b);
    const std::string path = CSVHandler(VOLTGUARD_TEST_OUTPUT_DIR).saveSchedule(s, "unit_export.csv");
    const CsvTable t = CsvTable::readFile(path);
    CHECK_EQ(t.rows().size(), std::size_t(1));
    CHECK_EQ(t.value(t.rows()[0], "StartTime"), std::string("08:00"));
    CHECK_EQ(t.value(t.rows()[0], "EndTime"), std::string("09:00"));
    CHECK_EQ(t.value(t.rows()[0], "Explanation"), std::string("Safe window, peak 1000/2500 W"));
    CHECK_EQ(t.value(t.rows()[0], "Status"), std::string("Scheduled"));
}
