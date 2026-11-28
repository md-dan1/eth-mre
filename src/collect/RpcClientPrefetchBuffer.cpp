#include "RpcClientPrefetchBuffer.hpp"

#include <cstdio>

RpcClientPrefetchBuffer::RpcClientPrefetchBuffer(std::string url, uint64_t batch_size)
    : RpcClient(std::move(url)), batch_size_(batch_size) {}

nlohmann::json RpcClientPrefetchBuffer::get_block(uint64_t block_number) {
    const bool buffered = block_number >= first_block_ && block_number - first_block_ < blocks_.size() && !blocks_[block_number - first_block_].is_null();
    if (!buffered) {
        fetch_batch(block_number);
    }
    // moved out instead of copied, a block with receipts is a few MB
    return std::move(blocks_[block_number - first_block_]);
}

void RpcClientPrefetchBuffer::fetch_batch(uint64_t first_block) {
    nlohmann::json batch = nlohmann::json::array();
    for (uint64_t i = 0; i < batch_size_; ++i) {
        add_block_requests(batch, first_block + i);
    }
    std::vector<nlohmann::json> results = post_batch(batch, true);
    // the node cuts a too large batch off at the end, so only a prefix of blocks is usable
    uint64_t usable = 0;
    while (usable < batch_size_ && !results[2 * usable].is_null() && !results[2 * usable + 1].is_null()) {
        ++usable;
    }
    if (usable < batch_size_) {
        std::printf("block %llu: only %llu of %llu blocks of the batch could be used\n",
                    static_cast<unsigned long long>(first_block), static_cast<unsigned long long>(usable),
                    static_cast<unsigned long long>(batch_size_));
    }
    if (usable == 0) {
        batch = nlohmann::json::array();
        add_block_requests(batch, first_block);
        results = post_batch(batch);
        usable = 1;
    }

    first_block_ = first_block;
    blocks_.resize(usable);
    for (uint64_t i = 0; i < usable; ++i) {
        blocks_[i] = take_block(results, 2 * i);
    }
}
