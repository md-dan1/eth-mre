#include "csv_output.hpp"
#include "processing/MaxReorgExposure.h"

#include <charconv>
#include <ctime>
#include <stdexcept>

namespace {

// shortest representation that still round-trips, like Python's repr()
std::string format_double(double value) {
    char buffer[32];
    const auto result = std::to_chars(buffer, buffer + sizeof(buffer), value);
    return std::string(buffer, result.ptr);
}

std::string format_timestamp(int64_t timestamp) {
    const std::time_t seconds = static_cast<std::time_t>(timestamp);
    std::tm utc{};
    gmtime_r(&seconds, &utc);
    char buffer[32];
    std::strftime(buffer, sizeof(buffer), "%Y-%m-%d %H:%M:%S", &utc);
    return buffer;
}

std::string make_header(const std::vector<std::string>& columns) {
    std::string header = "block_number;timestamp;epoch";
    for (const std::string& column : columns) {
        header += ';' + column;
    }
    return header;
}

} // namespace

CsvOutput::CsvOutput(const std::filesystem::path& path, const std::vector<std::string>& columns, bool resuming) {
    const std::string header = make_header(columns);

    // appending under a different header would silently shift the columns
    if (resuming) {
        std::ifstream in(path);
        std::string existing;
        std::getline(in, existing);
        if (existing != header) {
            throw std::runtime_error(path.string() + " has header \"" + existing + "\" but the config gives \"" +
                                     header + "\", use a new output file or restore the config");
        }
    }

    out_.open(path, resuming ? std::ios::app : std::ios::out);
    if (!out_) {
        throw std::runtime_error("cannot write to " + path.string());
    }
    if (!resuming) {
        out_ << header << '\n';
    }
}

// The row is built first and flushed on its own, so the file only ever ends on
// a complete line, both for a reader tailing it and for the resume scan.
void CsvOutput::write_row(uint64_t block_number, int64_t timestamp, const std::vector<double>& values) {
    std::string line = std::to_string(block_number) + ';' + format_timestamp(timestamp) + ';' + std::to_string(epoch_of(timestamp));
    for (const double value : values) {
        line += ';';
        line += format_double(value);
    }
    line += '\n';

    out_.write(line.data(), static_cast<std::streamsize>(line.size()));
    flush();
}

std::optional<uint64_t> CsvOutput::last_written_block(const std::filesystem::path& path) {
    std::ifstream in(path);
    if (!in) {
        return std::nullopt;
    }
    std::string line;
    std::string last;
    while (std::getline(in, line)) {
        if (!line.empty()) {
            last = line;
        }
    }
    if (last.empty()) {
        return std::nullopt;
    }
    try {
        return std::stoull(last.substr(0, last.find(';')));
    } catch (const std::exception&) {
        return std::nullopt; // only the header is there
    }
}
