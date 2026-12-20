"""reporter: вызывает indicators-api и risk-model через шлюз и сохраняет отчёт в S3."""
import json
import os
import time
import urllib.request

import boto3

gw, sym = os.environ["GATEWAY"], os.environ["SYMBOL"]
q = f"count={os.environ['COUNT']}&sma={os.environ['SMA']}&ema={os.environ['EMA']}&rsi={os.environ['RSI']}"
with urllib.request.urlopen(f"{gw}/v1/series/{sym}?{q}") as r:
    indicators = json.load(r)
    upstream = r.headers.get("X-Upstream")

# Для модели риска нужен сам ряд цен: берём его из генератора варианта
from tickgen import generate
prices = [t[2] / 100 for t in generate(sym, int(os.environ.get("SEED", "1037")),
                                         int(os.environ.get("BASE", "5750")), int(os.environ.get("STEP", "10")),
                                         int(os.environ.get("INTERVAL", "500")), int(os.environ["COUNT"]))]
req = urllib.request.Request(f"{gw}/risk/predict", data=json.dumps({"symbol": sym, "prices": prices}).encode(),
                             headers={"Content-Type": "application/json"}, method="POST")
with urllib.request.urlopen(req) as r:
    risk = json.load(r)

report = {"symbol": sym, "generated_at": int(time.time()), "indicators": indicators, "risk": risk,
          "served_by": upstream}
s3 = boto3.client("s3")
bucket = os.environ["BUCKET"]
s3.create_bucket(Bucket=bucket)
key = f"reports/{sym}/report.json"
s3.put_object(Bucket=bucket, Key=key, Body=json.dumps(report, ensure_ascii=False, indent=2).encode(),
              ContentType="application/json")
print(f"отчёт сохранён: s3://{bucket}/{key}")
print(json.dumps({"sma": indicators["sma"], "rsi": indicators["rsi"],
                  "volatility_forecast": risk["volatility_forecast"], "served_by": upstream}, ensure_ascii=False))
