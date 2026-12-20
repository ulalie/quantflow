#pragma once
#include <nlohmann/json.hpp>
#include <optional>
#include <string>

namespace qsec {

// JWT с алгоритмом HS256 (RFC 7519, RFC 7515): base64url(header).base64url(payload).base64url(HMAC)
std::string jwt_sign_hs256(const nlohmann::json& payload, const std::string& secret);

// Проверяет алгоритм, подпись и срок действия (exp, секунды UNIX). При ошибке — std::nullopt.
std::optional<nlohmann::json> jwt_verify_hs256(const std::string& token, const std::string& secret, long long now,
                                               std::string* reason = nullptr);

}  // namespace qsec
