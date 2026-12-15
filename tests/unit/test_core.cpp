/**
 * Unit tests: TimeSlot (15-minute discretisation, overlap) and Date arithmetic.
 */

#include "TestFramework.h"
#include "voltguard/core/Date.h"
#include "voltguard/core/Exceptions.h"
#include "voltguard/core/StringUtils.h"
#include "voltguard/core/TimeSlot.h"

using namespace voltguard;

TEST_CASE("TimeSlot parses and formats clock times") {
    CHECK_EQ(TimeSlot::parseClock("00:00"), 0);
    CHECK_EQ(TimeSlot::parseClock("09:45"), 585);
    CHECK_EQ(TimeSlot::parseClock(" 24:00 "), 1440);
    CHECK_EQ(TimeSlot::formatMinutes(585), std::string("09:45"));
    CHECK_EQ(TimeSlot::slotToClock(96), std::string("24:00"));
    CHECK_THROWS(TimeSlot::parseClock("24:15"), InvalidTimeException);
    CHECK_THROWS(TimeSlot::parseClock("9am"), InvalidTimeException);
    CHECK_THROWS(TimeSlot::parseClock("10:7"), InvalidTimeException);
    CHECK_THROWS(TimeSlot::parseClock("12:60"), InvalidTimeException);
}

TEST_CASE("Day is divided into 96 slots of 15 minutes") {
    CHECK_EQ(kSlotsPerDay, 96);
    const TimeSlot whole = TimeSlot::coveringClock("00:00", "24:00");
    CHECK_EQ(whole.start(), 0);
    CHECK_EQ(whole.end(), 96);
    CHECK_EQ(TimeSlot::durationToSlots(60), 4);
    CHECK_EQ(TimeSlot::durationToSlots(50), 4);  // rounds up
    CHECK_EQ(TimeSlot::durationToSlots(15), 1);
    CHECK_THROWS(TimeSlot::durationToSlots(0), InvalidTimeException);
}

TEST_CASE("covering rounds outward, within rounds inward, 23:59 means end of day") {
    const TimeSlot c = TimeSlot::coveringClock("09:10", "09:50");
    CHECK_EQ(c.start(), 36);  // 09:00
    CHECK_EQ(c.end(), 40);    // 10:00
    const TimeSlot w = TimeSlot::withinClock("09:10", "09:50");
    CHECK_EQ(w.start(), 37);  // 09:15
    CHECK_EQ(w.end(), 39);    // 09:45
    CHECK_EQ(TimeSlot::withinClock("00:00", "23:59").end(), 96);
    CHECK_THROWS(TimeSlot::coveringClock("10:00", "09:00"), InvalidTimeException);
    CHECK_THROWS(TimeSlot::withinClock("09:05", "09:20"), InvalidTimeException);
}

TEST_CASE("TimeSlot overlap, containment and operators") {
    const TimeSlot a(36, 40);
    const TimeSlot b(39, 44);
    const TimeSlot c(40, 44);
    CHECK(a.overlaps(b));
    CHECK(!a.overlaps(c));  // half-open: touching is not overlapping
    CHECK_EQ(a.overlapLength(b), 1);
    CHECK(TimeSlot(30, 50).contains(a));
    CHECK(!a.contains(b));
    CHECK(a == TimeSlot(36, 40));
    CHECK(a < b);
    CHECK_EQ(a.toString(), std::string("09:00 - 10:00"));
    CHECK_THROWS(TimeSlot(10, 5), InvalidTimeException);
    CHECK_THROWS(TimeSlot(0, 97), InvalidTimeException);
}

TEST_CASE("Date parsing, validation and day differences") {
    const Date d = Date::parse("2026-03-01");
    CHECK_EQ(d - Date::parse("2026-02-28"), 1L);
    CHECK_EQ(Date::parse("2024-03-01") - Date::parse("2024-02-28"), 2L);  // leap year
    CHECK_EQ(Date::parse("1970-01-02").daysSinceEpoch(), 1L);
    CHECK_EQ(d.toString(), std::string("2026-03-01"));
    CHECK(Date::parse("2026-01-01") < Date::parse("2026-01-02"));
    CHECK_THROWS(Date::parse("2026-02-29"), InvalidTimeException);
    CHECK_THROWS(Date::parse("2026-13-01"), InvalidTimeException);
    CHECK_THROWS(Date::parse("01-05-2026"), InvalidTimeException);
}

TEST_CASE("String helpers parse strictly") {
    int v = 0;
    CHECK(str::tryParseInt(" 42 ", v));
    CHECK_EQ(v, 42);
    CHECK(!str::tryParseInt("4x", v));
    CHECK(!str::tryParseInt("", v));
    CHECK_EQ(str::trim("\xEF\xBB\xBFId "), std::string("Id"));
    CHECK(str::iequals("Shiftable", "SHIFTABLE"));
    CHECK_EQ(str::padRight("abc", 5), std::string("abc  "));
    CHECK_EQ(str::fixed(2.345, 1), std::string("2.3"));
}
