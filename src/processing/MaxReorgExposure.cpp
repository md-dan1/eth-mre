//
// Created by Daniel Mader on 03.11.26.
//

#include "MaxReorgExposure.h"

#include <algorithm>
#include <cmath>

constexpr int64_t GENESIS_TIME = 1606824023; // Beacon Chain Mainnet
constexpr int64_t SECONDS_PER_SLOT = 12;
constexpr int64_t EPOCH_SIZE = 32;

MaxReorgExposure::MaxReorgExposure(int delta, bool calculate_marginals)
    : calculate_marginals_(calculate_marginals), gain_total_(0.0) {
    if (delta % EPOCH_SIZE != 0) throw std::invalid_argument("only multiples of 32 are supported as delta");
    epochs_delta_ = static_cast<size_t>(delta / EPOCH_SIZE);
}

MaxReorgExposure::MaxReorgExposure(const MaxReorgExposure& other)
    : epochs_delta_(other.epochs_delta_),
      calculate_marginals_(other.calculate_marginals_),
      net_balance_(other.net_balance_),
      window_(other.window_),
      gain_total_(other.gain_total_),
      owns_bbcs_(false) {}

MaxReorgExposure::~MaxReorgExposure() {
    if (!owns_bbcs_)
        return;
    for (Block_Balance_Change* bbc : window_)
        delete bbc;
}


BlockResult MaxReorgExposure::run_on_block(const Block &block) {
    Block_Balance_Change *bbc = convert_block_to_bbc(block);
    uint64_t current_epoch = epoch_of(bbc->timestamp);

    // remove all blocks that are out of epoch delta
    bool evicted_block = false;
    while (!window_.empty() && epoch_of(window_.front()->timestamp) + epochs_delta_ <= current_epoch) {
        evicted_block = true;
        Block_Balance_Change *old_bbc = window_.front();
        window_.pop_front();
        execute_bbc(*old_bbc, true);
        delete old_bbc;
    }

    double exposure_before = 0.0;
    if (calculate_marginals_ && !this->window_.empty()) {
        // optimization: if no block was evicted exposure before is same as the last exposure value
        exposure_before = evicted_block ? calc_max_reorg_exposure() : last_exposure_;
    }

    window_.push_back(bbc);
    execute_bbc(*bbc, false);

    last_exposure_ = calc_max_reorg_exposure();
    // without calculate_marginals the marginal is meaningless, it is not written
    return {last_exposure_, last_exposure_ - exposure_before};
}

double MaxReorgExposure::execute_bbc(const Block_Balance_Change &bbc, const bool reverse) {
    double block_gain = 0;
    const double sign = reverse ? -1.0 : 1.0;

    for (const auto& [address, delta] : bbc.delta_per_address) {
        auto it = net_balance_.find(address);
        const double old_balance = it == net_balance_.end() ? 0.0 : it->second;
        const double new_balance = old_balance + sign * delta;

        block_gain += std::max(0.0, new_balance) - std::max(0.0, old_balance);

        // drop balances that are net about zero to keep the map small
        if (std::abs(new_balance) < 1e-9) {
            if (it != net_balance_.end())
                net_balance_.erase(it);
        } else if (it != net_balance_.end()) {
            it->second = new_balance;
        } else {
            net_balance_.emplace(address, new_balance);
        }
    }

    gain_total_ += block_gain;
    return block_gain;
}

double MaxReorgExposure::calc_max_reorg_exposure() {
    double max_gain_total = this->gain_total_;

    MaxReorgExposure twin = MaxReorgExposure(*this);

    while(epoch_of(twin.window_.front()->timestamp) < epoch_of(twin.window_.back()->timestamp)) {
        uint64_t epoch_to_be_rmvd = epoch_of(twin.window_.front()->timestamp);

        // remove whole epoch
        while (epoch_of(twin.window_.front()->timestamp) == epoch_to_be_rmvd) {
            Block_Balance_Change *old_bbc = twin.window_.front();
            twin.window_.pop_front();
            twin.execute_bbc(*old_bbc, true);
        }

        max_gain_total = std::max(max_gain_total, twin.gain_total_);
    }

    return max_gain_total;
}

Block_Balance_Change* convert_block_to_bbc(const Block &block) {
    Block_Balance_Change* bbc = new Block_Balance_Change();

    bbc->number = block.number;
    bbc->timestamp = block.timestamp;
    bbc->delta_per_address.reserve(2 * block.transfers.size());

    // same sign convention: the sender goes up by value, the receiver goes down
    for (const Transfer& t : block.transfers) {
        bbc->delta_per_address.emplace_back(t.from, t.usd_value);
        bbc->delta_per_address.emplace_back(t.to, -t.usd_value);
    }

    if (bbc->delta_per_address.empty()) {
        return bbc;
    }

    // sort addresses so similar address are adjacent
    std::sort(bbc->delta_per_address.begin(), bbc->delta_per_address.end());

    // same addresses are merged together
    size_t out = 1;
    for (size_t i = 1; i < bbc->delta_per_address.size(); i++) {
        if (bbc->delta_per_address[out - 1].first == bbc->delta_per_address[i].first)
            bbc->delta_per_address[out - 1].second += bbc->delta_per_address[i].second;
        else
            bbc->delta_per_address[out++] = bbc->delta_per_address[i];
    }
    bbc->delta_per_address.resize(out);

    // address that are net 0 can be removed
    std::erase_if(bbc->delta_per_address, [](const auto& e) { return e.second == 0.0; });

    bbc->delta_per_address.shrink_to_fit();

    return bbc;
}

// only valid for blocks after GENESIS_TIME
uint64_t epoch_of(int64_t timestamp) {
    uint64_t slot = (timestamp - GENESIS_TIME) / SECONDS_PER_SLOT;
    return slot / EPOCH_SIZE;
}


