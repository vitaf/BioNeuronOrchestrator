// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

// test_orch_crypto.cpp — тесты криптографии оркестратора: AES-256-GCM, SHA-256, nonce, deriveKey.
#include <catch2/catch_test_macros.hpp>
#include "../src/orchestrator_crypto.h"
#include <cstring>

// Тестовый ключ (64 hex символов = 32 байта)
static const char* TEST_KEY = "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef";

TEST_CASE("OrchCrypto encrypt/decrypt roundtrip", "[crypto][aes]") {
    OrchestratorCrypto crypto;
    crypto.init("/tmp/test_orch_crypto");

    std::string plain = "{\"test\":\"data\",\"value\":42}";
    std::string enc = crypto.encrypt(plain, TEST_KEY);
    REQUIRE_FALSE(enc.empty());

    std::string dec = crypto.decrypt(enc, TEST_KEY);
    REQUIRE(dec == plain);
}

TEST_CASE("OrchCrypto encrypt with empty key returns empty", "[crypto][aes]") {
    OrchestratorCrypto crypto;
    crypto.init("/tmp/test_orch_crypto");

    std::string enc = crypto.encrypt("data", "");
    REQUIRE(enc.empty());
}

TEST_CASE("OrchCrypto encrypt with wrong-length key returns empty", "[crypto][aes]") {
    OrchestratorCrypto crypto;
    crypto.init("/tmp/test_orch_crypto");

    std::string enc = crypto.encrypt("data", "deadbeef"); // 8 hex = 4 bytes (не 32)
    REQUIRE(enc.empty());
}

TEST_CASE("OrchCrypto decrypt with wrong key returns empty", "[crypto][aes]") {
    OrchestratorCrypto crypto;
    crypto.init("/tmp/test_orch_crypto");

    std::string plain = "sensitive";
    std::string enc = crypto.encrypt(plain, TEST_KEY);
    REQUIRE_FALSE(enc.empty());

    std::string wrong_key = "fedcba9876543210fedcba9876543210fedcba9876543210fedcba9876543210";
    std::string dec = crypto.decrypt(enc, wrong_key);
    REQUIRE(dec.empty());
}

TEST_CASE("OrchCrypto decrypt corrupted data returns empty", "[crypto][aes]") {
    OrchestratorCrypto crypto;
    crypto.init("/tmp/test_orch_crypto");

    std::string enc = crypto.encrypt("sensitive data", TEST_KEY);
    REQUIRE_FALSE(enc.empty());

    if (enc.size() > 20) enc[20] ^= 0xFF;
    std::string dec = crypto.decrypt(enc, TEST_KEY);
    REQUIRE(dec.empty());
}

TEST_CASE("OrchCrypto decrypt truncated data returns empty", "[crypto][aes]") {
    OrchestratorCrypto crypto;
    crypto.init("/tmp/test_orch_crypto");

    std::string enc = crypto.encrypt("data", TEST_KEY);
    REQUIRE_FALSE(enc.empty());

    std::string truncated = enc.substr(0, 4);
    std::string dec = crypto.decrypt(truncated, TEST_KEY);
    REQUIRE(dec.empty());
}

TEST_CASE("OrchCrypto sha256hex known vector abc", "[crypto][sha256]") {
    std::string hash = OrchestratorCrypto::sha256hex("abc");
    REQUIRE(hash.size() == 64);
    REQUIRE(hash == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
}

TEST_CASE("OrchCrypto sha256hex empty string", "[crypto][sha256]") {
    std::string hash = OrchestratorCrypto::sha256hex("");
    REQUIRE(hash == "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
}

TEST_CASE("OrchCrypto sha256hex determinism", "[crypto][sha256]") {
    std::string h1 = OrchestratorCrypto::sha256hex("test");
    std::string h2 = OrchestratorCrypto::sha256hex("test");
    REQUIRE(h1 == h2);
}

TEST_CASE("OrchCrypto generateNonce produces 64-char hex", "[crypto][nonce]") {
    std::string n1 = OrchestratorCrypto::generateNonce();
    REQUIRE(n1.size() == 64);
}

TEST_CASE("OrchCrypto generateNonce produces unique values", "[crypto][nonce]") {
    std::string n1 = OrchestratorCrypto::generateNonce();
    std::string n2 = OrchestratorCrypto::generateNonce();
    std::string n3 = OrchestratorCrypto::generateNonce();
    REQUIRE(n1 != n2);
    REQUIRE(n2 != n3);
}

TEST_CASE("OrchCrypto deriveKey produces consistent results", "[crypto][pbkdf2]") {
    std::string k1 = OrchestratorCrypto::deriveKey("test@mindcopy.ru", TEST_KEY);
    std::string k2 = OrchestratorCrypto::deriveKey("test@mindcopy.ru", TEST_KEY);
    REQUIRE(k1 == k2);
    REQUIRE_FALSE(k1.empty());
}

TEST_CASE("OrchCrypto deriveKey different email different key", "[crypto][pbkdf2]") {
    std::string k1 = OrchestratorCrypto::deriveKey("a@test.com", TEST_KEY);
    std::string k2 = OrchestratorCrypto::deriveKey("b@test.com", TEST_KEY);
    REQUIRE(k1 != k2);
}

TEST_CASE("OrchCrypto verifySignature with invalid data", "[crypto][ecdsa]") {
    // Без валидного публичного ключа PEM верификация должна вернуть false
    bool ok = OrchestratorCrypto::verifySignature(
        "data", "invalid_sig", "invalid_pem");
    REQUIRE(ok == false);
}

TEST_CASE("OrchCrypto encrypt large payload", "[crypto][aes]") {
    OrchestratorCrypto crypto;
    crypto.init("/tmp/test_orch_crypto");

    std::string large(10000, 'X');
    std::string enc = crypto.encrypt(large, TEST_KEY);
    REQUIRE_FALSE(enc.empty());

    std::string dec = crypto.decrypt(enc, TEST_KEY);
    REQUIRE(dec == large);
}
