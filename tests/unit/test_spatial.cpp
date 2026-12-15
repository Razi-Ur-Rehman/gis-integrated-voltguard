/**
 * Unit tests: SpatialRiskAnalyzer filtering of outage records by zone.
 */

#include "TestFramework.h"
#include "TestHelpers.h"
#include "voltguard/core/Exceptions.h"
#include "voltguard/prediction/FixedFeederModel.h"
#include "voltguard/prediction/HistoricalFrequencyModel.h"
#include "voltguard/spatial/SpatialRiskAnalyzer.h"

using namespace voltguard;
using testutil::outage;

namespace {
SpatialRiskAnalyzer makeAnalyzer() {
    std::vector<ZoneProfile> zones = {ZoneProfile("A", "Residential Area 1"), ZoneProfile("B", "Commercial Area"),
                                      ZoneProfile("C", "Empty Zone")};
    std::vector<OutageRecord> recs = {
        outage("2026-05-01", "09:00", "10:00", "A"), outage("2026-05-02", "09:00", "10:00", "A"),
        outage("2026-05-01", "19:00", "21:00", "B"), OutageRecord::noOutageDay(Date::parse("2026-05-02"), "B")};
    return SpatialRiskAnalyzer(zones, recs);
}
int slotOf(const char* clock) { return TimeSlot::minutesToSlotFloor(TimeSlot::parseClock(clock)); }
}  // namespace

TEST_CASE("Records are filtered by zoneId") {
    const auto a = makeAnalyzer();
    const auto zoneA = a.recordsForZone("A");
    CHECK_EQ(zoneA.size(), std::size_t(2));
    for (const auto& r : zoneA) CHECK_EQ(r.zoneId(), std::string("A"));
    CHECK_EQ(a.recordsForZone("B").size(), std::size_t(2));
    CHECK_EQ(a.recordsForZone("C").size(), std::size_t(0));
    CHECK_EQ(a.observedDays("B"), 2);
}

TEST_CASE("Unknown zone raises ZoneNotFoundException") {
    const auto a = makeAnalyzer();
    CHECK(!a.hasZone("Z"));
    CHECK_THROWS(a.zone("Z"), ZoneNotFoundException);
    CHECK_THROWS(a.recordsForZone("Z"), ZoneNotFoundException);
}

TEST_CASE("Same model gives different risk for different zones") {
    const auto a = makeAnalyzer();
    const HistoricalFrequencyModel model;
    const RiskProfile ra = a.predictForZone("A", model);
    const RiskProfile rb = a.predictForZone("B", model);
    CHECK_NEAR(ra.risk(slotOf("09:00")), 100.0, 1e-9);
    CHECK_NEAR(rb.risk(slotOf("09:00")), 0.0, 1e-9);
    CHECK_NEAR(rb.risk(slotOf("20:00")), 50.0, 1e-9);
    CHECK_NEAR(ra.risk(slotOf("20:00")), 0.0, 1e-9);
    CHECK_EQ(ra.zoneId(), std::string("A"));
}

TEST_CASE("Zone with no records: historical models fail clearly, fixed feeder still works") {
    const auto a = makeAnalyzer();
    CHECK_THROWS(a.predictForZone("C", HistoricalFrequencyModel()), InsufficientDataException);
    CHECK_NOTHROW(a.predictForZone("C", FixedFeederModel(FeederPattern())));
}

TEST_CASE("Zone summaries report records, days and busiest hour") {
    const auto a = makeAnalyzer();
    const auto s = a.summaries();
    CHECK_EQ(s.size(), std::size_t(3));
    CHECK_EQ(s[0].recordCount, 2);
    CHECK_EQ(s[0].observedDays, 2);
    CHECK_NEAR(s[0].avgOutageHoursPerDay, 1.0, 1e-9);
    CHECK_EQ(s[0].busiestHour, 9);
    CHECK_EQ(s[1].recordCount, 1);  // the NONE marker is not an outage
    CHECK_NEAR(s[1].avgOutageHoursPerDay, 1.0, 1e-9);  // 2 h over 2 days
    CHECK_EQ(s[2].busiestHour, -1);
}
