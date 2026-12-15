#include "voltguard/data/ValidationReport.h"

#include <algorithm>

namespace voltguard {

std::string ValidationIssue::toString() const {
    std::string text = severity == IssueSeverity::Error ? "[ERROR]   " : "[WARNING] ";
    text += file;
    if (line > 0) {
        text += " line " + std::to_string(line);
    }
    return text + ": " + message;
}

void ValidationReport::addError(const std::string& file, int line, const std::string& message) {
    issues_.push_back(ValidationIssue{IssueSeverity::Error, file, line, message});
}

void ValidationReport::addWarning(const std::string& file, int line, const std::string& message) {
    issues_.push_back(ValidationIssue{IssueSeverity::Warning, file, line, message});
}

int ValidationReport::errorCount() const noexcept {
    return static_cast<int>(std::count_if(issues_.begin(), issues_.end(),
                                          [](const ValidationIssue& i) { return i.severity == IssueSeverity::Error; }));
}

int ValidationReport::warningCount() const noexcept { return static_cast<int>(issues_.size()) - errorCount(); }

void ValidationReport::merge(const ValidationReport& other) {
    issues_.insert(issues_.end(), other.issues_.begin(), other.issues_.end());
}

}  // namespace voltguard
