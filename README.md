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

`config/config.json`:

- `start_block` / `end_block`: the half-open block range to process.
- `pricing_mode`: `usd` or `eth`. In `eth` mode the output file gets an `_ETH` suffix.
- `output_csv` / `prices_csv`: paths relative to the project root.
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
