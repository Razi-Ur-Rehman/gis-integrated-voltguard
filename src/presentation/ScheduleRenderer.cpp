#include "voltguard/presentation/ScheduleRenderer.h"

#include <algorithm>

#include "voltguard/core/StringUtils.h"

namespace voltguard {

namespace {
constexpr std::size_t kWidth = 92;

char riskSymbol(double risk) {
    switch (classifyRisk(risk)) {
        case RiskLevel::High:
            return 'X';
        case RiskLevel::Moderate:
            return 'o';
        case RiskLevel::Low:
        default:
            return risk > 0.0 ? '.' : ' ';
    }
}

std::string joinNames(const std::vector<std::string>& names) {
    // An appliance appears once per quarter-hour it runs; list each name only once.
    std::vector<std::string> unique;
    for (const auto& n : names) {
        if (std::find(unique.begin(), unique.end(), n) == unique.end()) {
            unique.push_back(n);
        }
    }
    std::string text;
    for (const auto& n : unique) {
        text += (text.empty() ? "" : ", ") + n;
    }
    return text.empty() ? "-" : text;
}
}  // namespace

void ScheduleRenderer::banner() const {
    out_ << str::repeat('=', kWidth) << '\n'
         << "   VOLTGUARD: GIS-INTEGRATED SMART LOAD-SHEDDING & APPLIANCE SCHEDULE OPTIMIZER\n"
         << str::repeat('=', kWidth) << '\n';
}

void ScheduleRenderer::heading(const std::string& title) const {
    out_ << '\n' << str::repeat('-', kWidth) << '\n' << ' ' << title << '\n' << str::repeat('-', kWidth) << '\n';
}

void ScheduleRenderer::plan(const PlanResult& plan, const HouseholdProfile& household, bool showTimeline) const {
    heading("DAILY APPLIANCE PLAN");
    out_ << "Geographical Zone        : " << plan.zone.displayName() << '\n'
         << "Household Max Load Limit : " << household.maxLoadWatts() << " W\n"
         << "Prediction Model         : " << plan.risk.modelName() << '\n'
         << "Optimization Strategy    : " << plan.schedule.strategyName() << '\n'
         << "Data Basis               : " << plan.risk.note() << '\n';
    predictedWindows(plan.risk, plan.windows);
    scheduleTable(plan.schedule);
    if (showTimeline) {
        timeline(plan.schedule, plan.risk);
    }
    scheduleSummary(plan.schedule);
    if (!plan.auditProblems.empty()) {
        out_ << "\n[!] Hard-constraint audit FAILED:\n";
        for (const auto& p : plan.auditProblems) {
            out_ << "    - " << p << '\n';
        }
    } else {
        out_ << "[v] Hard-constraint audit passed (windows, durations, wattage ceiling, no overlaps).\n";
    }
}

void ScheduleRenderer::predictedWindows(const RiskProfile& risk, const std::vector<OutageWindow>& windows) const {
    out_ << "\n[!] Predicted Outage-Risk Windows for " << (risk.zoneId().empty() ? "zone" : "Zone " + risk.zoneId())
         << " (risk >= " << str::fixed(kModerateRiskThreshold, 0) << "%):\n";
    if (windows.empty()) {
        out_ << "    - None. No interval reaches the moderate-risk threshold.\n";
    }
    for (const auto& w : windows) {
        out_ << "    - " << w.slot << "  (" << riskLevelName(w.level) << " risk: peak " << str::fixed(w.peakRisk, 0)
             << "%, average " << str::fixed(w.averageRisk, 0) << "%)\n";
    }
    out_ << "    Note: estimates from supplied rules/records, not a guaranteed utility schedule.\n";
}

void ScheduleRenderer::scheduleTable(const Schedule& schedule) const {
    out_ << "\n[+] Generated Daily Schedule:\n" << str::repeat('-', kWidth) << '\n';
    out_ << str::padRight("Time Window", 14) << "| " << str::padRight("Appliance", 17) << "| "
         << str::padRight("Type", 11) << "| " << str::padRight("Load", 7) << "| " << "Status\n";
    out_ << str::repeat('-', kWidth) << '\n';
    for (const auto& b : schedule.chronological()) {
        const std::string when = b.slot ? b.slot->toString() : "--:-- - --:--";
        out_ << str::padRight(when, 14) << "| " << str::padRight(b.applianceName, 17) << "| "
             << str::padRight(b.categoryLabel, 11) << "| " << str::padLeft(std::to_string(b.powerWatts) + " W", 6)
             << " | " << statusName(b.status) << '\n';
        out_ << "              |   -> " << b.explanation << '\n';
    }
    out_ << str::repeat('-', kWidth) << '\n';
}

void ScheduleRenderer::timeline(const Schedule& schedule, const RiskProfile& risk) const {
    constexpr int kBarWidth = 20;
    out_ << "\n[#] 24-Hour Timeline  (risk per 15 min: ' ' none, '.' low, 'o' moderate, 'X' high)\n";
    out_ << "Hour  | Risk | Peak Load | " << str::padRight("Load bar (0-" + std::to_string(schedule.maxLoadWatts()) + " W)", kBarWidth)
         << " | Running appliances\n";
    out_ << str::repeat('-', kWidth) << '\n';
    for (int hour = 0; hour < 24; ++hour) {
        std::string riskCells;
        int peak = 0;
        std::vector<std::string> names;
        for (int q = 0; q < 4; ++q) {
            const int slot = hour * 4 + q;
            riskCells += riskSymbol(risk.risk(slot));
            peak = std::max(peak, schedule.loadAt(slot));
            for (auto& n : schedule.activeAt(slot)) {
                names.push_back(n);
            }
        }
        const int filled = schedule.maxLoadWatts() > 0
                               ? static_cast<int>(static_cast<double>(peak) / schedule.maxLoadWatts() * kBarWidth + 0.5)
                               : 0;
        const std::string bar = str::repeat('#', static_cast<std::size_t>(std::min(filled, kBarWidth)));
        out_ << TimeSlot::slotToClock(hour * 4) << " | " << riskCells << " | "
             << str::padLeft(std::to_string(peak) + " W", 9) << " | " << str::padRight(bar, kBarWidth) << " | "
             << joinNames(names) << '\n';
    }
    out_ << str::repeat('-', kWidth) << '\n';
}

void ScheduleRenderer::scheduleSummary(const Schedule& schedule) const {
    const int total = static_cast<int>(schedule.blocks().size());
    out_ << "Summary: " << schedule.scheduledCount() << " of " << total << " tasks scheduled, "
         << schedule.unscheduledCount() << " unscheduled, " << schedule.riskWarningCount()
         << " with outage-risk warning\n"
         << "         Peak simultaneous load " << schedule.peakLoad() << " W of " << schedule.maxLoadWatts()
         << " W; total outage-risk exposure " << str::fixed(schedule.totalRiskExposure(), 2) << " risk-hours\n";
}

void ScheduleRenderer::comparison(const std::vector<ComparisonRow>& rows, const ZoneProfile& zone,
                                  const RiskProfile& risk) const {
    heading("STRATEGY COMPARISON - " + zone.displayName() + " (" + risk.modelName() + ")");
    out_ << str::padRight("Strategy", 22) << "| " << str::padRight("Scheduled", 10) << "| "
         << str::padRight("Unscheduled", 12) << "| " << str::padRight("Risk warnings", 14) << "| "
         << str::padRight("Peak load", 10) << "| Outage-risk exposure\n";
    out_ << str::repeat('-', kWidth) << '\n';
    for (const auto& r : rows) {
        out_ << str::padRight(r.strategyName, 22) << "| "
             << str::padRight(std::to_string(r.scheduled) + "/" + std::to_string(r.scheduled + r.unscheduled), 10)
             << "| " << str::padRight(std::to_string(r.unscheduled), 12) << "| "
             << str::padRight(std::to_string(r.riskWarnings), 14) << "| "
             << str::padRight(std::to_string(r.peakLoadWatts) + " W", 10) << "| "
             << str::fixed(r.totalRiskExposure, 2) << " risk-hours\n";
    }
    out_ << str::repeat('-', kWidth) << '\n';
    out_ << "Exposure = sum over grid-dependent task intervals of (risk% / 100) x 0.25 h. Lower is better.\n"
         << "The comparison shows trade-offs; no strategy is best for every household.\n";
}

void ScheduleRenderer::zoneSummaries(const std::vector<ZoneSummary>& summaries) const {
    heading("ZONE-WISE HISTORICAL OUTAGE SUMMARY (from QGIS-prepared Outages.csv)");
    out_ << str::padRight("Zone", 34) << "| " << str::padRight("Records", 8) << "| " << str::padRight("Days", 5) << "| "
         << str::padRight("Avg outage h/day", 17) << "| Busiest hour\n";
    out_ << str::repeat('-', kWidth) << '\n';
    for (const auto& s : summaries) {
        out_ << str::padRight("Zone " + s.zoneId + " - " + s.zoneName, 34) << "| "
             << str::padRight(std::to_string(s.recordCount), 8) << "| " << str::padRight(std::to_string(s.observedDays), 5)
             << "| " << str::padRight(str::fixed(s.avgOutageHoursPerDay, 2), 17) << "| "
             << (s.busiestHour >= 0 ? TimeSlot::slotToClock(s.busiestHour * 4) + "-" +
                                          TimeSlot::slotToClock(s.busiestHour * 4 + 4)
                                    : std::string("-"))
             << '\n';
    }
    out_ << str::repeat('-', kWidth) << '\n';
}

void ScheduleRenderer::appliances(const HouseholdProfile& household) const {
    heading("HOUSEHOLD APPLIANCES (Appliances.csv)");
    out_ << str::padRight("Id", 5) << "| " << str::padRight("Name", 17) << "| " << str::padRight("Type", 11) << "| "
         << str::padRight("Load", 7) << "| " << str::padRight("Duration", 9) << "| " << str::padRight("Priority", 9)
         << "| Allowed window\n";
    out_ << str::repeat('-', kWidth) << '\n';
    for (const Appliance* a : household.appliances()) {
        out_ << str::padRight(a->id(), 5) << "| " << str::padRight(a->name(), 17) << "| "
             << str::padRight(a->categoryLabel(), 11) << "| " << str::padRight(std::to_string(a->powerWatts()) + " W", 7)
             << "| " << str::padRight(std::to_string(a->durationMinutes()) + " min", 9) << "| "
             << str::padRight("P" + std::to_string(a->priority()), 9) << "| " << a->window() << '\n';
    }
    out_ << str::repeat('-', kWidth) << '\n';
}

void ScheduleRenderer::validation(const ValidationReport& report, bool detailed) const {
    if (report.clean()) {
        out_ << "[v] All CSV records passed validation.\n";
        return;
    }
    out_ << "[!] Data validation: " << report.errorCount() << " error(s), " << report.warningCount()
         << " warning(s). Invalid records were excluded.\n";
    if (detailed) {
        for (const auto& issue : report.issues()) {
            out_ << "    " << issue.toString() << '\n';
        }
    }
}

}  // namespace voltguard
