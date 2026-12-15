/**
 * Unit tests: hard constraints (wattage ceiling, operating windows, overlapping blocks).
 */

#include "TestFramework.h"
#include "TestHelpers.h"
#include "voltguard/core/Exceptions.h"
#include "voltguard/scheduling/ConstraintChecker.h"

using namespace voltguard;
using testutil::make;

namespace {
ScheduleBlock placed(const Appliance& a, const TimeSlot& s) {
    ScheduleBlock b;
    b.applianceId = a.id();
    b.applianceName = a.name();
    b.powerWatts = a.powerWatts();
    b.priority = a.priority();
    b.slot = s;
    b.status = ScheduleStatus::Scheduled;
    return b;
}
}  // namespace

TEST_CASE("Wattage ceiling is a hard constraint") {
    const ConstraintChecker checker(2500);
    auto pump = make("Shiftable", "P", 1000, 60, 1, "06:00", "22:00");
    auto oven = make("TimeBound", "O", 1800, 45, 2, "08:00", "12:00");
    Schedule s("A", "M", "S", 2500);
    s.addBlock(placed(*pump, TimeSlot::coveringClock("09:00", "10:00")));

    const auto clash = checker.check(*oven, TimeSlot::coveringClock("09:30", "10:15"), s);
    CHECK(!clash.satisfied());
    CHECK(clash.has(ViolationType::WattageCeiling));
    CHECK_EQ(clash.resultingPeakWatts, 2800);
    CHECK_THROWS(checker.enforce(*oven, TimeSlot::coveringClock("09:30", "10:15"), s), WattageOverloadException);

    CHECK(checker.isFeasible(*oven, TimeSlot::coveringClock("10:00", "10:45"), s));  // touching, not overlapping
}

TEST_CASE("Block must stay inside the permitted window with the exact duration") {
    const ConstraintChecker checker(2500);
    auto iron = make("TimeBound", "I", 1000, 30, 3, "17:00", "19:30");
    Schedule s("A", "M", "S", 2500);
    CHECK(checker.check(*iron, TimeSlot::coveringClock("16:45", "17:15"), s).has(ViolationType::OutsideWindow));
    CHECK(checker.check(*iron, TimeSlot::coveringClock("17:00", "18:00"), s).has(ViolationType::WrongDuration));
    CHECK(checker.isFeasible(*iron, TimeSlot::coveringClock("19:00", "19:30"), s));
}

TEST_CASE("Same appliance cannot get overlapping blocks") {
    const ConstraintChecker checker(5000);
    auto pump = make("Shiftable", "P", 1000, 60, 1, "06:00", "22:00");
    Schedule s("A", "M", "S", 5000);
    s.addBlock(placed(*pump, TimeSlot::coveringClock("09:00", "10:00")));
    CHECK(checker.check(*pump, TimeSlot::coveringClock("09:30", "10:30"), s).has(ViolationType::OverlappingAssignment));
}

TEST_CASE("Audit detects a schedule that breaks hard constraints") {
    HouseholdProfile h(1500);
    h.addAppliance(make("Shiftable", "P", 1000, 60, 1, "06:00", "22:00"));
    h.addAppliance(make("Shiftable", "W", 600, 60, 2, "08:00", "20:00"));
    const ConstraintChecker checker(1500);
    Schedule bad("A", "M", "S", 1500);
    bad.addBlock(placed(*h.findAppliance("P"), TimeSlot::coveringClock("09:00", "10:00")));
    bad.addBlock(placed(*h.findAppliance("W"), TimeSlot::coveringClock("07:00", "08:00")));  // before its window
    Schedule overload("A", "M", "S", 1500);
    overload.addBlock(placed(*h.findAppliance("P"), TimeSlot::coveringClock("09:00", "10:00")));
    overload.addBlock(placed(*h.findAppliance("W"), TimeSlot::coveringClock("09:00", "10:00")));
    CHECK(!checker.audit(bad, h).empty());
    CHECK_EQ(checker.audit(overload, h).size(), std::size_t(4));  // 4 overloaded quarter-hours
}

TEST_CASE("Diagnosis explains why an appliance cannot be scheduled") {
    const ConstraintChecker checker(1000);
    auto big = make("Shiftable", "B", 1500, 30, 1, "08:00", "12:00");
    Schedule s("A", "M", "S", 1000);
    CHECK(checker.diagnoseUnschedulable(*big, s).find("exceeds") != std::string::npos);
}
