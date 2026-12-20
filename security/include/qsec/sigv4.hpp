#pragma once
#include <map>
#include <string>

namespace qsec {

// Входные данные запроса для подписи AWS Signature Version 4
struct SigV4Input {
  std::string method;                          // GET, PUT, ...
  std::string canonical_uri;                   // путь, уже URI-кодированный: /test.txt
  std::string canonical_query;                 // отсортированные параметры запроса: a=1&b=2
  std::map<std::string, std::string> headers;  // имена в нижнем регистре, значения без лишних пробелов
  std::string payload_hash;                    // SHA-256 тела в hex
  std::string amz_date;                        // 20130524T000000Z
  std::string region;                          // us-east-1
  std::string service;                         // s3
};

std::string sigv4_canonical_request(const SigV4Input& in);
std::string sigv4_string_to_sign(const SigV4Input& in);
std::string sigv4_signing_key(const std::string& secret, const std::string& date, const std::string& region,
                              const std::string& service);
std::string sigv4_signature(const SigV4Input& in, const std::string& secret);   // 64 hex-символа
std::string sigv4_authorization(const SigV4Input& in, const std::string& access_key, const std::string& secret);

}  // namespace qsec
