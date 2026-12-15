#include "voltguard/models/RiskProfile.h"

#include <algorithm>

#include "voltguard/core/Exceptions.h"

namespace voltguard {

RiskLevel classifyRisk(double percent) noexcept {
    if (percent >= kHighRiskThreshold) {
        return RiskLevel::High;
    }
    if (percent >= kModerateRiskThreshold) {
        return RiskLevel::Moderate;
    }
    return RiskLevel::Low;
}

std::string riskLevelName(RiskLevel level) {
    switch (level) {
        case RiskLevel::High:
            return "High";
        case RiskLevel::Moderate:
            return "Moderate";
        case RiskLevel::Low:
        default:
            return "Low";
    }
}

RiskProfile::RiskProfile(std::string modelName, std::string zoneId)
    : modelName_(std::move(modelName)), zoneId_(std::move(zoneId)) {}

void RiskProfile::setRisk(int slot, double percent) {
    if (slot < 0 || slot >= kSlotsPerDay) {
        throw InvalidTimeException("Risk slot index " + std::to_string(slot) + " is outside 0..95");
    }
    risk_[static_cast<std::size_t>(slot)] = std::clamp(percent, 0.0, 100.0);
}

double RiskProfile::risk(int slot) const {
    if (slot < 0 || slot >= kSlotsPerDay) {
        throw InvalidTimeException("Risk slot index " + std::to_string(slot) + " is outside 0..95");
    }
    return risk_[static_cast<std::size_t>(slot)];
}

double RiskProfile::maxRisk(const TimeSlot& block) const {
    double best = 0.0;
    for (int t = block.start(); t < block.end(); ++t) {
        best = std::max(best, risk(t));
    }
    return best;
}

double RiskProfile::exposure(const TimeSlot& block) const {
    double total = 0.0;
    for (int t = block.start(); t < block.end(); ++t) {
        total += risk(t) / 100.0 * (kMinutesPerSlot / 60.0);
    }
    return total;
}

int RiskProfile::slotsAtOrAbove(const TimeSlot& block, double threshold) const {
    int count = 0;
    for (int t = block.start(); t < block.end(); ++t) {
        if (risk(t) >= threshold) {
            ++count;
        }
    }
    return count;
}

std::vector<OutageWindow> RiskProfile::windows(double threshold) const {
    std::vector<OutageWindow> result;
    int t = 0;
    while (t < kSlotsPerDay) {
        if (risk(t) < threshold) {
            ++t;
            continue;
        }
        const int start = t;
        double peak = 0.0;
        double sum = 0.0;
        while (t < kSlotsPerDay && risk(t) >= threshold) {
            peak = std::max(peak, risk(t));
            sum += risk(t);
            ++t;
        }
        OutageWindow window;
        window.slot = TimeSlot(start, t);
        window.peakRisk = peak;
        window.averageRisk = sum / (t - start);
        window.level = classifyRisk(peak);
        result.push_back(window);
    }
    return result;
}

int RiskProfile::nextWindowStart(int slot, double threshold) const {
    for (int t = std::max(0, slot); t < kSlotsPerDay; ++t) {
        const bool startsHere = risk(t) >= threshold && (t == 0 || risk(t - 1) < threshold || t == slot);
        if (startsHere) {
            return t;
        }
    }
    return -1;
}

}  // namespace voltguard
