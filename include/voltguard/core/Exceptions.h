#pragma once
/**
 * @file Exceptions.h
 * @brief Custom exception hierarchy used across all VoltGuard layers.
 *
 * Every VoltGuard error derives from VoltGuardException, so the presentation
 * layer can catch one base type and print a clear message instead of crashing.
 */

#include <stdexcept>
#include <string>

namespace voltguard {

/// Root of the VoltGuard exception hierarchy.
class VoltGuardException : public std::runtime_error {
public:
    explicit VoltGuardException(const std::string& message) : std::runtime_error(message) {}
};

/// A file could not be opened, read or written.
class FileIOException : public VoltGuardException {
public:
    explicit FileIOException(const std::string& message) : VoltGuardException(message) {}
};

/// A CSV file is structurally wrong (for example, a required column is missing).
class FileFormatException : public VoltGuardException {
public:
    FileFormatException(const std::string& file, const std::string& message)
        : VoltGuardException(file + ": " + message), file_(file) {}
    const std::string& file() const noexcept { return file_; }

private:
    std::string file_;
};

/// A clock time, date or time interval is malformed or out of range.
class InvalidTimeException : public VoltGuardException {
public:
    explicit InvalidTimeException(const std::string& message) : VoltGuardException(message) {}
};

/// A domain object was given values that break its invariants.
class ValidationException : public VoltGuardException {
public:
    explicit ValidationException(const std::string& message) : VoltGuardException(message) {}
};

/// Placing a block would push the household above its wattage ceiling.
class WattageOverloadException : public VoltGuardException {
public:
    explicit WattageOverloadException(const std::string& message) : VoltGuardException(message) {}
};

/// The requested geographical zone does not exist in ZoneProfiles.csv.
class ZoneNotFoundException : public VoltGuardException {
public:
    explicit ZoneNotFoundException(const std::string& zoneId)
        : VoltGuardException("Geographical zone '" + zoneId + "' does not exist in ZoneProfiles.csv"),
          zoneId_(zoneId) {}
    const std::string& zoneId() const noexcept { return zoneId_; }

private:
    std::string zoneId_;
};

/// A prediction model does not have enough valid records to produce an estimate.
class InsufficientDataException : public VoltGuardException {
public:
    explicit InsufficientDataException(const std::string& message) : VoltGuardException(message) {}
};

/// The user or caller supplied an invalid setting (load limit, feeder pattern, option).
class ConfigurationException : public VoltGuardException {
public:
    explicit ConfigurationException(const std::string& message) : VoltGuardException(message) {}
};

}  // namespace voltguard
