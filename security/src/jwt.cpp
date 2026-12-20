#include "qsec/jwt.hpp"

#include "qsec/crypto.hpp"

namespace qsec {

std::string jwt_sign_hs256(const nlohmann::json& payload, const std::string& secret) {
  const std::string header = base64url_encode(R"({"alg":"HS256","typ":"JWT"})");
  const std::string body = base64url_encode(payload.dump());
  const std::string signing_input = header + "." + body;
  return signing_input + "." + base64url_encode(hmac_sha256(secret, signing_input));
}

std::optional<nlohmann::json> jwt_verify_hs256(const std::string& token, const std::string& secret, long long now,
                                               std::string* reason) {
  auto fail = [&](const char* why) -> std::optional<nlohmann::json> {
    if (reason) *reason = why;
    return std::nullopt;
  };
  const auto p1 = token.find('.');
  const auto p2 = token.find('.', p1 == std::string::npos ? 0 : p1 + 1);
  if (p1 == std::string::npos || p2 == std::string::npos) return fail("неверная структура токена");
  nlohmann::json header, payload;
  try {
    header = nlohmann::json::parse(base64url_decode(token.substr(0, p1)));
    payload = nlohmann::json::parse(base64url_decode(token.substr(p1 + 1, p2 - p1 - 1)));
  } catch (...) {
    return fail("заголовок или полезная нагрузка повреждены");
  }
  // Алгоритм задаёт сервер, а не токен: иначе возможна атака с подменой alg на "none"
  if (header.value("alg", "") != "HS256") return fail("недопустимый алгоритм");
  const std::string expected = hmac_sha256(secret, token.substr(0, p2));
  std::string actual;
  try { actual = base64url_decode(token.substr(p2 + 1)); } catch (...) { return fail("подпись повреждена"); }
  if (!constant_time_equal(expected, actual)) return fail("подпись не совпадает");
  if (!payload.contains("exp") || payload["exp"].get<long long>() <= now) return fail("срок действия истёк");
  return payload;
}

}  // namespace qsec
