#include "voltguard/presentation/AppOptions.h"

#include <fstream>

#include "voltguard/core/Exceptions.h"
#include "voltguard/core/StringUtils.h"
#include "voltguard/data/CSVHandler.h"
#include "voltguard/prediction/PredictionModelFactory.h"
#include "voltguard/presentation/ScheduleRenderer.h"
#include "voltguard/scheduling/SchedulerEngine.h"
#include "voltguard/scheduling/Strategies.h"

namespace voltguard {

AppOptions AppOptions::parse(const std::vector<std::string>& args) {
    AppOptions o;
    auto needValue = [&](std::size_t& i) -> std::string {
        if (i + 1 >= args.size()) {
            throw ConfigurationException("Option " + args[i] + " needs a value");
        }
        return args[++i];
    };
    for (std::size_t i = 0; i < args.size(); ++i) {
        const std::string& a = args[i];
        if (a == "--help" || a == "-h") {
            o.help = true;
        } else if (a == "--data") {
            o.dataDir = needValue(i);
        } else if (a == "--zone") {
            o.zoneId = needValue(i);
        } else if (a == "--model") {
            o.model = needValue(i);
            PredictionModelFactory::parseKind(o.model);  // validate early
        } else if (a == "--strategy") {
            o.strategy = needValue(i);
            StrategyFactory::parseKind(o.strategy);
        } else if (a == "--max-load") {
            int watts = 0;
            const std::string v = needValue(i);
            if (!str::tryParseInt(v, watts)) {
                throw ConfigurationException("--max-load expects a whole number of watts, got '" + v + "'");
            }
            o.maxLoadWatts = watts;
        } else if (a == "--feeder") {
            o.feeder = needValue(i);
        } else if (a == "--output") {
            o.outputFile = needValue(i);
        } else if (a == "--compare") {
            o.compare = true;
        } else if (a == "--no-timeline") {
            o.timeline = false;
        } else if (a == "--list-zones") {
            o.listZones = true;
        } else {
            throw ConfigurationException("Unknown option '" + a + "' (use --help)");
        }
    }
    return o;
}

void AppOptions::printUsage(std::ostream& out) {
    out << "Usage: voltguard [options]\n\n"
        << "Without --zone the program starts the interactive menu.\n\n"
        << "  --data DIR            Folder with Appliances.csv, Outages.csv, ZoneProfiles.csv\n"
        << "  --zone ID             Run once for this zone (batch mode)\n"
        << "  --model NAME          fixed | historical | weighted        (default weighted)\n"
        << "  --strategy NAME       priority | peak | disruption         (default disruption)\n"
        << "  --max-load W          Household wattage ceiling            (default 2500)\n"
        << "  --feeder HH:MM,L,C    Fixed feeder pattern: start, length, repeat (minutes)\n"
        << "  --output FILE         Schedule file name inside DIR        (default GeneratedSchedule.csv)\n"
        << "  --compare             Also compare all three strategies\n"
        << "  --no-timeline         Hide the 24-hour timeline\n"
        << "  --list-zones          Print the zone summary and exit\n"
        << "  --help                Show this text\n";
}

std::string resolveDataDirectory(const AppOptions& options) {
    if (options.dataDir) {
        return *options.dataDir;
    }
    for (const char* candidate : {"data", "../data", "../../data"}) {
        std::ifstream probe(std::string(candidate) + "/" + CSVHandler::kAppliancesFile);
        if (probe) {
            return candidate;
        }
    }
    return "data";
}

namespace {
FeederPattern parseFeeder(const std::string& text) {
    const auto parts = str::split(text, ',');
    int length = 0;
    int cycle = 0;
    if (parts.size() != 3 || !str::tryParseInt(parts[1], length) || !str::tryParseInt(parts[2], cycle)) {
        throw ConfigurationException("--feeder expects HH:MM,LENGTH,CYCLE (for example 09:00,60,240)");
    }
    return FeederPattern(str::trim(parts[0]), length, cycle);
}
}  // namespace

int runBatch(const AppOptions& options, std::ostream& out) {
    ScheduleRenderer renderer(out);
    SchedulerEngine engine{CSVHandler(resolveDataDirectory(options))};
    renderer.banner();
    renderer.validation(engine.loadData(), true);
    if (!engine.isReady()) {
        out << "[x] VoltGuard needs at least one valid zone and one valid appliance.\n";
        return 1;
    }
    if (options.listZones) {
        renderer.zoneSummaries(engine.zoneSummaries());
        if (!options.zoneId) {
            return 0;
        }
    }
    if (options.maxLoadWatts) {
        engine.setMaxLoadWatts(*options.maxLoadWatts);
    }
    if (options.feeder) {
        engine.setFeederPattern(parseFeeder(*options.feeder));
    }
    engine.selectModel(PredictionModelFactory::parseKind(options.model));
    engine.selectStrategy(StrategyFactory::parseKind(options.strategy));
    engine.selectZone(*options.zoneId);

    const PlanResult plan = engine.generatePlan();
    renderer.plan(plan, engine.household(), options.timeline);
    out << "[v] Exported schedule to: " << engine.exportSchedule(plan.schedule, options.outputFile) << '\n';

    if (options.compare) {
        renderer.comparison(engine.compareStrategies(), plan.zone, plan.risk);
    }
    return plan.auditProblems.empty() ? 0 : 2;
}

}  // namespace voltguard
