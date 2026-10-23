// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

#include "orchestrator_crypto.h"
#include "common/orch_log.h"
#include <openssl/evp.h>
#include <openssl/hmac.h>
#include <openssl/sha.h>
#include <openssl/rand.h>
#include <openssl/bio.h>
#include <openssl/buffer.h>
#include <openssl/pem.h>
#include <openssl/ec.h>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <sstream>

// ── BASE64 ──
static std::string base64Encode(const uint8_t* data, size_t len) {
    BIO* b64 = BIO_new(BIO_f_base64());
    BIO* mem = BIO_new(BIO_s_mem());
    b64 = BIO_push(b64, mem);
    BIO_set_flags(b64, BIO_FLAGS_BASE64_NO_NL);
    BIO_write(b64, data, (int)len);
    BIO_flush(b64);
    BUF_MEM* buf;
    BIO_get_mem_ptr(b64, &buf);
    std::string result(buf->data, buf->length);
    BIO_free_all(b64);
    return result;
}

static std::vector<uint8_t> base64Decode(const std::string& s) {
    BIO* b64 = BIO_new(BIO_f_base64());
    BIO_set_flags(b64, BIO_FLAGS_BASE64_NO_NL);
    BIO* mem = BIO_new_mem_buf(s.data(), (int)s.size());
    b64 = BIO_push(b64, mem);
    std::vector<uint8_t> out(s.size());
    int len = BIO_read(b64, out.data(), (int)s.size());
    out.resize(len > 0 ? len : 0);
    BIO_free_all(b64);
    return out;
}

static std::string hex(const uint8_t* data, size_t len) {
    static const char hexc[] = "0123456789abcdef";
    std::string s(len * 2, '\0');
    for (size_t i = 0; i < len; i++) {
        s[i*2]   = hexc[data[i] >> 4];
        s[i*2+1] = hexc[data[i] & 0xF];
    }
    return s;
}

static std::vector<uint8_t> unhex(const std::string& s) {
    std::vector<uint8_t> out(s.size() / 2);
    for (size_t i = 0; i < s.size() / 2; i++) {
        unsigned int hi, lo;
        sscanf(s.c_str() + i*2, "%1x%1x", &hi, &lo);
        out[i] = (uint8_t)((hi << 4) | lo);
    }
    return out;
}

// ── AES-256-GCM ──
std::string OrchestratorCrypto::aesEncrypt(const std::string& plaintext,
                                             const std::string& key,
                                             const std::string& iv) {
    EVP_CIPHER_CTX* ctx = EVP_CIPHER_CTX_new();
    if (!ctx) return "";

    std::vector<uint8_t> ciphertext(plaintext.size() + 16);
    int len = 0, total = 0;

    EVP_EncryptInit_ex(ctx, EVP_aes_256_gcm(), nullptr,
                       (const uint8_t*)key.data(), (const uint8_t*)iv.data());
    EVP_EncryptUpdate(ctx, ciphertext.data(), &len,
                      (const uint8_t*)plaintext.data(), (int)plaintext.size());
    total = len;
    EVP_EncryptFinal_ex(ctx, ciphertext.data() + total, &len);
    total += len;

    // GCM tag (16 bytes)
    uint8_t tag[16];
    EVP_CIPHER_CTX_ctrl(ctx, EVP_CTRL_GCM_GET_TAG, 16, tag);
    EVP_CIPHER_CTX_free(ctx);

    ciphertext.resize(total);
    // Формат: iv(12) + ciphertext + tag(16) → base64
    std::string result;
    result.reserve(12 + total + 16);
    result.append(iv);
    result.append((const char*)ciphertext.data(), total);
    result.append((const char*)tag, 16);
    return base64Encode((const uint8_t*)result.data(), result.size());
}

std::string OrchestratorCrypto::aesDecrypt(const std::string& ciphertext,
                                             const std::string& key,
                                             const std::string& iv,
                                             const std::string& tag) {
    EVP_CIPHER_CTX* ctx = EVP_CIPHER_CTX_new();
    if (!ctx) return "";

    std::vector<uint8_t> plaintext(ciphertext.size());
    int len = 0, total = 0;

    EVP_DecryptInit_ex(ctx, EVP_aes_256_gcm(), nullptr,
                       (const uint8_t*)key.data(), (const uint8_t*)iv.data());
    EVP_DecryptUpdate(ctx, plaintext.data(), &len,
                      (const uint8_t*)ciphertext.data(), (int)ciphertext.size());
    total = len;

    // Установить tag для верификации
    EVP_CIPHER_CTX_ctrl(ctx, EVP_CTRL_GCM_SET_TAG, 16, (void*)tag.data());

    int ret = EVP_DecryptFinal_ex(ctx, plaintext.data() + total, &len);
    EVP_CIPHER_CTX_free(ctx);
    if (ret <= 0) return "";  // tag mismatch — данные повреждены
    total += len;
    return std::string((const char*)plaintext.data(), total);
}

// ── Публичный API ──

bool OrchestratorCrypto::init(const std::string& data_dir) {
    data_dir_ = data_dir;
    // Загрузить серверный ключ из файла
    std::string key_path = data_dir + "/server_key.hex";
    std::ifstream f(key_path);
    if (f) {
        std::getline(f, server_key_hex_);
        // Убрать возможный перевод строки
        while (!server_key_hex_.empty() && server_key_hex_.back() == '\n')
            server_key_hex_.pop_back();
    }
    if (server_key_hex_.empty()) {
        OLOG_WARN("[Crypto] server_key.hex not found or empty. Using random key.");
        // Генерировать временный ключ (не сохранён — после перезапуска старые данные не расшифровать)
        uint8_t tmp[32];
        RAND_bytes(tmp, 32);
        server_key_hex_ = hex(tmp, 32);
    }
    return true;
}

std::string OrchestratorCrypto::encrypt(const std::string& plaintext, const std::string& key_hex) {
    if (key_hex.empty()) return "";
    auto key = unhex(key_hex);
    if (key.size() != 32) return "";

    // Случайный IV (12 байт для GCM)
    uint8_t iv[12];
    RAND_bytes(iv, 12);

    return aesEncrypt(plaintext,
                      std::string((const char*)key.data(), 32),
                      std::string((const char*)iv, 12));
}

std::string OrchestratorCrypto::decrypt(const std::string& payload_b64, const std::string& key_hex) {
    if (key_hex.empty()) return "";
    auto key = unhex(key_hex);
    if (key.size() != 32) return "";

    auto bin = base64Decode(payload_b64);
    if (bin.size() < 28) return ""; // iv(12) + min ciphertext(0) + tag(16) = 28

    std::string iv((const char*)bin.data(), 12);
    std::string tag((const char*)bin.data() + bin.size() - 16, 16);
    std::string ct((const char*)bin.data() + 12, bin.size() - 28);

    return aesDecrypt(ct,
                      std::string((const char*)key.data(), 32),
                      iv, tag);
}

std::string OrchestratorCrypto::deriveKey(const std::string& email, const std::string& enc_key_hex,
                                            int iterations) {
    auto enc_key = unhex(enc_key_hex);
    // Salt = SHA-256(email)[0:16]
    uint8_t email_hash[SHA256_DIGEST_LENGTH];
    SHA256((const uint8_t*)email.c_str(), email.size(), email_hash);

    uint8_t derived[32];
    PKCS5_PBKDF2_HMAC(email.c_str(), (int)email.size(),
                       email_hash, 16,
                       iterations,
                       EVP_sha256(),
                       32, derived);
    return hex(derived, 32);
}

bool OrchestratorCrypto::verifySignature(const std::string& data,
                                           const std::string& signature_b64,
                                           const std::string& public_key_pem) {
    BIO* bio = BIO_new_mem_buf(public_key_pem.data(), (int)public_key_pem.size());
    if (!bio) return false;
    EC_KEY* key = PEM_read_bio_EC_PUBKEY(bio, nullptr, nullptr, nullptr);
    BIO_free(bio);
    if (!key) return false;

    // SHA-256 хеш данных
    uint8_t hash[SHA256_DIGEST_LENGTH];
    SHA256((const uint8_t*)data.data(), data.size(), hash);

    auto sig = base64Decode(signature_b64);

    int result = ECDSA_verify(0, hash, SHA256_DIGEST_LENGTH,
                               sig.data(), (int)sig.size(), key);
    EC_KEY_free(key);
    return result == 1;
}

std::string OrchestratorCrypto::sha256hex(const std::string& data) {
    uint8_t hash[SHA256_DIGEST_LENGTH];
    SHA256((const uint8_t*)data.data(), data.size(), hash);
    return hex(hash, SHA256_DIGEST_LENGTH);
}

std::string OrchestratorCrypto::generateNonce() {
    uint8_t buf[32];
    RAND_bytes(buf, 32);
    return hex(buf, 32);
}
