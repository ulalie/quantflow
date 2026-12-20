"""Задание 9.2: третья подписка темы alerts-filtered — только сообщения инструмента LIMA."""
import json
import boto3

sqs, sns = boto3.client("sqs"), boto3.client("sns")
topic = sns.create_topic(Name="alerts-filtered")["TopicArn"]

url = sqs.create_queue(QueueName="lima-only")["QueueUrl"]
arn = sqs.get_queue_attributes(QueueUrl=url, AttributeNames=["QueueArn"])["Attributes"]["QueueArn"]
sns.subscribe(TopicArn=topic, Protocol="sqs", Endpoint=arn,
              Attributes={"RawMessageDelivery": "true",
                          "FilterPolicy": json.dumps({"symbol": ["LIMA"]})})

sent = [("LIMA", "high"), ("ALFA", "high"), ("MIKE", "low"), ("LIMA", "low")]
for sym, sev in sent:
    sns.publish(TopicArn=topic, Message=json.dumps({"symbol": sym, "severity": sev}),
                MessageAttributes={"symbol":   {"DataType": "String", "StringValue": sym},
                                   "severity": {"DataType": "String", "StringValue": sev}})
print("опубликовано:", sent)

got = sqs.receive_message(QueueUrl=url, MaxNumberOfMessages=10).get("Messages", [])
print(f"очередь lima-only: {len(got)} сообщ.",
      [(json.loads(m["Body"])["symbol"], json.loads(m["Body"])["severity"]) for m in got])
