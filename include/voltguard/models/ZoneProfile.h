#pragma once
/**
 * @file ZoneProfile.h
 * @brief Identification of one predefined geographical zone (proposal D.10).
 *
 * Zone geometry stays in QGIS; the application only needs the id and name
 * exported to ZoneProfiles.csv.
 */

#include <string>

namespace voltguard {

class ZoneProfile {
public:
    /// Throws ValidationException if id or name is empty.
    ZoneProfile(std::string zoneId, std::string zoneName);

    const std::string& zoneId() const noexcept { return zoneId_; }
    const std::string& zoneName() const noexcept { return zoneName_; }

    /// "Zone A - Residential Area 1".
    std::string displayName() const { return "Zone " + zoneId_ + " - " + zoneName_; }

    bool operator==(const ZoneProfile& other) const noexcept { return zoneId_ == other.zoneId_; }

private:
    std::string zoneId_;
    std::string zoneName_;
};

}  // namespace voltguard
