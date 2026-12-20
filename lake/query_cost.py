#!/usr/bin/env python3
"""Сколько байтов прочитает запрос: полное сканирование, секция, колоночное чтение."""
import glob
import math
import os
import sys

import pyarrow.parquet as pq

PRICE_PER_TB = 5.0         # тариф Athena за сканированный ТБ (us-east-1, сентябрь 2026)
MIN_SCAN_BYTES = 10 << 20  # минимальный тарифицируемый объём на запрос — 10 МБ
MB = 1 << 20               # объём округляется вверх до мегабайта


def size(paths):
    return sum(os.path.getsize(p) for p in paths)


def parquet_column_bytes(paths, columns):
    """Сжатый размер столбцов в файлах Parquet — столько прочитает колоночный движок."""
    total = 0
    for p in paths:
        md = pq.ParquetFile(p).metadata
        names = [md.schema.column(i).name for i in range(md.num_columns)]
        idx = [names.index(c) for c in columns]
        for rg in range(md.num_row_groups):
            for i in idx:
                total += md.row_group(rg).column(i).total_compressed_size
    return total


def cost(nbytes):
    """Тарифицируется объём, округлённый вверх до мегабайта, но не менее 10 МБ."""
    billed = max(math.ceil(nbytes / MB) * MB, MIN_SCAN_BYTES)
    return billed / (1 << 40) * PRICE_PER_TB, billed


def report(title, nbytes):
    c, billed = cost(nbytes)
    print(f"{title:<46} {nbytes:>12} байт   тарифицируется {billed / (1 << 20):8.2f} МБ   {c:.6f} USD")


if __name__ == "__main__":
    day = sys.argv[1] if len(sys.argv) > 1 else "2026-01-07"
    csv_all = sorted(glob.glob("lake/raw/ticks/dt=*/*.csv"))
    csv_day = sorted(glob.glob(f"lake/raw/ticks/dt={day}/*.csv"))
    pq_all = sorted(glob.glob("lake/curated/ticks/dt=*/*.parquet"))
    pq_day = sorted(glob.glob(f"lake/curated/ticks/dt={day}/*.parquet"))
    print(f"запрос: SELECT avg(price_cents) FROM ticks WHERE dt = '{day}'\n")
    report("1. CSV, без секционирования (весь набор)", size(csv_all))
    report("2. CSV, секция одного дня", size(csv_day))
    report("3. Parquet, секция одного дня, все столбцы", size(pq_day))
    report("4. Parquet, секция одного дня, один столбец", parquet_column_bytes(pq_day, ["price_cents"]))
    print()
    print(f"Parquet, весь набор, один столбец: {parquet_column_bytes(pq_all, ['price_cents'])} байт")
