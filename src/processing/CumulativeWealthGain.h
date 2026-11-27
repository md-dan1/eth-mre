#pragma once


#include "algorithm.hpp"
#include <map>
#include <cstddef>
#include <deque>

class CumulativeWealthGain : public Algorithm {
public:
    CumulativeWealthGain(int delta, bool calculate_marginals);
    ~CumulativeWealthGain() override;

    BlockResult run_on_block(const Block& block) override;

private:
    size_t delta_;
    bool calculate_marginals_;
    std::map<std::string, double> net_balance_;
    std::deque<Block_Balance_Change*> window_;
    double gain_total_;
    bool owns_bbcs_ = true;

    double execute_bbc(const Block_Balance_Change& bbc, bool reverse);
};

Block_Balance_Change* convert_block_to_bbc(const Block& block);
