"""Задание 1.4: конфликт трёх участников при условной записи (вариант 12, инструмент LIMA)."""
import boto3
from botocore.exceptions import ClientError

ddb = boto3.client("dynamodb")
TABLE = "positions"
SYMBOL = "LIMA"
MAX_ATTEMPTS = 5          # повторы ограничены, иначе при высокой конкуренции возможен бесконечный цикл

try:
    ddb.create_table(TableName=TABLE, BillingMode="PAY_PER_REQUEST",
                     KeySchema=[{"AttributeName": "symbol", "KeyType": "HASH"}],
                     AttributeDefinitions=[{"AttributeName": "symbol", "AttributeType": "S"}])
except ddb.exceptions.ResourceInUseException:
    pass


def reset():
    ddb.put_item(TableName=TABLE, Item={"symbol": {"S": SYMBOL}, "qty": {"N": "100"}, "version": {"N": "0"}})


def read():
    it = ddb.get_item(TableName=TABLE, Key={"symbol": {"S": SYMBOL}}, ConsistentRead=True)["Item"]
    return int(it["qty"]["N"]), int(it["version"]["N"])


def update(name, delta, snapshot):
    for attempt in range(1, MAX_ATTEMPTS + 1):
        qty, ver = snapshot if attempt == 1 else read()
        try:
            ddb.put_item(TableName=TABLE,
                         Item={"symbol": {"S": SYMBOL}, "qty": {"N": str(qty + delta)},
                               "version": {"N": str(ver + 1)}},
                         ConditionExpression="version = :v",
                         ExpressionAttributeValues={":v": {"N": str(ver)}})
            print(f"  {name}: записано qty={qty + delta}, версия {ver} -> {ver + 1}, попытка {attempt}")
            return attempt
        except ClientError as e:
            if e.response["Error"]["Code"] != "ConditionalCheckFailedException":
                raise
            print(f"  {name}: конфликт версии {ver}, запись отклонена, повторное чтение")
    raise RuntimeError(f"{name}: превышено число попыток ({MAX_ATTEMPTS})")


# Без условия: все трое читают qty=100, каждый записывает своё — выживает только последняя запись
reset()
snaps = [read(), read(), read()]
for (q, _), d in zip(snaps, (+10, -30, +5)):
    ddb.put_item(TableName=TABLE, Item={"symbol": {"S": SYMBOL}, "qty": {"N": str(q + d)}, "version": {"N": "1"}})
print("без условия: итог qty =", read()[0], "(ожидалось 100 + 10 - 30 + 5 = 85)")

# С условием: все трое прочитали версию 0, записывают по очереди
reset()
snaps = [read(), read(), read()]
attempts = {name: update(name, d, s) for name, d, s in zip("ABC", (+10, -30, +5), snaps)}
qty, ver = read()
print(f"с условием: итог qty = {qty}, версия = {ver}, попытки: " +
      ", ".join(f"{k} = {v}" for k, v in attempts.items()))
