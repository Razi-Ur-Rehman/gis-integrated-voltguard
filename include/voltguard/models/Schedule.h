#pragma once
/**
 * @file Schedule.h
 * @brief A generated daily plan: one ScheduleBlock per appliance plus the
 *        resulting per-interval household load.
 */

#include <array>
#include <optional>
#include <string>
#include <vector>

#include "voltguard/core/TimeSlot.h"

namespace voltguard {

enum class ScheduleStatus {
    Scheduled,           ///< Placed and avoids predicted outage-risk intervals.
    ScheduledWithRisk,   ///< Placed, but overlaps a predicted outage-risk interval (flagged).
    Unscheduled          ///< No feasible placement exists.
};

std::string statusName(ScheduleStatus status);

/// Snapshot of one appliance's result. It copies the appliance data it needs so a
/// Schedule stays valid even after the HouseholdProfile changes.
struct ScheduleBlock {
    std::string applianceId;
    std::string applianceName;
    std::string categoryLabel;
    int powerWatts = 0;
    int priority = 0;
    std::optional<TimeSlot> slot;  ///< Empty when unscheduled.
    ScheduleStatus status = ScheduleStatus::Unscheduled;
    double riskExposure = 0.0;     ///< Risk-hours inside the block (0 when unscheduled).
    double peakRisk = 0.0;         ///< Highest interval risk inside the block.
    std::string explanation;

    bool isScheduled() const noexcept { return status != ScheduleStatus::Unscheduled; }
};

class Schedule {
public:
    Schedule() = default;
    Schedule(std::string zoneId, std::string modelName, std::string strategyName, int maxLoadWatts);

    /// Adds a block. Scheduled blocks add their wattage to the load timeline.
    /// Throws ValidationException if the appliance already has a block.
    void addBlock(const ScheduleBlock& block);

    /// Removes the block of an appliance (and its load). Returns false if not present.
    bool removeBlock(const std::string& applianceId);

    /// Replaces the block of an appliance (remove + add).
    void replaceBlock(const ScheduleBlock& block);

    const ScheduleBlock* findBlock(const std::string& applianceId) const;
    const std::vector<ScheduleBlock>& blocks() const noexcept { return blocks_; }

    /// Scheduled blocks in chronological order, followed by unscheduled ones.
    std::vector<ScheduleBlock> chronological() const;

    /// Names of the appliances running in a slot.
    std::vector<std::string> activeAt(int slot) const;

    int loadAt(int slot) const;
    /// Highest load inside an interval.
    int peakLoad(const TimeSlot& interval) const;
    /// Highest load across the whole day.
    int peakLoad() const;

    int scheduledCount() const;
    int unscheduledCount() const;
    int riskWarningCount() const;
    double totalRiskExposure() const;

    const std::string& zoneId() const noexcept { return zoneId_; }
    const std::string& modelName() const noexcept { return modelName_; }
    const std::string& strategyName() const noexcept { return strategyName_; }
    int maxLoadWatts() const noexcept { return maxLoadWatts_; }

private:
    void applyLoad(const ScheduleBlock& block, int sign);

    std::string zoneId_;
    std::string modelName_;
    std::string strategyName_;
    int maxLoadWatts_ = 0;
    std::vector<ScheduleBlock> blocks_;
    std::array<int, kSlotsPerDay> load_{};
};

}  // namespace voltguard
