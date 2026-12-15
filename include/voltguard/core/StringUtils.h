#pragma once
/**
 * @file StringUtils.h
 * @brief Small string helpers shared by the data and presentation layers.
 */

#include <string>
#include <vector>

namespace voltguard::str {

/// Removes leading and trailing whitespace (including a UTF-8 BOM at the start).
std::string trim(const std::string& text);

/// Lower-case copy (ASCII only).
std::string toLower(const std::string& text);

/// Case-insensitive ASCII comparison.
bool iequals(const std::string& a, const std::string& b);

/// Strict integer parse: the whole string must be an integer. Returns false otherwise.
bool tryParseInt(const std::string& text, int& out);

/// Strict double parse: the whole string must be a number. Returns false otherwise.
bool tryParseDouble(const std::string& text, double& out);

/// Splits on a delimiter without any quote handling.
std::vector<std::string> split(const std::string& text, char delimiter);

/// Pads or truncates text to exactly `width` characters (left aligned).
std::string padRight(const std::string& text, std::size_t width);

/// Pads text on the left to `width` characters (right aligned).
std::string padLeft(const std::string& text, std::size_t width);

/// Formats a double with a fixed number of decimals.
std::string fixed(double value, int decimals);

/// Repeats a character.
std::string repeat(char c, std::size_t count);

}  // namespace voltguard::str
