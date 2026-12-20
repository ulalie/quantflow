"""Конвертное шифрование: ключ данных от KMS шифрует файл локально (AES-256-GCM)."""
import base64
import json
import os
import sys

import boto3
from cryptography.hazmat.primitives.ciphers.aead import AESGCM

kms, s3 = boto3.client("kms"), boto3.client("s3")
bucket = sys.argv[1] if len(sys.argv) > 1 else "cloud-lab-var01"
plaintext = json.dumps({"symbol": "ALFA", "position": 1500, "limit": 250000}).encode()

# 1. Главный ключ (KMS key) хранится в KMS и никогда его не покидает
key_id = kms.create_key(Description="study master key")["KeyMetadata"]["KeyId"]

# 2. KMS выдаёт ключ данных в двух видах: открытом (для шифрования) и зашифрованном (для хранения)
dk = kms.generate_data_key(KeyId=key_id, KeySpec="AES_256")
nonce = os.urandom(12)
ciphertext = AESGCM(dk["Plaintext"]).encrypt(nonce, plaintext, b"ALFA")   # b"ALFA" — связанные данные
del dk["Plaintext"]                                                         # открытый ключ данных больше не нужен

# 3. В хранилище кладём шифртекст, nonce и ЗАШИФРОВАННЫЙ ключ данных
s3.create_bucket(Bucket=bucket)
envelope = {"ciphertext": base64.b64encode(ciphertext).decode(), "nonce": base64.b64encode(nonce).decode(),
            "encrypted_key": base64.b64encode(dk["CiphertextBlob"]).decode(), "aad": "ALFA"}
s3.put_object(Bucket=bucket, Key="secure/position.json.enc", Body=json.dumps(envelope).encode())
print("размер открытого текста:", len(plaintext), "шифртекста (с тегом 16 байт):", len(ciphertext))

# 4. Расшифрование: KMS расшифровывает ключ данных, затем данные расшифровываются локально
env = json.loads(s3.get_object(Bucket=bucket, Key="secure/position.json.enc")["Body"].read())
data_key = kms.decrypt(CiphertextBlob=base64.b64decode(env["encrypted_key"]))["Plaintext"]
print("расшифровано:", AESGCM(data_key).decrypt(base64.b64decode(env["nonce"]),
                                               base64.b64decode(env["ciphertext"]), env["aad"].encode()).decode())

# 5. Шифрование на стороне сервера S3 ключом KMS (SSE-KMS)
s3.put_object(Bucket=bucket, Key="secure/report.csv", Body=b"symbol,var99\nALFA,82602.07\n",
              ServerSideEncryption="aws:kms", SSEKMSKeyId=key_id)
head = s3.head_object(Bucket=bucket, Key="secure/report.csv")
print("SSE:", head.get("ServerSideEncryption"), "ключ:", head.get("SSEKMSKeyId", "")[-12:])
