"""Задание 10.2–10.3: регистрация функции tick-alerts и привязки к потоку ticks в эмуляторе."""
import io, json, sys, zipfile
import boto3

PF = int(sys.argv[1]) if len(sys.argv) > 1 else 4      # коэффициент параллельности = шардов варианта (4)
iam, lam, kin = boto3.client("iam"), boto3.client("lambda"), boto3.client("kinesis")

trust = {"Version": "2012-10-17", "Statement": [{"Effect": "Allow", "Action": "sts:AssumeRole",
                                                  "Principal": {"Service": "lambda.amazonaws.com"}}]}
try:
    role_arn = iam.create_role(RoleName="tick-alerts-role",
                               AssumeRolePolicyDocument=json.dumps(trust))["Role"]["Arn"]
except iam.exceptions.EntityAlreadyExistsException:
    role_arn = iam.get_role(RoleName="tick-alerts-role")["Role"]["Arn"]

buf = io.BytesIO()
with zipfile.ZipFile(buf, "w") as z:
    z.write("lambda_handler.py")
try:
    lam.create_function(FunctionName="tick-alerts", Runtime="python3.12", Role=role_arn,
                        Handler="lambda_handler.handler", Code={"ZipFile": buf.getvalue()})
    print("функция tick-alerts создана")
except lam.exceptions.ResourceConflictException:
    print("функция tick-alerts уже существует")

stream_arn = kin.describe_stream_summary(StreamName="ticks")["StreamDescriptionSummary"]["StreamARN"]
print(f"поток: {stream_arn}")
try:
    resp = lam.create_event_source_mapping(
        EventSourceArn=stream_arn, FunctionName="tick-alerts",
        StartingPosition="TRIM_HORIZON", BatchSize=100,
        MaximumBatchingWindowInSeconds=5, ParallelizationFactor=PF)
except Exception as e:
    print(f"ParallelizationFactor={PF}: ОШИБКА {type(e).__name__}: {e}")
    sys.exit(1)

print(f"ParallelizationFactor={PF}: привязка создана")
for k in ["UUID", "EventSourceArn", "FunctionArn", "State", "StartingPosition", "BatchSize",
          "MaximumBatchingWindowInSeconds", "ParallelizationFactor"]:
    print(f"  {k:32s} {resp.get(k)}")
