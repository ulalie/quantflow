"""Потерянное обновление и его устранение условной записью (оптимистичная блокировка) в DynamoDB."""
import boto3
from botocore.exceptions import ClientError

ddb = boto3.client("dynamodb")
TABLE = "positions"
try:
    ddb.create_table(TableName=TABLE, BillingMode="PAY_PER_REQUEST",
                     KeySchema=[{"AttributeName": "symbol", "KeyType": "HASH"}],
                     AttributeDefinitions=[{"AttributeName": "symbol", "AttributeType": "S"}])
except ddb.exceptions.ResourceInUseException:
    pass


def reset():
    ddb.put_item(TableName=TABLE, Item={"symbol": {"S": "ALFA"}, "qty": {"N": "100"}, "version": {"N": "0"}})


def read():
    it = ddb.get_item(TableName=TABLE, Key={"symbol": {"S": "ALFA"}}, ConsistentRead=True)["Item"]
    return int(it["qty"]["N"]), int(it["version"]["N"])


# 1. Без условия: оба «процесса» читают qty=100 и записывают свои результаты — одно изменение теряется
reset()
qa, _ = read(); qb, _ = read()
ddb.put_item(TableName=TABLE, Item={"symbol": {"S": "ALFA"}, "qty": {"N": str(qa + 10)}, "version": {"N": "1"}})
ddb.put_item(TableName=TABLE, Item={"symbol": {"S": "ALFA"}, "qty": {"N": str(qb - 30)}, "version": {"N": "1"}})
print("без условия: итог qty =", read()[0], "(ожидалось 100 + 10 - 30 = 80)")


# 2. С условием version = прочитанной версии: второй записывающий получает отказ и повторяет попытку
def update(delta, snapshot=None):
    attempts = 0
    while True:
        attempts += 1
        qty, ver = snapshot if (snapshot and attempts == 1) else read()
        try:
            ddb.put_item(TableName=TABLE,
                         Item={"symbol": {"S": "ALFA"}, "qty": {"N": str(qty + delta)}, "version": {"N": str(ver + 1)}},
                         ConditionExpression="version = :v",
                         ExpressionAttributeValues={":v": {"N": str(ver)}})
            return attempts
        except ClientError as e:
            if e.response["Error"]["Code"] != "ConditionalCheckFailedException":
                raise
            print(f"  конфликт версии {ver}: запись отклонена, повторное чтение")


reset()
snap_a, snap_b = read(), read()               # оба прочитали одну и ту же версию 0
na = update(+10, snap_a)
nb = update(-30, snap_b)
print(f"с условием: итог qty = {read()[0]}, версия = {read()[1]}, попыток A = {na}, B = {nb}")
