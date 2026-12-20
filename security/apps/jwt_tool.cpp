// jwt-tool: выпуск и проверка токена JWT (HS256).
//   jwt-tool issue  <secret> <subject> <ttl_seconds> [now]
//   jwt-tool verify <secret> <token> [now]
#include <cstdio>
#include <ctime>
#include <string>

#include "qsec/jwt.hpp"

int main(int argc, char** argv) {
  if (argc < 4) { std::fprintf(stderr, "использование: jwt-tool issue|verify ...\n"); return 2; }
  const std::string cmd = argv[1], secret = argv[2];
  if (cmd == "issue" && argc >= 5) {
    const long long now = argc >= 6 ? std::stoll(argv[5]) : static_cast<long long>(std::time(nullptr));
    const nlohmann::json claims{{"sub", argv[3]}, {"iat", now}, {"exp", now + std::stoll(argv[4])}, {"scope", "indicators:read"}};
    std::printf("%s\n", qsec::jwt_sign_hs256(claims, secret).c_str());
    return 0;
  }
  if (cmd == "verify") {
    const long long now = argc >= 5 ? std::stoll(argv[4]) : static_cast<long long>(std::time(nullptr));
    std::string why;
    const auto claims = qsec::jwt_verify_hs256(argv[3], secret, now, &why);
    if (!claims) { std::printf("ОТКЛОНЁН: %s\n", why.c_str()); return 1; }
    std::printf("ПРИНЯТ: %s\n", claims->dump().c_str());
    return 0;
  }
  return 2;
}
