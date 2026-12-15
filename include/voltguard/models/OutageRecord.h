#pragma once
/**
 * @file OutageRecord.h
 * @brief One historical outage observation for a geographical zone.
 *
 * Each record stores the date, the covered 15-minute slots and the zone id
 * assigned by the QGIS spatial join. A record can also state that a day was
 * observed with no outage; such days count as valid observations in the
 * frequency formulas, while days with no record at all are treated as missing.
 */

#include <string>

#include "voltguard/core/Date.h"
#include "voltguard/core/TimeSlot.h"

namespace voltguard {

class OutageRecord {
public:
    /// Outage on `date` covering `interval` in zone `zoneId`. Throws ValidationException if
    /// the interval is empty or the zone id is blank.
    OutageRecord(Date date, TimeSlot interval, std::string zoneId);

    /// A day observed with no outage.
    static OutageRecord noOutageDay(Date date, std::string zoneId);

    const Date& date() const noexcept { return date_; }
    const TimeSlot& interval() const noexcept { return interval_; }
    int startSlot() const noexcept { return interval_.start(); }
    int endSlot() const noexcept { return interval_.end(); }
    const std::string& zoneId() const noexcept { return zoneId_; }
    bool isNoOutageDay() const noexcept { return noOutage_; }

private:
    OutageRecord(Date date, std::string zoneId);  // no-outage constructor

    Date date_;
    TimeSlot interval_;
    std::string zoneId_;
    bool noOutage_ = false;
};

}  // namespace voltguard
