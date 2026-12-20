#!/usr/bin/env python3
"""Наполнение озера данных: зона raw (CSV) и зона curated (Parquet), секционирование по дате."""
import argparse
import csv
import datetime as dt
import os

import pyarrow as pa
import pyarrow.parquet as pq

from tickgen import TickGenerator

RAW = "lake/raw/ticks"
CURATED = "lake/curated/ticks"


def build(symbol, seed, base, step, interval, per_day, days, start="2026-01-05"):
    gen = TickGenerator(symbol, seed, base, step, interval)
    day0 = dt.date.fromisoformat(start)
    out = []
    for d in range(days):
        day = day0 + dt.timedelta(days=d)
        rows = []
        for _ in range(per_day):
            sym, ts, price, vol = gen.next()
            rows.append((sym, ts, price, vol))
        out.append((day.isoformat(), rows))
    return out


def write_raw(parts):
    total = 0
    for day, rows in parts:
        d = os.path.join(RAW, f"dt={day}")
        os.makedirs(d, exist_ok=True)
        path = os.path.join(d, "part-0000.csv")
        with open(path, "w", newline="") as f:
            w = csv.writer(f)
            w.writerow(["symbol", "ts_ms", "price_cents", "volume"])
            w.writerows(rows)
        total += os.path.getsize(path)
    return total


def write_curated(parts, compression="snappy"):
    total = 0
    schema = pa.schema([("symbol", pa.string()), ("ts_ms", pa.int64()),
                        ("price_cents", pa.int64()), ("volume", pa.int64())])
    for day, rows in parts:
        d = os.path.join(CURATED, f"dt={day}")
        os.makedirs(d, exist_ok=True)
        path = os.path.join(d, "part-0000.parquet")
        table = pa.Table.from_pydict({
            "symbol": [r[0] for r in rows], "ts_ms": [r[1] for r in rows],
            "price_cents": [r[2] for r in rows], "volume": [r[3] for r in rows]}, schema=schema)
        pq.write_table(table, path, compression=compression)
        total += os.path.getsize(path)
    return total


if __name__ == "__main__":
    ap = argparse.ArgumentParser(description="наполнение озера данных котировками варианта")
    ap.add_argument("--symbol", default="ALFA")
    ap.add_argument("--seed", type=int, default=1037)
    ap.add_argument("--base", type=int, default=5750)
    ap.add_argument("--step", type=int, default=10)
    ap.add_argument("--interval", type=int, default=500)
    ap.add_argument("--per-day", type=int, default=100000)
    ap.add_argument("--days", type=int, default=5)
    ap.add_argument("--compression", default="snappy", choices=["snappy", "zstd", "gzip", "none"])
    a = ap.parse_args()
    parts = build(a.symbol, a.seed, a.base, a.step, a.interval, a.per_day, a.days)
    raw = write_raw(parts)
    cur = write_curated(parts, a.compression if a.compression != "none" else None)
    n = a.per_day * a.days
    print(f"котировок           {n}")
    print(f"raw (CSV)           {raw:>10} байт   {raw / n:6.2f} байт на котировку")
    print(f"curated (Parquet)   {cur:>10} байт   {cur / n:6.2f} байт на котировку")
    print(f"отношение           {raw / cur:.2f}")
