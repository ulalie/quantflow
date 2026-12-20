#pragma once
#include <string>

namespace qsec {

std::string to_hex(const std::string& bytes);                          // байты -> строчные hex-символы
std::string sha256(const std::string& data);                           // 32 байта
std::string sha256_hex(const std::string& data);                       // 64 hex-символа
std::string hmac_sha256(const std::string& key, const std::string& data);  // 32 байта
std::string base64url_encode(const std::string& bytes);                // RFC 4648, §5, без '='
std::string base64url_decode(const std::string& text);
bool constant_time_equal(const std::string& a, const std::string& b);  // сравнение без утечки по времени

}  // namespace qsec
