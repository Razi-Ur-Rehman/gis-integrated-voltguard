/**
 * Integration tests: complete workflow from CSV input to the exported schedule.
 *
 * Covers every combination of the 3 prediction models x 3 strategies for all
 * sample zones, checks that results depend on the selected zone, and drives
 * the interactive CLI and the batch runner with scripted input.
 */

#include <cmath>
#include <fstream>
#include <set>
#include <sstream>

#include "TestFramework.h"
#include "TestHelpers.h"
#include "voltguard/core/Exceptions.h"
#include "voltguard/data/CsvTable.h"
#include "voltguard/prediction/PredictionModelFactory.h"
#include "voltguard/presentation/AppOptions.h"
#include "voltguard/presentation/VoltGuardCLI.h"
#include "voltguard/scheduling/SchedulerEngine.h"
#include "voltguard/scheduling/Strategies.h"

using namespace voltguard;

namespace {

const std::vector<ModelKind> kModels = {ModelKind::FixedFeeder, ModelKind::HistoricalFrequency,
                                        ModelKind::WeightedAdaptive};

/// Copies the sample CSV files into a scratch folder so test exports never touch data/.
/// The folder <test_output>/sample_copy is created by CMake at configure time.
std::string sampleWorkDir() {
    static const std::string dir = [] {
        const std::string d = std::string(VOLTGUARD_TEST_OUTPUT_DIR) + "/sample_copy";
        for (const char* f : {CSVHandler::kAppliancesFile, CSVHandler::kOutagesFile, CSVHandler::kZoneProfilesFile}) {
            std::ifstream in(std::string(VOLTGUARD_SAMPLE_DATA_DIR) + "/" + f, std::ios::binary);
            std::ofstream out(d + "/" + f, std::ios::binary | std::ios::trunc);
            out << in.rdbuf();
        }
        return d;
    }();
    return dir;
}

SchedulerEngine loadedEngine() {
    SchedulerEngine e{CSVHandler(sampleWorkDir())};
    e.loadData();
    return e;
}

}  // namespace

TEST_CASE("Sample data loads without validation errors") {
    SchedulerEngine e = loadedEngine();
    CHECK(e.isReady());
    CHECK_EQ(e.validationReport().errorCount(), 0);
    CHECK_EQ(e.zones().size(), std::size_t(4));
    CHECK_EQ(e.household().applianceCount(), std::size_t(8));
    for (const auto& s : e.zoneSummaries()) {
        CHECK(s.observedDays >= 20);
    }
}

TEST_CASE("All 3 models x 3 strategies x 4 zones: valid plan and exported CSV") {
    SchedulerEngine e = loadedEngine();
    int runs = 0;
    for (const auto& zone : e.zones()) {
        e.selectZone(zone.zoneId());
        for (ModelKind m : kModels) {
            e.selectModel(m);
            for (StrategyKind k : StrategyFactory::allKinds()) {
                e.selectStrategy(k);
                const PlanResult plan = e.generatePlan();
                ++runs;
                CHECK(plan.auditProblems.empty());
                CHECK_EQ(plan.schedule.blocks().size(), e.household().applianceCount());
                CHECK(plan.schedule.peakLoad() <= e.household().maxLoadWatts());
                CHECK_EQ(plan.risk.zoneId(), zone.zoneId());
                CHECK_EQ(plan.schedule.zoneId(), zone.zoneId());
                CHECK(plan.schedule.scheduledCount() >= 6);

                const std::string file = "it_" + zone.zoneId() + "_" + std::to_string(static_cast<int>(m)) + "_" +
                                         std::to_string(static_cast<int>(k)) + ".csv";
                const CsvTable t = CsvTable::readFile(e.exportSchedule(plan.schedule, file));
                CHECK_EQ(t.rows().size(), e.household().applianceCount());
                for (const auto& row : t.rows()) {
                    CHECK_EQ(t.value(row, "ZoneId"), zone.zoneId());
                    CHECK_EQ(t.value(row, "Strategy"), e.strategy().name());
                    CHECK_EQ(t.value(row, "PredictionModel"), e.model().name());
                }
            }
        }
    }
    CHECK_EQ(runs, 36);
}

TEST_CASE("Predictions and schedules reflect the selected zone") {
    SchedulerEngine e = loadedEngine();
    e.selectModel(ModelKind::HistoricalFrequency);
    e.selectStrategy(StrategyKind::MinimizeDisruption);
    e.selectZone("A");
    const PlanResult a = e.generatePlan();
    e.selectZone("B");
    const PlanResult b = e.generatePlan();

    int differentSlots = 0;
    for (int t = 0; t < kSlotsPerDay; ++t) {
        if (std::abs(a.risk.risk(t) - b.risk.risk(t)) > 1.0) ++differentSlots;
    }
    CHECK(differentSlots > 10);

    // Zone A: morning and afternoon outages. Zone B: evening outages.
    const int morning = TimeSlot::parseClock("08:15") / kMinutesPerSlot;
    const int evening = TimeSlot::parseClock("20:00") / kMinutesPerSlot;
    CHECK(a.risk.risk(morning) >= kHighRiskThreshold);
    CHECK(b.risk.risk(morning) < kModerateRiskThreshold);
    CHECK(b.risk.risk(evening) >= kHighRiskThreshold);

    int movedAppliances = 0;
    for (const auto& blk : a.schedule.blocks()) {
        const ScheduleBlock* other = b.schedule.findBlock(blk.applianceId);
        if (blk.slot && other && other->slot && *blk.slot != *other->slot) ++movedAppliances;
    }
    CHECK(movedAppliances >= 1);

    // Fixed feeder ignores the zone's history, so both zones get the same risk.
    e.selectModel(ModelKind::FixedFeeder);
    e.selectZone("A");
    const RiskProfile fa = e.predict();
    e.selectZone("B");
    const RiskProfile fb = e.predict();
    for (int t = 0; t < kSlotsPerDay; ++t) CHECK_NEAR(fa.risk(t), fb.risk(t), 1e-9);
}

TEST_CASE("Weighted model reacts to Zone A's recent evening outages") {
    SchedulerEngine e = loadedEngine();
    e.selectZone("A");
    e.selectModel(ModelKind::HistoricalFrequency);
    const RiskProfile h = e.predict();
    e.selectModel(ModelKind::WeightedAdaptive);
    const RiskProfile w = e.predict();
    const int evening = TimeSlot::parseClock("20:15") / kMinutesPerSlot;
    CHECK(w.risk(evening) > h.risk(evening) + 30.0);
    CHECK(w.daysAnalysed() <= 7);
}

TEST_CASE("Comparison reports all strategies for the selected zone") {
    SchedulerEngine e = loadedEngine();
    e.selectZone("D");
    const auto rows = e.compareStrategies();
    CHECK_EQ(rows.size(), std::size_t(3));
    std::set<std::string> names;
    for (const auto& r : rows) {
        names.insert(r.strategyName);
        CHECK(r.peakLoadWatts <= e.household().maxLoadWatts());
        CHECK_EQ(r.scheduled + r.unscheduled, 8);
        CHECK(r.totalRiskExposure >= 0.0);
    }
    CHECK_EQ(names.size(), std::size_t(3));
}

TEST_CASE("Engine reports zone errors clearly") {
    SchedulerEngine e = loadedEngine();
    CHECK_THROWS(e.generatePlan(), ConfigurationException);  // no zone selected yet
    CHECK_THROWS(e.selectZone("Z"), ZoneNotFoundException);
    CHECK_THROWS(e.setMaxLoadWatts(10), ConfigurationException);
}

TEST_CASE("Invalid input files: bad rows are excluded, the rest still schedules") {
    SchedulerEngine e{CSVHandler(std::string(VOLTGUARD_FIXTURE_DIR) + "/invalid")};
    const ValidationReport& r = e.loadData();
    CHECK(r.errorCount() > 10);
    CHECK(e.isReady());
    CHECK_EQ(e.household().applianceCount(), std::size_t(3));
    e.selectZone("A");
    e.selectModel(ModelKind::HistoricalFrequency);
    const RiskProfile risk = e.predict();
    CHECK_EQ(risk.daysAnalysed(), 2);  // 05-01 and 05-05 are the valid Zone A days
    e.selectZone("E");                 // exists but has no records
    CHECK_THROWS(e.predict(), InsufficientDataException);
    e.selectModel(ModelKind::FixedFeeder);
    CHECK_NOTHROW(e.predict());
}

TEST_CASE("Interactive CLI: zone menu, schedule generation, export, exit") {
    SchedulerEngine e{CSVHandler(sampleWorkDir())};
    // zone 1 (A) -> generate schedule -> compare (no details) -> change model to historical -> exit
    std::istringstream in("1\n1\n2\nn\n4\n2\n7\n0\n");
    std::ostringstream out;
    VoltGuardCLI cli(e, in, out);
    CHECK_EQ(cli.run(), 0);
    const std::string text = out.str();
    CHECK(text.find("Welcome to VoltGuard!") != std::string::npos);
    CHECK(text.find("Select Your Geographical Zone:") != std::string::npos);
    CHECK(text.find("1. Zone A - Residential Area 1") != std::string::npos);
    CHECK(text.find("4. Zone D - Mixed-Use Area") != std::string::npos);
    CHECK(text.find("Generated Daily Schedule") != std::string::npos);
    CHECK(text.find("Exported schedule to") != std::string::npos);
    CHECK(text.find("STRATEGY COMPARISON") != std::string::npos);
    CHECK(text.find("Model set to Historical Frequency") != std::string::npos);
    CHECK(text.find("ZONE-WISE HISTORICAL OUTAGE SUMMARY") != std::string::npos);
    CHECK(text.find("Goodbye") != std::string::npos);
}

TEST_CASE("Interactive CLI rejects invalid menu input and survives end of input") {
    SchedulerEngine e{CSVHandler(sampleWorkDir())};
    std::istringstream in("9\nabc\n2\n");  // invalid, invalid, zone B, then EOF
    std::ostringstream out;
    VoltGuardCLI cli(e, in, out);
    CHECK_EQ(cli.run(), 0);
    CHECK(out.str().find("Please enter a whole number from 1 to 4") != std::string::npos);
    CHECK(out.str().find("Selected Zone B") != std::string::npos);
}

TEST_CASE("Batch mode runs one plan and exports it") {
    AppOptions o = AppOptions::parse({"--data", sampleWorkDir(), "--zone", "C", "--model", "historical", "--strategy",
                                      "peak", "--max-load", "3000", "--compare", "--output", "batch_schedule.csv"});
    std::ostringstream out;
    CHECK_EQ(runBatch(o, out), 0);
    CHECK(out.str().find("Zone C - Commercial Area") != std::string::npos);
    CHECK(out.str().find("Peak-Load-Balancing") != std::string::npos);
    const CsvTable t = CsvTable::readFile(sampleWorkDir() + "/batch_schedule.csv");
    CHECK_EQ(t.rows().size(), std::size_t(8));
    CHECK_THROWS(AppOptions::parse({"--bogus"}), ConfigurationException);
    CHECK_THROWS(AppOptions::parse({"--model", "neural"}), ConfigurationException);
}
