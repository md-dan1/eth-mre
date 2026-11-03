#pragma once

#include <cstdint>
#include <string>

#include <nlohmann/json.hpp>

// Minimal JSON-RPC 2.0 client over a single reused libcurl handle. Calls are
// issued one at a time, no batching: that is all the node proxy supports.
class RpcClient {
public:
    explicit RpcClient(std::string url);
    ~RpcClient();

    RpcClient(const RpcClient&) = delete;
    RpcClient& operator=(const RpcClient&) = delete;

    // Block with fullTransactions, with the matching receipts attached under "receipts".
    nlohmann::json get_block(uint64_t block_number);

private:
    nlohmann::json call(const std::string& method, const nlohmann::json& params);

    std::string url_;
    void* curl_;
    void* headers_;
    std::string response_;
};
