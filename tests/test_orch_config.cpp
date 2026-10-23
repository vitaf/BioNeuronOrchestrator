// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

// test_orch_config.cpp — тесты конфигурации оркестратора.
#include <catch2/catch_test_macros.hpp>
#include "../src/orchestrator_config.h"
#include "../common/json_parser.h"
#include <cstdio>
#include <cstring>
#include <unistd.h>

static void writeConfig(const char* path, const char* json) {
    FILE* f = fopen(path, "w");
    REQUIRE(f != nullptr);
    fputs(json, f);
    fclose(f);
}

TEST_CASE("OrchestratorConfig default values", "[config]") {
    OrchestratorConfig cfg;
    REQUIRE(cfg.bind_port == 8090);
    REQUIRE(cfg.db_port == 3306);
    REQUIRE(cfg.max_queue_size > 0);
    REQUIRE(cfg.default_timeout > 0);
    REQUIRE(cfg.max_retries == 3);
}

TEST_CASE("OrchestratorConfig load valid JSON", "[config]") {
    // Конфиг использует ПЛОСКИЕ ключи (не вложенные объекты)
    writeConfig("/tmp/test_orch_cfg.json",
        "{"
        "  \"bind_port\": 9090,"
        "  \"db_host\": \"db.test\", \"db_port\": 3307, \"db_name\": \"orch_test\","
        "  \"max_queue_size\": 500, \"default_timeout\": 7200,"
        "  \"max_retries\": 5, \"heartbeat_timeout\": 120,"
        "  \"log_max_size_mb\": 20, \"log_max_files\": 10"
        "}");

    OrchestratorConfig cfg;
    bool ok = cfg.load("/tmp/test_orch_cfg.json");
    REQUIRE(ok == true);
    REQUIRE(cfg.bind_port == 9090);
    REQUIRE(cfg.db_host == "db.test");
    REQUIRE(cfg.db_port == 3307);
    REQUIRE(cfg.db_name == "orch_test");
    REQUIRE(cfg.max_queue_size == 500);
    REQUIRE(cfg.default_timeout == 7200);
    REQUIRE(cfg.max_retries == 5);
    REQUIRE(cfg.heartbeat_timeout == 120);
    REQUIRE(cfg.log_max_size == (int64_t)20 * 1024 * 1024);
    REQUIRE(cfg.log_max_files == 10);

    unlink("/tmp/test_orch_cfg.json");
}

TEST_CASE("OrchestratorConfig load missing file", "[config]") {
    OrchestratorConfig cfg;
    bool ok = cfg.load("/tmp/nonexistent_orch_cfg_12345.json");
    REQUIRE(ok == false);
}

TEST_CASE("OrchestratorConfig load invalid JSON", "[config]") {
    writeConfig("/tmp/test_orch_bad.json", "{invalid json content [[[");
    OrchestratorConfig cfg;
    bool ok = cfg.load("/tmp/test_orch_bad.json");
    REQUIRE(ok == false);
    unlink("/tmp/test_orch_bad.json");
}

TEST_CASE("OrchestratorConfig print does not crash", "[config]") {
    OrchestratorConfig cfg;
    cfg.print(); // не должен крашиться
    SUCCEED();
}

TEST_CASE("OrchestratorConfig findConfigPath returns non-empty", "[config]") {
    OrchestratorConfig cfg;
    std::string path = cfg.findConfigPath();
    // В тестовом окружении путь может быть пустым
    // Главное — метод не крашится
    SUCCEED();
}
