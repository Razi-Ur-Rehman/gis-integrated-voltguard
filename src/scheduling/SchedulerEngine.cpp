#include "voltguard/scheduling/SchedulerEngine.h"

#include "voltguard/core/Exceptions.h"
#include "voltguard/prediction/PredictionModelFactory.h"
#include "voltguard/scheduling/ConstraintChecker.h"
#include "voltguard/scheduling/Strategies.h"

namespace voltguard {

SchedulerEngine::SchedulerEngine(CSVHandler csvHandler)
    : csv_(std::move(csvHandler)),
      model_(PredictionModelFactory::create(ModelKind::WeightedAdaptive, household_.feederPattern())),
      strategy_(StrategyFactory::create(StrategyKind::MinimizeDisruption)) {}

const ValidationReport& SchedulerEngine::loadData() {
    DataSet data = csv_.loadAll();
    report_ = data.report;
    analyzer_ = SpatialRiskAnalyzer(std::move(data.zones), std::move(data.outages));
    household_.clearAppliances();
    for (auto& a : data.appliances) {
        household_.addAppliance(std::move(a));
    }
    if (zoneId_ && !analyzer_.hasZone(*zoneId_)) {
        zoneId_.reset();
        household_.setZoneId("");
    }
    return report_;
}

bool SchedulerEngine::isReady() const noexcept { return !analyzer_.zones().empty() && household_.applianceCount() > 0; }

void SchedulerEngine::selectZone(const std::string& zoneId) {
    analyzer_.zone(zoneId);  // throws ZoneNotFoundException
    zoneId_ = zoneId;
    household_.setZoneId(zoneId);
}

std::optional<ZoneProfile> SchedulerEngine::selectedZone() const {
    if (!zoneId_) {
        return std::nullopt;
    }
    return analyzer_.zone(*zoneId_);
}

void SchedulerEngine::selectModel(ModelKind kind) { model_ = PredictionModelFactory::create(kind, household_.feederPattern()); }

void SchedulerEngine::selectStrategy(StrategyKind kind) { strategy_ = StrategyFactory::create(kind); }

void SchedulerEngine::setMaxLoadWatts(int watts) { household_.setMaxLoadWatts(watts); }

void SchedulerEngine::setFeederPattern(const FeederPattern& pattern) {
    household_.setFeederPattern(pattern);
    if (model_->kind() == ModelKind::FixedFeeder) {
        model_ = PredictionModelFactory::create(ModelKind::FixedFeeder, pattern);
    }
}

const std::string& SchedulerEngine::requireZone() const {
    if (!zoneId_) {
        throw ConfigurationException("Select a geographical zone before generating a schedule");
    }
    return *zoneId_;
}

RiskProfile SchedulerEngine::predict() const { return analyzer_.predictForZone(requireZone(), *model_); }

PlanResult SchedulerEngine::generatePlan() const {
    if (household_.applianceCount() == 0) {
        throw ConfigurationException("No valid appliances were loaded from Appliances.csv");
    }
    const std::string& zoneId = requireZone();
    RiskProfile risk = predict();
    Schedule schedule = strategy_->generate(household_, risk);
    const ConstraintChecker checker(household_.maxLoadWatts());
    auto problems = checker.audit(schedule, household_);
    auto windows = risk.windows();
    return PlanResult{analyzer_.zone(zoneId), std::move(risk), std::move(windows), std::move(schedule),
                      std::move(problems)};
}

std::vector<ComparisonRow> SchedulerEngine::compareStrategies() const {
    if (household_.applianceCount() == 0) {
        throw ConfigurationException("No valid appliances were loaded from Appliances.csv");
    }
    return ScheduleComparator::compareAll(household_, predict());
}

std::string SchedulerEngine::exportSchedule(const Schedule& schedule, const std::string& fileName) const {
    return csv_.saveSchedule(schedule, fileName);
}

}  // namespace voltguard
