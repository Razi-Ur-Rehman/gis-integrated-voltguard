#include "voltguard/presentation/VoltGuardCLI.h"

#include "voltguard/core/Exceptions.h"
#include "voltguard/core/StringUtils.h"
#include "voltguard/prediction/PredictionModelFactory.h"
#include "voltguard/scheduling/Strategies.h"

namespace voltguard {

VoltGuardCLI::VoltGuardCLI(SchedulerEngine& engine, std::istream& in, std::ostream& out)
    : engine_(engine), out_(out), input_(in, out), renderer_(out) {}

int VoltGuardCLI::run() {
    renderer_.banner();
    out_ << "Welcome to VoltGuard!\n";
    out_ << "Loading data from: " << engine_.dataDirectory() << "\n";
    try {
        renderer_.validation(engine_.loadData(), false);
        if (!engine_.isReady()) {
            renderer_.validation(engine_.validationReport(), true);
            out_ << "[x] VoltGuard needs at least one valid zone and one valid appliance. Fix the CSV files and retry.\n";
            return 1;
        }
        out_ << "Loaded " << engine_.zones().size() << " zones and " << engine_.household().applianceCount()
             << " appliances.\n";

        selectZoneMenu();  // the proposal requires a zone before any schedule is generated

        while (true) {
            const int choice = mainMenuChoice();
            try {
                switch (choice) {
                    case 1: generateSchedule(); break;
                    case 2: compareStrategies(); break;
                    case 3: selectZoneMenu(); break;
                    case 4: selectModelMenu(); break;
                    case 5: selectStrategyMenu(); break;
                    case 6: householdSettingsMenu(); break;
                    case 7: renderer_.zoneSummaries(engine_.zoneSummaries()); break;
                    case 8: renderer_.appliances(engine_.household()); break;
                    case 9: renderer_.validation(engine_.validationReport(), true); break;
                    case 10: reloadData(); break;
                    case 0:
                        out_ << "Goodbye. Stay powered!\n";
                        return 0;
                    default: break;
                }
            } catch (const InputClosedException&) {
                throw;
            } catch (const VoltGuardException& e) {
                // Recoverable problems (missing zone records, bad settings, file errors).
                out_ << "[x] " << e.what() << '\n';
            }
        }
    } catch (const InputClosedException&) {
        out_ << "Input closed. Exiting VoltGuard.\n";
        return 0;
    }
}

void VoltGuardCLI::printStatusLine() const {
    const auto zone = engine_.selectedZone();
    out_ << "Zone: " << (zone ? zone->displayName() : "(none)") << " | Model: " << engine_.model().name()
         << " | Strategy: " << engine_.strategy().name() << " | Max load: " << engine_.household().maxLoadWatts()
         << " W\n";
}

int VoltGuardCLI::mainMenuChoice() {
    renderer_.heading("MAIN MENU");
    printStatusLine();
    out_ << " 1. Generate daily schedule (and export to GeneratedSchedule.csv)\n"
         << " 2. Compare scheduling strategies\n"
         << " 3. Change geographical zone\n"
         << " 4. Select outage-prediction model\n"
         << " 5. Select scheduling strategy\n"
         << " 6. Household settings (load limit, feeder pattern)\n"
         << " 7. View zone-wise outage summary (GIS)\n"
         << " 8. View household appliances\n"
         << " 9. View data validation report\n"
         << "10. Reload CSV data\n"
         << " 0. Exit\n";
    return input_.readInt("Enter your choice: ", 0, 10);
}

void VoltGuardCLI::selectZoneMenu() {
    const auto& zones = engine_.zones();
    out_ << "\nSelect Your Geographical Zone:\n";
    for (std::size_t i = 0; i < zones.size(); ++i) {
        out_ << (i + 1) << ". " << zones[i].displayName() << '\n';
    }
    const int choice = input_.readInt("Enter your choice: ", 1, static_cast<int>(zones.size()));
    engine_.selectZone(zones[static_cast<std::size_t>(choice - 1)].zoneId());
    const ZoneSummary s = engine_.zoneSummaries()[static_cast<std::size_t>(choice - 1)];
    out_ << "[v] Selected " << zones[static_cast<std::size_t>(choice - 1)].displayName() << " (" << s.observedDays
         << " observed days, " << s.recordCount << " outage records).\n";
    if (s.observedDays == 0) {
        out_ << "[!] This zone has no outage records; only the Fixed Feeder model can be used.\n";
    }
}

void VoltGuardCLI::selectModelMenu() {
    out_ << "\nSelect Outage-Prediction Model:\n"
         << "1. " << PredictionModelFactory::displayName(ModelKind::FixedFeeder) << "  ("
         << engine_.household().feederPattern().toString() << ")\n"
         << "2. " << PredictionModelFactory::displayName(ModelKind::HistoricalFrequency)
         << "  (all records of the selected zone)\n"
         << "3. " << PredictionModelFactory::displayName(ModelKind::WeightedAdaptive)
         << "  (last 7 days of the selected zone, recent days weigh more)\n";
    const int choice = input_.readInt("Enter your choice: ", 1, 3);
    engine_.selectModel(static_cast<ModelKind>(choice - 1));
    out_ << "[v] Model set to " << engine_.model().name() << ".\n";
}

void VoltGuardCLI::selectStrategyMenu() {
    out_ << "\nSelect Scheduling Strategy:\n";
    int i = 1;
    for (StrategyKind kind : StrategyFactory::allKinds()) {
        const auto s = StrategyFactory::create(kind);
        out_ << i++ << ". " << s->name() << " - " << s->description() << '\n';
    }
    const int choice = input_.readInt("Enter your choice: ", 1, 3);
    engine_.selectStrategy(StrategyFactory::allKinds()[static_cast<std::size_t>(choice - 1)]);
    out_ << "[v] Strategy set to " << engine_.strategy().name() << ".\n";
}

void VoltGuardCLI::householdSettingsMenu() {
    const HouseholdProfile& h = engine_.household();
    out_ << "\nHousehold settings (press Enter to keep the current value)\n";
    const int load = input_.readIntOrDefault("Maximum household load in watts (" + std::to_string(HouseholdProfile::kMinLoadWatts) +
                                                 "-" + std::to_string(HouseholdProfile::kMaxLoadWatts) + ")",
                                             HouseholdProfile::kMinLoadWatts, HouseholdProfile::kMaxLoadWatts,
                                             h.maxLoadWatts());
    engine_.setMaxLoadWatts(load);

    if (input_.confirm("Change the fixed feeder pattern (" + h.feederPattern().toString() + ")?", false)) {
        const FeederPattern& p = h.feederPattern();
        while (true) {
            const std::string anchor =
                input_.readClockOrDefault("  Start time of one known outage", TimeSlot::formatMinutes(p.anchorMinutes()));
            const int length = input_.readIntOrDefault("  Outage length in minutes", 15, 720, p.outageMinutes());
            const int cycle = input_.readIntOrDefault("  Repeat every N minutes (0 = once a day)", 0, 1440, p.cycleMinutes());
            try {
                engine_.setFeederPattern(FeederPattern(anchor, length, cycle));
                break;
            } catch (const ConfigurationException& e) {
                out_ << "  [x] " << e.what() << '\n';
            }
        }
    }
    out_ << "[v] Max load " << h.maxLoadWatts() << " W; feeder pattern " << h.feederPattern().toString() << ".\n";
}

void VoltGuardCLI::generateSchedule() {
    const PlanResult plan = engine_.generatePlan();
    renderer_.plan(plan, engine_.household());
    const std::string path = engine_.exportSchedule(plan.schedule);
    out_ << "[v] Exported schedule to: " << path << '\n';
}

void VoltGuardCLI::compareStrategies() {
    const auto rows = engine_.compareStrategies();
    const RiskProfile risk = engine_.predict();
    renderer_.comparison(rows, *engine_.selectedZone(), risk);
    if (input_.confirm("Show the full schedule of each strategy?", false)) {
        for (const auto& r : rows) {
            renderer_.heading(r.strategyName);
            renderer_.scheduleTable(r.schedule);
            renderer_.scheduleSummary(r.schedule);
        }
    }
}

void VoltGuardCLI::reloadData() {
    renderer_.validation(engine_.loadData(), true);
    out_ << "Reloaded " << engine_.zones().size() << " zones and " << engine_.household().applianceCount()
         << " appliances.\n";
    if (!engine_.selectedZone() && !engine_.zones().empty()) {
        out_ << "[!] The previously selected zone is no longer available.\n";
        selectZoneMenu();
    }
}

}  // namespace voltguard
