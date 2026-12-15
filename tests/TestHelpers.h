#pragma once
/**
 * @file TestHelpers.h
 * @brief Shared builders for test inputs.
 */

#include <memory>
#include <string>
#include <vector>

#include "voltguard/models/ApplianceFactory.h"
#include "voltguard/models/HouseholdProfile.h"
#include "voltguard/models/OutageRecord.h"
#include "voltguard/models/RiskProfile.h"

#ifndef VOLTGUARD_SAMPLE_DATA_DIR
#define VOLTGUARD_SAMPLE_DATA_DIR "data"
#endif
#ifndef VOLTGUARD_FIXTURE_DIR
#define VOLTGUARD_FIXTURE_DIR "tests/fixtures"
#endif
#ifndef VOLTGUARD_TEST_OUTPUT_DIR
#define VOLTGUARD_TEST_OUTPUT_DIR "."
#endif

namespace testutil {

using namespace voltguard;

inline std::unique_ptr<Appliance> make(const std::string& category, const std::string& id, int watts, int minutes,
                                       int priority, const std::string& from, const std::string& to) {
    return ApplianceFactory::create(category, id, id + " name", watts, minutes, priority, TimeSlot::withinClock(from, to));
}

inline OutageRecord outage(const std::string& date, const std::string& from, const std::string& to,
                           const std::string& zone) {
    return OutageRecord(Date::parse(date), TimeSlot::coveringClock(from, to), zone);
}

/// Risk profile with the given percent inside [from, to) and 0 elsewhere.
inline RiskProfile riskWindow(const std::string& from, const std::string& to, double percent) {
    RiskProfile r("Test", "T");
    const TimeSlot w = TimeSlot::coveringClock(from, to);
    for (int t = w.start(); t < w.end(); ++t) {
        r.setRisk(t, percent);
    }
    return r;
}

}  // namespace testutil
