#pragma once

#include <memory>
#include <string>
#include <vector>

#include "../model.hpp"

struct BlockResult {
    double absolute;
    double marginal;
};

// Every volume algorithm keeps its own sliding window and reports two values
// per block. The marginal is only written when calculate_marginals is set, so
// an algorithm may skip it otherwise.
class Algorithm {
public:
    virtual ~Algorithm() = default;
    virtual BlockResult run_on_block(const Block& block) = 0;
};

// One algorithm with the window sizes it is run over, used to build the CSV columns.
struct AlgorithmSpec {
    std::string prefix; // CSV column prefix
    std::unique_ptr<Algorithm> (*make)(int delta_blocks, bool calculate_marginals);
    std::vector<int> deltas; // window sizes in blocks
};

template <typename T>
std::unique_ptr<Algorithm> make_algorithm(int delta_blocks, bool calculate_marginals) {
    return std::make_unique<T>(delta_blocks, calculate_marginals);
}
