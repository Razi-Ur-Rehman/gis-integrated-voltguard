#pragma once
/**
 * @file TimeSlot.h
 * @brief Half-open interval [start, end) of 15-minute slots within one day.
 *
 * The planning day is discretised into 96 slots: slot 0 is 00:00-00:15 and
 * slot 95 is 23:45-24:00. Slot index 96 is used only as an exclusive end.
 */

#include <ostream>
#include <string>

namespace voltguard {

constexpr int kSlotsPerDay = 96;
constexpr int kMinutesPerSlot = 15;
constexpr int kMinutesPerDay = 24 * 60;

class TimeSlot {
public:
    /// Empty interval [0, 0).
    TimeSlot() = default;

    /// Creates [startSlot, endSlot). Throws InvalidTimeException if out of range or reversed.
    TimeSlot(int startSlot, int endSlot);

    // ---- Clock conversion helpers -------------------------------------------------

    /// Parses "HH:MM" (00:00 to 24:00) into minutes after midnight.
    static int parseClock(const std::string& hhmm);

    /// Formats a minute count (0..1440) as "HH:MM".
    static std::string formatMinutes(int minutes);

    /// Formats a slot boundary (0..96) as "HH:MM".
    static std::string slotToClock(int slot);

    /// Slot containing the given minute (rounds down).
    static int minutesToSlotFloor(int minutes);

    /// First slot boundary at or after the given minute (rounds up).
    static int minutesToSlotCeil(int minutes);

    /// Number of slots needed to cover a duration (rounds up).
    static int durationToSlots(int minutes);

    /// Builds an interval from clock strings, rounding outward so the whole period is covered.
    static TimeSlot coveringClock(const std::string& start, const std::string& end);

    /// Builds an interval from clock strings, rounding inward so the result stays inside
    /// the stated window. "23:59" is treated as end-of-day (24:00).
    static TimeSlot withinClock(const std::string& start, const std::string& end);

    // ---- Queries ------------------------------------------------------------------

    int start() const noexcept { return start_; }
    int end() const noexcept { return end_; }
    int length() const noexcept { return end_ - start_; }
    int durationMinutes() const noexcept { return length() * kMinutesPerSlot; }
    bool empty() const noexcept { return length() == 0; }

    bool contains(int slot) const noexcept { return slot >= start_ && slot < end_; }
    bool contains(const TimeSlot& other) const noexcept {
        return other.start_ >= start_ && other.end_ <= end_;
    }
    bool overlaps(const TimeSlot& other) const noexcept {
        return start_ < other.end_ && other.start_ < end_;
    }
    /// Number of slots shared by both intervals.
    int overlapLength(const TimeSlot& other) const noexcept;

    /// "HH:MM - HH:MM".
    std::string toString() const;

    bool operator==(const TimeSlot& other) const noexcept {
        return start_ == other.start_ && end_ == other.end_;
    }
    bool operator!=(const TimeSlot& other) const noexcept { return !(*this == other); }
    /// Chronological order (by start, then end).
    bool operator<(const TimeSlot& other) const noexcept {
        return start_ != other.start_ ? start_ < other.start_ : end_ < other.end_;
    }

private:
    int start_ = 0;
    int end_ = 0;
};

std::ostream& operator<<(std::ostream& os, const TimeSlot& slot);

}  // namespace voltguard
