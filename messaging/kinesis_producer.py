"""Производитель: записывает котировки портфеля в поток Kinesis, ключ секционирования — тикер."""
import argparse
import hashlib
import json

import boto3

from common import portfolio, ticks_for

ap = argparse.ArgumentParser()
ap.add_argument("--variant", type=int, default=1)
ap.add_argument("--stream", default="ticks")
ap.add_argument("--shards", type=int, default=4)
ap.add_argument("--per-symbol", type=int, default=300)
a = ap.parse_args()

kin = boto3.client("kinesis")
try:                                            # повторный запуск не должен завершаться ошибкой
    kin.create_stream(StreamName=a.stream, ShardCount=a.shards)
except kin.exceptions.ResourceInUseException:
    print(f"поток {a.stream} уже существует — записи добавляются к имеющимся")
kin.get_waiter("stream_exists").wait(StreamName=a.stream)
shards = kin.list_shards(StreamName=a.stream)["Shards"]

def expected_shard(key: str) -> str:
    """MD5(ключ) как 128-битное целое попадает в HashKeyRange ровно одного шарда."""
    h = int(hashlib.md5(key.encode()).hexdigest(), 16)
    for s in shards:
        r = s["HashKeyRange"]
        if int(r["StartingHashKey"]) <= h <= int(r["EndingHashKey"]):
            return s["ShardId"]

mismatch = 0
placed = {}
for sym, ts, price, vol in ticks_for(a.variant, a.per_symbol):
    rec = {"symbol": sym, "ts_ms": ts, "price_cents": price, "volume": vol}
    resp = kin.put_record(StreamName=a.stream, Data=json.dumps(rec).encode(), PartitionKey=sym)
    placed.setdefault(sym, set()).add(resp["ShardId"])
    mismatch += resp["ShardId"] != expected_shard(sym)

print(f"записей: {a.per_symbol * 8}, шардов: {a.shards}, расхождений с расчётом MD5: {mismatch}")
for sym in portfolio(a.variant):
    print(f"  {sym:9s} -> {', '.join(sorted(placed[sym]))} (расчёт: {expected_shard(sym)})")
