#include "voltguard/core/Date.h"

#include <iomanip>
#include <sstream>

#include "voltguard/core/Exceptions.h"
#include "voltguard/core/StringUtils.h"

namespace voltguard {

bool Date::isLeapYear(int year) noexcept { return (year % 4 == 0 && year % 100 != 0) || year % 400 == 0; }

int Date::daysInMonth(int year, int month) noexcept {
    static const int kDays[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    if (month < 1 || month > 12) {
        return 0;
    }
    return (month == 2 && isLeapYear(year)) ? 29 : kDays[month - 1];
}

Date::Date(int year, int month, int day) : year_(year), month_(month), day_(day) {
    if (year < 1900 || year > 2200 || month < 1 || month > 12 || day < 1 || day > daysInMonth(year, month)) {
        throw InvalidTimeException("Date " + std::to_string(year) + "-" + std::to_string(month) + "-" +
                                   std::to_string(day) + " does not exist");
    }
}

Date Date::parse(const std::string& raw) {
    const std::string iso = str::trim(raw);
    const auto parts = str::split(iso, '-');
    int y = 0;
    int m = 0;
    int d = 0;
    if (parts.size() != 3 || parts[0].size() != 4 || parts[1].size() != 2 || parts[2].size() != 2 ||
        !str::tryParseInt(parts[0], y) || !str::tryParseInt(parts[1], m) || !str::tryParseInt(parts[2], d)) {
        throw InvalidTimeException("Date '" + iso + "' is not in YYYY-MM-DD format");
    }
    return Date(y, m, d);
}

long Date::daysSinceEpoch() const noexcept {
    // Howard Hinnant's days_from_civil algorithm.
    const int y = year_ - (month_ <= 2 ? 1 : 0);
    const long era = (y >= 0 ? y : y - 399) / 400;
    const long yoe = y - era * 400;
    const long mp = (month_ + 9) % 12;
    const long doy = (153 * mp + 2) / 5 + day_ - 1;
    const long doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + doe - 719468;
}

std::string Date::toString() const {
    std::ostringstream os;
    os << std::setfill('0') << std::setw(4) << year_ << '-' << std::setw(2) << month_ << '-' << std::setw(2)
       << day_;
    return os.str();
}

std::ostream& operator<<(std::ostream& os, const Date& date) { return os << date.toString(); }

}  // namespace voltguard
