#include "block_collector.hpp"

#include <array>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <optional>
#include <stdexcept>
#include <string_view>

namespace {

constexpr std::string_view TRANSFER_TOPIC = "0xddf252ad1be2c89b69c2b068fc378daa952ba7f163c4a11628f55a4df523b3ef";
constexpr std::string_view ZERO_ADDRESS = "0x0000000000000000000000000000000000000000";
constexpr std::string_view ETH_NAME = "ETH";

// 10^decimals as an exact double, up to the 18 decimals of ETH
constexpr std::array<double, 19> POW10 = {1e0, 1e1, 1e2, 1e3, 1e4, 1e5, 1e6, 1e7, 1e8, 1e9,
                                          1e10, 1e11, 1e12, 1e13, 1e14, 1e15, 1e16, 1e17, 1e18};

int hex_digit(char c) {
    if (c >= '0' && c <= '9') {
        return c - '0';
    }
    if (c >= 'a' && c <= 'f') {
        return c - 'a' + 10;
    }
    if (c >= 'A' && c <= 'F') {
        return c - 'A' + 10;
    }
    throw std::runtime_error(std::string("not a hex digit: ") + c);
}

uint64_t parse_hex_u64(const std::string& hex) {
    return std::strtoull(hex.c_str(), nullptr, 16);
}

// Returns nothing above 128 bits, no real token supply gets there
// (Transfer logs carrying 2^256-1 do occur on chain).
std::optional<unsigned __int128> parse_hex_amount(std::string_view hex) {
    if (hex.size() >= 2 && hex[0] == '0' && (hex[1] == 'x' || hex[1] == 'X')) {
        hex.remove_prefix(2);
    }
    while (!hex.empty() && hex.front() == '0') {
        hex.remove_prefix(1);
    }
    if (hex.size() > 32) {
        return std::nullopt;
    }
    unsigned __int128 value = 0;
    for (const char c : hex) {
        value = (value << 4) | static_cast<unsigned>(hex_digit(c));
    }
    return value;
}

std::string lower(std::string s) {
    for (char& c : s) {
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }
    return s;
}

// A log topic carries the address right-padded to 32 bytes
std::string address_from_topic(const std::string& topic) {
    if (topic.size() < 40) {
        throw std::runtime_error("topic too short for an address: " + topic);
    }
    return "0x" + lower(topic.substr(topic.size() - 40));
}

bool is_usable(const nlohmann::json& address) {
    return !address.is_null() && address.get<std::string>() != ZERO_ADDRESS;
}

} // namespace

BlockCollector::BlockCollector(RpcClient& rpc, const PriceTable& prices, const std::vector<Token>& tokens)
    : rpc_(rpc), prices_(prices), eth_(nullptr) {
    for (const Token& token : tokens) {
        if (token.name == ETH_NAME) {
            eth_ = &token;
        } else {
            tracked_erc20_[token.address] = &token;
        }
    }
    if (eth_ == nullptr) {
        throw std::runtime_error("the token list needs an active ETH entry");
    }
}

Block BlockCollector::collect(uint64_t block_number) {
    return decode(rpc_.get_block(block_number));
}

Block BlockCollector::decode(const nlohmann::json& raw) const {
    Block block;
    block.number = parse_hex_u64(raw.at("number").get<std::string>());
    block.timestamp = static_cast<int64_t>(parse_hex_u64(raw.at("timestamp").get<std::string>()));

    // every leg is valued through the ETH price, so a missing one is fatal
    const int32_t day = PriceTable::day_of(block.timestamp);
    const std::optional<double> eth_price = prices_.usd_price(eth_->name, day);
    if (!eth_price.has_value()) {
        throw std::runtime_error("no ETH price for the day of block " + std::to_string(block.number));
    }

    const nlohmann::json& transactions = raw.at("transactions");
    const nlohmann::json& receipts = raw.at("receipts");
    if (transactions.size() != receipts.size()) {
        throw std::runtime_error("block " + std::to_string(block.number) + " has " +
                                 std::to_string(transactions.size()) + " transactions but " +
                                 std::to_string(receipts.size()) + " receipts");
    }

    for (size_t i = 0; i < transactions.size(); ++i) {
        const nlohmann::json& tx = transactions[i];
        const std::string hash = tx.at("hash").get<std::string>();

        // top-level value only, internal transfers are not visible here
        if (is_usable(tx.at("from")) && is_usable(tx.at("to"))) {
            const auto wei = parse_hex_amount(tx.at("value").get<std::string>());
            if (wei.has_value() && *wei > 0) {
                const double amount = static_cast<double>(*wei);
                block.transfers.push_back({hash, eth_, lower(tx.at("from").get<std::string>()),
                                           lower(tx.at("to").get<std::string>()), amount / POW10[18],
                                           amount * *eth_price / POW10[18]});
            }
        }

        for (const nlohmann::json& log : receipts[i].at("logs")) {
            const nlohmann::json& topics = log.at("topics");
            if (topics.empty() || lower(topics[0].get<std::string>()) != TRANSFER_TOPIC) {
                continue;
            }
            const auto tracked = tracked_erc20_.find(lower(log.at("address").get<std::string>()));
            if (tracked == tracked_erc20_.end()) {
                continue;
            }
            const Token* coin = tracked->second;

            const std::string from = address_from_topic(topics.at(1).get<std::string>());
            const std::string to = address_from_topic(topics.at(2).get<std::string>());
            if (from == ZERO_ADDRESS || to == ZERO_ADDRESS) {
                continue; // mint or burn
            }

            const auto raw_amount = parse_hex_amount(log.at("data").get<std::string>());
            if (!raw_amount.has_value()) {
                std::fprintf(stderr, "skipped implausible amount: block %llu tx %s %s\n",
                             static_cast<unsigned long long>(block.number), hash.c_str(), coin->name.c_str());
                continue;
            }
            const std::optional<double> price = prices_.usd_price(coin->name, day);
            if (!price.has_value()) {
                ++unpriced_[coin->name];
                continue;
            }

            const double usd_value = static_cast<double>(*raw_amount) * *price / POW10[coin->decimals];
            // USD value converted at the daily ETH price
            block.transfers.push_back({hash, coin, from, to, usd_value / *eth_price, usd_value});
        }
    }

    return block;
}
