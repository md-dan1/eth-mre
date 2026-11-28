#include "RpcClientPrefetchBuffer.hpp"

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
    std::vector<nlohmann::json> results = post_batch(batch);

    first_block_ = first_block;
    blocks_.resize(batch_size_);
    for (uint64_t i = 0; i < batch_size_; ++i) {
        blocks_[i] = take_block(results, 2 * i);
    }
}
