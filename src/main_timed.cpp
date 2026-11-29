#include <algorithm>
#include <atomic>
#include <chrono>
#include <csignal>
#include <cstdio>
#include <exception>
#include <filesystem>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

#include "collect/block_collector.hpp"
#include "collect/price_table.hpp"
#include "collect/RpcClientPrefetchBuffer.hpp"
#include "collect/rpc_client.hpp"
#include "config.hpp"
#include "csv_output.hpp"
#include "processing/algorithm.hpp"
#include "processing/CumulativeWealthGain.h"
#include "processing/MaxReorgExposure.h"
#include "processing/MaxReorgExposureOptimized.h"
#include "processing/transaction_counting.hpp"

namespace fs = std::filesystem;

namespace {

constexpr uint64_t LOG_INTERVAL = 100;
constexpr uint64_t TIMED_ROWS = 1000;

std::atomic<bool> cancelled{false};

void handle_interrupt(int) { cancelled = true; }

void report_unpriced(const BlockCollector& collector) {
    for (const auto& [coin, count] : collector.unpriced_transfers()) {
        std::printf("skipped %llu transfers of %s (no price available)\n", static_cast<unsigned long long>(count),
                    coin.c_str());
    }
}

} // namespace

int main(int argc, char** argv) {
    const fs::path project_root = argc > 1 ? fs::path(argv[1]) : fs::current_path();

    try {
        const Config config = load_config(project_root, project_root / "config" / "config_timed.json");

        std::signal(SIGINT, handle_interrupt);
        std::signal(SIGTERM, handle_interrupt);

        const PriceTable prices(config.prices_csv);
        std::printf("Loaded %zu daily prices for %zu coins\n", prices.point_count(), prices.coin_count());

        SingleBlockRpcClient rpc(config.rpc_url);
        BlockCollector collector(rpc, prices, config.tokens);

        // one algorithm instance per configured window, in column order
        const std::vector<AlgorithmSpec> specs = {
            {"ttv", &make_algorithm<TransactionCounting>, config.deltas.at("transaction_counting")},
            {"mre", &make_algorithm<MaxReorgExposure>, config.deltas.at("max_reorg_exposure")},
            {"asp", &make_algorithm<CumulativeWealthGain>, config.deltas.at("cumulative_wealth_gain")},
        };

        if(config.calculate_marginals) {
            std::printf("[WARNING] calculate_marginals is enabled, the timings are not accurate because they include additional calculations for the marginals\n");
        }

        std::vector<std::unique_ptr<Algorithm>> instances;
        std::vector<std::string> columns;
        int max_delta = 0;
        for (const AlgorithmSpec& spec : specs) {
            for (const int delta : spec.deltas) {
                columns.push_back(spec.prefix + "_" + std::to_string(delta));
                instances.push_back(spec.make(delta, config.calculate_marginals));
                max_delta = std::max(max_delta, delta);
            }
        }

        const fs::path output = config.output_csv;

        // resume where the CSV left off, re-running the warm-up window so the
        // sliding windows are filled before the first new row is written
        uint64_t warm_up_start = config.start_block;
        uint64_t resume_from = config.start_block;
        const auto last_block = CsvOutput::last_written_block(output);
        if (last_block.has_value()) {
            // a window of N blocks needs the N - 1 blocks before the resume point
            const uint64_t warm_up_blocks = static_cast<uint64_t>(max_delta - 1);
            warm_up_start = std::max(config.start_block, *last_block + 1 - warm_up_blocks);
            resume_from = *last_block + 1;
            std::printf("Resuming from block %llu, warm-up starts at %llu (%llu blocks)\n",
                        static_cast<unsigned long long>(resume_from), static_cast<unsigned long long>(warm_up_start),
                        static_cast<unsigned long long>(warm_up_blocks));
        } else {
            std::printf("No existing CSV found, starting fresh at block %llu\n",
                        static_cast<unsigned long long>(config.start_block));
        }

        // nothing is written before the largest window is full
        const uint64_t first_written =
            std::max(resume_from, config.start_block + static_cast<uint64_t>(max_delta - 1));

        CsvOutput csv(output, columns, last_block.has_value());

        // the resume point comes from the main CSV only, keeping the flag
        // consistent across a continued run is up to the user
        std::optional<CsvOutput> marginal_csv;
        if (config.calculate_marginals) {
            fs::path marginal_output = output;
            marginal_output.replace_filename(output.stem().string() + "_marginal" + output.extension().string());
            marginal_csv.emplace(marginal_output, columns, last_block.has_value());
        }

        // run_on_block duration in ms per block and column, follows the result CSV on resume
        if (!config.timings_csv) {
            throw std::runtime_error("the timed runner needs 'timings_csv' in the config");
        }
        CsvOutput timings_csv(*config.timings_csv, columns, last_block.has_value());

        std::vector<double> values(instances.size());
        std::vector<double> marginals(instances.size());
        std::vector<double> durations(instances.size());
        uint64_t rows_written = 0;
        auto started = std::chrono::steady_clock::now();

        for (uint64_t block_number = warm_up_start; block_number < config.end_block && !cancelled; ++block_number) {
            const Block block = collector.collect(block_number);

            for (size_t i = 0; i < instances.size(); ++i) {
                const auto run_started = std::chrono::steady_clock::now();
                const BlockResult result = instances[i]->run_on_block(block);
                const auto run_finished = std::chrono::steady_clock::now();
                values[i] = result.absolute;
                marginals[i] = result.marginal;
                durations[i] = std::chrono::duration<double, std::milli>(run_finished - run_started).count();
            }

            if (block_number == first_written) {
                std::printf("Warm-up for largest delta (%d blocks) done, writing rows from block %llu\n", max_delta,
                            static_cast<unsigned long long>(block_number));
            }

            if (block_number >= first_written) {
                csv.write_row(block.number, block.timestamp, values);
                if (marginal_csv) {
                    marginal_csv->write_row(block.number, block.timestamp, marginals);
                }
                timings_csv.write_row(block.number, block.timestamp, durations);

                if (++rows_written == TIMED_ROWS) {
                    std::printf("Wrote %llu timed rows, stopping\n", static_cast<unsigned long long>(rows_written));
                    break;
                }
            }

            if ((block_number - warm_up_start + 1) % LOG_INTERVAL == 0) {
                const auto now = std::chrono::steady_clock::now();
                const double seconds = std::chrono::duration<double>(now - started).count();
                std::fprintf(stderr, "block %llu at %.1f blocks/s\n", static_cast<unsigned long long>(block_number),
                             LOG_INTERVAL / seconds);
                started = now;
            }
        }

        csv.flush();
        if (marginal_csv) {
            marginal_csv->flush();
        }
        timings_csv.flush();
        report_unpriced(collector);
        if (cancelled) {
            std::printf("Interrupted, stopped cleanly\n");
        }
    } catch (const std::exception& error) {
        std::fprintf(stderr, "error: %s\n", error.what());
        return 1;
    }

    return 0;
}
