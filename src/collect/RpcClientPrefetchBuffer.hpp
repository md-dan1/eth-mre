#pragma once

#include "rpc_client.hpp"

// Fetches BATCH_SIZE blocks per HTTP round trip and hands them out one by one.
class RpcClientPrefetchBuffer : public RpcClient {
public:
    using RpcClient::RpcClient;

    nlohmann::json get_block(uint64_t block_number) override;

private:
    static constexpr uint64_t BATCH_SIZE = 100;

    void fetch_batch(uint64_t first_block);

    uint64_t first_block_ = 0;
    // blocks_[i] is block first_block_ + i, null once it was handed out
    std::vector<nlohmann::json> blocks_;
};
