#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

// Minimal JSON-RPC 2.0 client over a single reused libcurl handle. Subclasses
// only decide how blocks are fetched, a block and its receipts always go out
// in one batch request.
class RpcClient {
public:
    explicit RpcClient(std::string url);
    virtual ~RpcClient();

    RpcClient(const RpcClient&) = delete;
    RpcClient& operator=(const RpcClient&) = delete;

    // Block with fullTransactions, with the matching receipts attached under "receipts".
    virtual nlohmann::json get_block(uint64_t block_number) = 0;

protected:
    // A request's id is its index in the batch.
    static void add_block_requests(nlohmann::json& batch, uint64_t block_number);
    // Results in request order. With allow_errors a failed or missing entry stays null instead of throwing.
    std::vector<nlohmann::json> post_batch(const nlohmann::json& batch, bool allow_errors = false);
    // results[first] with results[first + 1] attached under "receipts".
    static nlohmann::json take_block(std::vector<nlohmann::json>& results, size_t first);

private:
    nlohmann::json post(const nlohmann::json& request);

    std::string url_;
    void* curl_;
    void* headers_;
    std::string response_;
};

// One block per HTTP round trip.
class SingleBlockRpcClient : public RpcClient {
public:
    using RpcClient::RpcClient;

    nlohmann::json get_block(uint64_t block_number) override;
};
