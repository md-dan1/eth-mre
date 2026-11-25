#include "RpcClientPrefetchBuffer.hpp"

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
    for (uint64_t i = 0; i < BATCH_SIZE; ++i) {
        add_block_requests(batch, first_block + i);
    }
    std::vector<nlohmann::json> results = post_batch(batch);

    first_block_ = first_block;
    blocks_.resize(BATCH_SIZE);
    for (uint64_t i = 0; i < BATCH_SIZE; ++i) {
        blocks_[i] = take_block(results, 2 * i);
    }
}
