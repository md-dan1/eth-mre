#pragma once

#include <cstdint>
#include <string>
#include <vector>

struct Token {
    std::string name;
    std::string address; // lowercase contract address, or "ethereum" for native ETH
    int decimals;
};

// One transfer leg: either the native ETH value of a transaction or a single
// ERC-20 Transfer event. All legs of the same transaction share the hash.
struct Transfer {
    std::string hash;
    const Token* coin;
    std::string from; // lowercase 0x..., 42 chars
    std::string to;
    double eth_amount;
    double usd_value;
};

struct Block {
    uint64_t number;
    int64_t timestamp; // unix seconds
    std::vector<Transfer> transfers;
};
