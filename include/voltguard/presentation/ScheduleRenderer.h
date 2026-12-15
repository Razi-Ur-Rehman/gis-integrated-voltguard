#pragma once
/**
 * @file ScheduleRenderer.h
 * @brief Formats plans, comparisons and reports as plain-ASCII console text (D.5, D.7).
 *
 * Stateless apart from the output stream; it only reads business objects.
 */

#include <ostream>
#include <vector>

#include "voltguard/data/ValidationReport.h"
#include "voltguard/models/HouseholdProfile.h"
#include "voltguard/scheduling/SchedulerEngine.h"

namespace voltguard {

class ScheduleRenderer {
public:
    explicit ScheduleRenderer(std::ostream& out) : out_(out) {}

    void banner() const;
    void heading(const std::string& title) const;

    /// Full plan: header, predicted windows, schedule table, timeline and summary.
    void plan(const PlanResult& plan, const HouseholdProfile& household, bool showTimeline = true) const;

    void predictedWindows(const RiskProfile& risk, const std::vector<OutageWindow>& windows) const;
    void scheduleTable(const Schedule& schedule) const;
    void timeline(const Schedule& schedule, const RiskProfile& risk) const;
    void scheduleSummary(const Schedule& schedule) const;

    void comparison(const std::vector<ComparisonRow>& rows, const ZoneProfile& zone, const RiskProfile& risk) const;
    void zoneSummaries(const std::vector<ZoneSummary>& summaries) const;
    void appliances(const HouseholdProfile& household) const;
    void validation(const ValidationReport& report, bool detailed) const;

private:
    std::ostream& out_;
};

}  // namespace voltguard
