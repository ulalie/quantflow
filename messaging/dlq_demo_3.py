"""Очередь недоставленных сообщений и фильтрация подписки."""
import json
import time

import boto3

sqs = boto3.client("sqs")
sns = boto3.client("sns")

# 1. Очередь недоставленных сообщений: после maxReceiveCount неудачных обработок
dlq = sqs.create_queue(QueueName="orders-dlq3")["QueueUrl"]
dlq_arn = sqs.get_queue_attributes(QueueUrl=dlq, AttributeNames=["QueueArn"])["Attributes"]["QueueArn"]
main = sqs.create_queue(QueueName="orders-main3", Attributes={
    "VisibilityTimeout": "1",                      # короткое время видимости — чтобы опыт был быстрым
    "RedrivePolicy": json.dumps({"deadLetterTargetArn": dlq_arn, "maxReceiveCount": 3})})["QueueUrl"]
sqs.send_message(QueueUrl=main, MessageBody="broken-order")
for attempt in range(1, 6):
    msgs = sqs.receive_message(QueueUrl=main, MaxNumberOfMessages=1).get("Messages", [])
    print(f"попытка {attempt}: получено сообщений {len(msgs)} (обработка «неуспешна», не удаляем)")
    time.sleep(1.2)
moved = sqs.receive_message(QueueUrl=dlq, MaxNumberOfMessages=1).get("Messages", [])
print("в очереди недоставленных:", len(moved), moved[0]["Body"] if moved else "-")

