// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

// test_agent_config.cpp — тесты конфигурации агента.
#include <catch2/catch_test_macros.hpp>
#include "../agent/agent_config.h"
#include <cstdio>
#include <unistd.h>

static void writeFile(const char* path, const char* content) {
    FILE* f = fopen(path, "w");
    REQUIRE(f != nullptr);
    fputs(content, f);
    fclose(f);
}

TEST_CASE("AgentConfig default values", "[agent][config]") {
    AgentConfig cfg;
    REQUIRE(cfg.orchestrator_url == "http://127.0.0.1:8090");
    REQUIRE(cfg.poll_interval == 10);
    REQUIRE(cfg.heartbeat_period == 30);
    REQUIRE(cfg.max_cpu_load == 0.9f);
    REQUIRE(cfg.max_gpu_temp == 85);
    REQUIRE_FALSE(cfg.core_daemon_path.empty());
}

TEST_CASE("AgentConfig load valid JSON", "[agent][config]") {
    writeFile("/tmp/test_agent_cfg.json",
        "{"
        "  \"orchestrator_url\": \"http://localhost:8090\","
        "  \"node_key_path\": \"/etc/biocore/node_key\","
        "  \"core_daemon_path\": \"/usr/bin/biocore-daemon\","
        "  \"core_config_path\": \"/etc/biocore.conf\","
        "  \"poll_interval\": 5,"
        "  \"heartbeat_period\": 15,"
        "  \"max_cpu_load\": 0.75,"
        "  \"max_gpu_temp\": 80"
        "}");

    AgentConfig cfg;
    bool ok = cfg.load("/tmp/test_agent_cfg.json");
    REQUIRE(ok == true);
    REQUIRE(cfg.orchestrator_url == "http://localhost:8090");
    REQUIRE(cfg.poll_interval == 5);
    REQUIRE(cfg.heartbeat_period == 15);
    REQUIRE(cfg.max_cpu_load == 0.75f);
    REQUIRE(cfg.max_gpu_temp == 80);
    REQUIRE(cfg.core_daemon_path == "/usr/bin/biocore-daemon");
    REQUIRE(cfg.core_config_path == "/etc/biocore.conf");
    REQUIRE(cfg.node_key_path == "/etc/biocore/node_key");

    unlink("/tmp/test_agent_cfg.json");
}

TEST_CASE("AgentConfig load missing file", "[agent][config]") {
    AgentConfig cfg;
    bool ok = cfg.load("/tmp/nonexistent_agent_cfg.json");
    REQUIRE(ok == false);
}

TEST_CASE("AgentConfig load invalid JSON", "[agent][config]") {
    writeFile("/tmp/test_agent_bad.json", "not valid json {{{");
    AgentConfig cfg;
    bool ok = cfg.load("/tmp/test_agent_bad.json");
    REQUIRE(ok == false);
    unlink("/tmp/test_agent_bad.json");
}

TEST_CASE("AgentConfig print does not crash", "[agent][config]") {
    AgentConfig cfg;
    cfg.print();
    SUCCEED();
}
