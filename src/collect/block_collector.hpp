#pragma once

#include <cstdint>
#include <map>
#include <string>
#include <unordered_map>
#include <vector>

#include "../model.hpp"
#include "price_table.hpp"
#include "rpc_client.hpp"

// Turns one raw block into the list of transfer legs the algorithms consume:
// the native ETH value of every transaction plus every ERC-20 Transfer event of
// a tracked token. Legs without a price for that day are dropped and counted.
class BlockCollector {
public:
    // tokens has to outlive the collector, the transfers point into it
    BlockCollector(RpcClient& rpc, const PriceTable& prices, const std::vector<Token>& tokens);

    Block collect(uint64_t block_number);

    // Split out from collect() so the decoding can be run on a stored block.
    Block decode(const nlohmann::json& raw) const;

    const std::map<std::string, uint64_t>& unpriced_transfers() const { return unpriced_; }

private:
    RpcClient& rpc_;
    const PriceTable& prices_;
    const Token* eth_;
    std::unordered_map<std::string, const Token*> tracked_erc20_; // lowercase contract address
    mutable std::map<std::string, uint64_t> unpriced_;
};
