#pragma once
/**
 * @file SchedulerEngine.h
 * @brief Business-logic façade used by the presentation layer.
 *
 * Data flow (proposal G.1):
 *   CSV files -> CSVHandler + DataValidator -> SpatialRiskAnalyzer (selected zone)
 *   -> PredictionModel -> ScheduleStrategy (+ ConstraintChecker, ConflictResolver)
 *   -> Schedule -> presentation layer and GeneratedSchedule.csv
 *
 * SchedulerEngine composes the analyzer, the household profile, the selected
 * prediction model and the selected strategy. Model and strategy are held as
 * std::unique_ptr to their abstract base classes and can be swapped at runtime.
 */

#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "voltguard/data/CSVHandler.h"
#include "voltguard/data/ValidationReport.h"
#include "voltguard/models/HouseholdProfile.h"
#include "voltguard/models/RiskProfile.h"
#include "voltguard/models/Schedule.h"
#include "voltguard/prediction/PredictionModel.h"
#include "voltguard/scheduling/ScheduleComparator.h"
#include "voltguard/scheduling/ScheduleStrategy.h"
#include "voltguard/spatial/SpatialRiskAnalyzer.h"

namespace voltguard {

/// Everything the presentation layer needs to show one generated plan.
struct PlanResult {
    ZoneProfile zone;
    RiskProfile risk;
    std::vector<OutageWindow> windows;
    Schedule schedule;
    std::vector<std::string> auditProblems;  ///< Must be empty; checked after every run.
};

class SchedulerEngine {
public:
    explicit SchedulerEngine(CSVHandler csvHandler);

    /// (Re)loads and validates all CSV input. Returns the validation report.
    const ValidationReport& loadData();

    /// True when at least one zone and one appliance were loaded.
    bool isReady() const noexcept;

    const ValidationReport& validationReport() const noexcept { return report_; }
    const std::string& dataDirectory() const noexcept { return csv_.dataDirectory(); }

    // ---- Geographical zone ---------------------------------------------------------
    const std::vector<ZoneProfile>& zones() const noexcept { return analyzer_.zones(); }
    std::vector<ZoneSummary> zoneSummaries() const { return analyzer_.summaries(); }
    /// Throws ZoneNotFoundException.
    void selectZone(const std::string& zoneId);
    std::optional<ZoneProfile> selectedZone() const;

    // ---- Prediction model and strategy ---------------------------------------------
    void selectModel(ModelKind kind);
    const PredictionModel& model() const noexcept { return *model_; }
    void selectStrategy(StrategyKind kind);
    const ScheduleStrategy& strategy() const noexcept { return *strategy_; }

    // ---- Household configuration ---------------------------------------------------
    const HouseholdProfile& household() const noexcept { return household_; }
    /// Throws ConfigurationException.
    void setMaxLoadWatts(int watts);
    /// Also rebuilds the Fixed Feeder model if it is selected.
    void setFeederPattern(const FeederPattern& pattern);

    // ---- Workflow ------------------------------------------------------------------
    /// Throws ConfigurationException when no zone is selected, plus model exceptions.
    RiskProfile predict() const;
    PlanResult generatePlan() const;
    std::vector<ComparisonRow> compareStrategies() const;
    /// Writes GeneratedSchedule.csv (or another name) through the data layer.
    std::string exportSchedule(const Schedule& schedule, const std::string& fileName = CSVHandler::kScheduleFile) const;

private:
    const std::string& requireZone() const;

    CSVHandler csv_;
    ValidationReport report_;
    SpatialRiskAnalyzer analyzer_;
    HouseholdProfile household_;
    std::unique_ptr<PredictionModel> model_;
    std::unique_ptr<ScheduleStrategy> strategy_;
    std::optional<std::string> zoneId_;
};

}  // namespace voltguard
