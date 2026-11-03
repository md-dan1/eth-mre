import getpass
import json
import sys
import urllib.error
import urllib.request
from datetime import date, datetime, timedelta, timezone
from pathlib import Path

PROJECT_ROOT = Path(__file__).resolve().parents[1]
CONFIG_PATH = Path(__file__).resolve().parent / "config_download_prices.json"
PRICES_CSV = PROJECT_ROOT / "data" / "prices.csv"

# COINGECKO_URL = "https://pro-api.coingecko.com/api/v3" # coingecko pro
COINGECKO_URL = "https://api.coingecko.com/api/v3"
ETH_NAME = "ETH"
# CoinGecko only returns daily points for ranges over 90 days
MIN_RANGE_DAYS = 91


def get_json(url: str, api_key: str):
    # request = urllib.request.Request(url, headers={"x-cg-pro-api-key": api_key})
    request = urllib.request.Request(url, headers={"x-cg-demo-api-key": api_key})
    try:
        with urllib.request.urlopen(request, timeout=60) as resp:
            return json.load(resp)
    except urllib.error.HTTPError as e:
        raise SystemExit(f"{e.code} for {url}: {e.read().decode()}")


def last_days() -> dict[str, date]:
    last = {}
    if not PRICES_CSV.exists():
        return last
    with PRICES_CSV.open() as f:
        next(f, None)
        for line in f:
            if line.strip():
                coin, day, _ = line.strip().split(";")
                last[coin] = max(last.get(coin, date.min), date.fromisoformat(day))
    return last


def daily_prices(api_key: str, token: dict, first_day: date, last_day: date) -> list[tuple[str, float]]:
    to_day = max(last_day + timedelta(days=1), first_day + timedelta(days=MIN_RANGE_DAYS))
    if token["name"] == ETH_NAME:
        path = "/coins/ethereum/market_chart/range"
    else:
        path = f"/coins/ethereum/contract/{token['address'].lower()}/market_chart/range"
    from_ts = int(datetime.combine(first_day, datetime.min.time(), timezone.utc).timestamp())
    to_ts = int(datetime.combine(to_day, datetime.min.time(), timezone.utc).timestamp())
    resp = get_json(f"{COINGECKO_URL}{path}?vs_currency=usd&from={from_ts}&to={to_ts}", api_key)

    prices = {}
    for ms, price in resp["prices"]:
        day = datetime.fromtimestamp(ms / 1000, timezone.utc).date()
        if first_day <= day <= last_day:
            prices.setdefault(day, price)
    return [(day.isoformat(), price) for day, price in sorted(prices.items())]


def main():
    if len(sys.argv) != 3:
        raise SystemExit("usage: script_download_prices.py <start> <end> (YYYY-MM-DD, inclusive)")
    first_day, end_day = date.fromisoformat(sys.argv[1]), date.fromisoformat(sys.argv[2])
    if end_day < first_day:
        raise SystemExit("end is before start")

    with CONFIG_PATH.open() as f:
        tokens = json.load(f)["token"]
    if ETH_NAME not in (t["name"] for t in tokens):
        raise SystemExit(f"no {ETH_NAME} entry in {CONFIG_PATH.name}")

    # today has no 00:00 snapshot yet
    last_day = min(end_day, datetime.now(timezone.utc).date() - timedelta(days=1))
    api_key = getpass.getpass("CoinGecko API key: ")

    # resumes after the last day per coin, gaps are not refilled
    already = last_days()
    if not PRICES_CSV.exists():
        PRICES_CSV.parent.mkdir(parents=True, exist_ok=True)
        PRICES_CSV.write_text("coin;date;usd_value\n")

    for token in tokens:
        from_day = max(first_day, already.get(token["name"], date.min) + timedelta(days=1))
        if from_day > last_day:
            print(f"{token['name']}: up to date")
            continue
        rows = daily_prices(api_key, token, from_day, last_day)
        with PRICES_CSV.open("a") as f:
            f.writelines(f"{token['name']};{day};{price!r}\n" for day, price in rows)
        print(f"{token['name']}: {len(rows)}/{(last_day - from_day).days + 1} days from {from_day}")


if __name__ == "__main__":
    main()
