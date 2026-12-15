#pragma once
/**
 * @file ApplianceFactory.h
 * @brief Factory Method that turns a category name into the right Appliance subclass.
 *
 * Adding a new appliance category only requires a new subclass and one new
 * branch here; the data layer and the schedulers stay unchanged.
 */

#include <memory>
#include <string>

#include "voltguard/models/Appliance.h"

namespace voltguard {

class ApplianceFactory {
public:
    /// Accepts "Shiftable", "TimeBound"/"Time-Bound", "Backup"/"UPS" (case-insensitive).
    /// Throws ValidationException for an unknown category.
    static ApplianceCategory parseCategory(const std::string& text);

    static std::unique_ptr<Appliance> create(ApplianceCategory category, const std::string& id,
                                             const std::string& name, int powerWatts, int durationMinutes,
                                             int priority, const TimeSlot& window);

    static std::unique_ptr<Appliance> create(const std::string& category, const std::string& id,
                                             const std::string& name, int powerWatts, int durationMinutes,
                                             int priority, const TimeSlot& window);
};

}  // namespace voltguard
