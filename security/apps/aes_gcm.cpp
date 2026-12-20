// aes-gcm: шифрование AES-256-GCM средствами EVP (аутентифицированное шифрование).
//   aes-gcm enc <key_hex64> <nonce_hex24> <plaintext>   -> ciphertext_hex tag_hex
//   aes-gcm dec <key_hex64> <nonce_hex24> <ct_hex> <tag_hex>
#include <openssl/evp.h>

#include <cstdio>
#include <stdexcept>
#include <string>

#include "qsec/crypto.hpp"

static std::string from_hex(const std::string& h) {
  std::string out;
  for (std::size_t i = 0; i + 1 < h.size(); i += 2) out.push_back(static_cast<char>(std::stoi(h.substr(i, 2), nullptr, 16)));
  return out;
}

int main(int argc, char** argv) {
  if (argc < 5) { std::fprintf(stderr, "использование: aes-gcm enc|dec ...\n"); return 2; }
  const std::string mode = argv[1], key = from_hex(argv[2]), iv = from_hex(argv[3]);
  if (key.size() != 32 || iv.size() != 12) { std::fprintf(stderr, "ключ 32 байта, nonce 12 байт\n"); return 2; }
  EVP_CIPHER_CTX* ctx = EVP_CIPHER_CTX_new();
  auto u = [](const std::string& s) { return reinterpret_cast<const unsigned char*>(s.data()); };
  int len = 0, total = 0;
  if (mode == "enc") {
    const std::string pt = argv[4];
    std::string ct(pt.size(), '\0'), tag(16, '\0');
    EVP_EncryptInit_ex(ctx, EVP_aes_256_gcm(), nullptr, u(key), u(iv));
    EVP_EncryptUpdate(ctx, reinterpret_cast<unsigned char*>(ct.data()), &len, u(pt), static_cast<int>(pt.size()));
    total = len;
    EVP_EncryptFinal_ex(ctx, reinterpret_cast<unsigned char*>(ct.data()) + total, &len);
    EVP_CIPHER_CTX_ctrl(ctx, EVP_CTRL_GCM_GET_TAG, 16, tag.data());          // тег аутентичности
    std::printf("%s %s\n", qsec::to_hex(ct).c_str(), qsec::to_hex(tag).c_str());
  } else {
    if (argc < 6) return 2;
    const std::string ct = from_hex(argv[4]);
    std::string tag = from_hex(argv[5]), pt(ct.size(), '\0');
    EVP_DecryptInit_ex(ctx, EVP_aes_256_gcm(), nullptr, u(key), u(iv));
    EVP_DecryptUpdate(ctx, reinterpret_cast<unsigned char*>(pt.data()), &len, u(ct), static_cast<int>(ct.size()));
    EVP_CIPHER_CTX_ctrl(ctx, EVP_CTRL_GCM_SET_TAG, 16, tag.data());
    const int ok = EVP_DecryptFinal_ex(ctx, reinterpret_cast<unsigned char*>(pt.data()) + len, &len);
    if (ok <= 0) { std::printf("ОШИБКА: данные или тег изменены\n"); EVP_CIPHER_CTX_free(ctx); return 1; }
    std::printf("%s\n", pt.c_str());
  }
  EVP_CIPHER_CTX_free(ctx);
  return 0;
}
