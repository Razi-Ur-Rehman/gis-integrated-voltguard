#include "voltguard/presentation/ConsoleInput.h"

#include "voltguard/core/StringUtils.h"
#include "voltguard/core/TimeSlot.h"

namespace voltguard {

std::string ConsoleInput::readLine(const std::string& prompt) {
    out_ << prompt << std::flush;
    std::string line;
    if (!std::getline(in_, line)) {
        out_ << '\n';
        throw InputClosedException();
    }
    return str::trim(line);
}

int ConsoleInput::readInt(const std::string& prompt, int min, int max) {
    while (true) {
        const std::string text = readLine(prompt);
        int value = 0;
        if (str::tryParseInt(text, value) && value >= min && value <= max) {
            return value;
        }
        out_ << "  Please enter a whole number from " << min << " to " << max << ".\n";
    }
}

int ConsoleInput::readIntOrDefault(const std::string& prompt, int min, int max, int defaultValue) {
    while (true) {
        const std::string text = readLine(prompt + " [" + std::to_string(defaultValue) + "]: ");
        if (text.empty()) {
            return defaultValue;
        }
        int value = 0;
        if (str::tryParseInt(text, value) && value >= min && value <= max) {
            return value;
        }
        out_ << "  Please enter a whole number from " << min << " to " << max << ".\n";
    }
}

std::string ConsoleInput::readClockOrDefault(const std::string& prompt, const std::string& defaultValue) {
    while (true) {
        const std::string text = readLine(prompt + " [" + defaultValue + "]: ");
        if (text.empty()) {
            return defaultValue;
        }
        try {
            if (TimeSlot::parseClock(text) < kMinutesPerDay) {
                return text;
            }
        } catch (const InvalidTimeException&) {
        }
        out_ << "  Please enter a time as HH:MM between 00:00 and 23:59.\n";
    }
}

bool ConsoleInput::confirm(const std::string& prompt, bool defaultYes) {
    while (true) {
        const std::string text = str::toLower(readLine(prompt + (defaultYes ? " [Y/n]: " : " [y/N]: ")));
        if (text.empty()) {
            return defaultYes;
        }
        if (text == "y" || text == "yes") {
            return true;
        }
        if (text == "n" || text == "no") {
            return false;
        }
        out_ << "  Please answer y or n.\n";
    }
}

}  // namespace voltguard
