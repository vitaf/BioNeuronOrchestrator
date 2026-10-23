// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

#pragma once
// orchestrator_crypto.h — AES-256-GCM шифрование (общий подход с лицензированием)
#include <string>
#include <cstdint>
#include <vector>

class OrchestratorCrypto {
public:
    // Инициализация ключей из data_dir
    bool init(const std::string& data_dir);

    // AES-256-GCM шифрование payload (открытый текст → base64)
    std::string encrypt(const std::string& plaintext, const std::string& key_hex);
    // AES-256-GCM расшифрование (base64 → открытый текст)
    std::string decrypt(const std::string& payload_b64, const std::string& key_hex);

    // DeriveKey: PBKDF2-HMAC-SHA256 из email + encKey
    static std::string deriveKey(const std::string& email, const std::string& enc_key_hex,
                                  int iterations = 100000);

    // ECDSA-P256 проверка подписи
    static bool verifySignature(const std::string& data, const std::string& signature_b64,
                                 const std::string& public_key_pem);

    // SHA-256 хеш
    static std::string sha256hex(const std::string& data);

    // Генерация случайного nonce
    static std::string generateNonce();

private:
    std::string data_dir_;
    std::string server_key_hex_;  // серверный ключ шифрования

    // OpenSSL AES-256-GCM внутренние
    std::string aesEncrypt(const std::string& plaintext,
                            const std::string& key, const std::string& iv);
    std::string aesDecrypt(const std::string& ciphertext,
                            const std::string& key, const std::string& iv,
                            const std::string& tag);
};
