#pragma once

#include <cstddef>
#include <deque>

#include "algorithm.hpp"

// Raw sum of all transfer values in the window, no netting and no clearing.
// Returns the window total.
class TransactionCounting : public Algorithm {
public:
    TransactionCounting(int delta_blocks, bool eth_pricing_mode);

    double run_on_block(const Block& block) override;

private:
    size_t delta_;
    bool eth_pricing_mode_;
    double gain_total_;
    std::deque<double> window_; // one sum per block, at most delta_ entries
};
