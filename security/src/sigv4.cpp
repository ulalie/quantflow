#include "qsec/sigv4.hpp"

#include "qsec/crypto.hpp"

namespace qsec {

static std::string signed_headers(const SigV4Input& in) {
  std::string s;
  for (const auto& [k, v] : in.headers) s += (s.empty() ? "" : ";") + k;   // std::map уже упорядочен
  return s;
}

std::string sigv4_canonical_request(const SigV4Input& in) {
  std::string headers;
  for (const auto& [k, v] : in.headers) headers += k + ":" + v + "\n";
  return in.method + "\n" + in.canonical_uri + "\n" + in.canonical_query + "\n" + headers + "\n" +
         signed_headers(in) + "\n" + in.payload_hash;
}

std::string sigv4_string_to_sign(const SigV4Input& in) {
  const std::string date = in.amz_date.substr(0, 8);
  return "AWS4-HMAC-SHA256\n" + in.amz_date + "\n" + date + "/" + in.region + "/" + in.service +
         "/aws4_request\n" + sha256_hex(sigv4_canonical_request(in));
}

std::string sigv4_signing_key(const std::string& secret, const std::string& date, const std::string& region,
                              const std::string& service) {
  const std::string k_date = hmac_sha256("AWS4" + secret, date);
  const std::string k_region = hmac_sha256(k_date, region);
  const std::string k_service = hmac_sha256(k_region, service);
  return hmac_sha256(k_service, "aws4_request");
}

std::string sigv4_signature(const SigV4Input& in, const std::string& secret) {
  const std::string key = sigv4_signing_key(secret, in.amz_date.substr(0, 8), in.region, in.service);
  return to_hex(hmac_sha256(key, sigv4_string_to_sign(in)));
}

std::string sigv4_authorization(const SigV4Input& in, const std::string& access_key, const std::string& secret) {
  return "AWS4-HMAC-SHA256 Credential=" + access_key + "/" + in.amz_date.substr(0, 8) + "/" + in.region + "/" +
         in.service + "/aws4_request, SignedHeaders=" + signed_headers(in) + ", Signature=" + sigv4_signature(in, secret);
}

}  // namespace qsec
