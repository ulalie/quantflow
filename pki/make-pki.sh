#!/usr/bin/env bash
# Учебный удостоверяющий центр и сертификат сервера (OpenSSL 3.x)
set -euo pipefail
cd "$(dirname "$0")"
DAYS_CA=${DAYS_CA:-365}
DAYS_SRV=${DAYS_SRV:-90}
CN=${CN:-indicators-api}
CURVE=${CURVE:-P-256}        # кривая ключа: P-256 или P-384
SAN=${SAN:-DNS:$CN,DNS:localhost,IP:127.0.0.1}

# 1. Корневой ключ и самоподписанный сертификат УЦ (кривая P-256)
openssl genpkey -algorithm EC -pkeyopt ec_paramgen_curve:"$CURVE" -out ca.key
openssl req -x509 -new -key ca.key -sha256 -days "$DAYS_CA" -out ca.crt \
  -subj "/CN=Quantflow Study Root CA" \
  -addext "basicConstraints=critical,CA:TRUE" \
  -addext "keyUsage=critical,keyCertSign,cRLSign"

# 2. Ключ сервера и запрос на сертификат (CSR) с альтернативными именами
openssl genpkey -algorithm EC -pkeyopt ec_paramgen_curve:"$CURVE" -out server.key
openssl req -new -key server.key -out server.csr -subj "/CN=$CN" \
  -addext "subjectAltName=$SAN"

# 3. УЦ подписывает запрос; расширения переносятся из CSR
openssl x509 -req -in server.csr -CA ca.crt -CAkey ca.key -CAcreateserial -sha256 -days "$DAYS_SRV" \
  -copy_extensions copyall -out server.crt \
  -extfile <(printf "basicConstraints=critical,CA:FALSE\nkeyUsage=critical,digitalSignature\nextendedKeyUsage=serverAuth\n")

# 4. Проверка цепочки доверия
openssl verify -CAfile ca.crt server.crt
chmod 644 server.key   # учебный стенд: ключ читается непривилегированным пользователем контейнера
