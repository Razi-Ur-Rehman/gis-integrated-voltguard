/**
 * @file ZoneAndOutage.cpp
 * @brief Constructors of ZoneProfile and OutageRecord.
 */

#include "voltguard/core/Exceptions.h"
#include "voltguard/core/StringUtils.h"
#include "voltguard/models/OutageRecord.h"
#include "voltguard/models/ZoneProfile.h"

namespace voltguard {

ZoneProfile::ZoneProfile(std::string zoneId, std::string zoneName)
    : zoneId_(str::trim(zoneId)), zoneName_(str::trim(zoneName)) {
    if (zoneId_.empty()) {
        throw ValidationException("Zone id must not be empty");
    }
    if (zoneName_.empty()) {
        throw ValidationException("Zone '" + zoneId_ + "' must have a name");
    }
}

OutageRecord::OutageRecord(Date date, TimeSlot interval, std::string zoneId)
    : date_(date), interval_(interval), zoneId_(str::trim(zoneId)) {
    if (zoneId_.empty()) {
        throw ValidationException("Outage record on " + date_.toString() + " has no zone id");
    }
    if (interval_.empty()) {
        throw ValidationException("Outage record on " + date_.toString() + " has an empty interval");
    }
}

OutageRecord::OutageRecord(Date date, std::string zoneId)
    : date_(date), interval_(), zoneId_(str::trim(zoneId)), noOutage_(true) {
    if (zoneId_.empty()) {
        throw ValidationException("Outage record on " + date_.toString() + " has no zone id");
    }
}

OutageRecord OutageRecord::noOutageDay(Date date, std::string zoneId) { return OutageRecord(date, std::move(zoneId)); }

}  // namespace voltguard
