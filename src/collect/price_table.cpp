#include "price_table.hpp"

#include <chrono>
#include <cstdio>
#include <fstream>
#include <stdexcept>

namespace {

// "2025-04-15" -> days since the unix epoch
int32_t parse_day(const std::string& date) {
    int year = 0;
    int month = 0;
    int day = 0;
    if (std::sscanf(date.c_str(), "%4d-%2d-%2d", &year, &month, &day) != 3) {
        throw std::runtime_error("malformed date in the price file: " + date);
    }
    const std::chrono::year_month_day ymd{std::chrono::year{year}, std::chrono::month{static_cast<unsigned>(month)},
                                          std::chrono::day{static_cast<unsigned>(day)}};
    return static_cast<int32_t>(std::chrono::sys_days{ymd}.time_since_epoch().count());
}

} // namespace

PriceTable::PriceTable(const std::filesystem::path& csv_path) {
    std::ifstream in(csv_path);
    if (!in) {
        throw std::runtime_error("cannot open the price file " + csv_path.string());
    }

    std::string line;
    std::getline(in, line); // header

    while (std::getline(in, line)) {
        if (line.empty()) {
            continue;
        }
        const auto first = line.find(';');
        const auto second = line.find(';', first + 1);
        if (first == std::string::npos || second == std::string::npos) {
            throw std::runtime_error("malformed price row: " + line);
        }
        const std::string coin = line.substr(0, first);
        const int32_t day = parse_day(line.substr(first + 1, second - first - 1));
        prices_[coin][day] = std::stod(line.substr(second + 1));
        ++point_count_;
    }
}

std::optional<double> PriceTable::usd_price(const std::string& coin, int32_t day) const {
    const auto by_coin = prices_.find(coin);
    if (by_coin == prices_.end()) {
        return std::nullopt;
    }
    const auto price = by_coin->second.find(day);
    if (price == by_coin->second.end()) {
        return std::nullopt;
    }
    return price->second;
}
