#include "rpc_client.hpp"

#include <cstdio>
#include <stdexcept>

#include <curl/curl.h>

namespace {

constexpr long REQUEST_TIMEOUT_SECONDS = 120;

size_t append_response(char* data, size_t size, size_t count, void* target) {
    static_cast<std::string*>(target)->append(data, size * count);
    return size * count;
}

std::string to_hex(uint64_t value) {
    char buffer[32];
    std::snprintf(buffer, sizeof(buffer), "0x%llx", static_cast<unsigned long long>(value));
    return buffer;
}

} // namespace

RpcClient::RpcClient(std::string url) : url_(std::move(url)) {
    curl_global_init(CURL_GLOBAL_DEFAULT);
    CURL* curl = curl_easy_init();
    if (curl == nullptr) {
        throw std::runtime_error("cannot initialise curl");
    }
    curl_slist* headers = curl_slist_append(nullptr, "Content-Type: application/json");

    curl_easy_setopt(curl, CURLOPT_URL, url_.c_str());
    curl_easy_setopt(curl, CURLOPT_POST, 1L);
    curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, append_response);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &response_);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, REQUEST_TIMEOUT_SECONDS);
    // "" offers every encoding curl was built with
    curl_easy_setopt(curl, CURLOPT_ACCEPT_ENCODING, "");

    curl_ = curl;
    headers_ = headers;
}

RpcClient::~RpcClient() {
    curl_easy_cleanup(static_cast<CURL*>(curl_));
    curl_slist_free_all(static_cast<curl_slist*>(headers_));
    curl_global_cleanup();
}

nlohmann::json RpcClient::post(const nlohmann::json& request) {
    const std::string body = request.dump();

    CURL* curl = static_cast<CURL*>(curl_);
    response_.clear();
    curl_easy_setopt(curl, CURLOPT_POSTFIELDS, body.c_str());
    curl_easy_setopt(curl, CURLOPT_POSTFIELDSIZE, static_cast<long>(body.size()));

    const CURLcode code = curl_easy_perform(curl);
    if (code != CURLE_OK) {
        throw std::runtime_error(std::string("RPC request failed: ") + curl_easy_strerror(code));
    }
    return nlohmann::json::parse(response_);
}

void RpcClient::add_block_requests(nlohmann::json& batch, uint64_t block_number) {
    const std::string number = to_hex(block_number);
    batch.push_back({{"jsonrpc", "2.0"}, {"id", batch.size()}, {"method", "eth_getBlockByNumber"}, {"params", {number, true}}});
    batch.push_back({{"jsonrpc", "2.0"}, {"id", batch.size()}, {"method", "eth_getBlockReceipts"}, {"params", {number}}});
}

std::vector<nlohmann::json> RpcClient::post_batch(const nlohmann::json& batch, bool allow_errors) {
    nlohmann::json responses = post(batch);
    // a proxy that rejects the whole batch answers with a single error object
    if (!responses.is_array()) {
        throw std::runtime_error("batch request returned no array: " + responses.dump());
    }

    // JSON-RPC does not guarantee the order of a batch response, so sort by id in one pass
    std::vector<nlohmann::json> results(batch.size());
    for (nlohmann::json& response : responses) {
        if (!response.contains("id") || !response["id"].is_number_unsigned() || response["id"].get<size_t>() >= batch.size()) {
            throw std::runtime_error("batch response with unknown id: " + response.dump());
        }
        const size_t id = response["id"].get<size_t>();
        const std::string method = batch[id]["method"].get<std::string>();
        const bool failed = response.contains("error") || !response.contains("result") || response["result"].is_null();
        if (failed && allow_errors) {
            continue;
        }
        if (response.contains("error")) {
            throw std::runtime_error(method + " returned an error: " + response["error"].dump());
        }
        if (!response.contains("result") || response["result"].is_null()) {
            throw std::runtime_error(method + " returned no result");
        }
        results[id] = std::move(response["result"]);
    }
    for (size_t id = 0; id < results.size() && !allow_errors; ++id) {
        if (results[id].is_null()) {
            throw std::runtime_error(batch[id]["method"].get<std::string>() + " missing from batch response");
        }
    }
    return results;
}

nlohmann::json RpcClient::take_block(std::vector<nlohmann::json>& results, size_t first) {
    nlohmann::json block = std::move(results[first]);
    block["receipts"] = std::move(results[first + 1]);
    return block;
}

nlohmann::json SingleBlockRpcClient::get_block(uint64_t block_number) {
    nlohmann::json batch = nlohmann::json::array();
    add_block_requests(batch, block_number);
    std::vector<nlohmann::json> results = post_batch(batch);
    return take_block(results, 0);
}
