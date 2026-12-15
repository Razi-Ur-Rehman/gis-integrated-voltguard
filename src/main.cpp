/**
 * @file main.cpp
 * @brief Entry point of VoltGuard. Parses options, then starts either the
 *        interactive CLI or a single batch run.
 */

#include <iostream>
#include <string>
#include <vector>

#include "voltguard/core/Exceptions.h"
#include "voltguard/data/CSVHandler.h"
#include "voltguard/presentation/AppOptions.h"
#include "voltguard/presentation/VoltGuardCLI.h"
#include "voltguard/scheduling/SchedulerEngine.h"

int main(int argc, char* argv[]) {
    using namespace voltguard;
    try {
        const AppOptions options = AppOptions::parse(std::vector<std::string>(argv + 1, argv + argc));
        if (options.help) {
            AppOptions::printUsage(std::cout);
            return 0;
        }
        if (options.batchMode()) {
            return runBatch(options, std::cout);
        }
        SchedulerEngine engine{CSVHandler(resolveDataDirectory(options))};
        VoltGuardCLI cli(engine, std::cin, std::cout);
        return cli.run();
    } catch (const VoltGuardException& e) {
        std::cerr << "[x] " << e.what() << '\n';
        return 1;
    } catch (const std::exception& e) {
        std::cerr << "[x] Unexpected error: " << e.what() << '\n';
        return 3;
    }
}
