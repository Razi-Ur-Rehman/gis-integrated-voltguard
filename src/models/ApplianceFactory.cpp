#include "voltguard/models/ApplianceFactory.h"

#include "voltguard/core/Exceptions.h"
#include "voltguard/core/StringUtils.h"
#include "voltguard/models/ShiftableAppliance.h"
#include "voltguard/models/TimeBoundAppliance.h"
#include "voltguard/models/UPSUnit.h"

namespace voltguard {

ApplianceCategory ApplianceFactory::parseCategory(const std::string& text) {
    const std::string key = str::toLower(str::trim(text));
    if (key == "shiftable") {
        return ApplianceCategory::Shiftable;
    }
    if (key == "timebound" || key == "time-bound" || key == "time bound") {
        return ApplianceCategory::TimeBound;
    }
    if (key == "backup" || key == "ups" || key == "backupstorage") {
        return ApplianceCategory::Backup;
    }
    throw ValidationException("Unknown appliance category '" + str::trim(text) +
                              "' (expected Shiftable, TimeBound or Backup)");
}

std::unique_ptr<Appliance> ApplianceFactory::create(ApplianceCategory category, const std::string& id,
                                                    const std::string& name, int powerWatts,
                                                    int durationMinutes, int priority, const TimeSlot& window) {
    switch (category) {
        case ApplianceCategory::Shiftable:
            return std::make_unique<ShiftableAppliance>(id, name, powerWatts, durationMinutes, priority, window);
        case ApplianceCategory::TimeBound:
            return std::make_unique<TimeBoundAppliance>(id, name, powerWatts, durationMinutes, priority, window);
        case ApplianceCategory::Backup:
        default:
            return std::make_unique<UPSUnit>(id, name, powerWatts, durationMinutes, priority, window);
    }
}

std::unique_ptr<Appliance> ApplianceFactory::create(const std::string& category, const std::string& id,
                                                    const std::string& name, int powerWatts,
                                                    int durationMinutes, int priority, const TimeSlot& window) {
    return create(parseCategory(category), id, name, powerWatts, durationMinutes, priority, window);
}

}  // namespace voltguard
