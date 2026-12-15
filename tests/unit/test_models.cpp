/**
 * Unit tests: appliance hierarchy, factory, household composition, feeder pattern, schedule.
 */

#include "TestFramework.h"
#include "TestHelpers.h"
#include "voltguard/core/Exceptions.h"
#include "voltguard/models/FeederPattern.h"
#include "voltguard/models/Schedule.h"
#include "voltguard/models/ShiftableAppliance.h"
#include "voltguard/models/TimeBoundAppliance.h"
#include "voltguard/models/UPSUnit.h"

using namespace voltguard;
using testutil::make;

TEST_CASE("ApplianceFactory creates the right subclass (runtime polymorphism)") {
    auto s = make("Shiftable", "S", 600, 60, 2, "08:00", "20:00");
    auto t = make("time-bound", "T", 1200, 15, 1, "07:00", "08:30");
    auto u = make("UPS", "U", 400, 120, 1, "00:00", "23:59");
    CHECK(dynamic_cast<ShiftableAppliance*>(s.get()) != nullptr);
    CHECK(dynamic_cast<TimeBoundAppliance*>(t.get()) != nullptr);
    CHECK(dynamic_cast<UPSUnit*>(u.get()) != nullptr);
    const Appliance& base = *u;  // calls dispatch through the base reference
    CHECK_EQ(base.categoryLabel(), std::string("Backup"));
    CHECK(base.category() == ApplianceCategory::Backup);
    CHECK_EQ(s->categoryLabel(), std::string("Shiftable"));
    CHECK_EQ(t->categoryLabel(), std::string("Time-Bound"));
    CHECK(s->riskSensitivity() > t->riskSensitivity());
    CHECK_THROWS(ApplianceFactory::parseCategory("Freezer"), ValidationException);
}

TEST_CASE("Appliance enforces its invariants") {
    CHECK_THROWS(make("Shiftable", "A", 0, 60, 1, "08:00", "12:00"), ValidationException);
    CHECK_THROWS(make("Shiftable", "A", 500, 0, 1, "08:00", "12:00"), ValidationException);
    CHECK_THROWS(make("Shiftable", "A", 500, 60, 0, "08:00", "12:00"), ValidationException);
    CHECK_THROWS(make("Shiftable", "A", 500, 90, 1, "08:00", "09:00"), ValidationException);  // window too short
    CHECK_THROWS(make("Shiftable", "", 500, 30, 1, "08:00", "09:00"), ValidationException);
}

TEST_CASE("Appliance candidate blocks and energy") {
    auto a = make("TimeBound", "M", 1200, 30, 1, "07:00", "08:00");
    const auto blocks = a->candidateBlocks();
    CHECK_EQ(blocks.size(), std::size_t(3));  // 07:00, 07:15, 07:30
    CHECK_EQ(blocks.front().toString(), std::string("07:00 - 07:30"));
    CHECK_EQ(blocks.back().toString(), std::string("07:30 - 08:00"));
    CHECK_NEAR(a->energyWh(), 600.0, 1e-9);
}

TEST_CASE("operator< orders by priority, then higher wattage, then id") {
    auto p1 = make("Shiftable", "B", 500, 30, 1, "08:00", "12:00");
    auto p1big = make("Shiftable", "C", 900, 30, 1, "08:00", "12:00");
    auto p2 = make("Shiftable", "A", 2000, 30, 2, "08:00", "12:00");
    CHECK(*p1 < *p2);
    CHECK(*p1big < *p1);
    CHECK(!(*p2 < *p1));
}

TEST_CASE("UPS prefers to finish right before the next predicted outage") {
    auto ups = make("Backup", "U", 400, 120, 1, "00:00", "23:59");
    const RiskProfile risk = testutil::riskWindow("14:00", "16:00", 90.0);
    const double justBefore = ups->placementPenalty(TimeSlot::coveringClock("12:00", "14:00"), risk);
    const double early = ups->placementPenalty(TimeSlot::coveringClock("06:00", "08:00"), risk);
    const double after = ups->placementPenalty(TimeSlot::coveringClock("17:00", "19:00"), risk);
    CHECK_NEAR(justBefore, 0.0, 1e-9);
    CHECK_NEAR(early, 6.0, 1e-9);
    CHECK(after > early);  // nothing to prepare for after the last outage
    auto pump = make("Shiftable", "P", 1000, 60, 1, "06:00", "22:00");
    CHECK_NEAR(pump->placementPenalty(TimeSlot::coveringClock("12:00", "13:00"), risk), 0.0, 1e-9);
}

TEST_CASE("HouseholdProfile owns appliances and rejects duplicates") {
    HouseholdProfile h(2500);
    h.addAppliance(make("Shiftable", "A01", 1000, 60, 1, "06:00", "22:00"));
    h.addAppliance(make("Backup", "A02", 400, 120, 1, "00:00", "23:59"));
    CHECK_EQ(h.applianceCount(), std::size_t(2));
    CHECK_THROWS(h.addAppliance(make("Shiftable", "A01", 500, 30, 1, "06:00", "22:00")), ValidationException);
    CHECK(h.findAppliance("A02") != nullptr);
    CHECK(h.findAppliance("ZZ") == nullptr);

    HouseholdProfile copy(h);  // deep copy through clone()
    CHECK_EQ(copy.applianceCount(), std::size_t(2));
    CHECK(copy.findAppliance("A01") != h.findAppliance("A01"));
    CHECK(h.removeAppliance("A01"));
    CHECK_EQ(copy.applianceCount(), std::size_t(2));

    CHECK_THROWS(h.setMaxLoadWatts(0), ConfigurationException);
    h.setMaxLoadWatts(3000);
    CHECK_EQ(h.maxLoadWatts(), 3000);
}

TEST_CASE("FeederPattern expands a recurring outage over the day") {
    const FeederPattern p("09:00", 60, 240);
    const auto iv = p.intervals();
    CHECK_EQ(iv.size(), std::size_t(6));  // 01, 05, 09, 13, 17, 21
    CHECK_EQ(iv.front().toString(), std::string("01:00 - 02:00"));
    CHECK_EQ(iv[2].toString(), std::string("09:00 - 10:00"));
    CHECK_EQ(iv.back().toString(), std::string("21:00 - 22:00"));
    CHECK_EQ(FeederPattern("14:00", 120, 0).intervals().size(), std::size_t(1));
    CHECK_THROWS(FeederPattern("09:00", 60, 60), ConfigurationException);
    CHECK_THROWS(FeederPattern("09:00", 0, 240), ConfigurationException);
}

TEST_CASE("Schedule tracks per-slot load and rejects a second block for one appliance") {
    Schedule s("A", "Model", "Strategy", 2500);
    ScheduleBlock b;
    b.applianceId = "A01";
    b.applianceName = "Pump";
    b.powerWatts = 1000;
    b.slot = TimeSlot(36, 40);
    b.status = ScheduleStatus::Scheduled;
    s.addBlock(b);
    CHECK_EQ(s.loadAt(36), 1000);
    CHECK_EQ(s.loadAt(40), 0);
    CHECK_EQ(s.peakLoad(), 1000);
    CHECK_THROWS(s.addBlock(b), ValidationException);
    CHECK(s.removeBlock("A01"));
    CHECK_EQ(s.peakLoad(), 0);
    CHECK_EQ(s.scheduledCount(), 0);
}
