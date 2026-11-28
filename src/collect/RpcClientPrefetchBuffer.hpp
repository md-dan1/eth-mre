#pragma once

#include "rpc_client.hpp"

// Fetches batch_size blocks per HTTP round trip and hands them out one by one.
class RpcClientPrefetchBuffer : public RpcClient {
public:
    RpcClientPrefetchBuffer(std::string url, uint64_t batch_size);

    nlohmann::json get_block(uint64_t block_number) override;

private:
    void fetch_batch(uint64_t first_block);

    const uint64_t batch_size_;
    uint64_t first_block_ = 0;
    // blocks_[i] is block first_block_ + i, null once it was handed out
    std::vector<nlohmann::json> blocks_;
};
