#pragma once
/**
 * @file RiskProfile.h
 * @brief Per-interval outage-risk estimate produced by a prediction model.
 *
 * A RiskProfile holds one percentage per 15-minute interval (96 values). The
 * values are empirical frequencies or rule-based indicators, not guaranteed
 * probabilities of a future outage (proposal section D.1).
 */

#include <array>
#include <string>
#include <vector>

#include "voltguard/core/TimeSlot.h"

namespace voltguard {

/// Risk bands defined in proposal section D.1.
enum class RiskLevel { Low, Moderate, High };

constexpr double kModerateRiskThreshold = 30.0;  ///< 30% to below 70% is moderate.
constexpr double kHighRiskThreshold = 70.0;      ///< 70% or above is high.

RiskLevel classifyRisk(double percent) noexcept;
std::string riskLevelName(RiskLevel level);

/// A contiguous run of intervals whose risk is at least the moderate threshold.
struct OutageWindow {
    TimeSlot slot;
    double peakRisk = 0.0;
    double averageRisk = 0.0;
    RiskLevel level = RiskLevel::Low;
};

class RiskProfile {
public:
    RiskProfile() = default;
    RiskProfile(std::string modelName, std::string zoneId);

    // ---- Mutation (used by prediction models) ------------------------------------
    /// Sets the risk of one interval; values are clamped to 0..100.
    void setRisk(int slot, double percent);
    void setDaysAnalysed(int days) noexcept { daysAnalysed_ = days; }
    void setNote(std::string note) { note_ = std::move(note); }

    // ---- Queries --------------------------------------------------------------------
    double risk(int slot) const;
    RiskLevel level(int slot) const { return classifyRisk(risk(slot)); }

    /// Highest interval risk inside the block.
    double maxRisk(const TimeSlot& block) const;

    /// Risk-weighted exposure in "risk-hours": sum over intervals of (risk/100) x 0.25 h.
    double exposure(const TimeSlot& block) const;

    /// Number of intervals in the block at or above the given threshold.
    int slotsAtOrAbove(const TimeSlot& block, double threshold) const;

    /// Contiguous windows with risk >= threshold (default: moderate).
    std::vector<OutageWindow> windows(double threshold = kModerateRiskThreshold) const;

    /// Start slot of the first window (risk >= threshold) that begins at or after `slot`,
    /// or -1 when there is none.
    int nextWindowStart(int slot, double threshold = kModerateRiskThreshold) const;

    const std::string& modelName() const noexcept { return modelName_; }
    const std::string& zoneId() const noexcept { return zoneId_; }
    int daysAnalysed() const noexcept { return daysAnalysed_; }
    const std::string& note() const noexcept { return note_; }

private:
    std::array<double, kSlotsPerDay> risk_{};
    std::string modelName_;
    std::string zoneId_;
    int daysAnalysed_ = 0;
    std::string note_;
};

}  // namespace voltguard
