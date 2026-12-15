#pragma once
/**
 * @file ValidationReport.h
 * @brief Collects problems found while importing CSV data (proposal D.8).
 *
 * Invalid records are reported and excluded; they never crash the program.
 */

#include <string>
#include <vector>

namespace voltguard {

enum class IssueSeverity { Warning, Error };

struct ValidationIssue {
    IssueSeverity severity = IssueSeverity::Error;
    std::string file;
    int line = 0;  ///< 0 when the issue is not tied to a line.
    std::string message;

    /// "[ERROR] Appliances.csv line 4: ...".
    std::string toString() const;
};

class ValidationReport {
public:
    void addError(const std::string& file, int line, const std::string& message);
    void addWarning(const std::string& file, int line, const std::string& message);

    const std::vector<ValidationIssue>& issues() const noexcept { return issues_; }
    int errorCount() const noexcept;
    int warningCount() const noexcept;
    bool clean() const noexcept { return issues_.empty(); }
    void merge(const ValidationReport& other);
    void clear() noexcept { issues_.clear(); }

private:
    std::vector<ValidationIssue> issues_;
};

}  // namespace voltguard
