/**
 * Unit tests: prediction formulas checked against small hand-calculated histories.
 */

#include "TestFramework.h"
#include "TestHelpers.h"
#include "voltguard/core/Exceptions.h"
#include "voltguard/prediction/FixedFeederModel.h"
#include "voltguard/prediction/HistoricalFrequencyModel.h"
#include "voltguard/prediction/PredictionModelFactory.h"
#include "voltguard/prediction/WeightedAdaptiveModel.h"

using namespace voltguard;
using testutil::outage;

namespace {
const ZoneProfile kZone("A", "Residential Area 1");
int slotOf(const char* clock) { return TimeSlot::minutesToSlotFloor(TimeSlot::parseClock(clock)); }
}  // namespace

TEST_CASE("Historical Frequency: P(t) = outage days / valid days x 100") {
    // 4 observed days. 09:00-10:00 has an outage on 3 of them -> 75%.
    // 14:00-15:00 on 1 of them -> 25%. Day 4 is a recorded no-outage day.
    std::vector<OutageRecord> recs = {
        outage("2026-05-01", "09:00", "10:00", "A"), outage("2026-05-01", "14:00", "15:00", "A"),
        outage("2026-05-02", "09:00", "10:00", "A"), outage("2026-05-03", "09:00", "10:00", "A"),
        OutageRecord::noOutageDay(Date::parse("2026-05-04"), "A")};
    const RiskProfile r = HistoricalFrequencyModel().predict(kZone, recs);
    CHECK_EQ(r.daysAnalysed(), 4);
    CHECK_NEAR(r.risk(slotOf("09:00")), 75.0, 1e-9);
    CHECK_NEAR(r.risk(slotOf("09:45")), 75.0, 1e-9);
    CHECK_NEAR(r.risk(slotOf("10:00")), 0.0, 1e-9);
    CHECK_NEAR(r.risk(slotOf("14:30")), 25.0, 1e-9);
    CHECK(r.level(slotOf("09:00")) == RiskLevel::High);
    CHECK(r.level(slotOf("14:00")) == RiskLevel::Low);
}

TEST_CASE("Historical Frequency excludes missing days instead of treating them as outage-free") {
    // Records on 05-01 and 05-03 only; 05-02 is missing -> denominator is 2, not 3.
    std::vector<OutageRecord> recs = {outage("2026-05-01", "09:00", "10:00", "A"),
                                      OutageRecord::noOutageDay(Date::parse("2026-05-03"), "A")};
    const RiskProfile r = HistoricalFrequencyModel().predict(kZone, recs);
    CHECK_EQ(r.daysAnalysed(), 2);
    CHECK_NEAR(r.risk(slotOf("09:00")), 50.0, 1e-9);
}

TEST_CASE("Overlapping records on the same day count once") {
    std::vector<OutageRecord> recs = {outage("2026-05-01", "09:00", "10:00", "A"),
                                      outage("2026-05-01", "09:30", "10:30", "A")};
    const RiskProfile r = HistoricalFrequencyModel().predict(kZone, recs);
    CHECK_NEAR(r.risk(slotOf("09:30")), 100.0, 1e-9);
    CHECK_NEAR(r.risk(slotOf("10:15")), 100.0, 1e-9);
}

TEST_CASE("Weighted Adaptive: P(t) = sum(w*O)/sum(w) x 100 with weights 1..7") {
    // Seven consecutive days 05-01 (w=1) .. 05-07 (w=7).
    // 20:00 outage on the last two days only: (6+7)/28 = 46.43%.
    // 09:00 outage on the first two days only: (1+2)/28 = 10.71%.
    std::vector<OutageRecord> recs;
    for (int d = 1; d <= 7; ++d) {
        recs.push_back(OutageRecord::noOutageDay(Date(2026, 5, d), "A"));
    }
    recs.push_back(outage("2026-05-06", "20:00", "21:00", "A"));
    recs.push_back(outage("2026-05-07", "20:00", "21:00", "A"));
    recs.push_back(outage("2026-05-01", "09:00", "10:00", "A"));
    recs.push_back(outage("2026-05-02", "09:00", "10:00", "A"));
    const RiskProfile w = WeightedAdaptiveModel().predict(kZone, recs);
    CHECK_EQ(w.daysAnalysed(), 7);
    CHECK_NEAR(w.risk(slotOf("20:00")), 13.0 / 28.0 * 100.0, 1e-9);
    CHECK_NEAR(w.risk(slotOf("09:00")), 3.0 / 28.0 * 100.0, 1e-9);

    // The plain frequency model gives both the same 2/7 = 28.57% -> recent change is visible only when weighted.
    const RiskProfile h = HistoricalFrequencyModel().predict(kZone, recs);
    CHECK_NEAR(h.risk(slotOf("20:00")), 2.0 / 7.0 * 100.0, 1e-9);
    CHECK(w.risk(slotOf("20:00")) > h.risk(slotOf("20:00")));
}

TEST_CASE("Weighted Adaptive ignores days older than seven and excludes missing days") {
    // Latest day 05-10 (w=7). 05-09 missing. 05-08 has outage (w=5). 05-01 is too old.
    std::vector<OutageRecord> recs = {OutageRecord::noOutageDay(Date::parse("2026-05-10"), "A"),
                                      outage("2026-05-08", "12:00", "13:00", "A"),
                                      outage("2026-05-01", "12:00", "13:00", "A")};
    const RiskProfile w = WeightedAdaptiveModel().predict(kZone, recs);
    CHECK_EQ(w.daysAnalysed(), 2);
    CHECK_NEAR(w.risk(slotOf("12:00")), 5.0 / 12.0 * 100.0, 1e-9);
}

TEST_CASE("Fixed Feeder marks pattern intervals at 100% and ignores records") {
    const FixedFeederModel m(FeederPattern("09:00", 60, 240));
    const RiskProfile r = m.predict(kZone, {});
    CHECK_NEAR(r.risk(slotOf("09:00")), 100.0, 1e-9);
    CHECK_NEAR(r.risk(slotOf("13:30")), 100.0, 1e-9);
    CHECK_NEAR(r.risk(slotOf("10:00")), 0.0, 1e-9);
    CHECK_EQ(r.windows().size(), std::size_t(6));
    CHECK(!m.usesHistoricalRecords());
}

TEST_CASE("Historical models need data and reject records of another zone") {
    CHECK_THROWS(HistoricalFrequencyModel().predict(kZone, {}), InsufficientDataException);
    CHECK_THROWS(WeightedAdaptiveModel().predict(kZone, {}), InsufficientDataException);
    std::vector<OutageRecord> wrong = {outage("2026-05-01", "09:00", "10:00", "B")};
    CHECK_THROWS(HistoricalFrequencyModel().predict(kZone, wrong), ValidationException);
}

TEST_CASE("RiskProfile windows, exposure and categories") {
    RiskProfile r("M", "A");
    for (int t = slotOf("09:00"); t < slotOf("10:00"); ++t) r.setRisk(t, 80.0);
    for (int t = slotOf("10:00"); t < slotOf("10:30"); ++t) r.setRisk(t, 40.0);
    r.setRisk(slotOf("15:00"), 20.0);
    const auto w = r.windows();
    CHECK_EQ(w.size(), std::size_t(1));  // 09:00-10:30 merged, 15:00 below threshold
    CHECK_EQ(w[0].slot.toString(), std::string("09:00 - 10:30"));
    CHECK(w[0].level == RiskLevel::High);
    CHECK_NEAR(w[0].peakRisk, 80.0, 1e-9);
    CHECK_NEAR(r.exposure(TimeSlot::coveringClock("09:00", "10:00")), 0.8, 1e-9);  // 4 x 0.8 x 0.25 h
    CHECK(classifyRisk(29.9) == RiskLevel::Low);
    CHECK(classifyRisk(30.0) == RiskLevel::Moderate);
    CHECK(classifyRisk(70.0) == RiskLevel::High);
    CHECK_EQ(r.nextWindowStart(0), slotOf("09:00"));
    CHECK_EQ(r.nextWindowStart(slotOf("11:00")), -1);
}

TEST_CASE("PredictionModelFactory parses names and creates each model") {
    CHECK(PredictionModelFactory::parseKind("weighted") == ModelKind::WeightedAdaptive);
    CHECK(PredictionModelFactory::parseKind("Historical") == ModelKind::HistoricalFrequency);
    CHECK(PredictionModelFactory::parseKind("fixed") == ModelKind::FixedFeeder);
    CHECK_THROWS(PredictionModelFactory::parseKind("ml"), ConfigurationException);
    const FeederPattern p;
    for (ModelKind k : {ModelKind::FixedFeeder, ModelKind::HistoricalFrequency, ModelKind::WeightedAdaptive}) {
        const auto m = PredictionModelFactory::create(k, p);
        CHECK(m->kind() == k);
        CHECK_EQ(m->name(), PredictionModelFactory::displayName(k));
    }
}
