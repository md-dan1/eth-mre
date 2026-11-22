#pragma once

#include <cstdint>
#include <string>

#include <nlohmann/json.hpp>

// Minimal JSON-RPC 2.0 client over a single reused libcurl handle. A block and
// its receipts are fetched in one batch request.
class RpcClient {
public:
    explicit RpcClient(std::string url);
    ~RpcClient();

    RpcClient(const RpcClient&) = delete;
    RpcClient& operator=(const RpcClient&) = delete;

    // Block with fullTransactions, with the matching receipts attached under "receipts".
    nlohmann::json get_block(uint64_t block_number);

private:
    nlohmann::json post(const nlohmann::json& request);

    std::string url_;
    void* curl_;
    void* headers_;
    std::string response_;
};
