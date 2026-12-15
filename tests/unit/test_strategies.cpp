/**
 * Unit tests: the three scheduling strategies and the conflict resolver.
 */

#include "TestFramework.h"
#include "TestHelpers.h"
#include "voltguard/core/Exceptions.h"
#include "voltguard/scheduling/ConstraintChecker.h"
#include "voltguard/scheduling/ScheduleComparator.h"
#include "voltguard/scheduling/Strategies.h"

using namespace voltguard;
using testutil::make;
using testutil::riskWindow;

namespace {
const ScheduleBlock& blockOf(const Schedule& s, const char* id) {
    const ScheduleBlock* b = s.findBlock(id);
    if (b == nullptr) throw std::runtime_error(std::string("no block for ") + id);
    return *b;
}
std::vector<std::unique_ptr<ScheduleStrategy>> allStrategies() {
    std::vector<std::unique_ptr<ScheduleStrategy>> v;
    for (auto k : StrategyFactory::allKinds()) v.push_back(StrategyFactory::create(k));
    return v;
}
}  // namespace

TEST_CASE("Every strategy avoids a high-risk window when a safe slot exists") {
    HouseholdProfile h(2500);
    h.addAppliance(make("Shiftable", "P", 1000, 60, 1, "08:00", "14:00"));
    const RiskProfile risk = riskWindow("08:00", "12:00", 90.0);
    for (const auto& strategy : allStrategies()) {
        const Schedule s = strategy->generate(h, risk);
        const auto& b = blockOf(s, "P");
        CHECK(b.status == ScheduleStatus::Scheduled);
        CHECK(!b.slot->overlaps(TimeSlot::coveringClock("08:00", "12:00")));
        CHECK_NEAR(b.riskExposure, 0.0, 1e-9);
    }
}

TEST_CASE("Outage risk is soft: an unavoidable risky slot is used and flagged") {
    HouseholdProfile h(2500);
    h.addAppliance(make("TimeBound", "M", 1200, 15, 1, "07:00", "08:00"));
    const RiskProfile risk = riskWindow("07:00", "08:00", 80.0);
    for (const auto& strategy : allStrategies()) {
        const Schedule s = strategy->generate(h, risk);
        const auto& b = blockOf(s, "M");
        CHECK(b.status == ScheduleStatus::ScheduledWithRisk);
        CHECK(b.explanation.find("WARNING") != std::string::npos);
        CHECK_EQ(s.riskWarningCount(), 1);
    }
}

TEST_CASE("Priority-First picks the earliest valid slot") {
    HouseholdProfile h(2500);
    h.addAppliance(make("Shiftable", "P", 1000, 60, 1, "06:00", "22:00"));
    const Schedule s = PriorityFirstStrategy().generate(h, RiskProfile("Test", "T"));
    CHECK_EQ(blockOf(s, "P").slot->toString(), std::string("06:00 - 07:00"));
}

TEST_CASE("Higher priority wins when capacity is short; loser gets a reason") {
    HouseholdProfile h(1500);
    h.addAppliance(make("TimeBound", "LOW", 1000, 30, 3, "07:00", "07:30"));
    h.addAppliance(make("TimeBound", "HIGH", 1000, 30, 1, "07:00", "07:30"));
    const Schedule s = PriorityFirstStrategy().generate(h, RiskProfile("Test", "T"));
    CHECK(blockOf(s, "HIGH").isScheduled());
    CHECK(!blockOf(s, "LOW").isScheduled());
    CHECK(blockOf(s, "LOW").explanation.find("No feasible slot") != std::string::npos);
    CHECK_EQ(s.unscheduledCount(), 1);
}

TEST_CASE("Peak-Load-Balancing spreads loads that Priority-First stacks") {
    HouseholdProfile h(3000);
    h.addAppliance(make("Shiftable", "X", 1000, 60, 1, "08:00", "12:00"));
    h.addAppliance(make("Shiftable", "Y", 1000, 60, 1, "08:00", "12:00"));
    h.addAppliance(make("Shiftable", "Z", 1000, 60, 1, "08:00", "12:00"));
    const RiskProfile none("Test", "T");
    const Schedule pf = PriorityFirstStrategy().generate(h, none);
    const Schedule pl = PeakLoadBalancingStrategy().generate(h, none);
    CHECK_EQ(pf.peakLoad(), 3000);
    CHECK_EQ(pl.peakLoad(), 1000);
    CHECK_EQ(pl.scheduledCount(), 3);
}

TEST_CASE("Minimize-Disruption chooses the lowest exposure among safe slots") {
    HouseholdProfile h(2500);
    h.addAppliance(make("Shiftable", "P", 1000, 60, 1, "06:00", "10:00"));
    RiskProfile risk("Test", "T");
    const TimeSlot early = TimeSlot::coveringClock("06:00", "08:00");
    for (int t = early.start(); t < early.end(); ++t) risk.setRisk(t, 25.0);  // low, but not zero
    for (int t = early.end(); t < TimeSlot::coveringClock("08:00", "10:00").end(); ++t) risk.setRisk(t, 5.0);
    const Schedule pf = PriorityFirstStrategy().generate(h, risk);
    const Schedule md = MinimizeDisruptionStrategy().generate(h, risk);
    CHECK_EQ(blockOf(pf, "P").slot->toString(), std::string("06:00 - 07:00"));
    CHECK(blockOf(md, "P").slot->start() >= early.end());
    CHECK(md.totalRiskExposure() < pf.totalRiskExposure());
}

TEST_CASE("UPS charging is placed just before the next predicted outage") {
    HouseholdProfile h(2500);
    h.addAppliance(make("Backup", "U", 400, 120, 1, "00:00", "23:59"));
    const RiskProfile risk = riskWindow("14:00", "16:00", 90.0);
    for (const auto& strategy : allStrategies()) {
        const Schedule s = strategy->generate(h, risk);
        CHECK_EQ(blockOf(s, "U").slot->toString(), std::string("12:00 - 14:00"));
    }
}

TEST_CASE("Conflict resolver places a task by moving an already placed one") {
    // Greedy Priority-First puts A at 07:00-08:00, leaving no room for B (fixed 07:00-08:00).
    HouseholdProfile h(1500);
    h.addAppliance(make("Shiftable", "A", 1000, 60, 1, "07:00", "09:00"));
    h.addAppliance(make("TimeBound", "B", 1000, 60, 2, "07:00", "08:00"));
    const Schedule s = PriorityFirstStrategy().generate(h, RiskProfile("Test", "T"));
    CHECK_EQ(s.scheduledCount(), 2);
    CHECK_EQ(blockOf(s, "B").slot->toString(), std::string("07:00 - 08:00"));
    CHECK_EQ(blockOf(s, "A").slot->toString(), std::string("08:00 - 09:00"));
    CHECK(blockOf(s, "A").explanation.find("moved by conflict resolution") != std::string::npos);
    CHECK(ConstraintChecker(1500).audit(s, h).empty());
}

TEST_CASE("Appliance above the ceiling is reported unscheduled, never placed invalidly") {
    HouseholdProfile h(1000);
    h.addAppliance(make("Shiftable", "BIG", 2000, 30, 1, "08:00", "12:00"));
    for (const auto& strategy : allStrategies()) {
        const Schedule s = strategy->generate(h, RiskProfile("Test", "T"));
        CHECK(!blockOf(s, "BIG").isScheduled());
        CHECK_EQ(s.peakLoad(), 0);
    }
}

TEST_CASE("Comparator runs all three strategies on the same inputs") {
    HouseholdProfile h(3000);
    h.addAppliance(make("Shiftable", "X", 1000, 60, 1, "08:00", "12:00"));
    h.addAppliance(make("Shiftable", "Y", 1000, 60, 1, "08:00", "12:00"));
    const auto rows = ScheduleComparator::compareAll(h, RiskProfile("Test", "T"));
    CHECK_EQ(rows.size(), std::size_t(3));
    CHECK_EQ(rows[0].strategyName, std::string("Priority-First"));
    CHECK_EQ(rows[1].strategyName, std::string("Peak-Load-Balancing"));
    CHECK_EQ(rows[2].strategyName, std::string("Minimize-Disruption"));
    CHECK(rows[1].peakLoadWatts <= rows[0].peakLoadWatts);
}

TEST_CASE("StrategyFactory parses names") {
    CHECK(StrategyFactory::parseKind("priority") == StrategyKind::PriorityFirst);
    CHECK(StrategyFactory::parseKind("peak") == StrategyKind::PeakLoadBalancing);
    CHECK(StrategyFactory::parseKind("disruption") == StrategyKind::MinimizeDisruption);
    CHECK_THROWS(StrategyFactory::parseKind("energy-saving"), ConfigurationException);
}
