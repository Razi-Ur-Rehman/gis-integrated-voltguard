#pragma once
/**
 * @file FeederPattern.h
 * @brief A known or user-supplied recurring load-shedding pattern, used by the
 *        Fixed Feeder Schedule model. Example: a 60-minute outage every
 *        240 minutes, anchored at 09:00 (gives 01:00, 05:00, 09:00, 13:00 ...).
 */

#include <string>
#include <vector>

#include "voltguard/core/TimeSlot.h"

namespace voltguard {

class FeederPattern {
public:
    /**
     * @param anchorStart    "HH:MM" of one known outage start.
     * @param outageMinutes  Length of each outage (> 0, less than the cycle).
     * @param cycleMinutes   Repeat interval. 0 means the outage happens only once a day.
     * @throws ConfigurationException / InvalidTimeException for invalid values.
     */
    FeederPattern(const std::string& anchorStart = "09:00", int outageMinutes = 60, int cycleMinutes = 240);

    /// All outage intervals of the pattern that fall inside one day.
    std::vector<TimeSlot> intervals() const;

    int anchorMinutes() const noexcept { return anchorMinutes_; }
    int outageMinutes() const noexcept { return outageMinutes_; }
    int cycleMinutes() const noexcept { return cycleMinutes_; }

    /// "60 min every 240 min from 09:00".
    std::string toString() const;

private:
    int anchorMinutes_;
    int outageMinutes_;
    int cycleMinutes_;
};

}  // namespace voltguard
