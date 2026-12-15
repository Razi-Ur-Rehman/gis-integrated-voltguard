#pragma once
/**
 * @file VoltGuardCLI.h
 * @brief Interactive command-line interface (presentation layer).
 *
 * Responsibilities: zone selection, model/strategy selection, household
 * settings, showing plans and comparisons. All work is delegated to
 * SchedulerEngine; the CLI never touches CSV files itself.
 */

#include <istream>
#include <ostream>

#include "voltguard/presentation/ConsoleInput.h"
#include "voltguard/presentation/ScheduleRenderer.h"
#include "voltguard/scheduling/SchedulerEngine.h"

namespace voltguard {

class VoltGuardCLI {
public:
    VoltGuardCLI(SchedulerEngine& engine, std::istream& in, std::ostream& out);

    /// Runs the interactive session. Returns the process exit code.
    int run();

private:
    // Menu actions
    void selectZoneMenu();
    void selectModelMenu();
    void selectStrategyMenu();
    void householdSettingsMenu();
    void generateSchedule();
    void compareStrategies();
    void reloadData();

    void printStatusLine() const;
    int mainMenuChoice();

    SchedulerEngine& engine_;
    std::ostream& out_;
    ConsoleInput input_;
    ScheduleRenderer renderer_;
};

}  // namespace voltguard
