#include "voltguard/models/Schedule.h"

#include <algorithm>

#include "voltguard/core/Exceptions.h"

namespace voltguard {

std::string statusName(ScheduleStatus status) {
    switch (status) {
        case ScheduleStatus::Scheduled:
            return "Scheduled";
        case ScheduleStatus::ScheduledWithRisk:
            return "Scheduled (Risk Warning)";
        case ScheduleStatus::Unscheduled:
        default:
            return "Unscheduled";
    }
}

Schedule::Schedule(std::string zoneId, std::string modelName, std::string strategyName, int maxLoadWatts)
    : zoneId_(std::move(zoneId)),
      modelName_(std::move(modelName)),
      strategyName_(std::move(strategyName)),
      maxLoadWatts_(maxLoadWatts) {}

void Schedule::applyLoad(const ScheduleBlock& block, int sign) {
    if (!block.isScheduled() || !block.slot) {
        return;
    }
    for (int t = block.slot->start(); t < block.slot->end(); ++t) {
        load_[static_cast<std::size_t>(t)] += sign * block.powerWatts;
    }
}

void Schedule::addBlock(const ScheduleBlock& block) {
    if (findBlock(block.applianceId) != nullptr) {
        throw ValidationException("Appliance '" + block.applianceId +
                                  "' already has a block in this schedule (overlapping assignment)");
    }
    if (block.isScheduled() && !block.slot) {
        throw ValidationException("Scheduled block for '" + block.applianceId + "' has no time slot");
    }
    blocks_.push_back(block);
    applyLoad(block, +1);
}

bool Schedule::removeBlock(const std::string& applianceId) {
    const auto it = std::find_if(blocks_.begin(), blocks_.end(),
                                 [&](const ScheduleBlock& b) { return b.applianceId == applianceId; });
    if (it == blocks_.end()) {
        return false;
    }
    applyLoad(*it, -1);
    blocks_.erase(it);
    return true;
}

void Schedule::replaceBlock(const ScheduleBlock& block) {
    removeBlock(block.applianceId);
    addBlock(block);
}

const ScheduleBlock* Schedule::findBlock(const std::string& applianceId) const {
    for (const auto& b : blocks_) {
        if (b.applianceId == applianceId) {
            return &b;
        }
    }
    return nullptr;
}

std::vector<ScheduleBlock> Schedule::chronological() const {
    std::vector<ScheduleBlock> sorted = blocks_;
    std::stable_sort(sorted.begin(), sorted.end(), [](const ScheduleBlock& a, const ScheduleBlock& b) {
        if (a.isScheduled() != b.isScheduled()) {
            return a.isScheduled();
        }
        if (a.isScheduled() && *a.slot != *b.slot) {
            return *a.slot < *b.slot;
        }
        return a.priority < b.priority;
    });
    return sorted;
}

std::vector<std::string> Schedule::activeAt(int slot) const {
    std::vector<std::string> names;
    for (const auto& b : blocks_) {
        if (b.isScheduled() && b.slot->contains(slot)) {
            names.push_back(b.applianceName);
        }
    }
    return names;
}

int Schedule::loadAt(int slot) const {
    if (slot < 0 || slot >= kSlotsPerDay) {
        throw InvalidTimeException("Load slot index " + std::to_string(slot) + " is outside 0..95");
    }
    return load_[static_cast<std::size_t>(slot)];
}

int Schedule::peakLoad(const TimeSlot& interval) const {
    int peak = 0;
    for (int t = interval.start(); t < interval.end(); ++t) {
        peak = std::max(peak, load_[static_cast<std::size_t>(t)]);
    }
    return peak;
}

int Schedule::peakLoad() const { return *std::max_element(load_.begin(), load_.end()); }

int Schedule::scheduledCount() const {
    return static_cast<int>(std::count_if(blocks_.begin(), blocks_.end(),
                                          [](const ScheduleBlock& b) { return b.isScheduled(); }));
}

int Schedule::unscheduledCount() const { return static_cast<int>(blocks_.size()) - scheduledCount(); }

int Schedule::riskWarningCount() const {
    return static_cast<int>(std::count_if(blocks_.begin(), blocks_.end(), [](const ScheduleBlock& b) {
        return b.status == ScheduleStatus::ScheduledWithRisk;
    }));
}

double Schedule::totalRiskExposure() const {
    double total = 0.0;
    for (const auto& b : blocks_) {
        total += b.riskExposure;
    }
    return total;
}

}  // namespace voltguard
