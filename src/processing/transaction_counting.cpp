#include "transaction_counting.hpp"

TransactionCounting::TransactionCounting(int delta_blocks, bool eth_pricing_mode)
    : delta_(static_cast<size_t>(delta_blocks)), eth_pricing_mode_(eth_pricing_mode), gain_total_(0.0) {}

double TransactionCounting::run_on_block(const Block& block) {
    double block_sum = 0.0;
    for (const Transfer& transfer : block.transfers) {
        block_sum += eth_pricing_mode_ ? transfer.eth_amount : transfer.usd_value;
    }

    window_.push_back(block_sum);
    gain_total_ += block_sum;

    // the window holds exactly delta_ blocks, the current one included
    while (window_.size() > delta_) {
        gain_total_ -= window_.front();
        window_.pop_front();
    }

    return gain_total_;
}
