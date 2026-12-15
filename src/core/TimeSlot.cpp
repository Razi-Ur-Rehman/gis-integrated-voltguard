#include "voltguard/core/TimeSlot.h"

#include <algorithm>
#include <cctype>
#include <iomanip>
#include <sstream>

#include "voltguard/core/Exceptions.h"
#include "voltguard/core/StringUtils.h"

namespace voltguard {

TimeSlot::TimeSlot(int startSlot, int endSlot) : start_(startSlot), end_(endSlot) {
    if (startSlot < 0 || endSlot > kSlotsPerDay || startSlot > endSlot) {
        throw InvalidTimeException("Invalid time slot range [" + std::to_string(startSlot) + ", " +
                                   std::to_string(endSlot) + ")");
    }
}

int TimeSlot::parseClock(const std::string& raw) {
    const std::string hhmm = str::trim(raw);
    const auto colon = hhmm.find(':');
    if (colon == std::string::npos || colon == 0 || colon + 1 >= hhmm.size()) {
        throw InvalidTimeException("Time '" + hhmm + "' is not in HH:MM format");
    }
    int hours = 0;
    int minutes = 0;
    const std::string hPart = hhmm.substr(0, colon);
    const std::string mPart = hhmm.substr(colon + 1);
    if (mPart.size() != 2 || hPart.size() > 2 || !str::tryParseInt(hPart, hours) ||
        !str::tryParseInt(mPart, minutes)) {
        throw InvalidTimeException("Time '" + hhmm + "' is not in HH:MM format");
    }
    if (hours < 0 || minutes < 0 || minutes > 59 || hours > 24 || (hours == 24 && minutes != 0)) {
        throw InvalidTimeException("Time '" + hhmm + "' is outside 00:00-24:00");
    }
    return hours * 60 + minutes;
}

std::string TimeSlot::formatMinutes(int minutes) {
    std::ostringstream os;
    os << std::setw(2) << std::setfill('0') << minutes / 60 << ':' << std::setw(2) << std::setfill('0')
       << minutes % 60;
    return os.str();
}

std::string TimeSlot::slotToClock(int slot) { return formatMinutes(slot * kMinutesPerSlot); }

int TimeSlot::minutesToSlotFloor(int minutes) { return minutes / kMinutesPerSlot; }

int TimeSlot::minutesToSlotCeil(int minutes) { return (minutes + kMinutesPerSlot - 1) / kMinutesPerSlot; }

int TimeSlot::durationToSlots(int minutes) {
    if (minutes <= 0) {
        throw InvalidTimeException("Duration must be positive, got " + std::to_string(minutes) + " minutes");
    }
    return minutesToSlotCeil(minutes);
}

namespace {
/// "23:59" is commonly written to mean "until the end of the day".
int endOfDayAware(const std::string& clock) {
    const int m = TimeSlot::parseClock(clock);
    return m == kMinutesPerDay - 1 ? kMinutesPerDay : m;
}
}  // namespace

TimeSlot TimeSlot::coveringClock(const std::string& start, const std::string& end) {
    const int s = parseClock(start);
    const int e = endOfDayAware(end);
    if (e <= s) {
        throw InvalidTimeException("End time " + end + " must be after start time " + start);
    }
    return TimeSlot(minutesToSlotFloor(s), minutesToSlotCeil(e));
}

TimeSlot TimeSlot::withinClock(const std::string& start, const std::string& end) {
    const int s = parseClock(start);
    const int e = endOfDayAware(end);
    if (e <= s) {
        throw InvalidTimeException("End time " + end + " must be after start time " + start);
    }
    const int sSlot = minutesToSlotCeil(s);
    const int eSlot = minutesToSlotFloor(e);
    if (eSlot <= sSlot) {
        throw InvalidTimeException("Window " + start + "-" + end + " does not contain a full 15-minute slot");
    }
    return TimeSlot(sSlot, eSlot);
}

int TimeSlot::overlapLength(const TimeSlot& other) const noexcept {
    const int lo = std::max(start_, other.start_);
    const int hi = std::min(end_, other.end_);
    return std::max(0, hi - lo);
}

std::string TimeSlot::toString() const { return slotToClock(start_) + " - " + slotToClock(end_); }

std::ostream& operator<<(std::ostream& os, const TimeSlot& slot) { return os << slot.toString(); }

}  // namespace voltguard
