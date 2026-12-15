#pragma once
/**
 * @file CsvTable.h
 * @brief Minimal RFC-4180 style CSV reader/writer (quoted fields, escaped quotes).
 *
 * Data layer only. Converts files to rows of strings; it knows nothing about
 * appliances or outages.
 */

#include <map>
#include <string>
#include <vector>

namespace voltguard {

struct CsvRow {
    int lineNumber = 0;               ///< 1-based line in the source file.
    std::vector<std::string> fields;  ///< Trimmed values.
};

class CsvTable {
public:
    /// Reads a file. Throws FileIOException if it cannot be opened and
    /// FileFormatException if it is empty or a quoted field is not closed.
    static CsvTable readFile(const std::string& path);

    /// Parses CSV text (used by the tests and readFile()).
    static CsvTable parse(const std::string& text, const std::string& sourceName);

    const std::string& source() const noexcept { return source_; }
    const std::vector<std::string>& header() const noexcept { return header_; }
    const std::vector<CsvRow>& rows() const noexcept { return rows_; }

    /// Column index by case-insensitive name, or -1.
    int column(const std::string& name) const;

    /// Throws FileFormatException listing every missing column.
    void requireColumns(const std::vector<std::string>& names) const;

    /// Value of a named column in a row ("" when the row is short).
    std::string value(const CsvRow& row, const std::string& columnName) const;

    // ---- Writing ------------------------------------------------------------------
    /// Quotes a field when it contains a comma, quote or newline.
    static std::string escape(const std::string& field);
    static std::string formatLine(const std::vector<std::string>& fields);

    /// Writes header + rows. Throws FileIOException on failure.
    static void writeFile(const std::string& path, const std::vector<std::string>& header,
                          const std::vector<std::vector<std::string>>& rows);

private:
    static std::vector<std::string> parseLine(const std::string& line, bool& unterminated);

    std::string source_;
    std::vector<std::string> header_;
    std::map<std::string, int> columnIndex_;
    std::vector<CsvRow> rows_;
};

}  // namespace voltguard
