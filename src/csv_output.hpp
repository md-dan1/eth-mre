#pragma once

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <optional>
#include <string>
#include <vector>

// Writes the result CSV: one ";"-delimited row per block,
// block_number;timestamp;<one value per algorithm and window>.
class CsvOutput {
public:
    // Appends when resuming, otherwise creates the file and writes the header.
    CsvOutput(const std::filesystem::path& path, const std::vector<std::string>& columns, bool resuming);

    void write_row(uint64_t block_number, int64_t timestamp, const std::vector<double>& values);
    void flush() { out_.flush(); }

    // Block number of the last row of an existing file, nothing if it has no rows yet.
    static std::optional<uint64_t> last_written_block(const std::filesystem::path& path);

private:
    std::ofstream out_;
};
