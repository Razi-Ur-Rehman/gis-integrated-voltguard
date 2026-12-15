#pragma once
/**
 * @file Appliance.h
 * @brief Abstract base class for every schedulable household appliance.
 *
 * The base class encapsulates the data shared by all appliances (power,
 * duration, priority, permitted window). Derived classes describe how their
 * category behaves during scheduling by overriding the pure virtual hooks.
 */

#include <memory>
#include <ostream>
#include <string>
#include <vector>

#include "voltguard/core/TimeSlot.h"
#include "voltguard/models/RiskProfile.h"

namespace voltguard {

enum class ApplianceCategory { Shiftable, TimeBound, Backup };

/// Name used in CSV files: "Shiftable", "TimeBound", "Backup".
std::string categoryCsvName(ApplianceCategory category);

class Appliance {
public:
    /**
     * @param id              Unique identifier (for example "A01").
     * @param name            Human readable name.
     * @param powerWatts      Rated power, must be > 0.
     * @param durationMinutes Required continuous run time, must be > 0.
     * @param priority        1 = most important; larger numbers are less important.
     * @param window          Permitted operating window; must contain the duration.
     * @throws ValidationException if any invariant is broken.
     */
    Appliance(std::string id, std::string name, int powerWatts, int durationMinutes, int priority,
              TimeSlot window);
    virtual ~Appliance() = default;

    Appliance(const Appliance&) = default;
    Appliance& operator=(const Appliance&) = default;
    Appliance(Appliance&&) noexcept = default;
    Appliance& operator=(Appliance&&) noexcept = default;

    // ---- Encapsulated data (read-only access) ---------------------------------------
    const std::string& id() const noexcept { return id_; }
    const std::string& name() const noexcept { return name_; }
    int powerWatts() const noexcept { return powerWatts_; }
    int durationMinutes() const noexcept { return durationMinutes_; }
    int durationSlots() const noexcept { return durationSlots_; }
    int priority() const noexcept { return priority_; }
    const TimeSlot& window() const noexcept { return window_; }

    /// Energy for one run in watt-hours.
    double energyWh() const noexcept { return powerWatts_ * durationSlots_ * kMinutesPerSlot / 60.0; }

    /// Every block of the required length that fits inside the permitted window.
    std::vector<TimeSlot> candidateBlocks() const;

    // ---- Category behaviour (runtime polymorphism) ---------------------------------
    virtual ApplianceCategory category() const noexcept = 0;

    /// Label shown in the CLI ("Shiftable", "Time-Bound", "Backup").
    virtual std::string categoryLabel() const = 0;

    /// Multiplier applied to outage exposure. Higher = more harmed by an interruption.
    virtual double riskSensitivity() const noexcept = 0;

    /// True when the appliance draws power from the grid while it runs.
    virtual bool isGridDependent() const noexcept { return true; }

    /**
     * Category-specific placement penalty (lower is better). Used by every
     * strategy as a tie-breaker between equally safe placements.
     */
    virtual double placementPenalty(const TimeSlot& block, const RiskProfile& risk) const;

    /// Category-specific sentence explaining the placement.
    virtual std::string placementNote(const TimeSlot& block, const RiskProfile& risk) const = 0;

    /// Polymorphic deep copy (used by HouseholdProfile's copy constructor).
    virtual std::unique_ptr<Appliance> clone() const = 0;

    /// Ordering used for priority sorting: priority 1 first, then higher wattage, then id.
    bool operator<(const Appliance& other) const noexcept;

private:
    std::string id_;
    std::string name_;
    int powerWatts_;
    int durationMinutes_;
    int durationSlots_;
    int priority_;
    TimeSlot window_;
};

/// One-line description, for example "A01 Water Pump [Shiftable] 1000 W, 60 min, P1, 06:00 - 22:00".
std::ostream& operator<<(std::ostream& os, const Appliance& appliance);

}  // namespace voltguard
