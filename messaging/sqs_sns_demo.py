"""SQS Standard и FIFO, SNS с веерной рассылкой в две очереди."""
import json

import boto3

sqs = boto3.client("sqs")
sns = boto3.client("sns")

# 1. FIFO: порядок в пределах группы и устранение дубликатов по MessageDeduplicationId
fifo = sqs.create_queue(QueueName="orders.fifo", Attributes={"FifoQueue": "true"})["QueueUrl"]
for i, dedup in enumerate(["a", "b", "b", "c"]):          # «b» отправлено дважды
    sqs.send_message(QueueUrl=fifo, MessageBody=f"order-{dedup}", MessageGroupId="ALFA",
                     MessageDeduplicationId=dedup)
got = []
while True:
    msgs = sqs.receive_message(QueueUrl=fifo, MaxNumberOfMessages=10).get("Messages", [])
    if not msgs:
        break
    for m in msgs:
        got.append(m["Body"])
        sqs.delete_message(QueueUrl=fifo, ReceiptHandle=m["ReceiptHandle"])
print("FIFO получено:", got)

# 2. SNS → две очереди (веерная рассылка)
topic = sns.create_topic(Name="price-alerts")["TopicArn"]
queues = {}
for name in ("risk-alerts", "audit-log"):
    url = sqs.create_queue(QueueName=name)["QueueUrl"]
    arn = sqs.get_queue_attributes(QueueUrl=url, AttributeNames=["QueueArn"])["Attributes"]["QueueArn"]
    sns.subscribe(TopicArn=topic, Protocol="sqs", Endpoint=arn, Attributes={"RawMessageDelivery": "true"})
    queues[name] = url
sns.publish(TopicArn=topic, Message=json.dumps({"symbol": "ALFA", "event": "anomaly", "score": 3.4}))
for name, url in queues.items():
    msgs = sqs.receive_message(QueueUrl=url, MaxNumberOfMessages=10).get("Messages", [])
    print(f"очередь {name}: {len(msgs)} сообщ., тело: {msgs[0]['Body'] if msgs else '-'}")
