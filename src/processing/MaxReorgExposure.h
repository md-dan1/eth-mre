#pragma once

#include "algorithm.hpp"
#include <map>
#include <cstddef>
#include <cstdint>
#include <deque>

inline constexpr int64_t EPOCH_SIZE = 32;

class MaxReorgExposure : public Algorithm {
public:
    MaxReorgExposure(int delta, bool calculate_marginals);
    MaxReorgExposure(const MaxReorgExposure& other);
    ~MaxReorgExposure() override;

    BlockResult run_on_block(const Block& block) override;

private:
    size_t epochs_delta_;
    bool calculate_marginals_;
    std::map<std::string, double> net_balance_;
    std::deque<Block_Balance_Change*> window_;
    double gain_total_;
    double last_exposure_;
    bool owns_bbcs_ = true;

    double execute_bbc(const Block_Balance_Change& bbc, bool reverse);
    double calc_max_reorg_exposure();
};

Block_Balance_Change* convert_block_to_bbc(const Block& block);
uint64_t epoch_of(int64_t timestamp);
