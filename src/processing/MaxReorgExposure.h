#pragma once

#include "algorithm.hpp"
#include <map>
#include <cstddef>
#include <deque>

class MaxReorgExposure : public Algorithm {
public:
    explicit MaxReorgExposure(int delta);
    MaxReorgExposure(const MaxReorgExposure& other);
    ~MaxReorgExposure() override;

    double run_on_block(const Block& block) override;

private:
    size_t epochs_delta_;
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
