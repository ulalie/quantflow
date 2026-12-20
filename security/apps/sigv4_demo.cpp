// sigv4-demo: вычисление подписи AWS Signature Version 4 по шагам.
// Без параметров воспроизводит пример «GET Object» из документации Amazon S3.
#include <cstdio>
#include <string>

#include "qsec/crypto.hpp"
#include "qsec/sigv4.hpp"

int main(int argc, char** argv) {
  // Секретный ключ из примеров Amazon S3 (обратите внимание: «/bPxRfi», а не «+bPxRfi»)
  std::string secret = "wJalrXUtnFEMI/K7MDENG/bPxRfiCYEXAMPLEKEY", access = "AKIAIOSFODNN7EXAMPLE";
  qsec::SigV4Input in;
  in.method = "GET";
  in.canonical_uri = "/test.txt";
  in.amz_date = "20130524T000000Z";
  in.region = "us-east-1";
  in.service = "s3";
  std::string host = "examplebucket.s3.amazonaws.com", range = "bytes=0-9";
  for (int i = 1; i + 1 < argc; i += 2) {
    const std::string k = argv[i], v = argv[i + 1];
    if (k == "--secret") secret = v;
    else if (k == "--date") in.amz_date = v;
    else if (k == "--region") in.region = v;
    else if (k == "--uri") in.canonical_uri = v;
    else if (k == "--host") host = v;
    else if (k == "--range") range = v;
  }
  in.payload_hash = qsec::sha256_hex("");  // тело GET-запроса пустое
  in.headers = {{"host", host}, {"range", range}, {"x-amz-content-sha256", in.payload_hash},
                {"x-amz-date", in.amz_date}};

  std::printf("--- 1. Канонический запрос ---\n%s\n", qsec::sigv4_canonical_request(in).c_str());
  std::printf("--- 2. Строка для подписи ---\n%s\n", qsec::sigv4_string_to_sign(in).c_str());
  std::printf("--- 3. Ключ подписи ---\n%s\n",
              qsec::to_hex(qsec::sigv4_signing_key(secret, in.amz_date.substr(0, 8), in.region, in.service)).c_str());
  std::printf("--- 4. Подпись ---\n%s\n", qsec::sigv4_signature(in, secret).c_str());
  std::printf("--- 5. Заголовок Authorization ---\n%s\n", qsec::sigv4_authorization(in, access, secret).c_str());
  return 0;
}
