# mtv++

Measures the Ethereum transaction volume per block. For every block in a
configured range it collects the transferred value (native ETH plus the Transfer
events of a list of tracked ERC-20 tokens), runs it through one or more volume
algorithms over several sliding time windows, and writes one CSV row per block.

Data comes from a plain Ethereum JSON-RPC endpoint, prices from a local daily
price file. Nothing else is needed, no database and no API key.

## Build

Needs CMake 3.20, a C++20 compiler and libcurl. nlohmann/json is downloaded by
CMake on the first configure.

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
```

## Configure

```bash
cp .env.example .env     # then set RCP_URL
```

There are two runners and each reads its own config file:

- `mtv` (the volume run) reads `config/config.json`.
- `mtv_timed` (the timing run) reads `config/config_timed.json`.

Both files have the same keys, so a volume run and a timing run can use
different block ranges, algorithms and output files without touching each other.

- `start_block` / `end_block`: the half-open block range to process.
- `output_csv` / `prices_csv`: paths relative to the project root.
- `calculate_marginals`: also write `<output stem>_marginal.csv` with the marginals.
- `batch_size`: blocks per RPC request in `mtv`. `mtv_timed` always fetches one block per request.
- `timings_csv`: only used by `mtv_timed` and required there, see below.
- `analysis`: per algorithm the list of window sizes, **in blocks**. A window
  of N holds exactly N blocks, the current one included, so `1` is a single
  block. There is no time-based cutoff.
- `token`: the tracked tokens with contract address and decimals. The `ETH`
  entry is required, every value is priced through the daily ETH price.

## Run

```bash
./build/mtv            # from the project root
./build/mtv <path>     # or with the project root as the argument
```

The run is resumable: on restart it continues after the last block in the output
CSV and silently re-processes the preceding blocks so the largest window is
filled again. SIGINT and SIGTERM finish the current block and exit cleanly.

## Timing run

`mtv_timed` measures how long each algorithm takes per block. It is built
together with `mtv` and is started the same way:

```bash
./build/mtv_timed            # from the project root
./build/mtv_timed <path>     # or with the project root as the argument
```

It reads `config/config_timed.json`, not `config/config.json`. Besides the
normal result CSV (`output_csv`) it writes `timings_csv`, which has the same
rows and columns, but each value is the duration of that column's
`run_on_block` call in ms. Fetching and decoding are not included. Keep
`calculate_marginals` off for timing, otherwise the extra work for the marginals
is part of the measured time.

A run stops after 1000 written rows. Starting it again resumes after the last
block in `output_csv`, so the timings CSV grows by another 1000 rows each time.

## Attribution

The `asp` algorithm (`src/processing/CumulativeWealthGain.*`) is a C++ port of
`alg_cumulative_wealth_gain.py` from
[measuring-transaction-volume](https://github.com/clemensJul/measuring-transaction-volume)
by Clemens Blum, used under the MIT License (Copyright (c) 2026 Clemens Blum).
The port keeps the original net-balance logic but counts the window in blocks
instead of seconds, and nets the balance changes per block before applying
them.

Price data powered by [CoinGecko API](https://www.coingecko.com/en/api).

The daily USD prices are downloaded with `scripts/script_download_prices.py`.
The `data/prices.csv` in the repository only holds made-up example prices to
show the format, replace it with a real download before a run.
