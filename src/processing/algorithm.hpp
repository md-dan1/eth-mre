#pragma once

#include <memory>
#include <string>
#include <vector>

#include "../model.hpp"

// Every volume algorithm keeps its own sliding window of a fixed number of
// blocks and reports one value per block. What that value means is up to the
// algorithm: a window total, a per-block marginal, whatever its definition is.
class Algorithm {
public:
    virtual ~Algorithm() = default;
    virtual double run_on_block(const Block& block) = 0;
};

// One algorithm with the window sizes it is run over, used to build the CSV columns.
struct AlgorithmSpec {
    std::string prefix; // CSV column prefix
    std::unique_ptr<Algorithm> (*make)(int delta_blocks, bool eth_pricing_mode);
    std::vector<int> deltas; // window sizes in blocks
};

template <typename T>
std::unique_ptr<Algorithm> make_algorithm(int delta_blocks, bool eth_pricing_mode) {
    return std::make_unique<T>(delta_blocks, eth_pricing_mode);
}
