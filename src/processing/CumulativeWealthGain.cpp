#include "CumulativeWealthGain.h"

#include <algorithm>
#include <cmath>

CumulativeWealthGain::CumulativeWealthGain(int delta, bool calculate_marginals)
    : calculate_marginals_(calculate_marginals), gain_total_(0.0), delta_(delta) {}

CumulativeWealthGain::~CumulativeWealthGain() {
    if (!owns_bbcs_)
        return;
    for (Block_Balance_Change* bbc : window_)
        delete bbc;
}


BlockResult CumulativeWealthGain::run_on_block(const Block &block) {
    Block_Balance_Change *bbc = convert_block_to_bbc(block);

    // remove all blocks that are out of the delta
    while (!window_.empty() && window_.size() >= delta_) {
        Block_Balance_Change *old_bbc = window_.front();
        window_.pop_front();
        execute_bbc(*old_bbc, true);
        delete old_bbc;
    }

    double previous_gain = gain_total_;

    window_.push_back(bbc);
    execute_bbc(*bbc, false);

    return {gain_total_, gain_total_ - previous_gain};
}

double CumulativeWealthGain::execute_bbc(const Block_Balance_Change &bbc, const bool reverse) {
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
