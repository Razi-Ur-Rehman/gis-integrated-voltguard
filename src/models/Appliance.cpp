#include "voltguard/models/Appliance.h"

#include "voltguard/core/Exceptions.h"
#include "voltguard/core/StringUtils.h"

namespace voltguard {

std::string categoryCsvName(ApplianceCategory category) {
    switch (category) {
        case ApplianceCategory::Shiftable:
            return "Shiftable";
        case ApplianceCategory::TimeBound:
            return "TimeBound";
        case ApplianceCategory::Backup:
        default:
            return "Backup";
    }
}

Appliance::Appliance(std::string id, std::string name, int powerWatts, int durationMinutes, int priority,
                     TimeSlot window)
    : id_(str::trim(id)),
      name_(str::trim(name)),
      powerWatts_(powerWatts),
      durationMinutes_(durationMinutes),
      durationSlots_(0),
      priority_(priority),
      window_(window) {
    if (id_.empty()) {
        throw ValidationException("Appliance id must not be empty");
    }
    if (name_.empty()) {
        throw ValidationException("Appliance '" + id_ + "' must have a name");
    }
    if (powerWatts_ <= 0) {
        throw ValidationException("Appliance '" + id_ + "' must have positive wattage");
    }
    if (durationMinutes_ <= 0) {
        throw ValidationException("Appliance '" + id_ + "' must have positive duration");
    }
    if (priority_ < 1) {
        throw ValidationException("Appliance '" + id_ + "' priority must be 1 or greater");
    }
    durationSlots_ = TimeSlot::durationToSlots(durationMinutes_);
    if (window_.length() < durationSlots_) {
        throw ValidationException("Appliance '" + id_ + "' window " + window_.toString() +
                                  " cannot contain the required duration of " +
                                  std::to_string(durationMinutes_) + " minutes");
    }
}

std::vector<TimeSlot> Appliance::candidateBlocks() const {
    std::vector<TimeSlot> blocks;
    for (int s = window_.start(); s + durationSlots_ <= window_.end(); ++s) {
        blocks.emplace_back(s, s + durationSlots_);
    }
    return blocks;
}

double Appliance::placementPenalty(const TimeSlot& /*block*/, const RiskProfile& /*risk*/) const { return 0.0; }

bool Appliance::operator<(const Appliance& other) const noexcept {
    if (priority_ != other.priority_) {
        return priority_ < other.priority_;
    }
    if (powerWatts_ != other.powerWatts_) {
        return powerWatts_ > other.powerWatts_;
    }
    return id_ < other.id_;
}

std::ostream& operator<<(std::ostream& os, const Appliance& a) {
    return os << a.id() << ' ' << a.name() << " [" << a.categoryLabel() << "] " << a.powerWatts() << " W, "
              << a.durationMinutes() << " min, P" << a.priority() << ", " << a.window();
}

}  // namespace voltguard
