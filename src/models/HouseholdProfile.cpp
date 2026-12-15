#include "voltguard/models/HouseholdProfile.h"

#include <algorithm>

#include "voltguard/core/Exceptions.h"

namespace voltguard {

HouseholdProfile::HouseholdProfile(int maxLoadWatts, FeederPattern feederPattern)
    : maxLoadWatts_(0), feederPattern_(std::move(feederPattern)) {
    setMaxLoadWatts(maxLoadWatts);
}

HouseholdProfile::HouseholdProfile(const HouseholdProfile& other)
    : maxLoadWatts_(other.maxLoadWatts_), feederPattern_(other.feederPattern_), zoneId_(other.zoneId_) {
    appliances_.reserve(other.appliances_.size());
    for (const auto& a : other.appliances_) {
        appliances_.push_back(a->clone());
    }
}

HouseholdProfile& HouseholdProfile::operator=(const HouseholdProfile& other) {
    if (this != &other) {
        HouseholdProfile copy(other);
        *this = std::move(copy);
    }
    return *this;
}

void HouseholdProfile::addAppliance(std::unique_ptr<Appliance> appliance) {
    if (!appliance) {
        throw ValidationException("Cannot add a null appliance");
    }
    if (findAppliance(appliance->id()) != nullptr) {
        throw ValidationException("Duplicate appliance id '" + appliance->id() + "'");
    }
    appliances_.push_back(std::move(appliance));
}

bool HouseholdProfile::removeAppliance(const std::string& id) {
    const auto it = std::find_if(appliances_.begin(), appliances_.end(),
                                 [&](const std::unique_ptr<Appliance>& a) { return a->id() == id; });
    if (it == appliances_.end()) {
        return false;
    }
    appliances_.erase(it);
    return true;
}

const Appliance* HouseholdProfile::findAppliance(const std::string& id) const {
    for (const auto& a : appliances_) {
        if (a->id() == id) {
            return a.get();
        }
    }
    return nullptr;
}

std::vector<const Appliance*> HouseholdProfile::appliances() const {
    std::vector<const Appliance*> view;
    view.reserve(appliances_.size());
    for (const auto& a : appliances_) {
        view.push_back(a.get());
    }
    return view;
}

void HouseholdProfile::setMaxLoadWatts(int watts) {
    if (watts < kMinLoadWatts || watts > kMaxLoadWatts) {
        throw ConfigurationException("Household load limit must be between " + std::to_string(kMinLoadWatts) +
                                     " and " + std::to_string(kMaxLoadWatts) + " W");
    }
    maxLoadWatts_ = watts;
}

}  // namespace voltguard
