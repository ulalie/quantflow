"""ЛР 12, задание 6 (пункты 3-6): разбор конверта, подмена AAD, отключение главного ключа, SSE-KMS.
Запуск после kms_envelope.py:  python3 python/security/envelope_checks.py cloud-lab-var12
"""
import base64
import json
import sys

import boto3
from botocore.exceptions import ClientError
from cryptography.exceptions import InvalidTag
from cryptography.hazmat.primitives.ciphers.aead import AESGCM

kms, s3 = boto3.client("kms"), boto3.client("s3")
bucket = sys.argv[1] if len(sys.argv) > 1 else "cloud-lab-var12"
b64 = base64.b64decode

# 3. Конверт из хранилища
raw = s3.get_object(Bucket=bucket, Key="secure/position.json.enc")["Body"].read()
env = json.loads(raw)
print("=== 3. Содержимое конверта s3://%s/secure/position.json.enc ===" % bucket)
print(json.dumps(env, indent=2, ensure_ascii=False))
for field in ("ciphertext", "nonce", "encrypted_key"):
    print(f"  {field:14s}: {len(b64(env[field]))} байт")
print(f"  {'aad':14s}: {env['aad']!r} (открыто, но входит в тег)")

dec = kms.decrypt(CiphertextBlob=b64(env["encrypted_key"]))
key_arn, data_key = dec["KeyId"], dec["Plaintext"]
key_id = key_arn.split("/")[-1]          # короткий идентификатор ключа (без ARN)
print("  ключ данных зашифрован главным ключом:", key_arn)
print("  расшифровано с верными AAD:",
      AESGCM(data_key).decrypt(b64(env["nonce"]), b64(env["ciphertext"]), env["aad"].encode()).decode())

# 4. Подмена связанных данных
print("\n=== 4. Расшифрование с подменёнными AAD (LIMA вместо ALFA) ===")
try:
    AESGCM(data_key).decrypt(b64(env["nonce"]), b64(env["ciphertext"]), b"LIMA")
    print("  расшифровано (не ожидалось!)")
except InvalidTag:
    print("  ОШИБКА InvalidTag: тег не совпал, открытый текст не выдан")
del data_key

# 5. Отключение главного ключа
print("\n=== 5. Отключение главного ключа ===")
try:
    kms.disable_key(KeyId=key_id)
except ClientError as e:
    sys.exit("  эмулятор не выполнил DisableKey: %s (см. moto.log)" % e.response["Error"].get("Code"))
print("  состояние ключа:", kms.describe_key(KeyId=key_id)["KeyMetadata"]["KeyState"])
try:
    kms.decrypt(CiphertextBlob=b64(env["encrypted_key"]))
    print("  ключ данных РАСШИФРОВАН: эмулятор не проверяет состояние ключа")
except ClientError as e:
    print("  отказ:", e.response["Error"]["Code"], "-", e.response["Error"]["Message"])
kms.enable_key(KeyId=key_id)
print("  ключ снова включён:", kms.describe_key(KeyId=key_id)["KeyMetadata"]["KeyState"])

# 6. Шифрование на стороне хранилища
print("\n=== 6. Объект с шифрованием на стороне хранилища (SSE-KMS) ===")
head = s3.head_object(Bucket=bucket, Key="secure/report.csv")
print("  ServerSideEncryption:", head.get("ServerSideEncryption"))
print("  SSEKMSKeyId:         ", head.get("SSEKMSKeyId"))
body = s3.get_object(Bucket=bucket, Key="secure/report.csv")["Body"].read().decode()
print("  содержимое при чтении (расшифровано хранилищем):", body.replace("\n", " | "))
