#pragma once
/**
 * @file Date.h
 * @brief Calendar date (proleptic Gregorian) with day arithmetic.
 *
 * Used by the outage records and by the Seven-Day Weighted Adaptive model,
 * which needs to know how many days separate two records.
 */

#include <ostream>
#include <string>

namespace voltguard {

class Date {
public:
    /// 1970-01-01.
    Date() = default;

    /// Throws InvalidTimeException if the date does not exist.
    Date(int year, int month, int day);

    /// Parses "YYYY-MM-DD". Throws InvalidTimeException on malformed input.
    static Date parse(const std::string& iso);

    int year() const noexcept { return year_; }
    int month() const noexcept { return month_; }
    int day() const noexcept { return day_; }

    /// Days since 1970-01-01 (negative before the epoch).
    long daysSinceEpoch() const noexcept;

    /// "YYYY-MM-DD".
    std::string toString() const;

    /// Signed number of days from `other` to this date.
    long operator-(const Date& other) const noexcept { return daysSinceEpoch() - other.daysSinceEpoch(); }
    bool operator==(const Date& other) const noexcept { return daysSinceEpoch() == other.daysSinceEpoch(); }
    bool operator!=(const Date& other) const noexcept { return !(*this == other); }
    bool operator<(const Date& other) const noexcept { return daysSinceEpoch() < other.daysSinceEpoch(); }

    static bool isLeapYear(int year) noexcept;
    static int daysInMonth(int year, int month) noexcept;

private:
    int year_ = 1970;
    int month_ = 1;
    int day_ = 1;
};

std::ostream& operator<<(std::ostream& os, const Date& date);

}  // namespace voltguard
