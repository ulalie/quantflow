// Тесты на эталонных векторах: FIPS 180-2 (SHA-256), RFC 4231 (HMAC), пример AWS (SigV4).
#include <cstdio>
#include <string>

#include "qsec/crypto.hpp"
#include "qsec/jwt.hpp"
#include "qsec/sigv4.hpp"

static int fails = 0;
#define EXPECT_EQ(a, b) do { if ((a) != (b)) { std::printf("FAIL %d: %s\n  got      %s\n  expected %s\n", __LINE__, #a, std::string(a).c_str(), std::string(b).c_str()); ++fails; } } while (0)
#define EXPECT(c) do { if (!(c)) { std::printf("FAIL %d: %s\n", __LINE__, #c); ++fails; } } while (0)

int main() {
  EXPECT_EQ(qsec::sha256_hex("abc"), "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
  EXPECT_EQ(qsec::sha256_hex(""), "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
  EXPECT_EQ(qsec::to_hex(qsec::hmac_sha256(std::string(20, '\x0b'), "Hi There")),
            "b0344c61d8db38535ca8afceaf0bf12b881dc200c9833da726e9376c2e32cff7");
  EXPECT_EQ(qsec::base64url_decode(qsec::base64url_encode("any carnal pleas")), "any carnal pleas");
  EXPECT_EQ(qsec::base64url_encode("\xfb\xff"), "-_8");

  // Пример «GET Object» из документации Amazon S3
  qsec::SigV4Input in{"GET", "/test.txt", "", {}, qsec::sha256_hex(""), "20130524T000000Z", "us-east-1", "s3"};
  in.headers = {{"host", "examplebucket.s3.amazonaws.com"}, {"range", "bytes=0-9"},
                {"x-amz-content-sha256", in.payload_hash}, {"x-amz-date", in.amz_date}};
  EXPECT_EQ(qsec::sha256_hex(qsec::sigv4_canonical_request(in)),
            "7344ae5b7ee6c3e7e6b0fe0640412a37625d1fbfff95c48bbb2dc43964946972");
  EXPECT_EQ(qsec::sigv4_signature(in, "wJalrXUtnFEMI/K7MDENG/bPxRfiCYEXAMPLEKEY"),
            "f0e8bdb87c964420e857bd35b5d6ed310bd44f0170aba48dd91039c6036bdb41");

  // JWT: подпись, подмена полезной нагрузки, истечение срока
  const std::string tok = qsec::jwt_sign_hs256({{"sub", "student"}, {"exp", 2000}}, "s3cret");
  EXPECT(qsec::jwt_verify_hs256(tok, "s3cret", 1000).has_value());
  EXPECT(!qsec::jwt_verify_hs256(tok, "wrong", 1000).has_value());
  EXPECT(!qsec::jwt_verify_hs256(tok, "s3cret", 2000).has_value());
  const auto p1 = tok.find('.'), p2 = tok.rfind('.');
  const std::string forged = tok.substr(0, p1 + 1) + qsec::base64url_encode(R"({"sub":"admin","exp":2000})") + tok.substr(p2);
  EXPECT(!qsec::jwt_verify_hs256(forged, "s3cret", 1000).has_value());

  if (!fails) std::printf("OK: все эталонные векторы совпали\n");
  return fails ? 1 : 0;
}
