"""Очередь недоставленных сообщений и фильтрация подписки."""
import json
import time

import boto3

sqs = boto3.client("sqs")
sns = boto3.client("sns")

# 1. Очередь недоставленных сообщений: после maxReceiveCount неудачных обработок
dlq = sqs.create_queue(QueueName="orders-dlq")["QueueUrl"]
dlq_arn = sqs.get_queue_attributes(QueueUrl=dlq, AttributeNames=["QueueArn"])["Attributes"]["QueueArn"]
main = sqs.create_queue(QueueName="orders-main", Attributes={
    "VisibilityTimeout": "1",                      # короткое время видимости — чтобы опыт был быстрым
    "RedrivePolicy": json.dumps({"deadLetterTargetArn": dlq_arn, "maxReceiveCount": 2})})["QueueUrl"]
sqs.send_message(QueueUrl=main, MessageBody="broken-order")
for attempt in range(1, 5):
    msgs = sqs.receive_message(QueueUrl=main, MaxNumberOfMessages=1).get("Messages", [])
    print(f"попытка {attempt}: получено сообщений {len(msgs)} (обработка «неуспешна», не удаляем)")
    time.sleep(1.2)
moved = sqs.receive_message(QueueUrl=dlq, MaxNumberOfMessages=1).get("Messages", [])
print("в очереди недоставленных:", len(moved), moved[0]["Body"] if moved else "-")

# 2. Фильтрация подписки: подписчик получает только часть сообщений
topic = sns.create_topic(Name="alerts-filtered")["TopicArn"]
urls = {}
for name, policy in (("high-risk", {"severity": ["high"]}), ("all-events", None)):
    url = sqs.create_queue(QueueName=name)["QueueUrl"]
    arn = sqs.get_queue_attributes(QueueUrl=url, AttributeNames=["QueueArn"])["Attributes"]["QueueArn"]
    attrs = {"RawMessageDelivery": "true"}
    if policy:
        attrs["FilterPolicy"] = json.dumps(policy)
    sns.subscribe(TopicArn=topic, Protocol="sqs", Endpoint=arn, Attributes=attrs)
    urls[name] = url
for sev in ("low", "high"):
    sns.publish(TopicArn=topic, Message=json.dumps({"symbol": "ALFA", "severity": sev}),
                MessageAttributes={"severity": {"DataType": "String", "StringValue": sev}})
for name, url in urls.items():
    got = sqs.receive_message(QueueUrl=url, MaxNumberOfMessages=10).get("Messages", [])
    print(f"очередь {name}: {len(got)} сообщ. {[json.loads(m['Body'])['severity'] for m in got]}")
