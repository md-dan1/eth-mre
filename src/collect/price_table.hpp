#pragma once

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <unordered_map>

// Daily USD prices, one value per coin and UTC day, loaded from a ";"-delimited
// CSV (coin;date;usd_value). There is no intra-day granularity: every transfer
// of the same day is valued with the same price.
class PriceTable {
public:
    explicit PriceTable(const std::filesystem::path& csv_path);

    std::optional<double> usd_price(const std::string& coin, int32_t day) const;

    size_t coin_count() const { return prices_.size(); }
    size_t point_count() const { return point_count_; }

    static int32_t day_of(int64_t timestamp) { return static_cast<int32_t>(timestamp / 86400); }

private:
    std::unordered_map<std::string, std::unordered_map<int32_t, double>> prices_;
    size_t point_count_ = 0;
};
