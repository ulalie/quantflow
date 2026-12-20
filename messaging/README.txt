Сценарии занятия 10.
Каталог messaging распаковывается в корень проекта quantflow;
команды выполняются из каталога quantflow/messaging.

Перед запуском:

  docker run -d --name moto -p 5001:5000 motoserver/moto:5.2.3
  export AWS_ENDPOINT_URL=http://localhost:5001
  export AWS_ACCESS_KEY_ID=test AWS_SECRET_ACCESS_KEY=test AWS_DEFAULT_REGION=us-east-1
  pip install boto3

Порядок запуска:
  python3 kinesis_producer.py --variant НОМЕР --shards 4 --per-symbol 300
  python3 kinesis_consumer.py
  python3 sqs_sns_demo.py
  python3 dlq_filter_demo.py
  python3 lambda_handler.py          # локальная проверка обработчика

Сброс состояния эмулятора (если нужно начать заново):
  curl -X POST http://localhost:5001/moto-api/reset
