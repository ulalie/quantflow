"""Обработчик AWS Lambda для события Kinesis: декодирует записи и выделяет аномальные скачки цены."""
import base64
import json

THRESHOLD_CENTS = 5  # скачок цены между соседними котировками, считающийся аномальным


def handler(event, context):
    last = {}
    alerts = []
    for rec in event["Records"]:
        t = json.loads(base64.b64decode(rec["kinesis"]["data"]))
        prev = last.get(t["symbol"])
        if prev is not None and abs(t["price_cents"] - prev) >= THRESHOLD_CENTS:
            alerts.append({"symbol": t["symbol"], "ts_ms": t["ts_ms"], "jump_cents": t["price_cents"] - prev})
        last[t["symbol"]] = t["price_cents"]
    # Частичный отказ пакета не используется: обработчик идемпотентен и не имеет побочных эффектов
    return {"processed": len(event["Records"]), "alerts": alerts}


if __name__ == "__main__":
    # Локальная проверка: формируем событие в формате, который Lambda получает от Kinesis
    from common import ticks_for
    records = [{"kinesis": {"partitionKey": s, "data": base64.b64encode(json.dumps(
        {"symbol": s, "ts_ms": ts, "price_cents": p, "volume": v}).encode()).decode()},
        "eventSource": "aws:kinesis"} for s, ts, p, v in ticks_for(12, 50)]
    out = handler({"Records": records}, None)
    print("обработано:", out["processed"], "аномалий:", len(out["alerts"]), out["alerts"][:3])
