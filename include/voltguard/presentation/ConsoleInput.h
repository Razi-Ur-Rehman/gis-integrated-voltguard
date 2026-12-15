#pragma once
/**
 * @file ConsoleInput.h
 * @brief Validated reading of menu choices and values from an input stream.
 *
 * Streams are injected so the CLI can be driven by scripted input in tests.
 */

#include <istream>
#include <ostream>
#include <string>

#include "voltguard/core/Exceptions.h"

namespace voltguard {

/// Thrown when the input stream ends (Ctrl+Z / Ctrl+D or end of a script).
class InputClosedException : public VoltGuardException {
public:
    InputClosedException() : VoltGuardException("Input stream closed") {}
};

class ConsoleInput {
public:
    ConsoleInput(std::istream& in, std::ostream& out) : in_(in), out_(out) {}

    /// Reads a full line after printing the prompt. Throws InputClosedException at EOF.
    std::string readLine(const std::string& prompt);

    /// Repeats until a whole number in [min, max] is entered.
    int readInt(const std::string& prompt, int min, int max);

    /// Like readInt, but an empty line returns `defaultValue`.
    int readIntOrDefault(const std::string& prompt, int min, int max, int defaultValue);

    /// Repeats until a valid HH:MM time is entered; empty returns `defaultValue`.
    std::string readClockOrDefault(const std::string& prompt, const std::string& defaultValue);

    /// y/n question; empty returns `defaultYes`.
    bool confirm(const std::string& prompt, bool defaultYes);

private:
    std::istream& in_;
    std::ostream& out_;
};

}  // namespace voltguard
