"""Потребитель: читает все шарды, считает окна по одной минуте и пишет итоги в DynamoDB."""
import argparse
import json
from collections import defaultdict
from decimal import Decimal

import boto3

ap = argparse.ArgumentParser()
ap.add_argument("--stream", default="ticks")
ap.add_argument("--table", default="window_stats")
ap.add_argument("--window-ms", type=int, default=60_000)
a = ap.parse_args()

kin = boto3.client("kinesis")
ddb = boto3.resource("dynamodb")

# Агрегаты по ключу (тикер, начало окна)
agg = defaultdict(lambda: {"n": 0, "sum": 0, "min": None, "max": None, "volume": 0})
per_shard = {}
for shard in kin.list_shards(StreamName=a.stream)["Shards"]:
    it = kin.get_shard_iterator(StreamName=a.stream, ShardId=shard["ShardId"],
                                ShardIteratorType="TRIM_HORIZON")["ShardIterator"]
    got = 0
    while it:
        resp = kin.get_records(ShardIterator=it, Limit=1000)
        for r in resp["Records"]:
            t = json.loads(r["Data"])
            w = t["ts_ms"] - t["ts_ms"] % a.window_ms          # начало «плиточного» окна
            s = agg[(t["symbol"], w)]
            s["n"] += 1
            s["sum"] += t["price_cents"]
            s["min"] = t["price_cents"] if s["min"] is None else min(s["min"], t["price_cents"])
            s["max"] = t["price_cents"] if s["max"] is None else max(s["max"], t["price_cents"])
            s["volume"] += t["volume"]
            got += 1
        if not resp["Records"] and resp.get("MillisBehindLatest", 0) == 0:
            break
        it = resp.get("NextShardIterator")
    per_shard[shard["ShardId"]] = got

try:
    table = ddb.create_table(TableName=a.table, BillingMode="PAY_PER_REQUEST",
                             KeySchema=[{"AttributeName": "symbol", "KeyType": "HASH"},
                                        {"AttributeName": "window_start", "KeyType": "RANGE"}],
                             AttributeDefinitions=[{"AttributeName": "symbol", "AttributeType": "S"},
                                                   {"AttributeName": "window_start", "AttributeType": "N"}])
    table.wait_until_exists()
except ddb.meta.client.exceptions.ResourceInUseException:
    table = ddb.Table(a.table)

written = skipped = 0
for (sym, w), s in agg.items():
    try:
        # Условная запись: итог окна пишется один раз. Повторная обработка потока
        # (перезапуск потребителя, повторная доставка) не перезапишет готовый итог.
        table.put_item(Item={"symbol": sym, "window_start": w, "count": s["n"],
                             "avg_price": Decimal(str(round(s["sum"] / s["n"] / 100, 4))),
                             "min_price": Decimal(s["min"]) / 100, "max_price": Decimal(s["max"]) / 100,
                             "volume": s["volume"]},
                       ConditionExpression="attribute_not_exists(window_start)")
        written += 1
    except ddb.meta.client.exceptions.ConditionalCheckFailedException:
        skipped += 1

print("прочитано по шардам:", per_shard, "всего:", sum(per_shard.values()))
print(f"окон записано: {written}, пропущено (итог уже есть): {skipped}")
first = sorted(agg)[0]
s = agg[first]
print(f"пример: {first[0]} окно {first[1]} -> n={s['n']} avg={s['sum'] / s['n'] / 100:.4f}")
