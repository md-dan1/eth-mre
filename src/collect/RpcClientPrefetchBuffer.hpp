#pragma once

#include <future>

#include "rpc_client.hpp"

// Fetches batch_size blocks per HTTP round trip and hands them out one by one.
// After a complete batch the next one is requested in a background thread.
class RpcClientPrefetchBuffer : public RpcClient {
public:
    RpcClientPrefetchBuffer(std::string url, uint64_t batch_size);

    nlohmann::json get_block(uint64_t block_number) override;

private:
    std::vector<nlohmann::json> request_batch(uint64_t first_block);
    void fill(uint64_t first_block, std::vector<nlohmann::json> results);

    const uint64_t batch_size_;
    uint64_t first_block_ = 0;
    // blocks_[i] is block first_block_ + i, null once it was handed out
    std::vector<nlohmann::json> blocks_;

    uint64_t next_first_block_ = 0;
    std::future<std::vector<nlohmann::json>> next_;
};
