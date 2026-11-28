#pragma once

#include <filesystem>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include "model.hpp"

struct Config {
    uint64_t start_block;
    uint64_t end_block;
    std::filesystem::path output_csv;
    bool calculate_marginals; // also write <output stem>_marginal.csv
    std::optional<std::filesystem::path> timings_csv; // only used by the timed runner
    std::filesystem::path prices_csv;
    std::vector<Token> tokens; // active ones only
    std::map<std::string, std::vector<int>> deltas; // algorithm name -> window sizes in blocks
    std::string rpc_url;
    uint64_t batch_size; // blocks per RPC round trip, only used by the prefetching runner
};

// Reads the given config file and takes RCP_URL from the environment, falling back
// to a .env file in the project root. Paths inside the config are relative to the
// project root. Throws std::runtime_error on anything missing.
Config load_config(const std::filesystem::path& project_root, const std::filesystem::path& config_path);
