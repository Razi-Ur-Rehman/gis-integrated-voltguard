#pragma once
/**
 * @file AppOptions.h
 * @brief Command-line options. Without --zone the program runs interactively;
 *        with --zone it runs once in batch mode (useful for demos and testing).
 */

#include <optional>
#include <ostream>
#include <string>
#include <vector>

namespace voltguard {

struct AppOptions {
    std::optional<std::string> dataDir;
    std::optional<std::string> zoneId;
    std::string model = "weighted";
    std::string strategy = "disruption";
    std::optional<int> maxLoadWatts;
    std::optional<std::string> feeder;  ///< "HH:MM,LENGTH,CYCLE"
    std::string outputFile = "GeneratedSchedule.csv";
    bool compare = false;
    bool timeline = true;
    bool listZones = false;
    bool help = false;

    /// Throws ConfigurationException on an unknown or incomplete option.
    static AppOptions parse(const std::vector<std::string>& args);
    static void printUsage(std::ostream& out);

    bool batchMode() const noexcept { return zoneId.has_value() || listZones; }
};

/// Picks the data directory: --data if given, otherwise the first of
/// ./data, ../data, ../../data that contains Appliances.csv.
std::string resolveDataDirectory(const AppOptions& options);

/// Runs one non-interactive plan. Returns the exit code.
int runBatch(const AppOptions& options, std::ostream& out);

}  // namespace voltguard
