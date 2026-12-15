#include "voltguard/models/FeederPattern.h"

#include <algorithm>

#include "voltguard/core/Exceptions.h"

namespace voltguard {

FeederPattern::FeederPattern(const std::string& anchorStart, int outageMinutes, int cycleMinutes)
    : anchorMinutes_(TimeSlot::parseClock(anchorStart)), outageMinutes_(outageMinutes), cycleMinutes_(cycleMinutes) {
    if (anchorMinutes_ >= kMinutesPerDay) {
        throw ConfigurationException("Feeder pattern start must be before 24:00");
    }
    if (outageMinutes_ <= 0 || outageMinutes_ > kMinutesPerDay) {
        throw ConfigurationException("Feeder outage length must be between 1 and 1440 minutes");
    }
    if (cycleMinutes_ < 0) {
        throw ConfigurationException("Feeder repeat interval must not be negative");
    }
    if (cycleMinutes_ > 0 && cycleMinutes_ <= outageMinutes_) {
        throw ConfigurationException("Feeder repeat interval must be longer than the outage length");
    }
}

std::vector<TimeSlot> FeederPattern::intervals() const {
    std::vector<TimeSlot> result;
    auto addInterval = [&](int startMin) {
        const int s = std::max(0, startMin);
        const int e = std::min(kMinutesPerDay, startMin + outageMinutes_);
        if (e > s) {
            result.emplace_back(TimeSlot::minutesToSlotFloor(s), TimeSlot::minutesToSlotCeil(e));
        }
    };
    if (cycleMinutes_ == 0) {
        addInterval(anchorMinutes_);
        return result;
    }
    // Walk back to the first repetition that still touches the day, then forward.
    int first = anchorMinutes_;
    while (first - cycleMinutes_ + outageMinutes_ > 0) {
        first -= cycleMinutes_;
    }
    for (int start = first; start < kMinutesPerDay; start += cycleMinutes_) {
        addInterval(start);
    }
    return result;
}

std::string FeederPattern::toString() const {
    std::string text = std::to_string(outageMinutes_) + " min outage";
    if (cycleMinutes_ > 0) {
        text += " every " + std::to_string(cycleMinutes_) + " min";
    } else {
        text += " once a day";
    }
    return text + " (anchored at " + TimeSlot::formatMinutes(anchorMinutes_) + ")";
}

}  // namespace voltguard
