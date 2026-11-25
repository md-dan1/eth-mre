#pragma once

#include <filesystem>
#include <map>
#include <string>
#include <vector>

#include "model.hpp"

struct Config {
    uint64_t start_block;
    uint64_t end_block;
    std::filesystem::path output_csv;
    bool calculate_marginals; // also write <output stem>_marginal.csv
    std::filesystem::path prices_csv;
    std::vector<Token> tokens; // active ones only
    std::map<std::string, std::vector<int>> deltas; // algorithm name -> window sizes in blocks
    std::string rpc_url;
};

// Reads config/config.json and takes RCP_URL from the environment, falling back
// to a .env file next to it. Throws std::runtime_error on anything missing.
Config load_config(const std::filesystem::path& project_root);
