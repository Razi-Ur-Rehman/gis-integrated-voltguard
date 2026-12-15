#include "voltguard/data/CsvTable.h"

#include <fstream>
#include <sstream>

#include "voltguard/core/Exceptions.h"
#include "voltguard/core/StringUtils.h"

namespace voltguard {

std::vector<std::string> CsvTable::parseLine(const std::string& line, bool& unterminated) {
    std::vector<std::string> fields;
    std::string current;
    bool inQuotes = false;
    for (std::size_t i = 0; i < line.size(); ++i) {
        const char c = line[i];
        if (inQuotes) {
            if (c == '"') {
                if (i + 1 < line.size() && line[i + 1] == '"') {
                    current += '"';
                    ++i;
                } else {
                    inQuotes = false;
                }
            } else {
                current += c;
            }
        } else if (c == '"') {
            inQuotes = true;
        } else if (c == ',') {
            fields.push_back(str::trim(current));
            current.clear();
        } else {
            current += c;
        }
    }
    fields.push_back(str::trim(current));
    unterminated = inQuotes;
    return fields;
}

CsvTable CsvTable::parse(const std::string& text, const std::string& sourceName) {
    CsvTable table;
    table.source_ = sourceName;
    std::istringstream in(text);
    std::string line;
    int lineNo = 0;
    bool headerRead = false;
    while (std::getline(in, line)) {
        ++lineNo;
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }
        const std::string trimmed = str::trim(line);
        if (trimmed.empty() || trimmed[0] == '#') {
            continue;  // blank lines and comment lines are ignored
        }
        bool unterminated = false;
        auto fields = parseLine(line, unterminated);
        if (unterminated) {
            throw FileFormatException(sourceName, "line " + std::to_string(lineNo) + ": unterminated quoted field");
        }
        if (!headerRead) {
            table.header_ = fields;
            for (std::size_t i = 0; i < fields.size(); ++i) {
                table.columnIndex_[str::toLower(fields[i])] = static_cast<int>(i);
            }
            headerRead = true;
        } else {
            table.rows_.push_back(CsvRow{lineNo, std::move(fields)});
        }
    }
    if (!headerRead) {
        throw FileFormatException(sourceName, "file is empty (no header row)");
    }
    return table;
}

CsvTable CsvTable::readFile(const std::string& path) {
    std::ifstream file(path, std::ios::binary);
    if (!file) {
        throw FileIOException("Cannot open '" + path + "'");
    }
    std::ostringstream buffer;
    buffer << file.rdbuf();
    return parse(buffer.str(), path);
}

int CsvTable::column(const std::string& name) const {
    const auto it = columnIndex_.find(str::toLower(name));
    return it == columnIndex_.end() ? -1 : it->second;
}

void CsvTable::requireColumns(const std::vector<std::string>& names) const {
    std::string missing;
    for (const auto& n : names) {
        if (column(n) < 0) {
            missing += (missing.empty() ? "" : ", ") + n;
        }
    }
    if (!missing.empty()) {
        throw FileFormatException(source_, "missing required column(s): " + missing);
    }
}

std::string CsvTable::value(const CsvRow& row, const std::string& columnName) const {
    const int idx = column(columnName);
    if (idx < 0 || static_cast<std::size_t>(idx) >= row.fields.size()) {
        return "";
    }
    return row.fields[static_cast<std::size_t>(idx)];
}

std::string CsvTable::escape(const std::string& field) {
    if (field.find_first_of(",\"\n\r") == std::string::npos) {
        return field;
    }
    std::string out = "\"";
    for (char c : field) {
        out += c;
        if (c == '"') {
            out += '"';
        }
    }
    return out + "\"";
}

std::string CsvTable::formatLine(const std::vector<std::string>& fields) {
    std::string line;
    for (std::size_t i = 0; i < fields.size(); ++i) {
        if (i > 0) {
            line += ',';
        }
        line += escape(fields[i]);
    }
    return line;
}

void CsvTable::writeFile(const std::string& path, const std::vector<std::string>& header,
                         const std::vector<std::vector<std::string>>& rows) {
    std::ofstream file(path, std::ios::trunc);
    if (!file) {
        throw FileIOException("Cannot write '" + path + "'");
    }
    file << formatLine(header) << '\n';
    for (const auto& r : rows) {
        file << formatLine(r) << '\n';
    }
    if (!file) {
        throw FileIOException("Error while writing '" + path + "'");
    }
}

}  // namespace voltguard
