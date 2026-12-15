#pragma once
/**
 * @file HouseholdProfile.h
 * @brief The household being planned for: wattage ceiling, selected zone,
 *        recurring feeder pattern and the appliances it owns.
 *
 * HouseholdProfile *owns* its appliances (composition): they are stored as
 * std::unique_ptr and destroyed with the profile. Callers get read-only
 * access, so the invariants (unique ids, positive ceiling) cannot be broken
 * from outside.
 */

#include <memory>
#include <string>
#include <vector>

#include "voltguard/models/Appliance.h"
#include "voltguard/models/FeederPattern.h"

namespace voltguard {

class HouseholdProfile {
public:
    explicit HouseholdProfile(int maxLoadWatts = 2500, FeederPattern feederPattern = FeederPattern());

    HouseholdProfile(const HouseholdProfile& other);             ///< Deep copy via Appliance::clone().
    HouseholdProfile& operator=(const HouseholdProfile& other);  ///< Copy-and-swap.
    HouseholdProfile(HouseholdProfile&&) noexcept = default;
    HouseholdProfile& operator=(HouseholdProfile&&) noexcept = default;
    ~HouseholdProfile() = default;

    // ---- Appliances -----------------------------------------------------------------
    /// Takes ownership. Throws ValidationException on a duplicate id or a null pointer.
    void addAppliance(std::unique_ptr<Appliance> appliance);
    /// Removes by id; returns false if not found.
    bool removeAppliance(const std::string& id);
    void clearAppliances() noexcept { appliances_.clear(); }

    /// nullptr when the id is unknown.
    const Appliance* findAppliance(const std::string& id) const;

    /// Read-only views of the owned appliances.
    std::vector<const Appliance*> appliances() const;
    std::size_t applianceCount() const noexcept { return appliances_.size(); }

    // ---- Household settings ----------------------------------------------------------
    int maxLoadWatts() const noexcept { return maxLoadWatts_; }
    /// Throws ConfigurationException unless 100 <= watts <= 100000.
    void setMaxLoadWatts(int watts);

    const FeederPattern& feederPattern() const noexcept { return feederPattern_; }
    void setFeederPattern(const FeederPattern& pattern) { feederPattern_ = pattern; }

    const std::string& zoneId() const noexcept { return zoneId_; }
    void setZoneId(const std::string& zoneId) { zoneId_ = zoneId; }

    static constexpr int kMinLoadWatts = 100;
    static constexpr int kMaxLoadWatts = 100000;

private:
    int maxLoadWatts_;
    FeederPattern feederPattern_;
    std::string zoneId_;
    std::vector<std::unique_ptr<Appliance>> appliances_;
};

}  // namespace voltguard
