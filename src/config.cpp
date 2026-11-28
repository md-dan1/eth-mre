#include "config.hpp"

#include <cctype>
#include <cstdlib>
#include <fstream>
#include <stdexcept>

#include <nlohmann/json.hpp>

namespace fs = std::filesystem;
using nlohmann::json;

namespace {

std::string trim(const std::string& s) {
    const auto first = s.find_first_not_of(" \t\r\n\"");
    if (first == std::string::npos) {
        return {};
    }
    const auto last = s.find_last_not_of(" \t\r\n\"");
    return s.substr(first, last - first + 1);
}

std::string read_env_file(const fs::path& path, const std::string& key) {
    std::ifstream in(path);
    if (!in) {
        return {};
    }
    std::string line;
    while (std::getline(in, line)) {
        if (line.empty() || line[0] == '#') {
            continue;
        }
        const auto eq = line.find('=');
        if (eq == std::string::npos) {
            continue;
        }
        if (trim(line.substr(0, eq)) == key) {
            return trim(line.substr(eq + 1));
        }
    }
    return {};
}

std::string lower(std::string s) {
    for (char& c : s) {
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }
    return s;
}

} // namespace

Config load_config(const fs::path& project_root, const fs::path& config_path) {
    std::ifstream in(config_path);
    if (!in) {
        throw std::runtime_error("cannot open " + config_path.string());
    }

    json doc = json::parse(in, nullptr, true, true); // comments allowed

    Config config;
    config.start_block = doc.at("start_block").get<uint64_t>();
    config.end_block = doc.at("end_block").get<uint64_t>();
    config.output_csv = project_root / doc.at("output_csv").get<std::string>();
    config.prices_csv = project_root / doc.at("prices_csv").get<std::string>();
    config.calculate_marginals = doc.at("calculate_marginals").get<bool>();
    if (doc.contains("timings_csv")) {
        config.timings_csv = project_root / doc.at("timings_csv").get<std::string>();
    }
    // read as int so a negative value is caught instead of wrapping around
    const int batch_size = doc.value("batch_size", 1);
    if (batch_size < 1) {
        throw std::runtime_error("batch_size has to be at least 1");
    }
    config.batch_size = batch_size;

    bool has_eth = false;
    for (const auto& entry : doc.at("token")) {
        if (!entry.value("active", true)) {
            continue;
        }
        Token token;
        token.name = entry.at("name").get<std::string>();
        token.address = lower(entry.at("address").get<std::string>());
        token.decimals = entry.at("decimals").get<int>();
        if (token.decimals < 0 || token.decimals > 18) {
            throw std::runtime_error(token.name + " has " + std::to_string(token.decimals) +
                                     " decimals, only 0 to 18 are supported");
        }
        has_eth = has_eth || token.name == "ETH";
        config.tokens.push_back(std::move(token));
    }
    // native legs are valued through the ETH entry, so it is required
    if (!has_eth) {
        throw std::runtime_error("the token list needs an active ETH entry");
    }

    for (const auto& [name, list] : doc.at("analysis").items()) {
        config.deltas[name] = list.get<std::vector<int>>();
        for (const int delta : config.deltas[name]) {
            if (delta < 1) {
                throw std::runtime_error(name + " has a window of " + std::to_string(delta) +
                                         " blocks, the smallest window is 1 block");
            }
        }
    }
    if (config.deltas.empty()) {
        throw std::runtime_error("no deltas configured under 'analysis'");
    }

    if (const char* env = std::getenv("RCP_URL")) {
        config.rpc_url = env;
    } else {
        config.rpc_url = read_env_file(project_root / ".env", "RCP_URL");
    }
    if (config.rpc_url.empty()) {
        throw std::runtime_error("RCP_URL is not set, neither in the environment nor in .env");
    }

    return config;
}
